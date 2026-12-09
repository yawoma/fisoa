#include "persistence/airplane_data_access.h"
#include "persistence/booking_data_access.h"
#include "persistence/company_data_access.h"
#include "persistence/customer_data_access.h"
#include "persistence/flight_data_access.h"

#include <SQLiteCpp/Database.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

namespace fdao
{
namespace
{
using ::testing::_;
using ::testing::Return;

// The SQLite implementations are usable through their interfaces
static_assert(std::is_base_of_v<ICustomerDao, CustomerDataAccess>);
static_assert(std::is_base_of_v<ICompanyDao, CompanyDataAccess>);
static_assert(std::is_base_of_v<IAirplaneDao, AirplaneDataAccess>);
static_assert(std::is_base_of_v<IFlightDao, FlightDataAccess>);
static_assert(std::is_base_of_v<IBookingDao, BookingDataAccess>);
static_assert(std::has_virtual_destructor_v<ICustomerDao>);
static_assert(std::has_virtual_destructor_v<IBookingDao>);
static_assert(!std::is_copy_constructible_v<ICustomerDao>);

class MockCustomerDao : public ICustomerDao
{
public:
    MOCK_METHOD(int, insert_customer, (const Customer&), (override));
    MOCK_METHOD(int, update_customer, (const Customer&), (override));
    MOCK_METHOD(int, delete_customer, (const std::string&), (override));
    MOCK_METHOD(std::optional<Customer>, get_customer, (const std::string&), (override));
    MOCK_METHOD(std::vector<Customer>, list_customers, (), (override));
    MOCK_METHOD(int, create_table, (), (override));
};

class MockBookingDao : public IBookingDao
{
public:
    MOCK_METHOD(int, insert_booking, (const Booking&, uint32_t, uint32_t), (override));
    MOCK_METHOD(int, update_booking, (const Booking&), (override));
    MOCK_METHOD(int, delete_booking, (int64_t), (override));
    MOCK_METHOD(int, cancel_booking, (int64_t), (override));
    MOCK_METHOD(std::optional<Booking>, get_booking, (int64_t), (override));
    MOCK_METHOD(std::vector<Booking>, list_bookings, (), (override));
    MOCK_METHOD(int, create_table, (), (override));
};

// A consumer written against the interface only (what a business service will look like)
int register_customer(ICustomerDao& cdao, const Customer& customer)
{
    if (cdao.get_customer(customer.uuid).has_value())
    {
        return 0;
    }
    return cdao.insert_customer(customer);
}

TEST(DaoInterfaceTest, business_code_can_be_tested_with_a_mock_dao)
{
    MockCustomerDao cdao;
    Customer        customer;
    customer.uuid = "u-1";

    EXPECT_CALL(cdao, get_customer("u-1")).WillOnce(Return(std::nullopt));
    EXPECT_CALL(cdao, insert_customer(_)).WillOnce(Return(1));
    EXPECT_EQ(register_customer(cdao, customer), 1);

    EXPECT_CALL(cdao, get_customer("u-1")).WillOnce(Return(customer));
    EXPECT_CALL(cdao, insert_customer(_)).Times(0);
    EXPECT_EQ(register_customer(cdao, customer), 0);
}

TEST(DaoInterfaceTest, a_booking_mock_can_simulate_a_rejected_seat)
{
    MockBookingDao bdao;
    EXPECT_CALL(bdao, insert_booking(_, 1, 2)).WillOnce(Return(0));
    IBookingDao& interface = bdao;
    EXPECT_EQ(interface.insert_booking(Booking{}, 1, 2), 0);
}

TEST(DaoInterfaceTest, the_sqlite_implementation_works_through_the_interface)
{
    // NOLINTNEXTLINE (readability-identifier-length)
    SQLite::Database db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    std::unique_ptr<ICustomerDao> dao = std::make_unique<CustomerDataAccess>(db);
    ASSERT_GE(dao->create_table(), 0);
    Customer customer{
        .uuid       = "u-1",
        .firstName  = "Bob",
        .name       = "Kitani",
        .email      = "bob@test.com",
        .phone      = "0600000000",
        .address    = "somewhere",
        .gender     = "",
        .passportId = "AA0000000"};
    EXPECT_EQ(register_customer(*dao, customer), 1);
    EXPECT_EQ(register_customer(*dao, customer), 0);
}
}    // namespace
}    // namespace fdao
