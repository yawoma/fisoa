#include "utils/database.h"

#include "SQLiteCpp/Database.h"
#include "utils/logger.h"
#include "uuid.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <optional>
#include <random>
#include <string>

namespace fisoa
{
std::string get_database_path()
{
    const char* const from_env =
        std::getenv("FISOA_DB_PATH");    // NOLINT(concurrency-mt-unsafe)
    if (from_env != nullptr && *from_env != '\0')
    {
        return from_env;
    }
    return std::string(SOURCE_DIR) + "/data/fisoa.db3";
}

bool create_database_directory()
{
    const std::filesystem::path dir =
        std::filesystem::path(get_database_path()).parent_path();

    if (!dir.empty() && !std::filesystem::exists(dir))
    {
        try
        {
            std::filesystem::create_directories(dir);
            return true;
        }
        catch (const std::filesystem::filesystem_error& e)
        {
            std::string err_msg =
                "Error creating database directory: " + std::string(e.what());
            get_logger().error(err_msg);
            return false;
        }
    }
    return true;    // Directory already exists
}

void apply_connection_pragmas(SQLite::Database& database)
{
    database.exec("PRAGMA foreign_keys = ON");
    database.exec("PRAGMA synchronous = FULL");
}

void enable_wal(SQLite::Database& database)
{
    database.exec("PRAGMA journal_mode = WAL");
}

std::optional<SQLite::Database> DatabaseManager::instance()
{
    if (create_database_directory())
    {
        const std::string DB_PATH = get_database_path();
        SQLite::Database  database{
            DB_PATH, SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE,
            DEFAULT_BUSY_TIMEOUT_MS};
        enable_wal(database);
        apply_connection_pragmas(database);
        return database;
    }

    return std::nullopt;
}

int64_t get_timestamp_millisecond()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

namespace uuid
{
std::string generate()
{
    // The engine is seeded once per thread (seeding a mt19937 from random_device on
    // every call is expensive and this function is called for every new entity).
    thread_local std::mt19937 engine = []
    {
        std::random_device rdevice;
        auto               seed_data = std::array<int, std::mt19937::state_size>{};
        std::ranges::generate(seed_data.begin(), seed_data.end(), std::ref(rdevice));
        std::seed_seq seq(std::begin(seed_data), std::end(seed_data));
        return std::mt19937(seq);
    }();
    thread_local uuids::uuid_random_generator gen{engine};

    return uuids::to_string(gen());
}
}    // namespace uuid
}    // namespace fisoa
