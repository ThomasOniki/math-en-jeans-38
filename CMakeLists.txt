cmake_minimum_required(VERSION 3.28)
project(mej-toplevel LANGUAGES CXX)

include(
  "${CMAKE_CURRENT_SOURCE_DIR}/third_party/cmake-helpers/cmake-helpers.cmake")

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/vulkan-renderer")

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/brute-force")
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/presentation")
