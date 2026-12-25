include(GoogleTest)

add_executable(routing_tests
  car_profile_test.cpp
  geo_test.cpp
  graph_test.cpp
  network_io_test.cpp
  osm_loader_test.cpp
  road_network_test.cpp
  strongly_connected_test.cpp)
target_link_libraries(routing_tests PRIVATE routing routing_options GTest::gtest_main)
target_compile_definitions(routing_tests PRIVATE
  TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
# PRE_TEST because the default post-build discovery generates a shell command that
# breaks when the project path contains parentheses.
gtest_discover_tests(routing_tests DISCOVERY_MODE PRE_TEST)
