#include "persistence/booking_data_access.h"
#include "persistence/company_data_access.h"
#include "persistence/customer_data_access.h"
#include "persistence/flight_data_access.h"
#include "persistence/schema_migrator.h"
#include "utils/database.h"

#include <SQLiteCpp/Database.h>
#include <SQLiteCpp/Transaction.h>
#include <gtest/gtest.h>
#include <string>

namespace fdao
{
namespace
{
class BookingRulesTest : public ::testing::Test
{
protected:
    void SetUp() override    // NOLINT (readability-function-cognitive-complexity)
    {
        ASSERT_EQ(SchemaMigrator(db).upgrade_to_latest(), SchemaMigrator::LATEST_VERSION);
        fisoa::apply_connection_pragmas(db);

        CustomerDataAccess customers(db);
        for (int i = 0; i < 2; ++i)
        {
            Customer customer{
                .uuid       = fisoa::uuid::generate(),
                .firstName  = "Bob" + std::to_string(i),
                .name       = "Kitani",
                .email      = "bob@test.com",
                .phone      = "0600000000",
                .address    = "somewhere",
                .gender     = "",
                .passportId = "AA000000" + std::to_string(i)};
            ASSERT_GT(
                customers.insert_customer(customer),
                0);    // returns the number of rows, not the id
            customerIds.at(i)   = static_cast<uint32_t>(db.getLastInsertRowid());
            customerUuids.at(i) = customer.uuid;
        }
        CompanyDataAccess companies(db);
        companies.insert_company(
            Company{
                .name     = "Air Test",
                .codeIcao = "ATS",
                .codeIata = "AT",
                .callSign = "T"});
        FlightDataAccess flights(db);
        for (int i = 0; i < 2; ++i)
        {
            Flight flight{
                .uuid          = fisoa::uuid::generate(),
                .number        = "AT10" + std::to_string(i),
                .departureTown = "Rennes",
                .arrivalTown   = "Lyon",
                .departureDate = "2027-01-01 10:00",
                .arrivalDate   = "2027-01-01 11:00",
                .economicFee = 50.0,     // NOLINT (cppcoreguidelines-avoid-magic-numbers)
                .businessFee = 120.0,    // NOLINT (cppcoreguidelines-avoid-magic-numbers)
                .currency    = "euros"};
            ASSERT_GT(flights.insert_flight(flight, "Air Test"), 0);
            flightIds.at(i) = static_cast<uint32_t>(db.getLastInsertRowid());
        }
        ASSERT_NE(flightIds.at(0), flightIds.at(1));
        ASSERT_NE(customerIds.at(0), customerIds.at(1));
    }

    static Booking make(int64_t reservation, uint32_t seat)
    {
        return Booking{
            .reservationId = reservation,
            .date          = "2027-01-01",
            .isCanceled    = false,
            .seatNumber    = seat};
    }

