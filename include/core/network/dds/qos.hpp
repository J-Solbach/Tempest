#pragma once

#include "core/network/dds/error.hpp"

#include <chrono>
#include <cstdint>
#include <limits>
#include <optional>
#include <utility>

namespace core::network::dds
{

enum class Reliability
{
    reliable,
    best_effort
};
enum class Durability
{
    volatile_,
    transient_local
};

struct EndpointQos
{
    Reliability reliability{Reliability::reliable};
    std::uint32_t history_depth{1};
    Durability durability{Durability::volatile_};
    std::chrono::nanoseconds maximum_blocking_time{std::chrono::milliseconds{100}};
    std::optional<std::chrono::nanoseconds> deadline{};
};

struct ServiceOptions
{
    EndpointQos qos = [] {
        EndpointQos value;
        value.history_depth = 32;
        return value;
    }();
};

struct DomainOptions
{
    dds_domainid_t domain_id{DDS_DOMAIN_DEFAULT};
};

namespace detail
{

class Qos
{
  public:
    Qos() noexcept : value_(dds_create_qos())
    {
    }

    ~Qos()
    {
        if (value_ != nullptr)
        {
            dds_delete_qos(value_);
        }
    }

    Qos(const Qos&) = delete;
    Qos& operator=(const Qos&) = delete;

    Qos(Qos&& other) noexcept : value_(other.value_)
    {
        other.value_ = nullptr;
    }

    Qos& operator=(Qos&& other) noexcept
    {
        if (this != &other)
        {
            if (value_ != nullptr)
            {
                dds_delete_qos(value_);
            }
            value_ = other.value_;
            other.value_ = nullptr;
        }
        return *this;
    }

    [[nodiscard]] dds_qos_t* get() const noexcept
    {
        return value_;
    }

  private:
    dds_qos_t* value_;
};

[[nodiscard]] inline Result<Qos> make_qos(const EndpointQos& options) noexcept
{
    if (options.history_depth == 0 ||
        options.history_depth > static_cast<std::uint32_t>(std::numeric_limits<std::int32_t>::max()) ||
        options.maximum_blocking_time.count() < 0 || (options.deadline && options.deadline->count() < 0))
    {
        return std::unexpected(Error{ErrorCode::invalid_argument});
    }

    Qos qos;
    if (qos.get() == nullptr)
    {
        return std::unexpected(Error{ErrorCode::out_of_resources});
    }

    dds_qset_history(qos.get(), DDS_HISTORY_KEEP_LAST, static_cast<std::int32_t>(options.history_depth));
    dds_qset_reliability(qos.get(),
                         options.reliability == Reliability::reliable ? DDS_RELIABILITY_RELIABLE
                                                                      : DDS_RELIABILITY_BEST_EFFORT,
                         static_cast<dds_duration_t>(options.maximum_blocking_time.count()));
    dds_qset_durability(qos.get(), options.durability == Durability::volatile_ ? DDS_DURABILITY_VOLATILE
                                                                               : DDS_DURABILITY_TRANSIENT_LOCAL);
    if (options.deadline)
    {
        dds_qset_deadline(qos.get(), static_cast<dds_duration_t>(options.deadline->count()));
    }
    return qos;
}

} // namespace detail
} // namespace core::network::dds
