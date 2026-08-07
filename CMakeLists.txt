cmake_minimum_required(VERSION 3.24)

project(
  Tempest
  VERSION 0.1.0
  DESCRIPTION "C++23 application-type wrapper for Cyclone DDS"
  LANGUAGES C CXX
)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CTest)

option(
  Tempest_BUILD_EXAMPLES
  "Build the Tempest examples"
  ${PROJECT_IS_TOP_LEVEL}
)

find_package(CycloneDDS REQUIRED)

add_library(Tempest INTERFACE)

target_include_directories(
  Tempest
  INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(Tempest
  INTERFACE
    CycloneDDS::ddsc
)

target_compile_features(Tempest INTERFACE cxx_std_23)

install(
  TARGETS Tempest
  EXPORT TempestTargets
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(
  EXPORT TempestTargets
  FILE TempestTargets.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Tempest
)

configure_package_config_file(
  cmake/TempestConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/TempestConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Tempest
)
write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/TempestConfigVersion.cmake
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion
)
install(
  FILES
    ${CMAKE_CURRENT_BINARY_DIR}/TempestConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/TempestConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Tempest
)

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()

if(Tempest_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()
