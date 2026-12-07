#ifndef COMPANY_DATA_ACCESS_H
#define COMPANY_DATA_ACCESS_H

#include "SQLiteCpp/Database.h"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace fdao
{

struct Company
{
    uint32_t    id = 0;
    std::string name;
    std::string codeIcao;
    std::string codeIata;
    std::string callSign;
};

/// Company persistence interface (see ICustomerDao).
class ICompanyDao    // NOLINT (cppcoreguidelines-special-member-functions)
{
public:
    virtual ~ICompanyDao()                                                      = default;

    ICompanyDao(const ICompanyDao&)                                             = delete;
    ICompanyDao&                   operator=(const ICompanyDao&)                = delete;

    virtual int                    insert_company(const Company& company)       = 0;
    virtual int                    update_company(const Company& company)       = 0;
    virtual int                    delete_company(const std::string& code_icao) = 0;
    virtual std::optional<Company> get_company(const std::string& code_icao)    = 0;
    virtual std::vector<Company>   list_companies()                             = 0;

    virtual int                    create_table()                               = 0;

protected:
    ICompanyDao() = default;
};

// NOLINTNEXTLINE(cppcoreguidelines-special-member-functions)
class CompanyDataAccess : public ICompanyDao
{
public:
    explicit CompanyDataAccess(SQLite::Database& database);
    ~CompanyDataAccess() override                              = default;

    CompanyDataAccess(const CompanyDataAccess&)                = delete;
    CompanyDataAccess&     operator=(const CompanyDataAccess&) = delete;

    int                    insert_company(const Company& company) override;
    int                    update_company(const Company& company) override;
    int                    delete_company(const std::string& code_icao) override;
    std::optional<Company> get_company(const std::string& code_icao) override;
    std::vector<Company>   list_companies() override;

    int                    create_table() override;

private:
    SQLite::Database& m_db;
};

}    // namespace fdao

#endif    // COMPANY_DATA_ACCESS_H
