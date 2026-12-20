#ifndef BOOKING_DATA_ACCESS_H
#define BOOKING_DATA_ACCESS_H

#include "SQLiteCpp/Database.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

constexpr int64_t ONE_YEAR = 31536000000;    ///< one year in timestamp ms

namespace fdao
{
struct Booking
{
    uint32_t    id = 0;
    std::string customerUUID;
    std::string flightUUID;
    int64_t     reservationId;    ///< reservation date as timestamp
    std::string date;
    bool        isCanceled;
    uint32_t    seatNumber = 0;
};

/// Booking persistence interface (see ICustomerDao).
class IBookingDao    // NOLINT (cppcoreguidelines-special-member-functions)
{
public:
    virtual ~IBookingDao()                     = default;

    IBookingDao(const IBookingDao&)            = delete;
    IBookingDao& operator=(const IBookingDao&) = delete;

    virtual int
    insert_booking(const Booking& booking, uint32_t customer_id, uint32_t flight_id) = 0;
    virtual int                    update_booking(const Booking& booking)            = 0;
    virtual int                    delete_booking(int64_t reservation_id)            = 0;
    virtual int                    cancel_booking(int64_t reservation_id)            = 0;
    virtual std::optional<Booking> get_booking(int64_t reservation_id)               = 0;
    virtual std::vector<Booking>   list_bookings()                                   = 0;

    virtual int                    create_table()                                    = 0;

protected:
    IBookingDao() = default;
};

// NOLINTNEXTLINE(cppcoreguidelines-special-member-functions)
class BookingDataAccess : public IBookingDao
{
public:
    explicit BookingDataAccess(SQLite::Database& database);
    ~BookingDataAccess() override                          = default;

    BookingDataAccess(const BookingDataAccess&)            = delete;
    /*move assignement implicitly deleted due to reference database m_db*/
    BookingDataAccess& operator=(const BookingDataAccess&) = delete;

    /**
     * Atomic: the seat check and the insert run in one IMMEDIATE transaction (unless
     * the caller already opened one). Returns the number of inserted rows, 0 if the
     * booking was rejected (duplicate reservation id, seat already taken, unknown
     * customer/flight, DB error).
     */
    int                insert_booking(
        const Booking& booking, uint32_t customer_id, uint32_t flight_id) override;
    /// Atomic. Updates only the booking identified by booking.id of booking.customerUUID.
    int                    update_booking(const Booking& booking) override;
    int                    delete_booking(int64_t reservation_id) override;
    int                    cancel_booking(int64_t reservation_id) override;
    std::optional<Booking> get_booking(int64_t reservation_id) override;
    std::vector<Booking>   list_bookings() override;

    int                    create_table() override;

private:
    bool              is_seat_taken_on_flight(uint32_t flight_id, uint32_t seat_number);
    bool              is_seat_taken_by_other(const Booking& booking);

    SQLite::Database& m_db;
};
}    // namespace fdao
#endif    // BOOKING_DATA_ACCESS_H
