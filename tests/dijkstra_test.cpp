#include "routing/dijkstra.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <random>
#include <stdexcept>
#include <vector>

#include "graph_test_utils.hpp"

namespace routing {
namespace {

using testing_utils::path_length;
using testing_utils::random_graph;

/// Bellman-Ford: slow, but shares no idea or code with Dijkstra.
std::vector<Weight> bellman_ford(const Graph& graph, NodeId source) {
  std::vector<Weight> distance(graph.num_nodes(), kInfinity);
  distance[source] = 0;
  for (bool changed = true; changed;) {
    changed = false;
    for (NodeId u = 0; u < graph.num_nodes(); ++u) {
      if (distance[u] == kInfinity) continue;
      for (const EdgeId e : graph.out_edges(u)) {
        const Weight candidate = distance[u] + graph.weight(e);
        if (candidate < distance[graph.target(e)]) {
          distance[graph.target(e)] = candidate;
          changed = true;
        }
      }
    }
  }
  return distance;
}

TEST(Dijkstra, PrefersTheCheaperDetour) {
  const std::vector<Edge> edges{{0, 3, 10}, {0, 1, 2}, {1, 2, 3}, {2, 3, 4}};
  const Graph graph = Graph::from_edges(4, edges);
  Dijkstra dijkstra(graph);
  EXPECT_EQ(dijkstra.query(0, 3), 9u);
  EXPECT_EQ(dijkstra.path(), (std::vector<NodeId>{0, 1, 2, 3}));
}

TEST(Dijkstra, SourceEqualsTarget) {
  const std::vector<Edge> edges{{0, 0, 5}};
  const Graph graph = Graph::from_edges(1, edges);
  Dijkstra dijkstra(graph);
  EXPECT_EQ(dijkstra.query(0, 0), 0u);
  EXPECT_EQ(dijkstra.path(), std::vector<NodeId>{0});
  EXPECT_EQ(dijkstra.settled_nodes(), 1u);
}

TEST(Dijkstra, EdgesAreDirected) {
  const std::vector<Edge> edges{{0, 1, 5}};
  const Graph graph = Graph::from_edges(2, edges);
  Dijkstra dijkstra(graph);
  EXPECT_EQ(dijkstra.query(0, 1), 5u);
  EXPECT_EQ(dijkstra.query(1, 0), kInfinity);
  EXPECT_TRUE(dijkstra.path().empty());
}

TEST(Dijkstra, StopsOnceTheTargetIsSettled) {
  std::vector<Edge> edges;
  for (NodeId u = 0; u < 99; ++u) edges.push_back({u, u + 1, 1});
  const Graph graph = Graph::from_edges(100, edges);
  Dijkstra dijkstra(graph);
  EXPECT_EQ(dijkstra.query(0, 5), 5u);
  EXPECT_EQ(dijkstra.settled_nodes(), 6u);
}

TEST(Dijkstra, HugeWeightsDoNotWrapAround) {
  const std::vector<Edge> edges{{0, 1, kInfinity - 1}, {1, 2, kInfinity - 1}, {1, 3, 1}};
  const Graph graph = Graph::from_edges(4, edges);
  Dijkstra dijkstra(graph);
  EXPECT_EQ(dijkstra.query(0, 1), kInfinity - 1);
  EXPECT_EQ(dijkstra.query(0, 2), kInfinity);
  EXPECT_EQ(dijkstra.query(0, 3), kInfinity);
}

TEST(Dijkstra, RejectsUnknownNodes) {
  const Graph graph = Graph::from_edges(2, {});
  Dijkstra dijkstra(graph);
  EXPECT_THROW(dijkstra.query(0, 2), std::out_of_range);
  EXPECT_THROW(dijkstra.query(2, 0), std::out_of_range);
  EXPECT_THROW((void)dijkstra.all_distances(kInvalidNode), std::out_of_range);
}

// Runs every pair on one object, so it also checks that no state leaks from
// one query into the next.
TEST(Dijkstra, MatchesBellmanFordOnRandomGraphs) {
  std::mt19937 rng(3);
  for (int round = 0; round < 200; ++round) {
    const Graph graph = random_graph(rng, 25, round % 2 ? 1000 : 3);
    Dijkstra dijkstra(graph);
    for (NodeId s = 0; s < graph.num_nodes(); ++s) {
      const std::vector<Weight> expected = bellman_ford(graph, s);
      for (NodeId t = 0; t < graph.num_nodes(); ++t) {
        ASSERT_EQ(dijkstra.query(s, t), expected[t]);
        const std::vector<NodeId> path = dijkstra.path();
        if (expected[t] == kInfinity) {
          ASSERT_TRUE(path.empty());
          continue;
        }
        ASSERT_FALSE(path.empty());
        ASSERT_EQ(path.front(), s);
        ASSERT_EQ(path.back(), t);
        ASSERT_EQ(path_length(graph, path), expected[t]);
      }
      ASSERT_TRUE(std::ranges::equal(dijkstra.all_distances(s), expected));
      ASSERT_TRUE(dijkstra.path().empty());
    }
  }
}

}  // namespace
}  // namespace routing
