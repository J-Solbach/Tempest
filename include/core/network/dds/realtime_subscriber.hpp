#pragma once

#include "core/network/dds/detail/entity.hpp"
#include "core/network/dds/qos.hpp"
#include "core/network/dds/subscriber.hpp"

#include <chrono>
#include <concepts>
#include <functional>
#include <memory>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace core::network::dds
{

class Domain;

template <class T>
concept RealtimeReadable =
    DdsReadable<T> && std::is_nothrow_default_constructible_v<T> && std::is_nothrow_move_constructible_v<T>;

template <RealtimeReadable T> struct RealtimeTakeResult
{
    TakeStatus status{TakeStatus::no_data};
    SampleMetadata metadata{};
    std::optional<T> value{};

    [[nodiscard]] constexpr bool has_data() const noexcept
    {
        return status == TakeStatus::data && value.has_value();
    }
};

template <class Consumer, class T>
concept RealtimeConsumerFor = RealtimeReadable<T> && requires(Consumer& consumer, const T& value) {
    { std::invoke(consumer, value) } noexcept -> std::same_as<void>;
};

template <RealtimeReadable T, class Consumer>
    requires RealtimeConsumerFor<Consumer, T>
class ConsumerRealtimeSubscriber;

template <RealtimeReadable T> class RealtimeSubscriber
{
  public:
    using value_type = T;

    RealtimeSubscriber(const RealtimeSubscriber&) = delete;
    RealtimeSubscriber& operator=(const RealtimeSubscriber&) = delete;
    RealtimeSubscriber(RealtimeSubscriber&&) noexcept = default;
    RealtimeSubscriber& operator=(RealtimeSubscriber&&) noexcept = default;

    [[nodiscard]] Result<RealtimeTakeResult<T>> tick() noexcept
    {
        auto taken = take_wire();
        if (!taken)
        {
            return std::unexpected(taken.error());
        }

        RealtimeTakeResult<T> result{.status = taken->status, .metadata = taken->metadata};
        if (!taken->has_data())
        {
            return result;
        }

        T value{};
        if (auto converted = from_dds(sample_.get(), value); !converted)
        {
            return std::unexpected(converted.error());
        }
        result.value.emplace(std::move(value));
        return result;
    }

    template <class Consumer>
        requires RealtimeConsumerFor<Consumer, T>
    [[nodiscard]] Result<TakeResult> tick(Consumer&& consumer) noexcept
    {
        auto taken = take_wire();
        if (!taken)
        {
            return std::unexpected(taken.error());
        }
        if (!taken->has_data())
        {
            return *taken;
        }

        T value{};
        if (auto converted = from_dds(sample_.get(), value); !converted)
        {
            return std::unexpected(converted.error());
        }
        std::invoke(consumer, std::as_const(value));
        return *taken;
    }

  private:
    friend class Domain;

    RealtimeSubscriber(std::shared_ptr<detail::DomainState> state, detail::Entity topic, detail::Entity reader) noexcept
        : state_(std::move(state)), topic_(std::move(topic)), reader_(std::move(reader))
    {
    }

    [[nodiscard]] static Result<RealtimeSubscriber> create(std::shared_ptr<detail::DomainState> state,
                                                           std::string_view topic_name,
                                                           EndpointQos qos_options) noexcept
    {
        if ((detail::descriptor_v<T>->m_flagset & DDS_TOPIC_FIXED_SIZE) == 0)
        {
            return std::unexpected(Error{ErrorCode::unsupported_wire_type});
        }

        qos_options.history_depth = 1;
        qos_options.maximum_blocking_time = std::chrono::nanoseconds::zero();
        try
        {
            const std::string name{topic_name};
            auto qos = detail::make_qos(qos_options);
            if (!qos)
            {
                return std::unexpected(qos.error());
            }
            auto topic = detail::create_topic(state, detail::descriptor_v<T>, name.c_str());
            if (!topic)
            {
                return std::unexpected(topic.error());
            }
            const auto reader_value = dds_create_reader(state->participant.get(), topic->get(), qos->get(), nullptr);
            if (reader_value < 0)
            {
                return std::unexpected(detail::dds_error(reader_value, ErrorCode::entity_creation_failed));
            }
            return RealtimeSubscriber{std::move(state), std::move(*topic), detail::Entity{reader_value}};
        }
        catch (const std::bad_alloc&)
        {
            return std::unexpected(Error{ErrorCode::out_of_resources});
        }
    }

    [[nodiscard]] Result<TakeResult> take_wire() noexcept
    {
        sample_.clear();
        void* buffer = &sample_.get();
        dds_sample_info_t info{};
        const auto count = dds_take(reader_.get(), &buffer, &info, 1, 1);
        if (count < 0)
        {
            return std::unexpected(detail::dds_error(count));
        }
        if (count == 0)
        {
            return TakeResult{};
        }

        TakeResult result{.status = TakeStatus::no_data,
                          .metadata = {.source_timestamp = info.source_timestamp,
                                       .instance_handle = info.instance_handle,
                                       .publication_handle = info.publication_handle}};
        if (info.valid_data)
        {
            result.status = TakeStatus::data;
        }
        else if (info.instance_state == DDS_NOT_ALIVE_DISPOSED_INSTANCE_STATE)
        {
            result.status = TakeStatus::disposed;
        }
        else if (info.instance_state == DDS_NOT_ALIVE_NO_WRITERS_INSTANCE_STATE)
        {
            result.status = TakeStatus::no_writers;
        }
        return result;
    }

    std::shared_ptr<detail::DomainState> state_;
    detail::Entity topic_;
    detail::Entity reader_;
    detail::WireSample<T> sample_;
};

template <RealtimeReadable T, class Consumer>
    requires RealtimeConsumerFor<Consumer, T>
class ConsumerRealtimeSubscriber
{
  public:
    using value_type = T;
    using consumer_type = Consumer;

    ConsumerRealtimeSubscriber(const ConsumerRealtimeSubscriber&) = delete;
    ConsumerRealtimeSubscriber& operator=(const ConsumerRealtimeSubscriber&) = delete;
    ConsumerRealtimeSubscriber(ConsumerRealtimeSubscriber&&) noexcept = default;
    ConsumerRealtimeSubscriber& operator=(ConsumerRealtimeSubscriber&&) = delete;

    [[nodiscard]] Result<TakeResult> tick() noexcept
    {
        return subscriber_.tick(consumer_);
    }

  private:
    friend class Domain;

    ConsumerRealtimeSubscriber(RealtimeSubscriber<T> subscriber, Consumer consumer) noexcept
        : subscriber_(std::move(subscriber)), consumer_(std::move(consumer))
    {
    }

    RealtimeSubscriber<T> subscriber_;
    [[no_unique_address]] Consumer consumer_;
};

} // namespace core::network::dds
