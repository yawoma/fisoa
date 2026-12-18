#include "persistence/booking_data_access.h"
#include "persistence/company_data_access.h"
#include "persistence/customer_data_access.h"
#include "persistence/db_connection_pool.h"
#include "persistence/flight_data_access.h"
#include "persistence/schema_migrator.h"
#include "utils/database.h"

#include <atomic>
#include <chrono>
#include <filesystem>
#include <gtest/gtest.h>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace fdao
{
namespace
{
/// Unique temp database file, removed (with its -wal/-shm files) at the end of the test.
class TempDbFile    // NOLINT (cppcoreguidelines-special-member-functions)
{
public:
    TempDbFile()
        : m_path(
              std::filesystem::temp_directory_path() /
              ("fisoa_test_" + fisoa::uuid::generate() + ".db3"))
    {
    }
    ~TempDbFile()
    {
        std::error_code errc;
        std::filesystem::remove(m_path, errc);
        std::filesystem::remove(m_path.string() + "-wal", errc);
        std::filesystem::remove(m_path.string() + "-shm", errc);
    }
    TempDbFile(const TempDbFile&)                          = delete;
    TempDbFile&               operator=(const TempDbFile&) = delete;
    [[nodiscard]] std::string str() const { return m_path.string(); }

private:
    std::filesystem::path m_path;
};

TEST(DbConnectionPoolTest, opens_migrates_and_applies_pragmas)
{
    TempDbFile       file;
    DbConnectionPool pool(DbConfig{.file = file.str(), .readers = 2});

    auto             writer = pool.acquire_writer();
    EXPECT_EQ(SchemaMigrator(*writer).current_version(), SchemaMigrator::LATEST_VERSION);
    EXPECT_EQ(writer->execAndGet("PRAGMA foreign_keys").getInt(), 1);
    EXPECT_EQ(writer->execAndGet("PRAGMA synchronous").getInt(), 2);    // FULL
    EXPECT_EQ(writer->execAndGet("PRAGMA journal_mode").getString(), "wal");

    auto reader = pool.acquire_reader();
    EXPECT_EQ(reader->execAndGet("PRAGMA foreign_keys").getInt(), 1);
}

TEST(DbConnectionPoolTest, readers_are_read_only_and_see_committed_writes)
{
    TempDbFile       file;
    DbConnectionPool pool(DbConfig{.file = file.str(), .readers = 2});

    Customer         customer{
        .uuid       = "uuid-1",
        .firstName  = "Bob",
        .name       = "Kitani",
        .email      = "bob@test.com",
        .phone      = "0600000000",
        .address    = "somewhere",
        .gender     = "",
        .passportId = "AA0000000"};
    {
        auto               writer = pool.acquire_writer();
        CustomerDataAccess cdao(*writer);
        ASSERT_GT(cdao.insert_customer(customer), 0);
    }
    auto               reader = pool.acquire_reader();
    CustomerDataAccess cdao(*reader);
    EXPECT_TRUE(cdao.get_customer("uuid-1").has_value());
    customer.uuid       = "uuid-2";
    customer.passportId = "BB1111111";
    EXPECT_EQ(
        cdao.insert_customer(customer), 0);    // read-only connection: refused, no throw
}

TEST(DbConnectionPoolTest, in_memory_pool_uses_the_single_connection_for_readers)
{
    DbConnectionPool pool(DbConfig{.file = ":memory:"});
    {
        auto               writer = pool.acquire_writer();
        CustomerDataAccess cdao(*writer);
        ASSERT_GE(cdao.create_table(), 0);
    }
    auto reader = pool.acquire_reader();
    EXPECT_TRUE(reader->tableExists("Customers"));
}

TEST(DbConnectionPoolTest, writer_leases_are_exclusive)
{
    DbConnectionPool pool(DbConfig{.file = ":memory:"});
    int       counter = 0;    // deliberately not atomic: protected by the writer lease
    const int THREADS = 8;
    const int LOOPS   = 200;
    std::vector<std::thread> threads;
    threads.reserve(THREADS);
    for (int i = 0; i < THREADS; ++i)
    {
        threads.emplace_back(
            [&]
            {
                for (int j = 0; j < LOOPS; ++j)
                {
                    auto      lease = pool.acquire_writer();
                    const int seen  = counter;
                    std::this_thread::yield();
                    counter = seen + 1;
                }
            });
    }
    for (auto& thread: threads)
    {
        thread.join();
    }
    EXPECT_EQ(counter, THREADS * LOOPS);
}

TEST(DbConnectionPoolTest, more_threads_than_readers_all_complete)
{
    TempDbFile               file;
    DbConnectionPool         pool(DbConfig{.file = file.str(), .readers = 2});
    std::atomic<int>         done{0};
    std::atomic<int>         concurrent{0};
    std::atomic<int>         max_concurrent{0};
    std::vector<std::thread> threads;
    const int                THREADS = 8;
    threads.reserve(THREADS);
    for (int i = 0; i < THREADS; ++i)
    {
        threads.emplace_back(
            [&]
            {
                for (int j = 0; j < 20; ++j)    // NOLINT
                {
                    auto      lease = pool.acquire_reader();
                    const int now   = ++concurrent;
                    int       prev  = max_concurrent.load();
                    while (now > prev && !max_concurrent.compare_exchange_weak(prev, now))
                    {
                    }
                    lease->execAndGet("SELECT COUNT(*) FROM Customers");
                    --concurrent;
                }
                ++done;
            });
    }
    for (auto& thread: threads)
    {
        thread.join();
    }
    EXPECT_EQ(done.load(), THREADS);
    EXPECT_LE(max_concurrent.load(), 2);    // never more leases than reader connections
}

TEST(DbConnectionPoolTest, close_waits_for_leases_and_then_refuses_new_ones)
{
    TempDbFile        file;
    DbConnectionPool  pool(DbConfig{.file = file.str(), .readers = 1});
    std::atomic<bool> closed{false};

    auto              lease = pool.acquire_writer();
    std::thread       closer(
        [&]
        {
            pool.close();
            closed = true;
        });
    std::this_thread::sleep_for(std::chrono::milliseconds(100));    // NOLINT
    EXPECT_FALSE(closed.load());          // still waiting for our lease
    lease = DbConnectionPool::Lease{};    // release
    closer.join();
    EXPECT_TRUE(closed.load());
    EXPECT_THROW(pool.acquire_writer(), std::runtime_error);
    EXPECT_THROW(pool.acquire_reader(), std::runtime_error);
    EXPECT_NO_THROW(pool.close());    // idempotent
}

TEST(DbConnectionPoolTest, failing_migration_makes_the_constructor_throw)
{
    TempDbFile file;
    {
        // NOLINTNEXTLINE (readability-identifier-length)
        SQLite::Database db(file.str(), SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
        db.exec("PRAGMA user_version = 99");    // newer than this application
    }
    EXPECT_THROW(DbConnectionPool(DbConfig{.file = file.str()}), std::runtime_error);
}

// ---- booking atomicity -------------------------------------------------------------

struct BookingFixtureIds
{
    uint32_t customerId = 0;
    uint32_t flightId   = 0;
};

// NOLINTNEXTLINE (readability-identifier-length)
BookingFixtureIds seed_customer_and_flight(SQLite::Database& db)
{
    CustomerDataAccess customers(db);
    CompanyDataAccess  companies(db);
    FlightDataAccess   flights(db);
    BookingFixtureIds  ids;
    Customer           customer{
        .uuid       = fisoa::uuid::generate(),
        .firstName  = "Bob",
        .name       = "Kitani",
        .email      = "bob@test.com",
        .phone      = "0600000000",
        .address    = "somewhere",
        .gender     = "",
        .passportId = "AA0000000"};
    customers.insert_customer(customer);    // returns the number of rows, not the id
    ids.customerId = static_cast<uint32_t>(db.getLastInsertRowid());
    Company company{
        .name = "Air Test", .codeIcao = "ATS", .codeIata = "AT", .callSign = "TEST"};
    companies.insert_company(company);
    Flight flight{
        .uuid          = fisoa::uuid::generate(),
        .number        = "AT100",
        .departureTown = "Rennes",
        .arrivalTown   = "Lyon",
        .departureDate = "2027-01-01 10:00",
        .arrivalDate   = "2027-01-01 11:00",
        .economicFee   = 50.0,     // NOLINT (cppcoreguidelines-avoid-magic-numbers)
        .businessFee   = 120.0,    // NOLINT
        .currency      = "euros"};
    flights.insert_flight(flight, "Air Test");
    ids.flightId = static_cast<uint32_t>(db.getLastInsertRowid());
    return ids;
}

TEST(BookingAtomicityTest, same_seat_cannot_be_booked_twice_through_the_pool)
{
    TempDbFile        file;
    DbConnectionPool  pool(DbConfig{.file = file.str(), .readers = 2});
    BookingFixtureIds ids;
    {
        auto writer = pool.acquire_writer();
        ids         = seed_customer_and_flight(*writer);
    }
    ASSERT_GT(ids.customerId, 0U);
    ASSERT_GT(ids.flightId, 0U);

    const int                THREADS = 8;
    std::atomic<int>         succeeded{0};
    std::vector<std::thread> threads;
    threads.reserve(THREADS);
    for (int i = 0; i < THREADS; ++i)
    {
        threads.emplace_back(
            [&, i]
            {
                auto              writer = pool.acquire_writer();
                BookingDataAccess dao(*writer);
                Booking           booking{
                    .reservationId = 1000 + i,    // NOLINT
                    .date          = "2027-01-01",
                    .isCanceled    = false,
                    .seatNumber    = 12};    // everybody wants seat 12 NOLINT
                if (dao.insert_booking(booking, ids.customerId, ids.flightId) > 0)
                {
                    ++succeeded;
                }
            });
    }
    for (auto& thread: threads)
    {
        thread.join();
    }
    EXPECT_EQ(succeeded.load(), 1);
    auto              reader = pool.acquire_reader();
    BookingDataAccess dao(*reader);
    EXPECT_EQ(dao.list_bookings().size(), 1U);
}

TEST(BookingAtomicityTest, same_seat_cannot_be_booked_twice_from_separate_connections)
{
    // two independent connections (no pool): BEGIN IMMEDIATE + busy timeout must
    // serialise them, the loser must see the seat as taken (and never fail with BUSY)
    TempDbFile        file;
    BookingFixtureIds ids;
    {
        DbConnectionPool pool(DbConfig{.file = file.str(), .readers = 0});
        auto             writer = pool.acquire_writer();
        ids                     = seed_customer_and_flight(*writer);
    }
    std::atomic<int>         succeeded{0};
    std::vector<std::thread> threads;
    threads.reserve(4);
    for (int i = 0; i < 4; ++i)
    {
        threads.emplace_back(
            [&, i]
            {
                // NOLINTNEXTLINE (readability-identifier-length)
                SQLite::Database db(
                    file.str(), SQLite::OPEN_READWRITE, fisoa::DEFAULT_BUSY_TIMEOUT_MS);
                fisoa::apply_connection_pragmas(db);
                BookingDataAccess dao(db);
                Booking           booking{
                    .reservationId = 2000 + i,    // NOLINT
                    .date          = "2027-01-01",
                    .isCanceled    = false,
                    .seatNumber    = 7};    // NOLINT
                if (dao.insert_booking(booking, ids.customerId, ids.flightId) > 0)
                {
                    ++succeeded;
                }
            });
    }
    for (auto& thread: threads)
    {
        thread.join();
    }
    EXPECT_EQ(succeeded.load(), 1);
}
}    // namespace
}    // namespace fdao
