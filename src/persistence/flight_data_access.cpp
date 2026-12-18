#include "persistence/flight_data_access.h"

#include "SQLiteCpp/Database.h"
#include "SQLiteCpp/Statement.h"
#include "persistence/dao_guard.h"
#include "utils/logger.h"
#include <optional>
#include <string>
#include <vector>

namespace fdao
{
namespace
{
const char* const FLIGHT_COLUMNS =
    "id, companyId, uuid, codeIcao, flightNumber, departureTown, arrivalTown, "
    "departureDate, arrivalDate, economicPlaceFee, businessPlaceFee, currency";

Flight read_flight(SQLite::Statement& query)
{
    return Flight{
        .id            = query.getColumn("id").getUInt(),
        .companyId     = query.getColumn("companyId").getUInt(),
        .uuid          = query.getColumn("uuid").getString(),
        .codeIcao      = query.getColumn("codeIcao").getString(),
        .number        = query.getColumn("flightNumber").getString(),
        .departureTown = query.getColumn("departureTown").getString(),
        .arrivalTown   = query.getColumn("arrivalTown").getString(),
        .departureDate = query.getColumn("departureDate").getString(),
        .arrivalDate   = query.getColumn("arrivalDate").getString(),
        .economicFee   = query.getColumn("economicPlaceFee").getDouble(),
        .businessFee   = query.getColumn("businessPlaceFee").getDouble(),
        .currency      = query.getColumn("currency").getString()};
}
}    // namespace

FlightDataAccess::FlightDataAccess(SQLite::Database& database): m_db(database) {}

int FlightDataAccess::insert_flight(const Flight& flight, const std::string& company_name)
{
    return guarded(
        "insert flight number " + flight.number, 0,
        [&]
        {
            SQLite::Statement query(
                m_db,
                "INSERT INTO Flights "
                "(companyId, uuid, codeIcao, flightNumber, departureTown, arrivalTown, "
                "departureDate, arrivalDate, economicPlaceFee, businessPlaceFee, "
                "currency)"
                "VALUES ((SELECT company.id FROM Companies company WHERE company.name = "
                "?), "
                "?, (SELECT company.codeIcao FROM Companies company WHERE company.name = "
                "?), "
                "?, ?, ?, ?, ?, ?, ?, ?)");
            int col = 0;
            query.bind(++col, company_name);
            query.bind(++col, flight.uuid);
            query.bind(++col, company_name);
            query.bind(++col, flight.number);
            query.bind(++col, flight.departureTown);
            query.bind(++col, flight.arrivalTown);
            query.bind(++col, flight.departureDate);
            query.bind(++col, flight.arrivalDate);
            query.bind(++col, flight.economicFee);
            query.bind(++col, flight.businessFee);
            query.bind(++col, flight.currency);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Flight " + flight.number + " has been inserted successfully");
            }
            return result;
        });
}

int FlightDataAccess::update_flight(const Flight& flight)
{
    return guarded(
        "update flight " + flight.number, 0,
        [&]
        {
            SQLite::Statement query(
                m_db, "UPDATE Flights SET flightNumber = ?, "
                      "departureTown = ?, arrivalTown = ?, "
                      "departureDate = ?, arrivalDate = ?, "
                      "economicPlaceFee = ?, businessPlaceFee = ?, "
                      "currency = ? WHERE uuid = ?");
            int col = 0;
            query.bind(++col, flight.number);
            query.bind(++col, flight.departureTown);
            query.bind(++col, flight.arrivalTown);
            query.bind(++col, flight.departureDate);
            query.bind(++col, flight.arrivalDate);
            query.bind(++col, flight.economicFee);
            query.bind(++col, flight.businessFee);
            query.bind(++col, flight.currency);
            query.bind(++col, flight.uuid);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Flight " + flight.number + " has been updated successfully");
            }
            return result;
        });
}

int FlightDataAccess::delete_flight(const std::string& flight_uuid)
{
    return guarded(
        "delete flight " + flight_uuid, 0,
        [&]
        {
            SQLite::Statement query(m_db, "DELETE FROM Flights WHERE uuid = ?");
            query.bind(1, flight_uuid);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info("Flight id " + flight_uuid + " has been deleted");
            }
            return result;
        });
}

std::optional<Flight> FlightDataAccess::get_flight(const std::string& flight_uuid)
{
    return guarded<std::optional<Flight>>(
        "get flight " + flight_uuid, std::nullopt,
        [&]() -> std::optional<Flight>
        {
            SQLite::Statement query(
                m_db,
                std::string("SELECT ") + FLIGHT_COLUMNS + " FROM Flights WHERE uuid = ?");
            query.bind(1, flight_uuid);
            if (query.executeStep())
            {
                return read_flight(query);
            }
            return std::nullopt;
        });
}

std::vector<Flight> FlightDataAccess::list_flights()
{
    return guarded<std::vector<Flight>>(
        "list flights", {},
        [&]
        {
            SQLite::Statement query(
                m_db, std::string("SELECT ") + FLIGHT_COLUMNS + " FROM Flights");
            std::vector<Flight> flights;
            while (query.executeStep())
            {
                flights.push_back(read_flight(query));
            }
            return flights;
        });
}

int FlightDataAccess::create_table()
{
    if (m_db.getHandle() == nullptr)
    {
        get_logger().error("Database has not been connected");
        return -1;
    }
    return guarded(
        "create Flights table", -1,
        [&]
        {
            if (!m_db.tableExists("Companies"))
            {
                return -1;
            }
            if (m_db.tableExists("Flights"))
            {
                get_logger().info("Flights table found");
                return 0;
            }
            const int created = m_db.exec(
                "CREATE TABLE Flights ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                "companyId INTEGER, "
                "uuid TEXT NOT NULL UNIQUE, "
                "codeIcao TEXT NOT NULL, "
                "flightNumber TEXT NOT NULL, "
                "departureTown TEXT NOT NULL, "
                "arrivalTown TEXT NOT NULL, "
                "departureDate TEXT NOT NULL, "
                "arrivalDate TEXT NOT NULL, "
                "economicPlaceFee REAL NOT NULL, "
                "businessPlaceFee REAL NOT NULL, "
                "currency TEXT, "
                "CONSTRAINT fk_company FOREIGN KEY (companyId) REFERENCES Companies(id)"
                "   ON DELETE RESTRICT"
                "   ON UPDATE CASCADE"
                ")");
            if (created >= 0)
            {
                get_logger().info("Flights table created successfully");
            }
            return created;
        });
}
}    // namespace fdao
