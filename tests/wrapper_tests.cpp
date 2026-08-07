#include "core/network/dds/dds.hpp"
#include "test_types.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <thread>

namespace
{

std::atomic<bool> count_allocations{false};
std::atomic<std::size_t> allocation_count{0};

} // namespace

void* operator new(std::size_t size)
{
    if (count_allocations.load(std::memory_order_relaxed))
    {
        allocation_count.fetch_add(1, std::memory_order_relaxed);
    }
    if (void* result = std::malloc(size))
    {
        return result;
    }
    throw std::bad_alloc{};
}

void operator delete(void* pointer) noexcept
{
    std::free(pointer);
}
void operator delete(void* pointer, std::size_t) noexcept
{
    std::free(pointer);
}

namespace test_app
{

using core::network::dds::CorrelationId;
using core::network::dds::Error;
using core::network::dds::ErrorCode;
using core::network::dds::Result;
using core::network::dds::static_type_adapter;
using core::network::dds::type_tag;

struct Message
{
    std::int32_t value{};
};

struct DynamicMessage
{
    std::string text;
};

struct Request
{
    std::int32_t value{};
};

struct Response
{
    std::int32_t value{};
};

struct Service
{
    Request request;
    Response response;
};

auto dds_adapter(type_tag<Message>) -> static_type_adapter<wrapper_test_Message, &wrapper_test_Message_desc>;
auto dds_adapter(type_tag<DynamicMessage>)
    -> static_type_adapter<wrapper_test_DynamicMessage, &wrapper_test_DynamicMessage_desc>;
auto dds_adapter(type_tag<Request>) -> static_type_adapter<wrapper_test_Request, &wrapper_test_Request_desc>;
auto dds_adapter(type_tag<Response>) -> static_type_adapter<wrapper_test_Response, &wrapper_test_Response_desc>;

Result<void> to_dds(const Message& source, wrapper_test_Message& destination) noexcept
{
    if (source.value == -999)
    {
        return std::unexpected(Error{ErrorCode::conversion_failed});
    }
    destination.value = source.value;
    return {};
}

Result<void> from_dds(const wrapper_test_Message& source, Message& destination) noexcept
{
    if (source.value == -998)
    {
        return std::unexpected(Error{ErrorCode::conversion_failed});
    }
    destination.value = source.value;
    return {};
}

Result<void> to_dds(const DynamicMessage& source, wrapper_test_DynamicMessage& destination) noexcept
{
    destination.text = dds_string_dup(source.text.c_str());
    if (destination.text == nullptr)
    {
        return std::unexpected(Error{ErrorCode::out_of_resources});
    }
    return {};
}

Result<void> from_dds(const wrapper_test_DynamicMessage& source, DynamicMessage& destination) noexcept
{
    try
    {
        destination.text = source.text == nullptr ? "" : source.text;
        return {};
    }
    catch (const std::bad_alloc&)
    {
        return std::unexpected(Error{ErrorCode::out_of_resources});
    }
}

Result<void> to_dds(const Request& source, wrapper_test_Request& destination) noexcept
{
    destination.value = source.value;
    return {};
}

Result<void> from_dds(const wrapper_test_Request& source, Request& destination) noexcept
{
    destination.value = source.value;
    return {};
}

Result<void> to_dds(const Response& source, wrapper_test_Response& destination) noexcept
{
    destination.value = source.value;
    return {};
}

Result<void> from_dds(const wrapper_test_Response& source, Response& destination) noexcept
{
    destination.value = source.value;
    return {};
}

} // namespace test_app

core::network::dds::Result<void> set_correlation_id(wrapper_test_Request& wire,
                                                    const core::network::dds::CorrelationId& id) noexcept
{
    std::memcpy(wire.client, id.client.data(), id.client.size());
    wire.request_sequence = id.sequence;
    return {};
}

