#pragma once

#include <dds/dds.h>

#include <expected>
#include <string_view>

namespace core::network::dds
{

enum class ErrorCode
{
    invalid_argument,
    out_of_resources,
    entity_creation_failed,
    dds_failure,
    conversion_failed,
    timeout,
    backpressure,
    unsupported_wire_type,
    sequence_exhausted,
};

struct Error
{
    ErrorCode code{ErrorCode::dds_failure};
    dds_return_t native_code{DDS_RETCODE_OK};

    friend constexpr bool operator==(const Error&, const Error&) = default;
};

template <class T> using Result = std::expected<T, Error>;

[[nodiscard]] constexpr std::string_view to_string(ErrorCode code) noexcept
{
    switch (code)
    {
    case ErrorCode::invalid_argument:
        return "invalid argument";
    case ErrorCode::out_of_resources:
        return "out of resources";
    case ErrorCode::entity_creation_failed:
        return "DDS entity creation failed";
    case ErrorCode::dds_failure:
        return "DDS operation failed";
    case ErrorCode::conversion_failed:
        return "application/IDL conversion failed";
    case ErrorCode::timeout:
        return "operation timed out";
    case ErrorCode::backpressure:
        return "writer backpressure";
    case ErrorCode::unsupported_wire_type:
        return "wire type is not fixed-size";
    case ErrorCode::sequence_exhausted:
        return "request sequence exhausted";
    }
    return "unknown error";
}

namespace detail
{

[[nodiscard]] constexpr Error dds_error(dds_return_t native_code, ErrorCode fallback = ErrorCode::dds_failure) noexcept
{
    if (native_code == DDS_RETCODE_TIMEOUT)
    {
        return {ErrorCode::timeout, native_code};
    }
    if (native_code == DDS_RETCODE_OUT_OF_RESOURCES)
    {
        return {ErrorCode::out_of_resources, native_code};
    }
    return {fallback, native_code};
}

} // namespace detail
} // namespace core::network::dds
