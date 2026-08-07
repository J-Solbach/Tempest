#include "example/dds_mapping.hpp"
#include "example/support.hpp"

#include <chrono>
#include <iostream>
#include <thread>

int main()
{
    using namespace std::chrono_literals;
    namespace dds = core::network::dds;

    auto domain = dds::Domain::create();
    if (!domain)
    {
        return example::report_error("create domain", domain.error());
    }

    example::Telemetry input{};
    auto input_subscriber = domain->make_realtime_subscriber<example::Telemetry>(
        "examples/setpoint", [&](const example::Telemetry& value) noexcept { input = value; });
    if (!input_subscriber)
    {
        return example::report_error("create real-time subscriber", input_subscriber.error());
    }

    example::Telemetry output{};
    auto output_publisher = domain->make_realtime_publisher<example::Telemetry>(
        "examples/control_output", {.period = 100ms}, [&]() noexcept -> const example::Telemetry& { return output; });
    if (!output_publisher)
    {
        return example::report_error("create real-time publisher", output_publisher.error());
    }

    constexpr auto cycle_period = 10ms;
    auto next_cycle = std::chrono::steady_clock::now();
    for (std::uint32_t cycle = 0; cycle < 1'000; ++cycle)
    {
        auto input_result = input_subscriber->tick();
        if (!input_result)
        {
            return example::report_error("input tick", input_result.error());
        }

        output.sample_index = cycle;
        output.temperature_celsius = input.temperature_celsius + 1.0;

        auto output_result = output_publisher->tick();
        if (!output_result)
        {
            return example::report_error("output tick", output_result.error());
        }
        if (*output_result == dds::TickOutcome::published)
        {
            std::cout << "cycle " << cycle << ": input " << input.temperature_celsius << " C, output "
                      << output.temperature_celsius << " C\n";
        }

        next_cycle += cycle_period;
        std::this_thread::sleep_until(next_cycle);
    }
}
