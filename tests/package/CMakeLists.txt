cmake_minimum_required(VERSION 3.24)

project(core_network_dds_package_consumer LANGUAGES CXX)

find_package(core_network_dds REQUIRED)

add_executable(core_network_dds_package_consumer main.cpp)
target_link_libraries(
  core_network_dds_package_consumer
  PRIVATE core::network::dds
)
