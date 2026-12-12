#include "SQLiteCpp/Exception.h"
#include "persistence/customer_data_access.h"
#include "persistence/schema_migrator.h"
#include "utils/logger.h"

#include <SQLiteCpp/Database.h>
#include <gtest/gtest.h>
#include <stdexcept>

namespace fdao
{
namespace
{
class SchemaMigratorTest : public ::testing::Test
{
protected:
    SQLite::Database db{":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE};
};

TEST_F(SchemaMigratorTest, new_database_starts_at_version_zero)
{
    EXPECT_EQ(SchemaMigrator(db).current_version(), 0);
}

TEST_F(SchemaMigratorTest, upgrade_creates_the_schema_and_sets_user_version)
{
    SchemaMigrator migrator(db);
    EXPECT_EQ(migrator.upgrade_to_latest(), SchemaMigrator::LATEST_VERSION);
    EXPECT_EQ(migrator.current_version(), SchemaMigrator::LATEST_VERSION);
    for (const char* table:
         {"Customers", "Companies", "Airplanes", "Flights", "Bookings"})
    {
        EXPECT_TRUE(db.tableExists(table)) << table;
    }
}

TEST_F(SchemaMigratorTest, upgrade_is_idempotent)
{
    SchemaMigrator migrator(db);
    ASSERT_EQ(migrator.upgrade_to_latest(), SchemaMigrator::LATEST_VERSION);
    EXPECT_EQ(migrator.upgrade_to_latest(), SchemaMigrator::LATEST_VERSION);
}

TEST_F(SchemaMigratorTest, adopts_a_database_created_by_the_former_create_table_calls)
{
    // legacy database: tables exist and contain data, user_version is still 0
    CustomerDataAccess customers(db);
    ASSERT_GE(customers.create_table(), 0);
    Customer customer{
        .uuid       = "legacy-uuid",
        .firstName  = "Bob",
        .name       = "Kitani",
        .email      = "bob@test.com",
        .phone      = "0600000000",
        .address    = "somewhere",
        .gender     = "",
        .passportId = "AA0000000"};
    ASSERT_GT(customers.insert_customer(customer), 0);

    SchemaMigrator migrator(db);
    EXPECT_EQ(migrator.upgrade_to_latest(), SchemaMigrator::LATEST_VERSION);
    EXPECT_TRUE(customers.get_customer("legacy-uuid").has_value());    // data kept
    EXPECT_TRUE(db.tableExists("Bookings"));
}

TEST_F(SchemaMigratorTest, refuses_a_database_newer_than_the_application)
{
    db.exec("PRAGMA user_version = 99");
    SchemaMigrator migrator(db);
    EXPECT_EQ(migrator.upgrade_to_latest(), -1);
    EXPECT_EQ(migrator.current_version(), 99);    // untouched
    EXPECT_FALSE(db.tableExists("Customers"));
}

TEST_F(SchemaMigratorTest, a_failing_step_is_rolled_back_entirely)
{
    // An index named "Flights" makes CREATE TABLE Flights fail after Customers,
    // Companies and Airplanes have been created inside the same step.
    db.exec("CREATE TABLE Other (v INTEGER)");
    db.exec("CREATE INDEX Flights ON Other (v)");

    SchemaMigrator migrator(db);
    EXPECT_THROW(migrator.upgrade_to_latest(), std::runtime_error);
    EXPECT_EQ(migrator.current_version(), 0);
    EXPECT_FALSE(db.tableExists("Customers"));    // rolled back with the failed step
    EXPECT_FALSE(db.tableExists("Companies"));
    EXPECT_FALSE(db.tableExists("Airplanes"));
}
}    // namespace
}    // namespace fdao
