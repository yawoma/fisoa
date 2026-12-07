#include "persistence/airplane_data_access.h"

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
const char* const AIRPLANE_COLUMNS =
    "id, uuid, model, numberOfRows, numberOfColumns, numberOfLanes, acquisitionDate";

Airplane read_airplane(SQLite::Statement& query)
{
    return Airplane{
        .id              = query.getColumn("id").getUInt(),
        .uuid            = query.getColumn("uuid").getString(),
        .model           = query.getColumn("model").getString(),
        .numberRows      = query.getColumn("numberOfRows").getUInt(),
        .numberColumns   = query.getColumn("numberOfColumns").getUInt(),
        .numberLanes     = query.getColumn("numberOfLanes").getUInt(),
        .acquisitionDate = query.getColumn("acquisitionDate").getString()};
}
}    // namespace

AirplaneDataAccess::AirplaneDataAccess(SQLite::Database& database): m_db(database) {}

int AirplaneDataAccess::insert_airplane(const Airplane& airplane)
{
    return guarded(
        "insert airplane " + airplane.model, 0,
        [&]
        {
            SQLite::Statement query(
                m_db, "INSERT INTO Airplanes (uuid, model, numberOfRows, "
                      "numberOfColumns, numberOfLanes, acquisitionDate) "
                      "VALUES (?, ?, ?, ?, ?, ?)");
            int col = 0;
            query.bind(++col, airplane.uuid);
            query.bind(++col, airplane.model);
            query.bind(++col, airplane.numberRows);
            query.bind(++col, airplane.numberColumns);
            query.bind(++col, airplane.numberLanes);
            query.bind(++col, airplane.acquisitionDate);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Airplane " + airplane.model + " has been inserted successfully");
            }
            return result;
        });
}

int AirplaneDataAccess::update_airplane(const Airplane& airplane)
{
    return guarded(
        "update airplane " + airplane.model, 0,
        [&]
        {
            SQLite::Statement query(
                m_db,
                "UPDATE Airplanes SET model=?, numberOfRows=?, "
                "numberOfColumns=?, numberOfLanes=?, acquisitionDate=? WHERE uuid=?");
            int col = 0;
            query.bind(++col, airplane.model);
            query.bind(++col, airplane.numberRows);
            query.bind(++col, airplane.numberColumns);
            query.bind(++col, airplane.numberLanes);
            query.bind(++col, airplane.acquisitionDate);
            query.bind(++col, airplane.uuid);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Airplane " + airplane.model + " has been updated successfully");
            }
            return result;
        });
}

int AirplaneDataAccess::delete_aiplane(const std::string& airplane_uuid)
{
    return guarded(
        "delete airplane with uuid " + airplane_uuid, 0,
        [&]
        {
            SQLite::Statement query(m_db, "DELETE FROM Airplanes WHERE uuid=?");
            query.bind(1, airplane_uuid);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Airplane with uuid " + airplane_uuid +
                    " has been deleted successfully");
            }
            return result;
        });
}

std::optional<Airplane> AirplaneDataAccess::get_airplane(const std::string& airplane_uuid)
{
    return guarded<std::optional<Airplane>>(
        "get airplane " + airplane_uuid, std::nullopt,
        [&]() -> std::optional<Airplane>
        {
            SQLite::Statement query(
                m_db, std::string("SELECT ") + AIRPLANE_COLUMNS +
                          " FROM Airplanes WHERE uuid=?");
            query.bind(1, airplane_uuid);
            if (query.executeStep())
            {
                return read_airplane(query);
            }
            return std::nullopt;
        });
}

std::vector<Airplane> AirplaneDataAccess::list_airplanes()
{
    return guarded<std::vector<Airplane>>(
        "list airplanes", {},
        [&]
        {
            SQLite::Statement query(
                m_db, std::string("SELECT ") + AIRPLANE_COLUMNS + " FROM Airplanes");
            std::vector<Airplane> airplanes;
            while (query.executeStep())
            {
                airplanes.push_back(read_airplane(query));
            }
            return airplanes;
        });
}

int AirplaneDataAccess::create_table()
{
    if (m_db.getHandle() == nullptr)
    {
        get_logger().error("Database has not been connected");
        return -1;
    }
    return guarded(
        "create Airplanes table", -1,
        [&]
        {
            // Check if the airplanes table exists, if not create it
            if (m_db.tableExists("Airplanes"))
            {
                get_logger().info("Airplanes table found");
                return 0;
            }
            const int created = m_db.exec(
                "CREATE TABLE Airplanes ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                "uuid TEXT NOT NULL UNIQUE, "
                "model TEXT NOT NULL, "
                "numberOfRows INTEGER NOT NULL, "
                "numberOfColumns INTEGER NOT NULL, "
                "numberOfLanes INTEGER NOT NULL, "
                "acquisitionDate TEXT)");
            if (created >= 0)
            {
                get_logger().info("Airplanes table created");
            }
            return created;
        });
}
}    // namespace fdao
