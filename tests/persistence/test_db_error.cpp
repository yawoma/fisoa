#include "persistence/dao_guard.h"
#include "persistence/db_error.h"

#include <SQLiteCpp/Database.h>
#include <SQLiteCpp/Exception.h>
#include <SQLiteCpp/Statement.h>
#include <gtest/gtest.h>
#include <sqlite3.h>
#include <stdexcept>

namespace fdao
{
namespace
{
TEST(DbErrorTest, maps_primary_result_codes)
{
    EXPECT_EQ(map_exception(SQLite::Exception("busy", SQLITE_BUSY)), DbError::Busy);
    EXPECT_EQ(map_exception(SQLite::Exception("locked", SQLITE_LOCKED)), DbError::Busy);
    EXPECT_EQ(
        map_exception(SQLite::Exception("constraint", SQLITE_CONSTRAINT)),
        DbError::Constraint);
    EXPECT_EQ(
        map_exception(SQLite::Exception("full", SQLITE_FULL)), DbError::StorageFull);
    EXPECT_EQ(
        map_exception(SQLite::Exception("corrupt", SQLITE_CORRUPT)), DbError::Corrupt);
    EXPECT_EQ(map_exception(SQLite::Exception("other", SQLITE_ERROR)), DbError::Internal);
}

TEST(DbErrorTest, maps_a_real_constraint_violation)
{
    // NOLINTNEXTLINE (readability-identifier-length)
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE t (id INTEGER PRIMARY KEY, v TEXT UNIQUE)");
    db.exec("INSERT INTO t (v) VALUES ('a')");
    try
    {
        db.exec("INSERT INTO t (v) VALUES ('a')");
        FAIL() << "expected a constraint violation";
    }
    catch (const SQLite::Exception& e)
    {
        EXPECT_EQ(map_exception(e), DbError::Constraint);
    }
}

TEST(DbErrorTest, has_a_name_for_every_category)
{
    EXPECT_STREQ(to_string(DbError::Busy), "busy");
    EXPECT_STREQ(to_string(DbError::Constraint), "constraint");
    EXPECT_STREQ(to_string(DbError::StorageFull), "storage-full");
    EXPECT_STREQ(to_string(DbError::Corrupt), "corrupt");
    EXPECT_STREQ(to_string(DbError::Internal), "internal");
    EXPECT_STREQ(to_string(DbError::None), "none");
}

TEST(DaoGuardTest, returns_the_fallback_instead_of_throwing)
{
    // NOLINTNEXTLINE (readability-identifier-length)
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    const int        result = guarded(
        "query a missing table", -7,
        [&]
        {
            SQLite::Statement query(db, "SELECT * FROM does_not_exist");    // throws
            return query.exec();
        });
    EXPECT_EQ(result, -7);
}

TEST(DaoGuardTest, does_not_swallow_other_exceptions)
{
    EXPECT_THROW(
        guarded("fail", 0, []() -> int { throw std::logic_error("bug"); }),
        std::logic_error);
}

TEST(DaoGuardTest, write_scope_rolls_back_when_not_committed)
{
    // NOLINTNEXTLINE (readability-identifier-length)
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE t (v INTEGER)");
    {
        WriteScope scope(db);
        db.exec("INSERT INTO t VALUES (1)");
    }    // no commit() -> rollback
    EXPECT_EQ(db.execAndGet("SELECT COUNT(*) FROM t").getInt(), 0);
    {
        WriteScope scope(db);
        db.exec("INSERT INTO t VALUES (1)");
        scope.commit();
    }
    EXPECT_EQ(db.execAndGet("SELECT COUNT(*) FROM t").getInt(), 1);
}

TEST(DaoGuardTest, write_scope_joins_an_outer_transaction)
{
    // NOLINTNEXTLINE (readability-identifier-length)
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    db.exec("CREATE TABLE t (v INTEGER)");
    SQLite::Transaction outer(db);
    {
        WriteScope inner(db);    // must not try to BEGIN again
        db.exec("INSERT INTO t VALUES (1)");
        inner.commit();    // no-op: the outer transaction decides
    }
    // outer not committed -> everything is rolled back
}
}    // namespace
}    // namespace fdao
