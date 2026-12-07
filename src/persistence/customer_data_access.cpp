#include "persistence/customer_data_access.h"

#include "SQLiteCpp/Database.h"
#include "SQLiteCpp/Statement.h"
#include "persistence/dao_guard.h"
#include "utils/database.h"
#include "utils/logger.h"

#include <optional>
#include <string>
#include <vector>

namespace fdao
{
namespace
{
const char* const CUSTOMER_COLUMNS =
    "id, uuid, firstName, name, email, phone, address, gender, passportId";

Customer read_customer(SQLite::Statement& query)
{
    return Customer{
        .id         = query.getColumn("id").getUInt(),
        .uuid       = query.getColumn("uuid").getString(),
        .firstName  = query.getColumn("firstName").getString(),
        .name       = query.getColumn("name").getString(),
        .email      = query.getColumn("email").getString(),
        .phone      = query.getColumn("phone").getString(),
        .address    = query.getColumn("address").getString(),
        .gender     = query.getColumn("gender").getString(),
        .passportId = query.getColumn("passportId").getString()};
}
}    // namespace

CustomerDataAccess::CustomerDataAccess(SQLite::Database& database): m_db(database) {}

int CustomerDataAccess::insert_customer(const Customer& customer)
{
    return guarded(
        "insert customer " + customer.uuid, 0,
        [&]
        {
            SQLite::Statement query(
                m_db, "INSERT INTO Customers (uuid, firstName, name, email, phone, "
                      "address, gender, passportId) VALUES (?, ?, ?, ?, ?, ?, ?, ?)");
            int col = 0;
            query.bind(++col, customer.uuid);
            query.bind(++col, customer.firstName);
            query.bind(++col, customer.name);
            query.bind(++col, customer.email);
            query.bind(++col, customer.phone);
            query.bind(++col, customer.address);
            query.bind(++col, customer.gender);
            query.bind(++col, customer.passportId);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Customer with uuid " + customer.uuid + " inserted successfully");
            }
            return result;
        });
}

int CustomerDataAccess::update_customer(const Customer& customer)
{
    return guarded(
        "update customer " + customer.uuid, 0,
        [&]
        {
            SQLite::Statement query(
                m_db,
                "UPDATE Customers SET firstName = ?, name = ?, email = ?, "
                "phone = ?, address = ?, gender = ?, passportId = ? WHERE uuid = ?");
            int col = 0;
            query.bind(++col, customer.firstName);
            query.bind(++col, customer.name);
            query.bind(++col, customer.email);
            query.bind(++col, customer.phone);
            query.bind(++col, customer.address);
            query.bind(++col, customer.gender);
            query.bind(++col, customer.passportId);
            query.bind(++col, customer.uuid);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Customer with uuid " + customer.uuid +
                    " has been updated successfully");
            }
            return result;
        });
}

int CustomerDataAccess::delete_customer(const std::string& customer_uuid)
{
    return guarded(
        "delete customer " + customer_uuid, 0,
        [&]
        {
            SQLite::Statement query(m_db, "DELETE FROM Customers WHERE uuid = ?");
            query.bind(1, customer_uuid);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Customer with uuid " + customer_uuid +
                    " has been deleted successfully");
            }
            return result;
        });
}

std::optional<Customer> CustomerDataAccess::get_customer(const std::string& customer_uuid)
{
    return guarded<std::optional<Customer>>(
        "get customer " + customer_uuid, std::nullopt,
        [&]() -> std::optional<Customer>
        {
            SQLite::Statement query(
                m_db, std::string("SELECT ") + CUSTOMER_COLUMNS +
                          " FROM Customers WHERE uuid = ?");
            query.bind(1, customer_uuid);
            if (query.executeStep())
            {
                return read_customer(query);
            }
            return std::nullopt;
        });
}

std::vector<Customer> CustomerDataAccess::list_customers()
{
    return guarded<std::vector<Customer>>(
        "list customers", {},
        [&]
        {
            SQLite::Statement query(
                m_db, std::string("SELECT ") + CUSTOMER_COLUMNS + " FROM Customers");
            std::vector<Customer> customers;
            while (query.executeStep())
            {
                customers.push_back(read_customer(query));
            }
            return customers;
        });
}

int CustomerDataAccess::create_table()
{
    if (m_db.getHandle() == nullptr)
    {
        get_logger().error("Database has not been connected");
        return -1;
    }
    return guarded(
        "create Customers table", -1,
        [&]
        {
            // Check if the customers table exists, if not create it
            if (m_db.tableExists("Customers"))
            {
                get_logger().info("Customers table found.");
                return 0;
            }
            const int created = m_db.exec(
                "CREATE TABLE Customers ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                "uuid TEXT NOT NULL UNIQUE, "
                "firstName TEXT NOT NULL, "
                "name TEXT NOT NULL, "
                "email TEXT NOT NULL, "
                "phone TEXT NOT NULL, "
                "address TEXT NOT NULL, "
                "gender TEXT, "
                "passportId TEXT NOT NULL UNIQUE)");
            if (created >= 0)
            {
                get_logger().info("Customers table created successfully.");
            }
            return created;
        });
}
}    // namespace fdao
