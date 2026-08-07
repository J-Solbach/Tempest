#include "core/network/dds/dds.hpp"

int main()
{
    const core::network::dds::Error error{core::network::dds::ErrorCode::invalid_argument};
    return core::network::dds::to_string(error.code) == "invalid argument" ? 0 : 1;
}
