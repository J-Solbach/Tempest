#pragma once

#include <cstdint>

namespace example
{

struct Telemetry
{
    std::uint32_t sample_index{};
    double temperature_celsius{};
};

struct AddRequest
{
    std::int32_t lhs{};
    std::int32_t rhs{};
};

struct AddResponse
{
    std::int32_t sum{};
};

struct AddService
{
    AddRequest request;
    AddResponse response;
};

} // namespace example
