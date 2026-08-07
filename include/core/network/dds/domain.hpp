#pragma once

#include "core/network/dds/publisher.hpp"
#include "core/network/dds/realtime_publisher.hpp"
#include "core/network/dds/realtime_subscriber.hpp"
#include "core/network/dds/service.hpp"
#include "core/network/dds/subscriber.hpp"

#include <memory>
#include <new>
#include <string_view>
#include <type_traits>
#include <utility>

namespace core::network::dds
{

class Domain
{
  public:
    Domain(const Domain&) = delete;
    Domain& operator=(const Domain&) = delete;
    Domain(Domain&&) noexcept = default;
    Domain& operator=(Domain&&) noexcept = default;

    [[nodiscard]] static Result<Domain> create(DomainOptions options = {}) noexcept
    {
        const auto participant = dds_create_participant(options.domain_id, nullptr, nullptr);
        if (participant < 0)
        {
            return std::unexpected(detail::dds_error(participant, ErrorCode::entity_creation_failed));
        }
        try
        {
            return Domain{std::make_shared<detail::DomainState>(participant)};
        }
        catch (const std::bad_alloc&)
        {
            static_cast<void>(dds_delete(participant));
            return std::unexpected(Error{ErrorCode::out_of_resources});
        }
    }

    template <DdsWritable T>
    [[nodiscard]] Result<Publisher<T>> make_publisher(std::string_view topic,
                                                      const EndpointQos& qos = {}) const noexcept
    {
        return Publisher<T>::create(state_, topic, qos);
    }

    template <DdsReadable T>
    [[nodiscard]] Result<Subscriber<T>> make_subscriber(std::string_view topic,
                                                        const EndpointQos& qos = {}) const noexcept
    {
        return Subscriber<T>::create(state_, topic, qos);
    }

    template <RealtimeReadable T>
    [[nodiscard]] Result<RealtimeSubscriber<T>> make_realtime_subscriber(std::string_view topic,
                                                                         EndpointQos qos = {}) const noexcept
    {
        return RealtimeSubscriber<T>::create(state_, topic, qos);
    }

    template <RealtimeReadable T, class Consumer>
        requires RealtimeConsumerFor<std::decay_t<Consumer>, T> &&
                 std::is_nothrow_constructible_v<std::decay_t<Consumer>, Consumer&&> &&
                 std::is_nothrow_move_constructible_v<std::decay_t<Consumer>>
    [[nodiscard]] Result<ConsumerRealtimeSubscriber<T, std::decay_t<Consumer>>> make_realtime_subscriber(
        std::string_view topic, Consumer&& consumer, EndpointQos qos = {}) const noexcept
    {
        using Subscriber = ConsumerRealtimeSubscriber<T, std::decay_t<Consumer>>;

        auto subscriber = RealtimeSubscriber<T>::create(state_, topic, qos);
        if (!subscriber)
        {
            return std::unexpected(subscriber.error());
        }
        return Subscriber{std::move(*subscriber), std::forward<Consumer>(consumer)};
    }

    template <DdsWritable T>
    [[nodiscard]] Result<RealtimePublisher<T>> make_realtime_publisher(std::string_view topic,
                                                                       PeriodicPublisherOptions options) const noexcept
    {
        return RealtimePublisher<T>::create(state_, topic, options);
    }

    template <DdsWritable T, class Provider>
        requires RealtimeProviderFor<std::decay_t<Provider>, T> &&
                 std::is_nothrow_constructible_v<std::decay_t<Provider>, Provider&&> &&
                 std::is_nothrow_move_constructible_v<std::decay_t<Provider>>
    [[nodiscard]] Result<ProviderRealtimePublisher<T, std::decay_t<Provider>>> make_realtime_publisher(
        std::string_view topic, PeriodicPublisherOptions options, Provider&& provider) const noexcept
    {
        using Publisher = ProviderRealtimePublisher<T, std::decay_t<Provider>>;

        auto publisher = RealtimePublisher<T>::create(state_, topic, options);
        if (!publisher)
        {
            return std::unexpected(publisher.error());
        }
        return Publisher{std::move(*publisher), std::forward<Provider>(provider)};
    }

    template <DdsService Service>
        requires DdsWritable<service_request_t<Service>> && DdsReadable<service_response_t<Service>> &&
                 std::default_initializable<service_response_t<Service>> &&
                 detail::CorrelationWritable<service_request_t<Service>> &&
                 detail::CorrelationReadable<service_response_t<Service>>
    [[nodiscard]] Result<Client<Service>> make_client(std::string_view service,
                                                      const ServiceOptions& options = {}) const noexcept
    {
        return Client<Service>::create(state_, service, options);
    }

    template <DdsService Service>
        requires DdsReadable<service_request_t<Service>> && DdsWritable<service_response_t<Service>> &&
                 detail::CorrelationReadable<service_request_t<Service>> &&
                 detail::CorrelationWritable<service_response_t<Service>>
    [[nodiscard]] Result<Server<Service>> make_server(std::string_view service,
                                                      const ServiceOptions& options = {}) const noexcept
    {
        return Server<Service>::create(state_, service, options);
    }

  private:
    explicit Domain(std::shared_ptr<detail::DomainState> state) noexcept : state_(std::move(state))
    {
    }

    std::shared_ptr<detail::DomainState> state_;
};

} // namespace core::network::dds
