#ifndef DATABASE_H
#define DATABASE_H

#include "SQLiteCpp/Database.h"
#include <cstdint>
#include <optional>
#include <string>

namespace fisoa
{
constexpr int DEFAULT_BUSY_TIMEOUT_MS = 5000;

bool          create_database_directory();

/**
 * Path of the database file: the value of the FISOA_DB_PATH environment variable
 * if set (e.g. the writable data volume on the device), otherwise
 * <SOURCE_DIR>/data/fisoa.db3.
 */
std::string   get_database_path();

/**
 * Settings that SQLite keeps per connection and that must therefore be applied on
 * every connection that is opened: foreign_keys=ON (off by default) and
 * synchronous=FULL (a committed transaction survives power loss).
 */
void          apply_connection_pragmas(SQLite::Database& database);

/// Switch the database file to WAL journal mode (persistent in the file).
void          enable_wal(SQLite::Database& database);

class DatabaseManager
{
public:
    /// Opens a new connection with the per-connection pragmas applied and WAL enabled.
    static std::optional<SQLite::Database> instance();
};

/**Getting millisecond timestamp since the Unix epoch*/
int64_t get_timestamp_millisecond();

namespace uuid
{
std::string generate();
}    // namespace uuid
}    // namespace fisoa

#endif    // DATABASE_H
