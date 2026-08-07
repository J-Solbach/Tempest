#pragma once

#include "core/network/dds/detail/entity.hpp"
#include "core/network/dds/qos.hpp"

#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <string_view>

namespace core::network::dds
{

class Domain;

enum class TakeStatus
{
    no_data,
    data,
    disposed,
    no_writers
};

struct SampleMetadata
{
    dds_time_t source_timestamp{};
    dds_instance_handle_t instance_handle{};
    dds_instance_handle_t publication_handle{};
};

struct TakeResult
{
    TakeStatus status{TakeStatus::no_data};
    SampleMetadata metadata{};

    [[nodiscard]] constexpr bool has_data() const noexcept
    {
        return status == TakeStatus::data;
    }
};

template <DdsReadable T> class Subscriber
{
  public:
    Subscriber(const Subscriber&) = delete;
    Subscriber& operator=(const Subscriber&) = delete;
    Subscriber(Subscriber&&) noexcept = default;
    Subscriber& operator=(Subscriber&&) noexcept = default;

    [[nodiscard]] Result<TakeResult> take(T& value) noexcept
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
            if (auto converted = from_dds(sample_.get(), value); !converted)
            {
                return std::unexpected(converted.error());
            }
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

  private:
    friend class Domain;

    Subscriber(std::shared_ptr<detail::DomainState> state, detail::Entity topic, detail::Entity reader) noexcept
        : state_(std::move(state)), topic_(std::move(topic)), reader_(std::move(reader))
    {
    }

    [[nodiscard]] static Result<Subscriber> create(std::shared_ptr<detail::DomainState> state,
                                                   std::string_view topic_name, const EndpointQos& qos_options) noexcept
    {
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
            return Subscriber{std::move(state), std::move(*topic), detail::Entity{reader_value}};
        }
        catch (const std::bad_alloc&)
        {
            return std::unexpected(Error{ErrorCode::out_of_resources});
        }
    }

    std::shared_ptr<detail::DomainState> state_;
    detail::Entity topic_;
    detail::Entity reader_;
    detail::WireSample<T> sample_;
};

} // namespace core::network::dds
