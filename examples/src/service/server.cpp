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

    auto server = domain->make_server<example::AddService>("examples/add");
    if (!server)
    {
        return example::report_error("create server", server.error());
    }

    std::cout << "waiting for 5 requests\n";
    for (int handled = 0; handled < 5;)
    {
        example::AddRequest request{};
        dds::RequestContext context{};
        auto taken = server->take_request(request, context);
        if (!taken)
        {
            return example::report_error("take request", taken.error());
        }
        if (!*taken)
        {
            std::this_thread::sleep_for(1ms);
            continue;
        }

        const example::AddResponse response{.sum = request.lhs + request.rhs};
        if (auto result = server->respond(context, response); !result)
        {
            return example::report_error("send response", result.error());
        }
        std::cout << request.lhs << " + " << request.rhs << " = " << response.sum << '\n';
        ++handled;
    }
}
