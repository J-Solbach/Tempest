idlc_generate(
  TARGET core_network_dds_test_types
  FILES test_types.idl
  WARNINGS no-implicit-extensibility
)

add_executable(core_network_dds_tests wrapper_tests.cpp)
target_link_libraries(
  core_network_dds_tests
  PRIVATE
    core::network::dds
    core_network_dds_test_types
)
target_compile_features(core_network_dds_tests PRIVATE cxx_std_23)

add_test(NAME core_network_dds_tests COMMAND core_network_dds_tests)
set_tests_properties(core_network_dds_tests PROPERTIES TIMEOUT 20)
