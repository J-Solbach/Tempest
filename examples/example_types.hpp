#pragma once

#include "core/network/dds/dds.hpp"
#include "example_types.h"

#include <cstdint>
#include <cstring>

namespace example
{

namespace dds = core::network::dds;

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

auto dds_adapter(dds::type_tag<Telemetry>)
    -> dds::static_type_adapter<dds_examples_Telemetry, &dds_examples_Telemetry_desc>;

auto dds_adapter(dds::type_tag<AddRequest>)
    -> dds::static_type_adapter<dds_examples_AddRequest, &dds_examples_AddRequest_desc>;

auto dds_adapter(dds::type_tag<AddResponse>)
    -> dds::static_type_adapter<dds_examples_AddResponse, &dds_examples_AddResponse_desc>;

inline dds::Result<void> to_dds(const Telemetry& source, dds_examples_Telemetry& destination) noexcept
{
    destination.sample_index = source.sample_index;
    destination.temperature_celsius = source.temperature_celsius;
    return {};
}

inline dds::Result<void> from_dds(const dds_examples_Telemetry& source, Telemetry& destination) noexcept
{
    destination.sample_index = source.sample_index;
    destination.temperature_celsius = source.temperature_celsius;
    return {};
}

inline dds::Result<void> to_dds(const AddRequest& source, dds_examples_AddRequest& destination) noexcept
{
    destination.lhs = source.lhs;
    destination.rhs = source.rhs;
    return {};
}

inline dds::Result<void> from_dds(const dds_examples_AddRequest& source, AddRequest& destination) noexcept
{
    destination.lhs = source.lhs;
    destination.rhs = source.rhs;
    return {};
}

inline dds::Result<void> to_dds(const AddResponse& source, dds_examples_AddResponse& destination) noexcept
{
    destination.sum = source.sum;
    return {};
}

inline dds::Result<void> from_dds(const dds_examples_AddResponse& source, AddResponse& destination) noexcept
{
    destination.sum = source.sum;
    return {};
}

} // namespace example

inline core::network::dds::Result<void> set_correlation_id(dds_examples_AddRequest& wire,
                                                           const core::network::dds::CorrelationId& id) noexcept
{
    std::memcpy(wire.client_id, id.client.data(), id.client.size());
    wire.request_id = id.sequence;
    return {};
}

inline core::network::dds::Result<core::network::dds::CorrelationId> get_correlation_id(
    const dds_examples_AddRequest& wire) noexcept
{
    core::network::dds::CorrelationId id{};
    std::memcpy(id.client.data(), wire.client_id, id.client.size());
    id.sequence = wire.request_id;
    return id;
}

inline core::network::dds::Result<void> set_correlation_id(dds_examples_AddResponse& wire,
                                                           const core::network::dds::CorrelationId& id) noexcept
{
    std::memcpy(wire.client_id, id.client.data(), id.client.size());
    wire.request_id = id.sequence;
    return {};
}

inline core::network::dds::Result<core::network::dds::CorrelationId> get_correlation_id(
    const dds_examples_AddResponse& wire) noexcept
{
    core::network::dds::CorrelationId id{};
    std::memcpy(id.client.data(), wire.client_id, id.client.size());
    id.sequence = wire.request_id;
    return id;
}
