#include "persistence/schema_migrator.h"

#include "SQLiteCpp/Exception.h"
#include "SQLiteCpp/Transaction.h"
#include "persistence/airplane_data_access.h"
#include "persistence/booking_data_access.h"
#include "persistence/company_data_access.h"
#include "persistence/customer_data_access.h"
#include "persistence/flight_data_access.h"
#include "utils/logger.h"

#include <stdexcept>
#include <string>

namespace fdao
{
SchemaMigrator::SchemaMigrator(SQLite::Database& database): m_db(database) {}

int SchemaMigrator::current_version() const
{
    return m_db.execAndGet("PRAGMA user_version").getInt();
}

void SchemaMigrator::apply_step(int version)
{
    switch (version)
    {
        case 1:
        {
            // initial schema, in foreign-key dependency order
            CustomerDataAccess customers(m_db);
            CompanyDataAccess  companies(m_db);
            AirplaneDataAccess airplanes(m_db);
            FlightDataAccess   flights(m_db);
            BookingDataAccess  bookings(m_db);
            if (customers.create_table() < 0 || companies.create_table() < 0 ||
                airplanes.create_table() < 0 || flights.create_table() < 0 ||
                bookings.create_table() < 0)
            {
                throw std::runtime_error("initial schema creation failed");
            }
            break;
        }
        default:
            throw std::logic_error("unknown schema version " + std::to_string(version));
    }
}

int SchemaMigrator::upgrade_to_latest()
{
    try
    {
        int version = current_version();
        if (version > LATEST_VERSION)
        {
            get_logger().error(
                "Database schema version " + std::to_string(version) +
                " is newer than this application supports (" +
                std::to_string(LATEST_VERSION) + ")");
            return -1;
        }
        while (version < LATEST_VERSION)
        {
            const int           next = version + 1;
            SQLite::Transaction transaction(m_db, SQLite::TransactionBehavior::IMMEDIATE);
            apply_step(next);
            m_db.exec("PRAGMA user_version = " + std::to_string(next));
            transaction.commit();
            get_logger().info(
                "Database schema migrated to version " + std::to_string(next));
            version = next;
        }
        return version;
    }
    catch (const SQLite::Exception& e)
    {
        get_logger().error(std::string("Schema migration failed: ") + e.what());
        return -1;
    }
}
}    // namespace fdao
