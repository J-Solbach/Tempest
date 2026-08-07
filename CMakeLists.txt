cmake_minimum_required(VERSION 3.24)

project(
  core_network_dds
  VERSION 0.1.0
  DESCRIPTION "C++23 application-type wrapper for Cyclone DDS"
  LANGUAGES C CXX
)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CTest)

option(
  CORE_NETWORK_DDS_BUILD_EXAMPLES
  "Build the core_network_dds examples"
  ${PROJECT_IS_TOP_LEVEL}
)

find_package(CycloneDDS REQUIRED)

add_library(core_network_dds INTERFACE)
add_library(core::network::dds ALIAS core_network_dds)

set_target_properties(core_network_dds PROPERTIES EXPORT_NAME dds)

target_include_directories(
  core_network_dds
  INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(core_network_dds
  INTERFACE
    CycloneDDS::ddsc
)

target_compile_features(core_network_dds INTERFACE cxx_std_23)

install(
  TARGETS core_network_dds
  EXPORT core_network_ddsTargets
)
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(
  EXPORT core_network_ddsTargets
  FILE core_network_ddsTargets.cmake
  NAMESPACE core::network::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/core_network_dds
)

configure_package_config_file(
  cmake/core_network_ddsConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/core_network_ddsConfig.cmake
  INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/core_network_dds
)
write_basic_package_version_file(
  ${CMAKE_CURRENT_BINARY_DIR}/core_network_ddsConfigVersion.cmake
  VERSION ${PROJECT_VERSION}
  COMPATIBILITY SameMajorVersion
)
install(
  FILES
    ${CMAKE_CURRENT_BINARY_DIR}/core_network_ddsConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/core_network_ddsConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/core_network_dds
)

if(BUILD_TESTING)
  add_subdirectory(tests)
endif()

if(CORE_NETWORK_DDS_BUILD_EXAMPLES)
  add_subdirectory(examples)
endif()
