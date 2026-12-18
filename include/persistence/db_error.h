#ifndef DB_ERROR_H
#define DB_ERROR_H

#include "SQLiteCpp/Exception.h"
#include <cstdint>

namespace fdao
{
/**
 * Persistence-layer error categories.
 * SQLite::Exception never crosses the persistence boundary: it is caught in the
 * DAOs and mapped to one of these categories (used for logging and for callers
 * that need to decide whether a retry makes sense).
 */
enum class DbError : std::uint8_t
{
    None,
    Busy,    ///< SQLITE_BUSY / SQLITE_LOCKED: another writer holds the lock, retry may
             ///< help
    Constraint,     ///< UNIQUE / NOT NULL / FOREIGN KEY / CHECK violation
    StorageFull,    ///< SQLITE_FULL: disk full
    Corrupt,        ///< SQLITE_CORRUPT / SQLITE_NOTADB
    Internal        ///< anything else
};

/// Maps a SQLite exception to a persistence error category.
DbError     map_exception(const SQLite::Exception& exception) noexcept;

/// Human readable name of the category (for logs).
const char* to_string(DbError error) noexcept;
}    // namespace fdao

#endif    // DB_ERROR_H
