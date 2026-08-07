#pragma once

#include "core/network/dds/detail/entity.hpp"
#include "core/network/dds/qos.hpp"

#include <array>
#include <chrono>
#include <concepts>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

namespace core::network::dds
{

class Domain;

template <class Service>
concept DdsService = requires(Service& service) {
    service.request;
    service.response;
};

template <DdsService Service> using service_request_t = std::remove_cvref_t<decltype(std::declval<Service&>().request)>;

template <DdsService Service>
using service_response_t = std::remove_cvref_t<decltype(std::declval<Service&>().response)>;

struct CorrelationId
{
    std::array<std::uint8_t, 16> client{};
    std::uint64_t sequence{};

    friend constexpr bool operator==(const CorrelationId&, const CorrelationId&) = default;
};

namespace detail
{

template <class T>
concept CorrelationWritable = MappedType<T> && requires(wire_type_t<T>& wire, const CorrelationId& id) {
    { set_correlation_id(wire, id) } noexcept -> std::same_as<Result<void>>;
};

template <class T>
concept CorrelationReadable = MappedType<T> && requires(const wire_type_t<T>& wire) {
    { get_correlation_id(wire) } noexcept -> std::same_as<Result<CorrelationId>>;
};

[[nodiscard]] inline std::string request_topic_name(std::string_view service)
{
    std::string result{service};
    result += "/request";
    return result;
}

[[nodiscard]] inline std::string response_topic_name(std::string_view service)
{
    std::string result{service};
    result += "/response";
    return result;
}

} // namespace detail

class RequestContext
{
  public:
    RequestContext() = default;
    explicit RequestContext(CorrelationId id) noexcept : id_(id)
    {
    }

    [[nodiscard]] constexpr const CorrelationId& correlation_id() const noexcept
    {
        return id_;
    }

  private:
    CorrelationId id_{};
};

template <DdsService Service>
    requires DdsWritable<service_request_t<Service>> && DdsReadable<service_response_t<Service>> &&
             std::default_initializable<service_response_t<Service>> &&
             detail::CorrelationWritable<service_request_t<Service>> &&
             detail::CorrelationReadable<service_response_t<Service>>
class Client
{
  public:
    using service_type = Service;
    using request_type = service_request_t<Service>;
    using response_type = service_response_t<Service>;

    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;
    Client(Client&&) noexcept = default;
    Client& operator=(Client&&) noexcept = default;

    [[nodiscard]] Result<response_type> call(const request_type& request, std::chrono::nanoseconds timeout)
    {
        if (timeout.count() < 0)
        {
            return std::unexpected(Error{ErrorCode::invalid_argument});
        }
        if (sequence_ == std::numeric_limits<std::uint64_t>::max())
        {
            return std::unexpected(Error{ErrorCode::sequence_exhausted});
        }

        const CorrelationId expected{client_id_, ++sequence_};
        request_sample_.clear();
        if (auto converted = to_dds(request, request_sample_.get()); !converted)
        {
            return std::unexpected(converted.error());
        }
        if (auto correlated = set_correlation_id(request_sample_.get(), expected); !correlated)
        {
            return std::unexpected(correlated.error());
        }
        const auto written = dds_write(request_writer_.get(), &request_sample_.get());
        if (written != DDS_RETCODE_OK)
        {
            return std::unexpected(detail::dds_error(written));
        }

        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (true)
        {
            response_sample_.clear();
            void* buffer = &response_sample_.get();
            dds_sample_info_t info{};
            const auto count = dds_take(response_reader_.get(), &buffer, &info, 1, 1);
            if (count < 0)
            {
                return std::unexpected(detail::dds_error(count));
            }
            if (count > 0 && info.valid_data)
            {
                auto actual = get_correlation_id(response_sample_.get());
                if (!actual)
                {
                    return std::unexpected(actual.error());
                }
                if (*actual == expected)
                {
                    response_type response{};
                    if (auto converted = from_dds(response_sample_.get(), response); !converted)
                    {
                        return std::unexpected(converted.error());
                    }
                    return response;
                }
                continue;
            }
            if (count > 0)
            {
                continue;
            }

            const auto now = std::chrono::steady_clock::now();
            if (now >= deadline)
            {
                return std::unexpected(Error{ErrorCode::timeout, DDS_RETCODE_TIMEOUT});
            }
            const auto remaining = std::chrono::duration_cast<std::chrono::nanoseconds>(deadline - now);
            const auto waited =
                dds_waitset_wait(waitset_.get(), nullptr, 0, static_cast<dds_duration_t>(remaining.count()));
            if (waited < 0)
            {
                return std::unexpected(detail::dds_error(waited));
            }
            if (waited == 0)
            {
                return std::unexpected(Error{ErrorCode::timeout, DDS_RETCODE_TIMEOUT});
            }
        }
    }

