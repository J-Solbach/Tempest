#include "Tempest/dds.hpp"

int main()
{
    const tempest::Error error{tempest::ErrorCode::invalid_argument};
    return tempest::to_string(error.code) == "invalid argument" ? 0 : 1;
}
