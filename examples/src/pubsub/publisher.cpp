#include "example/dds_mapping.hpp"
#include "example/support.hpp"

#include <chrono>
#include <iostream>
#include <string_view>
#include <thread>

int main(int argc, char** argv)
{
    using namespace std::chrono_literals;
    namespace dds = core::network::dds;

    auto domain = dds::Domain::create();
    if (!domain)
    {
        return example::report_error("create domain", domain.error());
    }

    const std::string_view topic = argc > 1 ? argv[1] : "examples/telemetry";
    auto publisher = domain->make_publisher<example::Telemetry>(topic);
    if (!publisher)
    {
        return example::report_error("create publisher", publisher.error());
    }

    std::this_thread::sleep_for(500ms);
    for (std::uint32_t index = 0; index < 20; ++index)
    {
        const example::Telemetry sample{
            .sample_index = index,
            .temperature_celsius = 20.0 + static_cast<double>(index) * 0.25,
        };

        if (auto result = publisher->publish(sample); !result)
        {
            return example::report_error("publish", result.error());
        }
        std::cout << "published sample " << sample.sample_index << ": " << sample.temperature_celsius << " C\n";
        std::this_thread::sleep_for(100ms);
    }
}
