#pragma once

#include "core/network/dds/detail/entity.hpp"
#include "core/network/dds/qos.hpp"

#include <chrono>
#include <memory>
#include <new>
#include <string>
#include <string_view>

namespace core::network::dds
{

class Domain;

struct PeriodicPublisherOptions
{
    std::chrono::nanoseconds period{};
    EndpointQos qos{};
};

enum class TickOutcome
{
    not_due,
    published
};

template <DdsWritable T> class RealtimePublisher
{
  public:
    using clock = std::chrono::steady_clock;

    RealtimePublisher(const RealtimePublisher&) = delete;
    RealtimePublisher& operator=(const RealtimePublisher&) = delete;
    RealtimePublisher(RealtimePublisher&&) noexcept = default;
    RealtimePublisher& operator=(RealtimePublisher&&) noexcept = default;

    [[nodiscard]] Result<TickOutcome> tick(const T& value) noexcept
    {
        return tick_at(clock::now(), value);
    }

    [[nodiscard]] Result<TickOutcome> tick_at(clock::time_point now, const T& value) noexcept
    {
        if (last_tick_ && now < *last_tick_)
        {
            return std::unexpected(Error{ErrorCode::invalid_argument});
        }
        last_tick_ = now;

        if (!next_deadline_)
        {
            next_deadline_ = now + period_;
        }
        else if (now < *next_deadline_)
        {
            return TickOutcome::not_due;
        }
        else
        {
            const auto late = now - *next_deadline_;
            const auto periods_missed = late / period_;
            *next_deadline_ += period_ * (periods_missed + 1);
        }

        sample_.clear();
        if (auto converted = to_dds(value, sample_.get()); !converted)
        {
            return std::unexpected(converted.error());
        }
        const auto result = dds_write(writer_.get(), &sample_.get());
        if (result == DDS_RETCODE_TIMEOUT || result == DDS_RETCODE_TRY_AGAIN)
        {
            return std::unexpected(Error{ErrorCode::backpressure, result});
        }
        if (result != DDS_RETCODE_OK)
        {
            return std::unexpected(detail::dds_error(result));
        }
        return TickOutcome::published;
    }

  private:
    friend class Domain;

    RealtimePublisher(std::shared_ptr<detail::DomainState> state, detail::Entity topic, detail::Entity writer,
                      std::chrono::nanoseconds period) noexcept
        : state_(std::move(state)), topic_(std::move(topic)), writer_(std::move(writer)), period_(period)
    {
    }

    [[nodiscard]] static Result<RealtimePublisher> create(std::shared_ptr<detail::DomainState> state,
                                                          std::string_view topic_name,
                                                          PeriodicPublisherOptions options) noexcept
    {
        if (options.period.count() <= 0)
        {
            return std::unexpected(Error{ErrorCode::invalid_argument});
        }
        if ((detail::descriptor_v<T>->m_flagset & DDS_TOPIC_FIXED_SIZE) == 0)
        {
            return std::unexpected(Error{ErrorCode::unsupported_wire_type});
        }

        options.qos.maximum_blocking_time = std::chrono::nanoseconds::zero();
        try
        {
            const std::string name{topic_name};
            auto qos = detail::make_qos(options.qos);
            if (!qos)
            {
                return std::unexpected(qos.error());
            }
            auto topic = detail::create_topic(state, detail::descriptor_v<T>, name.c_str());
            if (!topic)
            {
                return std::unexpected(topic.error());
            }
            const auto writer_value = dds_create_writer(state->participant.get(), topic->get(), qos->get(), nullptr);
            if (writer_value < 0)
            {
                return std::unexpected(detail::dds_error(writer_value, ErrorCode::entity_creation_failed));
            }
            return RealtimePublisher{std::move(state), std::move(*topic), detail::Entity{writer_value}, options.period};
        }
        catch (const std::bad_alloc&)
        {
            return std::unexpected(Error{ErrorCode::out_of_resources});
        }
    }

    std::shared_ptr<detail::DomainState> state_;
    detail::Entity topic_;
    detail::Entity writer_;
    detail::WireSample<T> sample_;
    std::chrono::nanoseconds period_{};
    std::optional<clock::time_point> last_tick_{};
    std::optional<clock::time_point> next_deadline_{};
};

} // namespace core::network::dds
