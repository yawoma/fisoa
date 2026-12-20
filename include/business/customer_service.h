#ifndef CUSTOMER_SERVICE_H
#define CUSTOMER_SERVICE_H

#include "persistence/customer_data_access.h"

namespace fservice
{
class CustomerService
{
public:
    explicit CustomerService(fdao::ICustomerDao& customerDao);
    ~CustomerService() = default;
};
}    // namespace fservice
#endif    // CUSTOMER_SERVICE_H