core::network::dds::Result<core::network::dds::CorrelationId> get_correlation_id(
    const wrapper_test_Request& wire) noexcept
{
    core::network::dds::CorrelationId id{};
    std::memcpy(id.client.data(), wire.client, id.client.size());
    id.sequence = wire.request_sequence;
    return id;
}

core::network::dds::Result<void> set_correlation_id(wrapper_test_Response& wire,
                                                    const core::network::dds::CorrelationId& id) noexcept
{
    std::memcpy(wire.client, id.client.data(), id.client.size());
    wire.request_sequence = id.sequence;
    return {};
}

core::network::dds::Result<core::network::dds::CorrelationId> get_correlation_id(
    const wrapper_test_Response& wire) noexcept
{
    core::network::dds::CorrelationId id{};
    std::memcpy(id.client.data(), wire.client, id.client.size());
    id.sequence = wire.request_sequence;
    return id;
}

static_assert(core::network::dds::DdsWritable<test_app::Message>);
static_assert(core::network::dds::DdsReadable<test_app::Message>);
static_assert(core::network::dds::RealtimeReadable<test_app::Message>);
static_assert(core::network::dds::DdsWritable<test_app::DynamicMessage>);
static_assert(core::network::dds::DdsService<test_app::Service>);
static_assert(std::same_as<core::network::dds::service_request_t<test_app::Service>, test_app::Request>);
static_assert(std::same_as<core::network::dds::service_response_t<test_app::Service>, test_app::Response>);

namespace
{

using namespace std::chrono_literals;
namespace dds = core::network::dds;

template <class Predicate> bool eventually(Predicate&& predicate, std::chrono::milliseconds timeout = 3s)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    do
    {
        if (predicate())
        {
            return true;
        }
        std::this_thread::sleep_for(5ms);
    } while (std::chrono::steady_clock::now() < deadline);
    return false;
}

void test_publish_subscribe(const dds::Domain& domain)
{
    auto subscriber = domain.make_subscriber<test_app::Message>("wrapper/test");
    auto publisher = domain.make_publisher<test_app::Message>("wrapper/test");
    assert(subscriber);
    assert(publisher);

    test_app::Message received{};
    assert(eventually([&] {
        assert(publisher->publish(test_app::Message{42}));
        auto result = subscriber->take(received);
        assert(result);
        return result->has_data();
    }));
    assert(received.value == 42);

    auto failed = publisher->publish(test_app::Message{-999});
    assert(!failed);
    assert(failed.error().code == dds::ErrorCode::conversion_failed);
}

