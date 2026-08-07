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

    const std::string_view topic = argc > 1 ? argv[1] : "examples/telemetry";
    auto domain = dds::Domain::create();
    if (!domain)
    {
        return example::report_error("create domain", domain.error());
    }

    auto subscriber = domain->make_subscriber<example::Telemetry>(topic);
    if (!subscriber)
    {
        return example::report_error("create subscriber", subscriber.error());
    }

    std::cout << "waiting for 10 samples on " << topic << "\n";
    const auto deadline = std::chrono::steady_clock::now() + 30s;
    for (int received = 0; received < 10;)
    {
        example::Telemetry sample{};
        auto result = subscriber->take(sample);
        if (!result)
        {
            return example::report_error("take", result.error());
        }
        if (result->has_data())
        {
            std::cout << "received sample " << sample.sample_index << ": " << sample.temperature_celsius << " C\n";
            ++received;
        }
        else
        {
            if (std::chrono::steady_clock::now() >= deadline)
            {
                std::cerr << "timed out waiting for samples\n";
                return 1;
            }
            std::this_thread::sleep_for(1ms);
        }
    }
}
