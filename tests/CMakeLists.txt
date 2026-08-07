idlc_generate(
  TARGET Tempest_test_types
  FILES test_types.idl
  WARNINGS no-implicit-extensibility
)

add_executable(Tempest_tests wrapper_tests.cpp)
target_link_libraries(
  Tempest_tests
  PRIVATE
    Tempest
    Tempest_test_types
)
target_compile_features(Tempest_tests PRIVATE cxx_std_23)

add_test(NAME Tempest_tests COMMAND Tempest_tests)
set_tests_properties(Tempest_tests PROPERTIES TIMEOUT 20)
