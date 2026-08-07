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

    example::Telemetry current_state{};
    auto publisher = domain->make_realtime_publisher<example::Telemetry>(
        "examples/telemetry_rt", {.period = 100ms},
        [&]() noexcept -> const example::Telemetry& { return current_state; });
    if (!publisher)
    {
        return example::report_error("create real-time publisher", publisher.error());
    }

    constexpr auto cycle_period = 10ms;
    auto next_cycle = std::chrono::steady_clock::now();
    for (std::uint32_t cycle = 0; cycle < 200; ++cycle)
    {
        current_state.sample_index = cycle;
        current_state.temperature_celsius = 25.0 + static_cast<double>(cycle) * 0.01;

        auto result = publisher->tick();
        if (!result)
        {
            return example::report_error("periodic tick", result.error());
        }
        if (*result == dds::TickOutcome::published)
        {
            std::cout << "published on cycle " << cycle << '\n';
        }

        next_cycle += cycle_period;
        std::this_thread::sleep_until(next_cycle);
    }
}
