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

    auto client = domain->make_client<example::AddService>("examples/add");
    if (!client)
    {
        return example::report_error("create client", client.error());
    }

    std::this_thread::sleep_for(500ms);
    for (std::int32_t value = 1; value <= 5; ++value)
    {
        const example::AddRequest request{.lhs = value, .rhs = value * 10};
        auto response = client->call(request, 2s);
        if (!response)
        {
            return example::report_error("call service", response.error());
        }
        std::cout << request.lhs << " + " << request.rhs << " = " << response->sum << '\n';
    }
}
