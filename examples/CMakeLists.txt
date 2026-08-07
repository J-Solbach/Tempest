idlc_generate(
  TARGET core_network_dds_example_types
  FILES example_types.idl
  WARNINGS no-implicit-extensibility
)

function(add_dds_example target source)
  add_executable(${target} ${source})
  target_link_libraries(
    ${target}
    PRIVATE
      core::network::dds
      core_network_dds_example_types
  )
  target_compile_features(${target} PRIVATE cxx_std_23)
endfunction()

add_dds_example(dds_publisher publisher.cpp)
add_dds_example(dds_subscriber subscriber.cpp)
add_dds_example(dds_realtime_publisher realtime_publisher.cpp)
add_dds_example(dds_realtime_pipeline realtime_pipeline.cpp)
add_dds_example(dds_add_server add_server.cpp)
add_dds_example(dds_add_client add_client.cpp)
