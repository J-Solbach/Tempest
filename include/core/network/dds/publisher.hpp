#pragma once

#include "core/network/dds/detail/entity.hpp"
#include "core/network/dds/qos.hpp"

#include <memory>
#include <new>
#include <string>
#include <string_view>

namespace core::network::dds
{

class Domain;

template <DdsWritable T> class Publisher
{
  public:
    Publisher(const Publisher&) = delete;
    Publisher& operator=(const Publisher&) = delete;
    Publisher(Publisher&&) noexcept = default;
    Publisher& operator=(Publisher&&) noexcept = default;

    [[nodiscard]] Result<void> publish(const T& value) noexcept
    {
        sample_.clear();
        if (auto converted = to_dds(value, sample_.get()); !converted)
        {
            return std::unexpected(converted.error());
        }

        const auto result = dds_write(writer_.get(), &sample_.get());
        if (result != DDS_RETCODE_OK)
        {
            return std::unexpected(detail::dds_error(result));
        }
        return {};
    }

  private:
    friend class Domain;

    Publisher(std::shared_ptr<detail::DomainState> state, detail::Entity topic, detail::Entity writer) noexcept
        : state_(std::move(state)), topic_(std::move(topic)), writer_(std::move(writer))
    {
    }

    [[nodiscard]] static Result<Publisher> create(std::shared_ptr<detail::DomainState> state,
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
            const auto writer_value = dds_create_writer(state->participant.get(), topic->get(), qos->get(), nullptr);
            if (writer_value < 0)
            {
                return std::unexpected(detail::dds_error(writer_value, ErrorCode::entity_creation_failed));
            }
            return Publisher{std::move(state), std::move(*topic), detail::Entity{writer_value}};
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
};

} // namespace core::network::dds
