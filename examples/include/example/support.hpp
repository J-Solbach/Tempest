#pragma once

#include "Tempest/error.hpp"

#include <iostream>
#include <string_view>

namespace example
{

inline int report_error(std::string_view operation, const tempest::Error& error)
{
    std::cerr << operation << ": " << tempest::to_string(error.code);
    if (error.native_code != DDS_RETCODE_OK)
    {
        std::cerr << " (Cyclone DDS code " << error.native_code << ')';
    }
    std::cerr << '\n';
    return 1;
}

} // namespace example
