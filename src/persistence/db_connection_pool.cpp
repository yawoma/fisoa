#include "persistence/db_connection_pool.h"

#include "persistence/schema_migrator.h"
#include "utils/database.h"
#include "utils/logger.h"

#include <stdexcept>
#include <utility>

namespace fdao
{
namespace
{
bool is_in_memory(const DbConfig& config)
{
    return config.file.empty() || config.file == ":memory:";
}
}    // namespace

DbConnectionPool::DbConnectionPool(DbConfig config): m_config(std::move(config))
{
    const std::string file = m_config.file.empty() ? ":memory:" : m_config.file;

    m_writer               = std::make_unique<SQLite::Database>(
        file, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE, m_config.busyTimeoutMs);
    if (!is_in_memory(m_config))
    {
        fisoa::enable_wal(*m_writer);
    }
    fisoa::apply_connection_pragmas(*m_writer);

    if (m_config.migrate && SchemaMigrator(*m_writer).upgrade_to_latest() < 0)
    {
        throw std::runtime_error("database schema migration failed");
    }

    if (!is_in_memory(m_config))
    {
        for (std::size_t i = 0; i < m_config.readers; ++i)
        {
            auto reader = std::make_unique<SQLite::Database>(
                file, SQLite::OPEN_READONLY, m_config.busyTimeoutMs);
            fisoa::apply_connection_pragmas(*reader);
            m_freeReaders.push_back(reader.get());
            m_readers.push_back(std::move(reader));
        }
    }
}

DbConnectionPool::~DbConnectionPool()
{
    try
    {
        close();
    }
    catch (...)    // never throw from a destructor
    {
        get_logger().error("Error while closing the database connection pool");
    }
}

DbConnectionPool::Lease
DbConnectionPool::acquire_writer_locked(std::unique_lock<std::mutex>& lock)
{
    m_changed.wait(lock, [this] { return !m_writerBusy || m_closed; });
    if (m_closed)
    {
        throw std::runtime_error("database connection pool is closed");
    }
    m_writerBusy = true;
    return Lease(
        m_writer.get(),
        [this]
        {
            {
                const std::lock_guard<std::mutex> guard(m_mutex);
                m_writerBusy = false;
            }
            m_changed.notify_all();
        });
}

DbConnectionPool::Lease DbConnectionPool::acquire_writer()
{
    std::unique_lock<std::mutex> lock(m_mutex);
    return acquire_writer_locked(lock);
}

DbConnectionPool::Lease DbConnectionPool::acquire_reader()
{
    std::unique_lock<std::mutex> lock(m_mutex);
    if (m_closed)
    {
        throw std::runtime_error("database connection pool is closed");
    }
    if (m_readers.empty())
    {
        return acquire_writer_locked(lock);    // in-memory database: single connection
    }
    m_changed.wait(lock, [this] { return !m_freeReaders.empty() || m_closed; });
    if (m_closed)
    {
        throw std::runtime_error("database connection pool is closed");
    }
    SQLite::Database* reader = m_freeReaders.back();
    m_freeReaders.pop_back();
    return Lease(
        reader,
        [this, reader]
        {
            {
                const std::lock_guard<std::mutex> guard(m_mutex);
                m_freeReaders.push_back(reader);
            }
            m_changed.notify_all();
        });
}

void DbConnectionPool::close()
{
    std::unique_lock<std::mutex> lock(m_mutex);
    if (m_closed)
    {
        return;
    }
    m_closed = true;
    m_changed.notify_all();    // wake up blocked acquirers (they throw)
    // wait for the leases that are still alive
    m_changed.wait(
        lock,
        [this] { return !m_writerBusy && m_freeReaders.size() == m_readers.size(); });
    m_freeReaders.clear();
    m_readers.clear();
    m_writer.reset();    // closing the last connection checkpoints the WAL
}
}    // namespace fdao
