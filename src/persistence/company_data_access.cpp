#include "persistence/company_data_access.h"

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
const char* const COMPANY_COLUMNS = "id, name, codeIcao, codeIata, callSign";

Company           read_company(SQLite::Statement& query)
{
    return Company{
        .id       = query.getColumn("id").getUInt(),
        .name     = query.getColumn("name").getString(),
        .codeIcao = query.getColumn("codeIcao").getString(),
        .codeIata = query.getColumn("codeIata").getString(),
        .callSign = query.getColumn("callSign").getString()};
}
}    // namespace

CompanyDataAccess::CompanyDataAccess(SQLite::Database& database): m_db(database) {}

int CompanyDataAccess::insert_company(const Company& company)
{
    return guarded(
        "insert company " + company.codeIcao, 0,
        [&]
        {
            SQLite::Statement query(
                m_db, "INSERT INTO Companies (name, codeIcao, codeIata, callSign)"
                      " VALUES (?, ?, ?, ?)");
            int col = 0;
            query.bind(++col, company.name);
            query.bind(++col, company.codeIcao);
            query.bind(++col, company.codeIata);
            query.bind(++col, company.callSign);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Company " + company.codeIcao + " has been inserted successfully");
            }
            return result;
        });
}

int CompanyDataAccess::update_company(const Company& company)
{
    return guarded(
        "update company " + std::to_string(company.id), 0,
        [&]
        {
            SQLite::Statement query(
                m_db, "UPDATE Companies SET name = ?, codeIcao = ?, codeIata = ?, "
                      "callSign = ? WHERE id = ?");
            int col = 0;
            query.bind(++col, company.name);
            query.bind(++col, company.codeIcao);
            query.bind(++col, company.codeIata);
            query.bind(++col, company.callSign);
            query.bind(++col, company.id);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Company with id = " + std::to_string(company.id) +
                    " has been updated succesfully");
            }
            return result;
        });
}

int CompanyDataAccess::delete_company(const std::string& code_icao)
{
    return guarded(
        "delete company " + code_icao, 0,
        [&]
        {
            SQLite::Statement query(m_db, "DELETE FROM Companies WHERE codeIcao = ?");
            query.bind(1, code_icao);
            const int result = query.exec();
            if (result > 0)
            {
                get_logger().info(
                    "Company " + code_icao + " has been deleted successfully");
            }
            return result;
        });
}

std::optional<Company> CompanyDataAccess::get_company(const std::string& code_icao)
{
    return guarded<std::optional<Company>>(
        "get company " + code_icao, std::nullopt,
        [&]() -> std::optional<Company>
        {
            SQLite::Statement query(
                m_db, std::string("SELECT ") + COMPANY_COLUMNS +
                          " FROM Companies WHERE codeIcao = ?");
            query.bind(1, code_icao);
            if (query.executeStep())
            {
                return read_company(query);
            }
            return std::nullopt;
        });
}

std::vector<Company> CompanyDataAccess::list_companies()
{
    return guarded<std::vector<Company>>(
        "list companies", {},
        [&]
        {
            SQLite::Statement query(
                m_db, std::string("SELECT ") + COMPANY_COLUMNS + " FROM Companies");
            std::vector<Company> companies;
            while (query.executeStep())
            {
                companies.push_back(read_company(query));
            }
            return companies;
        });
}

int CompanyDataAccess::create_table()
{
    if (m_db.getHandle() == nullptr)
    {
        get_logger().error("Database has not been connected");
        return -1;
    }
    return guarded(
        "create Companies table", -1,
        [&]
        {
            // Check if the companies table exists, if not create it
            if (m_db.tableExists("Companies"))
            {
                get_logger().info("Companies table found.");
                return 0;
            }
            const int created = m_db.exec(
                "CREATE TABLE Companies ("
                "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                "name TEXT NOT NULL, "
                "codeIcao TEXT NOT NULL UNIQUE, "
                "codeIata TEXT, "
                "callSign TEXT)");
            if (created >= 0)
            {
                get_logger().info("Companies table create successfully.");
            }
            return created;
        });
}
}    // namespace fdao
