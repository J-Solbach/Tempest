# Examples

The examples are organized by responsibility:

```text
examples/
|-- idl/example_types.idl
|-- include/example/
|   |-- types.hpp
|   |-- dds_mapping.hpp
|   `-- support.hpp
`-- src/
    |-- pubsub/
    |-- realtime/
    `-- service/
```

`types.hpp` contains application-owned C++ types and has no DDS dependency.
`dds_mapping.hpp` provides the ADL adapters and conversions to the C structs
generated from `idl/example_types.idl`. Each directory under `src/` contains
the executable entry points for one wrapper feature.

## Build

```sh
cmake -S . -B build \
  -DCORE_NETWORK_DDS_BUILD_EXAMPLES=ON
cmake --build build
```

If Cyclone DDS is installed in a non-standard prefix, add
`-DCMAKE_PREFIX_PATH=/path/to/cyclonedds` to the configure command.

## Publisher and subscriber

Start the subscriber first:

```sh
./build/examples/dds_subscriber
```

Then start the publisher in another terminal:

```sh
./build/examples/dds_publisher
```

They communicate on `examples/telemetry`. The publisher sends 20 samples and
the subscriber exits after receiving 10.

## Periodic publisher

Listen on the periodic publisher's topic:

```sh
./build/examples/dds_subscriber examples/telemetry_rt
```

Then run:

```sh
./build/examples/dds_realtime_publisher
```

The publisher owns a `noexcept` provider returning the current application
state. The application loop calls `tick()` every 10 ms, but the provider is
invoked only when a publication is due. DDS publication is rate-limited to one
sample every 100 ms without a scheduler thread or `std::function`. Advanced
loops that already own their cycle timestamp can call `tick_at(time_point)`.

## Realtime control pipeline

Start listeners for the pipeline output and a publisher for its input:

```sh
./build/examples/dds_subscriber examples/control_output
./build/examples/dds_publisher examples/setpoint
```

Then run the control loop:

```sh
./build/examples/dds_realtime_pipeline
```

At the start of each 10 ms cycle, the realtime subscriber invokes its bound
consumer when a newer setpoint is available. The loop computes its output and
then ticks the realtime publisher. The input reader keeps only the latest
sample, while the output publisher emits at most once every 100 ms.

## Client and server

Start the polled server first:

```sh
./build/examples/dds_add_server
```

Then run the blocking client:

```sh
./build/examples/dds_add_client
```

The client sends five requests to `examples/add`. `example::AddService` is used
only to infer its `request` and `response` member types; it is never published.
Correlation metadata is stored only in the generated request/response structs,
and the application types do not contain DDS-specific fields.
