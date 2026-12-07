#ifndef AIRPLANE_DATA_ACCESS_H
#define AIRPLANE_DATA_ACCESS_H

#include "SQLiteCpp/Database.h"
#include <cstdint>
#include <optional>
#include <string>
#include <sys/types.h>
#include <vector>

namespace fdao
{
struct Airplane
{
    uint32_t    id = 0;
    std::string uuid;
    std::string model;
    uint32_t    numberRows    = 0;    ///< number of seats rows
    uint32_t    numberColumns = 0;    ///< number of seats columns
    uint32_t    numberLanes   = 0;    ///< number of lanes
    std::string acquisitionDate;
};

/// Airplane persistence interface (see ICustomerDao).
class IAirplaneDao    // NOLINT
                      // (cppcoreguidelines-special-member-functions.html)
{
public:
    virtual ~IAirplaneDao()                                                   = default;

    IAirplaneDao(const IAirplaneDao&)                                         = delete;
    IAirplaneDao&                   operator=(const IAirplaneDao&)            = delete;

    virtual int                     insert_airplane(const Airplane& airplane) = 0;
    virtual int                     update_airplane(const Airplane& airplane) = 0;
    virtual int                     delete_aiplane(const std::string& airplane_uuid) = 0;
    virtual std::optional<Airplane> get_airplane(const std::string& airplane_uuid)   = 0;
    virtual std::vector<Airplane>   list_airplanes()                                 = 0;

    virtual int                     create_table()                                   = 0;

protected:
    IAirplaneDao() = default;
};

// NOLINTNEXTLINE(cppcoreguidelines-special-member-functions)
class AirplaneDataAccess : public IAirplaneDao
{
public:
    explicit AirplaneDataAccess(SQLite::Database& database);
    ~AirplaneDataAccess() override                               = default;

    AirplaneDataAccess(const AirplaneDataAccess&)                = delete;
    AirplaneDataAccess&     operator=(const AirplaneDataAccess&) = delete;

    int                     insert_airplane(const Airplane& airplane) override;
    int                     update_airplane(const Airplane& airplane) override;
    int                     delete_aiplane(const std::string& airplane_uuid) override;
    std::optional<Airplane> get_airplane(const std::string& airplane_uuid) override;
    std::vector<Airplane>   list_airplanes() override;

    int                     create_table() override;

private:
    SQLite::Database& m_db;
};
}    // namespace fdao
#endif    // AIRPLANE_DATA_ACCESS_H
