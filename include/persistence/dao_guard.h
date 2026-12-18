#ifndef DAO_GUARD_H
#define DAO_GUARD_H

#include "SQLiteCpp/Database.h"
#include "SQLiteCpp/Exception.h"
#include "SQLiteCpp/Transaction.h"
#include "persistence/db_error.h"
#include "utils/logger.h"

#include <optional>
#include <sqlite3.h>
#include <string>
#include <utility>

namespace fdao
{
/**
 * Runs `operation` (statement preparation, binding and execution) and turns any
 * SQLite::Exception into a logged failure: returns `fallback` instead of throwing.
 * Statement preparation and binding are inside the guarded scope on purpose, since
 * they can throw as well (e.g. missing table).
 */
template<typename Result, typename Operation>
Result guarded(const std::string& context, Result fallback, Operation&& operation)
{
    try
    {
        return std::forward<Operation>(operation)();
    }
    catch (const SQLite::Exception& e)
    {
        get_logger().error(
            "Failed to " + context + " [" + to_string(map_exception(e)) +
            "] : " + e.what());
        return fallback;
    }
}

/**
 * RAII write scope: opens a `BEGIN IMMEDIATE` transaction unless the caller already
 * opened one (so the DAOs can be composed in an outer transaction). IMMEDIATE takes
 * the write lock up front, which avoids SQLITE_BUSY(_SNAPSHOT) when a read is
 * followed by a write. Rolls back automatically if commit() is not reached.
 */
class WriteScope
{
public:
    explicit WriteScope(SQLite::Database& database)
    {
        if (sqlite3_get_autocommit(database.getHandle()) != 0)
        {
            m_transaction.emplace(database, SQLite::TransactionBehavior::IMMEDIATE);
        }
    }

    void commit()
    {
        if (m_transaction)
        {
            m_transaction->commit();
        }
    }

private:
    std::optional<SQLite::Transaction> m_transaction;
};
}    // namespace fdao

#endif    // DAO_GUARD_H
