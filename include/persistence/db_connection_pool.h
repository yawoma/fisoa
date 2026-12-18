#ifndef DB_CONNECTION_POOL_H
#define DB_CONNECTION_POOL_H

#include "SQLiteCpp/Database.h"
#include "utils/database.h"

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace fdao
{
struct DbConfig
{
    std::string file;    ///< database file, or ":memory:"
    int         busyTimeoutMs = fisoa::DEFAULT_BUSY_TIMEOUT_MS;
    std::size_t readers       = 4;       ///< number of read-only connections
    bool        migrate       = true;    ///< run SchemaMigrator at startup
};

/**
 * Connection pool of the persistence layer: ONE writer connection plus N read-only
 * reader connections (SQLiteCpp has no pool of its own).
 *
 * - A SQLite::Database and its statements must not be used by several threads at
 *   the same time: a connection is handed out through an RAII Lease and used by one
 *   thread until the lease is released.
 * - Writes are serialised: acquire_writer() blocks while another lease on the
 *   writer is alive (WAL allows concurrent readers during that time).
 * - Every connection gets the per-connection pragmas (foreign_keys, synchronous);
 *   WAL is enabled once on the writer.
 * - With ":memory:" (or readers == 0) there are no separate readers, since each
 *   in-memory connection would be a different database: acquire_reader() then
 *   hands out the writer connection.
 * - Keep leases short and do not keep a SQLite::Statement open across leases: an
 *   open read statement blocks WAL checkpoints.
 */
class DbConnectionPool    // NOLINT (cppcoreguidelines-special-member-functions)
{
public:
    class Lease
    {
    public:
        Lease() = default;
        ~Lease() { release(); }

        Lease(const Lease&)            = delete;
        Lease& operator=(const Lease&) = delete;
        Lease(Lease&& other) noexcept
            : m_db(other.m_db), m_release(std::move(other.m_release))
        {
            other.m_db      = nullptr;
            other.m_release = nullptr;
        }
        Lease& operator=(Lease&& other) noexcept
        {
            if (this != &other)
            {
                release();
                m_db            = other.m_db;
                m_release       = std::move(other.m_release);
                other.m_db      = nullptr;
                other.m_release = nullptr;
            }
            return *this;
        }

        SQLite::Database& operator*() const { return *m_db; }
        SQLite::Database* operator->() const { return m_db; }
        explicit          operator bool() const { return m_db != nullptr; }

    private:
        friend class DbConnectionPool;
        Lease(SQLite::Database* database, std::function<void()> release)
            : m_db(database), m_release(std::move(release))
        {
        }
        void release()
        {
            if (m_release)
            {
                m_release();
            }
            m_db      = nullptr;
            m_release = nullptr;
        }

        SQLite::Database*     m_db = nullptr;
        std::function<void()> m_release;
    };

    /// Opens the connections and (if config.migrate) upgrades the schema.
    /// Throws SQLite::Exception / std::runtime_error if the database cannot be opened
    /// or migrated.
    explicit DbConnectionPool(DbConfig config);
    ~DbConnectionPool();

    DbConnectionPool(const DbConnectionPool&)                        = delete;
    DbConnectionPool&             operator=(const DbConnectionPool&) = delete;

    Lease                         acquire_writer();
    Lease                         acquire_reader();

    /// Waits for all leases to be returned, then closes every connection
    /// (closing the last connection checkpoints the WAL). Idempotent.
    void                          close();

    [[nodiscard]] const DbConfig& config() const { return m_config; }

private:
    Lease    acquire_writer_locked(std::unique_lock<std::mutex>& lock);

    DbConfig m_config;
    std::unique_ptr<SQLite::Database>              m_writer;
    std::vector<std::unique_ptr<SQLite::Database>> m_readers;

    std::mutex                                     m_mutex;
    std::condition_variable                        m_changed;
    bool                                           m_writerBusy = false;
    std::vector<SQLite::Database*>                 m_freeReaders;
    bool                                           m_closed = false;
};
}    // namespace fdao

#endif    // DB_CONNECTION_POOL_H