    // NOLINTBEGIN (misc-non-private-member-variables-in-classes)
    SQLite::Database        db{":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE};
    BookingDataAccess       bdao{db};
    std::array<uint32_t, 2> customerIds{0, 0};
    std::array<std::string, 2> customerUuids{""};
    std::array<uint32_t, 2>    flightIds{0, 0};
    // NOLINTEND
};

TEST_F(BookingRulesTest, a_seat_can_only_be_booked_once_per_flight)
{
    EXPECT_GT(bdao.insert_booking(make(1, 10), customerIds[0], flightIds[0]), 0);
    EXPECT_EQ(bdao.insert_booking(make(2, 10), customerIds[1], flightIds[0]), 0);
    EXPECT_EQ(bdao.list_bookings().size(), 1U);
}

TEST_F(BookingRulesTest, the_same_seat_number_is_free_on_another_flight)
{
    EXPECT_GT(bdao.insert_booking(make(1, 10), customerIds[0], flightIds[0]), 0);
    EXPECT_GT(bdao.insert_booking(make(2, 10), customerIds[1], flightIds[1]), 0);
}

TEST_F(BookingRulesTest, a_canceled_booking_releases_its_seat)
{
    ASSERT_GT(bdao.insert_booking(make(1, 10), customerIds[0], flightIds[0]), 0);
    ASSERT_GT(bdao.cancel_booking(1), 0);
    EXPECT_GT(bdao.insert_booking(make(2, 10), customerIds[1], flightIds[0]), 0);
}

TEST_F(BookingRulesTest, seat_zero_means_no_seat_assigned_and_never_conflicts)
{
    EXPECT_GT(bdao.insert_booking(make(1, 0), customerIds[0], flightIds[0]), 0);
    EXPECT_GT(bdao.insert_booking(make(2, 0), customerIds[1], flightIds[0]), 0);
}

TEST_F(BookingRulesTest, rejected_insert_leaves_no_trace_and_no_open_transaction)
{
    EXPECT_EQ(
        bdao.insert_booking(make(1, 10), 9999, flightIds[0]), 0);    // unknown customer
    EXPECT_TRUE(bdao.list_bookings().empty());
    // the connection is usable and not stuck in a transaction
    EXPECT_NO_THROW(SQLite::Transaction(db).commit());
    EXPECT_GT(bdao.insert_booking(make(2, 10), customerIds[0], flightIds[0]), 0);
}

TEST_F(BookingRulesTest, update_only_touches_the_given_booking_of_the_customer)
{
    ASSERT_GT(bdao.insert_booking(make(1, 10), customerIds[0], flightIds[0]), 0);
    ASSERT_GT(bdao.insert_booking(make(2, 11), customerIds[0], flightIds[1]), 0);

    auto first = bdao.get_booking(1);
    ASSERT_TRUE(first.has_value());
    first->seatNumber = 20;    // NOLINT
    first->date       = "2030-02-02";
    EXPECT_EQ(
        bdao.update_booking(*first), 1);    // one row, not every booking of the customer

    EXPECT_EQ(bdao.get_booking(1)->seatNumber, 20U);
    EXPECT_EQ(bdao.get_booking(2)->seatNumber, 11U);
    EXPECT_EQ(bdao.get_booking(2)->date, "2027-01-01");
}

TEST_F(BookingRulesTest, update_cannot_take_a_seat_already_booked_by_someone_else)
{
    ASSERT_GT(bdao.insert_booking(make(1, 10), customerIds[0], flightIds[0]), 0);
    ASSERT_GT(bdao.insert_booking(make(2, 11), customerIds[1], flightIds[0]), 0);

    auto second = bdao.get_booking(2);
    ASSERT_TRUE(second.has_value());
    second->seatNumber = 10;    // NOLINT taken by booking 1
    EXPECT_EQ(bdao.update_booking(*second), 0);
    EXPECT_EQ(bdao.get_booking(2)->seatNumber, 11U);

    second->seatNumber = 11;    // NOLINT keeping its own seat is fine
    second->date       = "2030-03-03";
    EXPECT_EQ(bdao.update_booking(*second), 1);
}

TEST_F(BookingRulesTest, dao_calls_inside_an_outer_transaction_join_it)
{
    {
        SQLite::Transaction outer(db);
        EXPECT_GT(bdao.insert_booking(make(1, 10), customerIds[0], flightIds[0]), 0);
        // outer rolls back
    }
    EXPECT_TRUE(bdao.list_bookings().empty());
}

TEST_F(BookingRulesTest, foreign_keys_protect_referenced_rows)
{
    ASSERT_GT(bdao.insert_booking(make(1, 10), customerIds[0], flightIds[0]), 0);
    CustomerDataAccess customers(db);
    EXPECT_EQ(customers.delete_customer(customerUuids[0]), 0);    // RESTRICT (pragma on)
}

TEST(DaoRobustnessTest, missing_tables_are_reported_not_thrown)
{
    // NOLINTNEXTLINE (readability-identifier-length)
    SQLite::Database   db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    CustomerDataAccess customers(db);
    BookingDataAccess  bookings(db);
    EXPECT_NO_THROW(EXPECT_FALSE(customers.get_customer("x").has_value()));
    EXPECT_NO_THROW(EXPECT_TRUE(customers.list_customers().empty()));
    EXPECT_NO_THROW(EXPECT_EQ(customers.insert_customer(Customer{}), 0));
    EXPECT_NO_THROW(EXPECT_TRUE(bookings.list_bookings().empty()));
    EXPECT_NO_THROW(EXPECT_EQ(bookings.insert_booking(Booking{}, 1, 1), 0));
}

TEST(DaoRobustnessTest, booking_table_needs_both_customers_and_flights)
{
    // NOLINTNEXTLINE (readability-identifier-length)
    SQLite::Database   db(":memory:", SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    CustomerDataAccess customers(db);
    BookingDataAccess  bookings(db);
    ASSERT_GE(customers.create_table(), 0);    // Flights still missing
    EXPECT_EQ(bookings.create_table(), -1);
}
}    // namespace
}    // namespace fdao