  private:
    friend class Domain;

    Client(std::shared_ptr<detail::DomainState> state, detail::Entity request_topic, detail::Entity request_writer,
           detail::Entity response_topic, detail::Entity response_reader, detail::Entity read_condition,
           detail::Entity waitset, std::array<std::uint8_t, 16> client_id) noexcept
        : state_(std::move(state)), request_topic_(std::move(request_topic)),
          request_writer_(std::move(request_writer)), response_topic_(std::move(response_topic)),
          response_reader_(std::move(response_reader)), read_condition_(std::move(read_condition)),
          waitset_(std::move(waitset)), client_id_(client_id)
    {
    }

    [[nodiscard]] static Result<Client> create(std::shared_ptr<detail::DomainState> state,
                                               std::string_view service_name, const ServiceOptions& options) noexcept
    {
        try
        {
            const auto request_name = detail::request_topic_name(service_name);
            const auto response_name = detail::response_topic_name(service_name);
            auto qos = detail::make_qos(options.qos);
            if (!qos)
            {
                return std::unexpected(qos.error());
            }

            auto request_topic = detail::create_topic(state, detail::descriptor_v<request_type>, request_name.c_str());
            if (!request_topic)
            {
                return std::unexpected(request_topic.error());
            }
            const auto writer_value =
                dds_create_writer(state->participant.get(), request_topic->get(), qos->get(), nullptr);
            if (writer_value < 0)
            {
                return std::unexpected(detail::dds_error(writer_value, ErrorCode::entity_creation_failed));
            }
            detail::Entity request_writer{writer_value};

            auto response_topic =
                detail::create_topic(state, detail::descriptor_v<response_type>, response_name.c_str());
            if (!response_topic)
            {
                return std::unexpected(response_topic.error());
            }
            const auto reader_value =
                dds_create_reader(state->participant.get(), response_topic->get(), qos->get(), nullptr);
            if (reader_value < 0)
            {
                return std::unexpected(detail::dds_error(reader_value, ErrorCode::entity_creation_failed));
            }
            detail::Entity response_reader{reader_value};

            const auto condition_value = dds_create_readcondition(response_reader.get(), DDS_ANY_STATE);
            if (condition_value < 0)
            {
                return std::unexpected(detail::dds_error(condition_value, ErrorCode::entity_creation_failed));
            }
            detail::Entity read_condition{condition_value};

            const auto waitset_value = dds_create_waitset(state->participant.get());
            if (waitset_value < 0)
            {
                return std::unexpected(detail::dds_error(waitset_value, ErrorCode::entity_creation_failed));
            }
            detail::Entity waitset{waitset_value};
            const auto attached = dds_waitset_attach(waitset.get(), read_condition.get(), static_cast<dds_attach_t>(1));
            if (attached != DDS_RETCODE_OK)
            {
                return std::unexpected(detail::dds_error(attached));
            }

            dds_guid_t guid{};
            const auto guid_result = dds_get_guid(request_writer.get(), &guid);
            if (guid_result != DDS_RETCODE_OK)
            {
                return std::unexpected(detail::dds_error(guid_result));
            }
            std::array<std::uint8_t, 16> client_id{};
            std::memcpy(client_id.data(), guid.v, client_id.size());

            return Client{std::move(state),           std::move(*request_topic),
                          std::move(request_writer),  std::move(*response_topic),
                          std::move(response_reader), std::move(read_condition),
                          std::move(waitset),         client_id};
        }
        catch (const std::bad_alloc&)
        {
            return std::unexpected(Error{ErrorCode::out_of_resources});
        }
    }

