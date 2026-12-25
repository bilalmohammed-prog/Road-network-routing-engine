#include "routing/road_network.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <vector>

namespace routing {
namespace {

TEST(TravelTime, RoundsUpAndIsNeverZero) {
  EXPECT_EQ(travel_time(100, 36), 10'000u);  // 36 km/h is 10 m/s
  EXPECT_EQ(travel_time(100.001, 36), 10'001u);
  EXPECT_EQ(travel_time(0, 50), 1u);
}

TEST(TravelTime, RejectsNonsense) {
  EXPECT_THROW((void)travel_time(-1, 50), std::invalid_argument);
  EXPECT_THROW((void)travel_time(1, 0), std::invalid_argument);
  EXPECT_THROW((void)travel_time(1e12, 5), std::invalid_argument);
}

TEST(BuildNetwork, EmptyInputGivesEmptyNetwork) {
  EXPECT_EQ(build_network({}, {}, {}), RoadNetwork{});
}

TEST(BuildNetwork, NoCycleMeansNothingToRouteOn) {
  const std::vector<Coordinate> nodes(2);
  const std::vector<RoadSegment> segments{{0, 1, 10, 36}};
  EXPECT_EQ(build_network(nodes, segments, {}), RoadNetwork{});
}

TEST(BuildNetwork, KeepsFastestParallelSegmentWithItsShape) {
  const std::vector<Coordinate> nodes(2);
  const std::vector<Coordinate> shapes{{1, 1}, {2, 2}, {3, 3}};
  const std::vector<RoadSegment> segments{
      {0, 1, 200, 36, 0, 1, false},
      {0, 1, 100, 36, 1, 3, false},
      {1, 0, 100, 36, 1, 3, true},
      {0, 0, 5, 36},  // self-loop
  };
  const RoadNetwork network = build_network(nodes, segments, shapes);
  ASSERT_EQ(network.graph.num_edges(), 2u);
  EXPECT_EQ(network.graph.weight(0), 10'000u);
  const auto there = network.shape(0);
  const auto back = network.shape(1);
  EXPECT_EQ(std::vector(there.begin(), there.end()),
            (std::vector<Coordinate>{{2, 2}, {3, 3}}));
  EXPECT_EQ(std::vector(back.begin(), back.end()),
            (std::vector<Coordinate>{{3, 3}, {2, 2}}));
}

TEST(BuildNetwork, KeepsOnlyTheLargestComponentAndItsSpeed) {
  // 0 <-> 1 is separate; 2 -> 3 -> 4 -> 2 is a cycle; 5 is a dead end off it.
  const std::vector<Coordinate> nodes{{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}, {5, 0}};
  const std::vector<RoadSegment> segments{
      {0, 1, 10, 130}, {1, 0, 10, 130}, {4, 2, 30, 36},
      {3, 4, 20, 36},  {2, 3, 10, 36},  {4, 5, 10, 36},
  };
  const RoadNetwork network = build_network(nodes, segments, {});
  EXPECT_EQ(network.coordinates, (std::vector<Coordinate>{{2, 0}, {3, 0}, {4, 0}}));
  const std::vector<Edge> expected{{0, 1, 1000}, {1, 2, 2000}, {2, 0, 3000}};
  EXPECT_EQ(network.graph, Graph::from_edges(3, expected));
  EXPECT_EQ(network.shape_offsets, (std::vector<std::uint32_t>{0, 0, 0, 0}));
  EXPECT_EQ(network.max_speed_kmh, 36);
}

TEST(BuildNetwork, RejectsShapeOutOfRange) {
  const std::vector<Coordinate> nodes(2);
  const std::vector<RoadSegment> segments{{0, 1, 10, 36, 0, 1, false}};
  EXPECT_THROW((void)build_network(nodes, segments, {}), std::invalid_argument);
}

}  // namespace
}  // namespace routing
