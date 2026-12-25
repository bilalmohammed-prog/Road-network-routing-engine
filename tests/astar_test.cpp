#include "routing/astar.hpp"

#include <gtest/gtest.h>

#include <random>
#include <stdexcept>
#include <vector>

#include "graph_test_utils.hpp"
#include "routing/dijkstra.hpp"

namespace routing {
namespace {

using testing_utils::random_below;

/// Random strongly connected network. Many roads are perfectly straight and at
/// top speed, which leaves the lower bound no slack.
RoadNetwork random_network(std::mt19937& rng, std::uint32_t extent_e7, int base_lat_e7,
                           int base_lon_e7) {
  const NodeId n = 2 + random_below(rng, 40);
  std::vector<Coordinate> nodes(n);
  for (Coordinate& c : nodes) {
    c = {base_lat_e7 + static_cast<int>(random_below(rng, extent_e7)),
         base_lon_e7 + static_cast<int>(random_below(rng, extent_e7))};
  }
  std::vector<RoadSegment> segments;
  const auto add = [&](NodeId u, NodeId v) {
    const double detour = random_below(rng, 2) ? 1.0 : 1.0 + random_below(rng, 100) / 100.0;
    // At least 20 km/h, so that even the longest road fits in a 32-bit weight.
    const double speed = random_below(rng, 2) ? 100 : 20 + random_below(rng, 80);
    segments.push_back({u, v, distance_m(nodes[u], nodes[v]) * detour, speed});
  };
  for (NodeId u = 0; u < n; ++u) add(u, (u + 1) % n);
  for (NodeId i = 0; i < 2 * n; ++i) add(random_below(rng, n), random_below(rng, n));
  return build_network(nodes, segments, {});
}

struct Region {
  std::uint32_t extent_e7;
  int lat_e7;
  int lon_e7;
};
// A few metres, a city, a continent, and across the date line.
constexpr Region kRegions[] = {{1'000, 525'000'000, 134'000'000},
                               {2'000'000, 525'000'000, 134'000'000},
                               {400'000'000, 100'000'000, 0},
                               {100'000'000, -500'000'000, 1'750'000'000}};

// One test per region, so that they can run in parallel.
class AStarInRegion : public testing::TestWithParam<std::size_t> {};
INSTANTIATE_TEST_SUITE_P(Regions, AStarInRegion, testing::Range<std::size_t>(0, 4));

TEST_P(AStarInRegion, MatchesDijkstraAndBoundNeverExceedsTheDistance) {
  const Region region = kRegions[GetParam()];
  std::mt19937 rng(5 + static_cast<std::uint32_t>(GetParam()));
  for (int round = 0; round < 50; ++round) {
    const RoadNetwork network =
        random_network(rng, region.extent_e7, region.lat_e7, region.lon_e7);
    const StraightLineBound bound(network);
    Dijkstra dijkstra(network.graph);
    AStar astar(network.graph, bound);
    for (NodeId s = 0; s < network.graph.num_nodes(); ++s) {
      for (NodeId t = 0; t < network.graph.num_nodes(); ++t) {
        const Weight expected = dijkstra.query(s, t);
        ASSERT_LE(bound(s, t), expected);
        ASSERT_NO_FATAL_FAILURE(
            testing_utils::expect_correct(network.graph, astar, s, t, expected));
      }
    }
  }
}

TEST(AStar, BoundIsConsistentAlongEveryEdge) {
  std::mt19937 rng(6);
  for (int round = 0; round < 100; ++round) {
    const Region region = kRegions[round % 4];
    const RoadNetwork network =
        random_network(rng, region.extent_e7, region.lat_e7, region.lon_e7);
    const StraightLineBound bound(network);
    for (NodeId t = 0; t < network.graph.num_nodes(); ++t) {
      for (NodeId u = 0; u < network.graph.num_nodes(); ++u) {
        for (const EdgeId e : network.graph.out_edges(u)) {
          ASSERT_LE(bound(u, t), network.graph.weight(e) + bound(network.graph.target(e), t));
        }
      }
    }
  }
}

TEST(AStar, SettlesFewerNodesThanDijkstraOnAStraightRoad) {
  std::vector<Coordinate> nodes;
  std::vector<RoadSegment> segments;
  for (NodeId u = 0; u < 101; ++u) nodes.push_back({0, static_cast<int>(u) * 10'000});
  for (NodeId u = 0; u < 100; ++u) {
    const double length = distance_m(nodes[u], nodes[u + 1]);
    segments.push_back({u, u + 1, length, 50});
    segments.push_back({u + 1, u, length, 50});
  }
  const RoadNetwork network = build_network(nodes, segments, {});
  const StraightLineBound bound(network);
  Dijkstra dijkstra(network.graph);
  AStar astar(network.graph, bound);
  EXPECT_EQ(astar.query(50, 100), dijkstra.query(50, 100));
  EXPECT_LT(astar.settled_nodes(), 60u);
  EXPECT_GT(dijkstra.settled_nodes(), 95u);
}

TEST(AStar, UnreachableTargetAndUnknownNodes) {
  RoadNetwork network;
  const std::vector<Edge> edges{{0, 1, 1'000'000}};
  network.graph = Graph::from_edges(2, edges);
  network.coordinates = {{0, 0}, {0, 100}};
  network.max_speed_kmh = 50;
  const StraightLineBound bound(network);
  AStar astar(network.graph, bound);
  EXPECT_EQ(astar.query(1, 0), kInfinity);
  EXPECT_TRUE(astar.path().empty());
  EXPECT_THROW(astar.query(0, 2), std::out_of_range);
  EXPECT_THROW(astar.query(2, 0), std::out_of_range);
}

}  // namespace
}  // namespace routing
