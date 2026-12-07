#include "persistence/db_error.h"

#include <sqlite3.h>

namespace fdao
{
DbError map_exception(const SQLite::Exception& exception) noexcept
{
    // The extended code (if any, otherwise -1) carries the primary code in its 8 low bits
    const int PRIMARY_MASK = 0xFF;
    const int extended     = exception.getExtendedErrorCode();
    const int primary =
        (extended >= 0 ? extended : exception.getErrorCode()) & PRIMARY_MASK;
    switch (primary)
    {
        case SQLITE_BUSY:
        case SQLITE_LOCKED:
            return DbError::Busy;
        case SQLITE_CONSTRAINT:
            return DbError::Constraint;
        case SQLITE_FULL:
            return DbError::StorageFull;
        case SQLITE_CORRUPT:
        case SQLITE_NOTADB:
            return DbError::Corrupt;
        default:
            return DbError::Internal;
    }
}

const char* to_string(DbError error) noexcept
{
    switch (error)
    {
        case DbError::None:
            return "none";
        case DbError::Busy:
            return "busy";
        case DbError::Constraint:
            return "constraint";
        case DbError::StorageFull:
            return "storage-full";
        case DbError::Corrupt:
            return "corrupt";
        case DbError::Internal:
            return "internal";
    }
    return "internal";
}
}    // namespace fdao
