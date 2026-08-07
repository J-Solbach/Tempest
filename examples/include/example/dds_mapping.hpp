#pragma once

#include "example/types.hpp"

#include "Tempest/dds.hpp"
#include "example_types.h"

#include <cstring>

namespace example
{

namespace dds = tempest;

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

inline tempest::Result<void> set_correlation_id(dds_examples_AddRequest& wire,
                                                const tempest::CorrelationId& id) noexcept
{
    std::memcpy(wire.client_id, id.client.data(), id.client.size());
    wire.request_id = id.sequence;
    return {};
}

inline tempest::Result<tempest::CorrelationId> get_correlation_id(const dds_examples_AddRequest& wire) noexcept
{
    tempest::CorrelationId id{};
    std::memcpy(id.client.data(), wire.client_id, id.client.size());
    id.sequence = wire.request_id;
    return id;
}

inline tempest::Result<void> set_correlation_id(dds_examples_AddResponse& wire,
                                                const tempest::CorrelationId& id) noexcept
{
    std::memcpy(wire.client_id, id.client.data(), id.client.size());
    wire.request_id = id.sequence;
    return {};
}

inline tempest::Result<tempest::CorrelationId> get_correlation_id(const dds_examples_AddResponse& wire) noexcept
{
    tempest::CorrelationId id{};
    std::memcpy(id.client.data(), wire.client_id, id.client.size());
    id.sequence = wire.request_id;
    return id;
}