void test_dynamic_and_realtime(const dds::Domain& domain)
{
    auto dynamic_subscriber = domain.make_subscriber<test_app::DynamicMessage>("wrapper/dynamic");
    auto dynamic_publisher = domain.make_publisher<test_app::DynamicMessage>("wrapper/dynamic");
    assert(dynamic_subscriber);
    assert(dynamic_publisher);

    test_app::DynamicMessage dynamic_received{};
    for (const std::string expected : {"first", "second value"})
    {
        assert(eventually([&] {
            assert(dynamic_publisher->publish({expected}));
            auto result = dynamic_subscriber->take(dynamic_received);
            assert(result);
            return result->has_data() && dynamic_received.text == expected;
        }));
    }

    auto dynamic = domain.make_realtime_publisher<test_app::DynamicMessage>("wrapper/dynamic-rt", {.period = 10ms});
    assert(!dynamic);
    assert(dynamic.error().code == dds::ErrorCode::unsupported_wire_type);

    auto subscriber = domain.make_subscriber<test_app::Message>("wrapper/rt");
    auto publisher = domain.make_realtime_publisher<test_app::Message>("wrapper/rt", {.period = 10ms});
    assert(subscriber);
    assert(publisher);
    std::this_thread::sleep_for(100ms);

    const auto start = dds::RealtimePublisher<test_app::Message>::clock::now();
    auto first = publisher->tick_at(start, test_app::Message{1});
    assert(first && *first == dds::TickOutcome::published);
    auto early = publisher->tick_at(start + 5ms, test_app::Message{2});
    assert(early && *early == dds::TickOutcome::not_due);
    auto due = publisher->tick_at(start + 10ms, test_app::Message{3});
    assert(due && *due == dds::TickOutcome::published);
    auto skipped = publisher->tick_at(start + 35ms, test_app::Message{4});
    assert(skipped && *skipped == dds::TickOutcome::published);
    auto after_skip = publisher->tick_at(start + 39ms, test_app::Message{5});
    assert(after_skip && *after_skip == dds::TickOutcome::not_due);
    auto backwards = publisher->tick_at(start + 30ms, test_app::Message{6});
    assert(!backwards);
    assert(backwards.error().code == dds::ErrorCode::invalid_argument);

    allocation_count.store(0, std::memory_order_relaxed);
    count_allocations.store(true, std::memory_order_relaxed);
    auto allocation_check = publisher->tick_at(start + 40ms, test_app::Message{7});
    count_allocations.store(false, std::memory_order_relaxed);
    assert(allocation_check);
    assert(allocation_count.load(std::memory_order_relaxed) == 0);

    auto conversion_failure = publisher->tick_at(start + 50ms, test_app::Message{-999});
    assert(!conversion_failure);
    assert(conversion_failure.error().code == dds::ErrorCode::conversion_failed);
    auto consumed_slot = publisher->tick_at(start + 51ms, test_app::Message{8});
    assert(consumed_slot && *consumed_slot == dds::TickOutcome::not_due);

    auto automatic_subscriber = domain.make_subscriber<test_app::Message>("wrapper/rt-auto");
    auto automatic_publisher = domain.make_realtime_publisher<test_app::Message>("wrapper/rt-auto", {.period = 10ms});
    assert(automatic_subscriber);
    assert(automatic_publisher);
    auto automatic_tick = automatic_publisher->tick(test_app::Message{9});
    assert(automatic_tick && *automatic_tick == dds::TickOutcome::published);

    auto provided_subscriber = domain.make_subscriber<test_app::Message>("wrapper/rt-provided");
    test_app::Message provided_value{10};
    int provider_calls = 0;
    auto provider = [&]() noexcept -> const test_app::Message& {
        ++provider_calls;
        return provided_value;
    };
    auto provided_publisher =
        domain.make_realtime_publisher<test_app::Message>("wrapper/rt-provided", {.period = 10ms}, provider);
    assert(provided_subscriber);
    assert(provided_publisher);

    const auto provided_start = dds::RealtimePublisher<test_app::Message>::clock::now();
    auto provided_first = provided_publisher->tick_at(provided_start);
    assert(provided_first && *provided_first == dds::TickOutcome::published);
    assert(provider_calls == 1);

    provided_value.value = 11;
    auto provided_early = provided_publisher->tick_at(provided_start + 5ms);
    assert(provided_early && *provided_early == dds::TickOutcome::not_due);
    assert(provider_calls == 1);

    allocation_count.store(0, std::memory_order_relaxed);
    count_allocations.store(true, std::memory_order_relaxed);
    auto provided_due = provided_publisher->tick_at(provided_start + 10ms);
    count_allocations.store(false, std::memory_order_relaxed);
    assert(provided_due && *provided_due == dds::TickOutcome::published);
    assert(provider_calls == 2);
    assert(allocation_count.load(std::memory_order_relaxed) == 0);
}