    std::shared_ptr<detail::DomainState> state_;
    detail::Entity request_topic_;
    detail::Entity request_writer_;
    detail::Entity response_topic_;
    detail::Entity response_reader_;
    detail::Entity read_condition_;
    detail::Entity waitset_;
    detail::WireSample<request_type> request_sample_;
    detail::WireSample<response_type> response_sample_;
    std::array<std::uint8_t, 16> client_id_{};
    std::uint64_t sequence_{};
};

template <DdsService Service>
    requires DdsReadable<service_request_t<Service>> && DdsWritable<service_response_t<Service>> &&
             detail::CorrelationReadable<service_request_t<Service>> &&
             detail::CorrelationWritable<service_response_t<Service>>
class Server
{
  public:
    using service_type = Service;
    using request_type = service_request_t<Service>;
    using response_type = service_response_t<Service>;

    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;
    Server(Server&&) noexcept = default;
    Server& operator=(Server&&) noexcept = default;

    [[nodiscard]] Result<bool> take_request(request_type& request, RequestContext& context) noexcept
    {
        request_sample_.clear();
        void* buffer = &request_sample_.get();
        dds_sample_info_t info{};
        const auto count = dds_take(request_reader_.get(), &buffer, &info, 1, 1);
        if (count < 0)
        {
            return std::unexpected(detail::dds_error(count));
        }
        if (count == 0 || !info.valid_data)
        {
            return false;
        }

        auto correlation = get_correlation_id(request_sample_.get());
        if (!correlation)
        {
            return std::unexpected(correlation.error());
        }
        if (auto converted = from_dds(request_sample_.get(), request); !converted)
        {
            return std::unexpected(converted.error());
        }
        context = RequestContext{*correlation};
        return true;
    }

    [[nodiscard]] Result<void> respond(const RequestContext& context, const response_type& response) noexcept
    {
        response_sample_.clear();
        if (auto converted = to_dds(response, response_sample_.get()); !converted)
        {
            return std::unexpected(converted.error());
        }
        if (auto correlated = set_correlation_id(response_sample_.get(), context.correlation_id()); !correlated)
        {
            return std::unexpected(correlated.error());
        }
        const auto written = dds_write(response_writer_.get(), &response_sample_.get());
        if (written != DDS_RETCODE_OK)
        {
            return std::unexpected(detail::dds_error(written));
        }
        return {};
    }

  private:
    friend class Domain;

    Server(std::shared_ptr<detail::DomainState> state, detail::Entity request_topic, detail::Entity request_reader,
           detail::Entity response_topic, detail::Entity response_writer) noexcept
        : state_(std::move(state)), request_topic_(std::move(request_topic)),
          request_reader_(std::move(request_reader)), response_topic_(std::move(response_topic)),
          response_writer_(std::move(response_writer))
    {
    }

    [[nodiscard]] static Result<Server> create(std::shared_ptr<detail::DomainState> state,
                                               std::string_view service_name, const ServiceOptions& options) noexcept
    {
        try
        {
            const auto request_name = detail::request_topic_name(service_name);
            const auto response_name = detail::response_topic_name(service_name);
            auto qos = detail::make_qos(options.qos);
            if (!qos)
            {
                return std::unexpected(qos.error());
            }

            auto request_topic = detail::create_topic(state, detail::descriptor_v<request_type>, request_name.c_str());
            if (!request_topic)
            {
                return std::unexpected(request_topic.error());
            }
            const auto reader_value =
                dds_create_reader(state->participant.get(), request_topic->get(), qos->get(), nullptr);
            if (reader_value < 0)
            {
                return std::unexpected(detail::dds_error(reader_value, ErrorCode::entity_creation_failed));
            }

            auto response_topic =
                detail::create_topic(state, detail::descriptor_v<response_type>, response_name.c_str());
            if (!response_topic)
            {
                return std::unexpected(response_topic.error());
            }
            const auto writer_value =
                dds_create_writer(state->participant.get(), response_topic->get(), qos->get(), nullptr);
            if (writer_value < 0)
            {
                return std::unexpected(detail::dds_error(writer_value, ErrorCode::entity_creation_failed));
            }

            return Server{std::move(state), std::move(*request_topic), detail::Entity{reader_value},
                          std::move(*response_topic), detail::Entity{writer_value}};
        }
        catch (const std::bad_alloc&)
        {
            return std::unexpected(Error{ErrorCode::out_of_resources});
        }
    }

    std::shared_ptr<detail::DomainState> state_;
    detail::Entity request_topic_;
    detail::Entity request_reader_;
    detail::Entity response_topic_;
    detail::Entity response_writer_;
    detail::WireSample<request_type> request_sample_;
    detail::WireSample<response_type> response_sample_;
};

} // namespace core::network::dds
