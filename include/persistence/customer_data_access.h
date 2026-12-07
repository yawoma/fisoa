#ifndef CUSTOMER_DATA_ACCESS_H
#define CUSTOMER_DATA_ACCESS_H

#include "SQLiteCpp/Database.h"
#include <SQLiteCpp/SQLiteCpp.h>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace fdao
{
struct Customer
{
    uint32_t    id = 0;
    std::string uuid;
    std::string firstName;
    std::string name;
    std::string email;
    std::string phone;
    std::string address;
    std::string gender;
    std::string passportId;
};

/**
 * Customer persistence interface. The business layer depends on this abstraction
 * only (constructor injection), which allows GoogleMock doubles in unit tests.
 */
class ICustomerDao    // NOLINT (cppcoreguidelines-special-member-functions)
{
public:
    virtual ~ICustomerDao()                                                   = default;

    ICustomerDao(const ICustomerDao&)                                         = delete;
    ICustomerDao&                   operator=(const ICustomerDao&)            = delete;

    virtual int                     insert_customer(const Customer& customer) = 0;
    virtual int                     update_customer(const Customer& customer) = 0;
    virtual int                     delete_customer(const std::string& customer_uuid) = 0;
    virtual std::optional<Customer> get_customer(const std::string& customer_uuid)    = 0;
    virtual std::vector<Customer>   list_customers()                                  = 0;

    virtual int                     create_table()                                    = 0;

protected:
    ICustomerDao() = default;
};

// NOLINTNEXTLINE(cppcoreguidelines-special-member-functions)
class CustomerDataAccess : public ICustomerDao
{
public:
    explicit CustomerDataAccess(SQLite::Database& database);
    ~CustomerDataAccess() override                               = default;

    CustomerDataAccess(const CustomerDataAccess&)                = delete;
    CustomerDataAccess&     operator=(const CustomerDataAccess&) = delete;

    int                     insert_customer(const Customer& customer) override;
    int                     update_customer(const Customer& customer) override;
    int                     delete_customer(const std::string& customer_uuid) override;
    std::optional<Customer> get_customer(const std::string& customer_uuid) override;
    std::vector<Customer>   list_customers() override;

    int                     create_table() override;

private:
    SQLite::Database& m_db;
};
}    // namespace fdao

#endif    // CUSTOMER_DATA_ACCESS_H
