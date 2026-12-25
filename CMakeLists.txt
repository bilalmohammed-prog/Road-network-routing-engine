cmake_minimum_required(VERSION 3.25)
project(road_routing LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(ROUTING_SANITIZE "Build with AddressSanitizer and UBSan" OFF)
option(ROUTING_WERROR "Treat warnings as errors" OFF)

include(cmake/CompilerOptions.cmake)
include(cmake/Dependencies.cmake)

add_library(routing
  src/astar.cpp
  src/bidirectional_dijkstra.cpp
  src/car_profile.cpp
  src/ch/contraction.cpp
  src/ch/hierarchy.cpp
  src/ch/hierarchy_io.cpp
  src/ch/query.cpp
  src/dijkstra.cpp
  src/geo.cpp
  src/graph.cpp
  src/kd_tree.cpp
  src/network_io.cpp
  src/osm_loader.cpp
  src/road_network.cpp
  src/route.cpp
  src/strongly_connected.cpp)
target_include_directories(routing PUBLIC include PRIVATE src)
target_link_libraries(routing PRIVATE routing_options osmium_headers)

add_executable(build_graph apps/build_graph.cpp)
target_link_libraries(build_graph PRIVATE routing routing_options)

add_executable(build_hierarchy apps/build_hierarchy.cpp)
target_link_libraries(build_hierarchy PRIVATE routing routing_options)

add_executable(bench_queries bench/bench_queries.cpp)
target_link_libraries(bench_queries PRIVATE routing routing_options)

add_executable(bench_nearest bench/bench_nearest.cpp)
target_link_libraries(bench_nearest PRIVATE routing routing_options)

add_executable(demo_server apps/demo_server.cpp)
target_link_libraries(demo_server PRIVATE routing routing_options httplib_headers)
target_compile_definitions(demo_server PRIVATE WEB_DIR="${CMAKE_CURRENT_SOURCE_DIR}/web")

include(CTest)
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
