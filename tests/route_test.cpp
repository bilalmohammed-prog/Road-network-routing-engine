#include "routing/route.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <vector>

namespace routing {
namespace {

RoadNetwork bent_road() {
  const std::vector<Coordinate> nodes{{0, 0}, {0, 30'000}, {0, 40'000}};
  const std::vector<Coordinate> shapes{{10'000, 10'000}, {10'000, 20'000}};
  const std::vector<RoadSegment> segments{{0, 1, 1000, 50, 0, 2, false},
                                          {1, 0, 1000, 50, 0, 2, true},
                                          {1, 2, 1000, 50},
                                          {2, 1, 1000, 50}};
  return build_network(nodes, segments, shapes);
}

TEST(RouteShape, FollowsBendsInBothDirections) {
  const RoadNetwork network = bent_road();
  const std::vector<NodeId> there{0, 1, 2};
  const std::vector<NodeId> back{2, 1, 0};
  const std::vector<Coordinate> expected{
      {0, 0}, {10'000, 10'000}, {10'000, 20'000}, {0, 30'000}, {0, 40'000}};
  const RouteShape a = route_shape(network, there);
  const RouteShape b = route_shape(network, back);
  EXPECT_EQ(a.points, expected);
  EXPECT_EQ(b.points, std::vector<Coordinate>(expected.rbegin(), expected.rend()));
  EXPECT_NEAR(a.length_m, b.length_m, 1e-9);
  EXPECT_GT(a.length_m, distance_m({0, 0}, {0, 40'000}));
}

TEST(RouteShape, EmptyAndSingleNodePaths) {
  const RoadNetwork network = bent_road();
  EXPECT_TRUE(route_shape(network, {}).points.empty());
  const std::vector<NodeId> single{1};
  EXPECT_EQ(route_shape(network, single).points.size(), 1u);
  EXPECT_EQ(route_shape(network, single).length_m, 0);
}

TEST(RouteShape, RejectsDisconnectedPath) {
  const std::vector<NodeId> jump{0, 2};
  EXPECT_THROW((void)route_shape(bent_road(), jump), std::invalid_argument);
}

}  // namespace
}  // namespace routing
