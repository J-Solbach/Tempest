cmake_minimum_required(VERSION 3.24)

project(Tempest_package_consumer LANGUAGES CXX)

find_package(Tempest REQUIRED)

add_executable(Tempest_package_consumer main.cpp)
target_link_libraries(
  Tempest_package_consumer
  PRIVATE Tempest
)
