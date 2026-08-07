# Examples

These examples use application-owned C++ types from `example_types.hpp`. ADL
adapters transparently map them to the C structs generated from
`example_types.idl`.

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

The application loop calls `tick(value)` every 10 ms. `RealtimePublisher` reads
the monotonic clock internally and rate-limits DDS publication to one sample
every 100 ms without owning a scheduler thread. Advanced loops that already own
their cycle timestamp can call `tick_at(time_point, value)` instead.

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
