# core_network_dds

`core_network_dds` is a header-only C++23 wrapper around the Cyclone DDS C API.
It keeps application models independent from generated IDL structs and provides
RAII publishers, subscribers, blocking clients, polled servers, and externally
clocked realtime endpoints.

## Type mapping

Generate C types with Cyclone DDS `idlc`, then declare an ADL adapter and the
directional conversions next to the application type:

```cpp
namespace application {

struct Pose
{
    std::int32_t x;
    std::int32_t y;
};

auto dds_adapter(core::network::dds::type_tag<Pose>)
    -> core::network::dds::static_type_adapter<PoseMsg, &PoseMsg_desc>;

core::network::dds::Result<void> to_dds(
    const Pose& source, PoseMsg& destination) noexcept;

core::network::dds::Result<void> from_dds(
    const PoseMsg& source, Pose& destination) noexcept;

}  // namespace application
```

The adapter is used only through `decltype`, so it needs a declaration but no
definition. Conversion functions return a fixed-size error and may not throw.

## Endpoints

```cpp
namespace dds = core::network::dds;

auto domain = dds::Domain::create().value();
auto publisher = domain.make_publisher<application::Pose>("robot/pose").value();
auto subscriber = domain.make_subscriber<application::Pose>("robot/pose").value();

publisher.publish({.x = 10, .y = 20});

application::Pose pose{};
auto sample = subscriber.take(pose);
if (sample && sample->has_data())
{
    // Use pose.
}
```

Ordinary endpoints default to reliable, keep-last depth 1, volatile durability,
and 100 ms maximum blocking. `EndpointQos` can override these policies.

## Periodic publication

The caller supplies the monotonic tick; the wrapper never creates a timing
thread:

```cpp
auto periodic = domain.make_realtime_publisher<application::Pose>(
    "robot/pose",
    {.period = std::chrono::milliseconds{10}},
    [&]() noexcept -> const application::Pose& { return current_pose; }).value();

periodic.tick();
```

The provider is stored by value and invoked only when a publication is due.
It must be `noexcept` and return `T`, `T&`, or `const T&`. No `std::function` or
runtime allocation is used. `tick()` reads `std::chrono::steady_clock`
internally; use `tick_at(time_point)` when the caller owns the cycle timestamp
or for deterministic tests. Publishers without a bound provider retain the
`tick(value)` and `tick_at(time_point, value)` forms.

The first tick publishes immediately. Missed periods produce one publication,
not a catch-up burst. The factory rejects pointer-backed generated types and
sets reliable maximum blocking time to zero. After construction the wrapper
does not allocate or lock in `tick`; the provider and converter must uphold the
same rule. Cyclone DDS internals and operating-system scheduling are outside
this contract.

## Realtime subscription

A realtime subscriber keeps only the newest DDS sample. `tick()` can return it
directly:

```cpp
auto input = domain.make_realtime_subscriber<application::Pose>("robot/input").value();

auto sample = input.tick();
if (sample && sample->value)
{
    current_input = *sample->value;
}
```

Alternatively, bind a `noexcept` consumer to update application-owned state:

```cpp
auto input = domain.make_realtime_subscriber<application::Pose>(
    "robot/input",
    [&](const application::Pose& value) noexcept { current_input = value; }).value();

input.tick();
```

The consumer runs only for valid data. The tick result still exposes
`no_data`, `disposed`, and `no_writers` states plus DDS sample metadata. The
factory enforces keep-last depth 1, zero maximum blocking time, nothrow
application value construction, and a fixed-size generated DDS type. The
wrapper itself does not allocate or lock during `tick`; the consumer and ADL
converter must follow the same rule.

A control loop can therefore tick all realtime subscribers before computing
the cycle, then tick its realtime publishers after producing the outputs.

## Services

Services use `<name>/request` and `<name>/response`. Generated request and
response types must contain a 16-byte client identifier marked as an IDL key and
a 64-bit sequence. Provide ADL `set_correlation_id` and `get_correlation_id`
functions for both generated types. A service definition is used only to infer
the application request and response types:

```cpp
struct AddService {
    AddRequest request;
    AddResponse response;
};

auto client = domain.make_client<AddService>("calculator/add").value();
auto response = client.call(AddRequest{.lhs = 10, .rhs = 20}, 1s);
```

`AddService` is never published. A client supports one active call; create
multiple clients for concurrent calls.

## CMake

```cmake
find_package(core_network_dds REQUIRED)
target_link_libraries(my_target PRIVATE core::network::dds)
```

The same target is available when this project is included with
`add_subdirectory`.

## Runnable examples

Six generated-IDL examples are available under [`examples/`](examples/):

- ordinary publisher and subscriber;
- externally clocked periodic publisher;
- realtime input/output control pipeline;
- correlated blocking client and polled server.

They are built by default for a top-level build, or explicitly with
`-DCORE_NETWORK_DDS_BUILD_EXAMPLES=ON`. See
[`examples/README.md`](examples/README.md) for build and two-terminal run
commands.
