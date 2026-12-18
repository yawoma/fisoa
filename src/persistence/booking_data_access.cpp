#include "persistence/booking_data_access.h"

#include "SQLiteCpp/Database.h"
#include "SQLiteCpp/Statement.h"
#include "persistence/dao_guard.h"
#include "utils/database.h"
#include "utils/logger.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace fdao
{
namespace
{
const char* const BOOKING_COLUMNS =
    "id, customerUuid, flightUuid, reservationId, reservationDate, "
    "reservationCanceled, seatNumber";

/// Seat number 0 means "no seat assigned": it never conflicts.
const uint32_t NO_SEAT = 0;

Booking        read_booking(SQLite::Statement& query)
{
    return Booking{
        .id            = query.getColumn("id").getUInt(),
        .customerUUID  = query.getColumn("customerUuid").getString(),
        .flightUUID    = query.getColumn("flightUuid").getString(),
        .reservationId = query.getColumn("reservationId").getInt64(),
        .date          = query.getColumn("reservationDate").getString(),
        .isCanceled = static_cast<bool>(query.getColumn("reservationCanceled").getInt()),
        .seatNumber = query.getColumn("seatNumber").getUInt()};
}
}    // namespace

BookingDataAccess::BookingDataAccess(SQLite::Database& database): m_db(database) {}

bool BookingDataAccess::is_seat_taken_on_flight(uint32_t flight_id, uint32_t seat_number)
{
    SQLite::Statement query(
        m_db, "SELECT COUNT(*) FROM Bookings WHERE seatNumber = ? "
              "AND COALESCE(reservationCanceled, 0) = 0 "
              "AND flightUuid = (SELECT flight.uuid FROM Flights flight "
              "WHERE flight.id = ?)");
    query.bind(1, seat_number);
    query.bind(2, flight_id);
    return query.executeStep() && query.getColumn(0).getInt() > 0;
}

bool BookingDataAccess::is_seat_taken_by_other(const Booking& booking)
{
    SQLite::Statement query(
        m_db, "SELECT COUNT(*) FROM Bookings WHERE seatNumber = ? AND id <> ? "
              "AND COALESCE(reservationCanceled, 0) = 0 "
              "AND flightUuid = (SELECT current.flightUuid FROM Bookings current "
              "WHERE current.id = ?)");
    query.bind(1, booking.seatNumber);
    query.bind(2, booking.id);
    query.bind(3, booking.id);
    return query.executeStep() && query.getColumn(0).getInt() > 0;
}

int BookingDataAccess::insert_booking(
    const Booking& booking, uint32_t customer_id, uint32_t flight_id)
{
    return guarded(
        "book booking " + std::to_string(booking.reservationId), 0,
        [&]
        {
            WriteScope scope(m_db);
            if (!booking.isCanceled && booking.seatNumber != NO_SEAT &&
                is_seat_taken_on_flight(flight_id, booking.seatNumber))
            {
                get_logger().warn(
                    "Booking " + std::to_string(booking.reservationId) +
                    " rejected: seat " + std::to_string(booking.seatNumber) +
                    " is already taken");
                return 0;
            }
            SQLite::Statement query(
                m_db,
                "INSERT INTO Bookings "
                "(customerUuid, flightUuid, reservationId, reservationDate, "
                "reservationCanceled, seatNumber) VALUES ((SELECT customer.uuid FROM "
                "Customers customer WHERE customer.id = ?), "
                "(SELECT flight.uuid FROM Flights flight WHERE flight.id = ?), ?, ?, ?, "
                "?)");
            int col = 0;
            query.bind(++col, customer_id);
            query.bind(++col, flight_id);
            query.bind(++col, booking.reservationId);
            query.bind(++col, booking.date);
            query.bind(++col, static_cast<int32_t>(booking.isCanceled));
            query.bind(++col, booking.seatNumber);
            const int result = query.exec();
            scope.commit();
            if (result > 0)
            {
                get_logger().info(
                    "Booking " + std::to_string(booking.reservationId) +
                    " has been booked successfully");
            }
            return result;
        });
}

int BookingDataAccess::update_booking(const Booking& booking)
{
    return guarded(
        "update booking of customer uuid " + booking.customerUUID, 0,
        [&]
        {
            WriteScope scope(m_db);
            if (booking.seatNumber != NO_SEAT && is_seat_taken_by_other(booking))
            {
                get_logger().warn(
                    "Booking " + std::to_string(booking.id) + " not updated: seat " +
                    std::to_string(booking.seatNumber) + " is already taken");
                return 0;
            }
            SQLite::Statement query(
                m_db, "UPDATE Bookings SET reservationId = ?, reservationDate = ?, "
                      "seatNumber = ? WHERE id = ? AND customerUuid = ?");
            int col = 0;
            query.bind(++col, booking.reservationId);
            query.bind(++col, booking.date);
            query.bind(++col, booking.seatNumber);
            query.bind(++col, booking.id);
            query.bind(++col, booking.customerUUID);
            const int result = query.exec();
            scope.commit();
            if (result > 0)
            {
                get_logger().info(
                    "Customer uuid " + booking.customerUUID +
                    " booking has been updated successfully");
            }
            return result;
        });
}

int BookingDataAccess::delete_booking(int64_t reservation_id)
{
    return guarded(
        "delete booking " + std::to_string(reservation_id), 0,
        [&]
        {
            // reservation must be able to be deleted only after one year
            const int64_t     diff_time = fisoa::get_timestamp_millisecond() - ONE_YEAR;
            SQLite::Statement query(
                m_db, "DELETE FROM Bookings WHERE reservationId = ? "
                      "AND reservationId <= ?");
            query.bind(1, reservation_id);
            query.bind(2, diff_time);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Booking " + std::to_string(reservation_id) +
                    " has been deleted successfully");
            }
            return result;
        });
}

