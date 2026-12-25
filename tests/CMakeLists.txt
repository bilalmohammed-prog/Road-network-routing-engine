include(GoogleTest)

add_executable(routing_tests
  astar_test.cpp
  bidirectional_dijkstra_test.cpp
  car_profile_test.cpp
  ch_test.cpp
  dijkstra_test.cpp
  geo_test.cpp
  graph_test.cpp
  kd_tree_test.cpp
  network_io_test.cpp
  osm_loader_test.cpp
  road_network_test.cpp
  route_test.cpp
  statistics_test.cpp
  strongly_connected_test.cpp)
target_link_libraries(routing_tests PRIVATE routing_osm routing_options GTest::gtest_main)
target_include_directories(routing_tests PRIVATE ${PROJECT_SOURCE_DIR}/bench)
target_compile_definitions(routing_tests PRIVATE
  TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
# PRE_TEST because the default post-build discovery generates a shell command that
# breaks when the project path contains parentheses.
gtest_discover_tests(routing_tests DISCOVERY_MODE PRE_TEST)
