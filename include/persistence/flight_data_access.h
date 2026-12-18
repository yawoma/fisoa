#ifndef FLIGHT_DATA_ACCESS_H
#define FLIGHT_DATA_ACCESS_H

#include "SQLiteCpp/Database.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace fdao
{
struct Flight
{
    uint32_t    id        = 0;
    uint32_t    companyId = 0;
    std::string uuid;
    std::string codeIcao;    ///< company code ICAO
    std::string number;      ///< flight number
    std::string departureTown;
    std::string arrivalTown;
    std::string departureDate;
    std::string arrivalDate;
    double      economicFee;
    double      businessFee;
    std::string currency;    //< the default one would be euro
};

/// Flight persistence interface (see ICustomerDao).
class IFlightDao    // NOLINT (cppcoreguidelines-special-member-functions)
{
public:
    virtual ~IFlightDao()                    = default;

    IFlightDao(const IFlightDao&)            = delete;
    IFlightDao& operator=(const IFlightDao&) = delete;

    virtual int insert_flight(const Flight& flight, const std::string& company_name) = 0;
    virtual int update_flight(const Flight& flight)                                  = 0;
    virtual int delete_flight(const std::string& flight_uuid)                        = 0;
    virtual std::optional<Flight> get_flight(const std::string& flight_uuid)         = 0;
    virtual std::vector<Flight>   list_flights()                                     = 0;

    virtual int                   create_table()                                     = 0;

protected:
    IFlightDao() = default;
};

// NOLINTNEXTLINE (cppcoreguidelines-special-member-functions)
class FlightDataAccess : public IFlightDao
{
public:
    explicit FlightDataAccess(SQLite::Database& database);
    ~FlightDataAccess() override                         = default;

    FlightDataAccess(const FlightDataAccess&)            = delete;
    FlightDataAccess& operator=(const FlightDataAccess&) = delete;

    int insert_flight(const Flight& flight, const std::string& company_name) override;
    int update_flight(const Flight& flight) override;
    int delete_flight(const std::string& flight_uuid) override;
    std::optional<Flight> get_flight(const std::string& flight_uuid) override;
    std::vector<Flight>   list_flights() override;

    int                   create_table() override;

private:
    SQLite::Database& m_db;
};
}    // namespace fdao
#endif    // FLIGHT_DATA_ACCESS_H