int BookingDataAccess::cancel_booking(int64_t reservation_id)
{
    return guarded(
        "cancel booking " + std::to_string(reservation_id), 0,
        [&]
        {
            SQLite::Statement query(
                m_db,
                "UPDATE Bookings SET reservationCanceled = ? WHERE reservationId = ?");
            const int IS_CANCELED = 1;
            query.bind(1, IS_CANCELED);
            query.bind(2, reservation_id);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Booking " + std::to_string(reservation_id) + " has been cancled");
            }
            return result;
        });
}

std::optional<Booking> BookingDataAccess::get_booking(int64_t reservation_id)
{
    return guarded<std::optional<Booking>>(
        "get booking " + std::to_string(reservation_id), std::nullopt,
        [&]() -> std::optional<Booking>
        {
            SQLite::Statement query(
                m_db, std::string("SELECT ") + BOOKING_COLUMNS +
                          " FROM Bookings WHERE reservationId = ?");
            query.bind(1, reservation_id);
            if (query.executeStep())
            {
                return read_booking(query);
            }
            return std::nullopt;
        });
}

std::vector<Booking> BookingDataAccess::list_bookings()
{
    return guarded<std::vector<Booking>>(
        "list bookings", {},
        [&]
        {
            SQLite::Statement query(
                m_db, std::string("SELECT ") + BOOKING_COLUMNS + " FROM Bookings");
            std::vector<Booking> bookings;
            while (query.executeStep())
            {
                bookings.push_back(read_booking(query));
            }
            return bookings;
        });
}

int BookingDataAccess::create_table()
{
    if (m_db.getHandle() == nullptr)
    {
        get_logger().error("Database has not been connceted");
        return -1;
    }
    return guarded(
        "create Bookings table", -1,
        [&]
        {
            // the Bookings table references both tables: they must exist first
            if (!m_db.tableExists("Customers") || !m_db.tableExists("Flights"))
            {
                return -1;
            }
            if (m_db.tableExists("Bookings"))
            {
                get_logger().info("Bookings table found");
                return 0;
            }
            const int created = m_db.exec(
                "CREATE TABLE Bookings ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                "customerUuid TEXT NOT NULL, "
                "flightUuid TEXT NOT NULL, "
                "reservationId INTEGER UNIQUE, "
                "reservationDate TEXT NOT NULL, "
                "reservationCanceled BOOLEAN, "
                "seatNumber INTEGER, "
                "FOREIGN KEY (customerUuid) REFERENCES Customers(uuid)"
                "   ON DELETE RESTRICT, "
                "FOREIGN KEY (flightUuid) REFERENCES Flights(uuid)"
                "   ON DELETE RESTRICT"
                ")");
            if (created >= 0)
            {
                get_logger().info("Bookings table created successfully");
            }
            return created;
        });
}
}    // namespace fdao
