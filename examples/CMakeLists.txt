idlc_generate(
    TARGET core_network_dds_example_types
    FILES idl/example_types.idl
    WARNINGS no-implicit-extensibility
)

add_library(core_network_dds_example_support INTERFACE)
target_include_directories(
    core_network_dds_example_support
    INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)
target_link_libraries(
    core_network_dds_example_support
    INTERFACE
        core::network::dds
        core_network_dds_example_types
)

function(add_dds_example target source)
    add_executable(${target} ${source})
    target_link_libraries(${target} PRIVATE core_network_dds_example_support)
    target_compile_features(${target} PRIVATE cxx_std_23)
endfunction()

add_dds_example(dds_publisher src/pubsub/publisher.cpp)
add_dds_example(dds_subscriber src/pubsub/subscriber.cpp)
add_dds_example(dds_realtime_publisher src/realtime/publisher.cpp)
add_dds_example(dds_realtime_pipeline src/realtime/pipeline.cpp)
add_dds_example(dds_add_server src/service/server.cpp)
add_dds_example(dds_add_client src/service/client.cpp)