void test_realtime_subscriber(const dds::Domain& domain)
{
    auto dynamic = domain.make_realtime_subscriber<test_app::DynamicMessage>("wrapper/dynamic-rt-reader");
    assert(!dynamic);
    assert(dynamic.error().code == dds::ErrorCode::unsupported_wire_type);

    auto publisher = domain.make_publisher<test_app::Message>("wrapper/rt-reader");
    auto subscriber = domain.make_realtime_subscriber<test_app::Message>("wrapper/rt-reader");
    assert(publisher);
    assert(subscriber);
    std::this_thread::sleep_for(100ms);

    auto empty = subscriber->tick();
    assert(empty);
    assert(!empty->has_data());
    assert(empty->status == dds::TakeStatus::no_data);

    assert(publisher->publish({20}));
    assert(publisher->publish({21}));
    assert(eventually([&] {
        auto result = subscriber->tick();
        assert(result);
        return result->has_data() && result->value->value == 21;
    }));

    allocation_count.store(0, std::memory_order_relaxed);
    count_allocations.store(true, std::memory_order_relaxed);
    auto allocation_check = subscriber->tick();
    count_allocations.store(false, std::memory_order_relaxed);
    assert(allocation_check);
    assert(allocation_count.load(std::memory_order_relaxed) == 0);

    test_app::Message input{};
    int consumer_calls = 0;
    auto consumer = [&](const test_app::Message& value) noexcept {
        ++consumer_calls;
        input = value;
    };
    auto consumed_subscriber = domain.make_realtime_subscriber<test_app::Message>("wrapper/rt-consumer", consumer);
    auto consumed_publisher = domain.make_publisher<test_app::Message>("wrapper/rt-consumer");
    assert(consumed_subscriber);
    assert(consumed_publisher);
    std::this_thread::sleep_for(100ms);

    auto no_input = consumed_subscriber->tick();
    assert(no_input && !no_input->has_data());
    assert(consumer_calls == 0);

    assert(consumed_publisher->publish({42}));
    assert(eventually([&] {
        auto result = consumed_subscriber->tick();
        assert(result);
        return result->has_data();
    }));
    assert(consumer_calls == 1);
    assert(input.value == 42);

    assert(consumed_publisher->publish({43}));
    allocation_count.store(0, std::memory_order_relaxed);
    count_allocations.store(true, std::memory_order_relaxed);
    const bool consumed_without_allocation = eventually([&] {
        auto result = consumed_subscriber->tick();
        assert(result);
        return result->has_data();
    });
    count_allocations.store(false, std::memory_order_relaxed);
    assert(consumed_without_allocation);
    assert(consumer_calls == 2);
    assert(input.value == 43);
    assert(allocation_count.load(std::memory_order_relaxed) == 0);
}

void test_service(const dds::Domain& domain)
{
    auto server = domain.make_server<test_app::Service>("wrapper/add_one");
    auto client = domain.make_client<test_app::Service>("wrapper/add_one");
    auto second_client = domain.make_client<test_app::Service>("wrapper/add_one");
    assert(server);
    assert(client);
    assert(second_client);
    std::this_thread::sleep_for(100ms);

    std::jthread server_worker([&] {
        for (int handled = 0; handled < 2;)
        {
            test_app::Request request{};
            dds::RequestContext context{};
            auto taken = server->take_request(request, context);
            assert(taken);
            if (*taken)
            {
                assert(server->respond(context, test_app::Response{request.value + 1}));
                ++handled;
            }
            else
            {
                std::this_thread::sleep_for(1ms);
            }
        }
    });

    dds::Result<test_app::Response> first_response = std::unexpected(dds::Error{dds::ErrorCode::timeout});
    dds::Result<test_app::Response> second_response = std::unexpected(dds::Error{dds::ErrorCode::timeout});
    std::jthread first_call([&] { first_response = client->call(test_app::Request{9}, 3s); });
    std::jthread second_call([&] { second_response = second_client->call(test_app::Request{19}, 3s); });
    first_call.join();
    second_call.join();
    server_worker.join();
    assert(first_response && first_response->value == 10);
    assert(second_response && second_response->value == 20);

    auto timed_out = client->call(test_app::Request{11}, 10ms);
    assert(!timed_out);
    assert(timed_out.error().code == dds::ErrorCode::timeout);
}

} // namespace

int main()
{
    auto domain = core::network::dds::Domain::create();
    assert(domain);
    test_publish_subscribe(*domain);
    test_dynamic_and_realtime(*domain);
    test_realtime_subscriber(*domain);
    test_service(*domain);
}
