#include "routing/bidirectional_dijkstra.hpp"

#include <gtest/gtest.h>

#include <random>
#include <stdexcept>
#include <vector>

#include "graph_test_utils.hpp"
#include "routing/dijkstra.hpp"

namespace routing {
namespace {

TEST(BidirectionalDijkstra, FirstMeetingIsNotAlwaysTheShortestPath) {
  // The searches first meet at node 1 (6 + 6), but 0-2-3-4 costs only 11.
  const std::vector<Edge> edges{{0, 1, 6}, {1, 4, 6}, {0, 2, 4}, {2, 3, 3}, {3, 4, 4}};
  const Graph graph = Graph::from_edges(5, edges);
  const Graph backward = graph.reversed();
  BidirectionalDijkstra search(graph, backward);
  EXPECT_EQ(search.query(0, 4), 11u);
  EXPECT_EQ(search.path(), (std::vector<NodeId>{0, 2, 3, 4}));
}

TEST(BidirectionalDijkstra, SourceEqualsTarget) {
  const Graph graph = Graph::from_edges(1, {});
  const Graph backward = graph.reversed();
  BidirectionalDijkstra search(graph, backward);
  EXPECT_EQ(search.query(0, 0), 0u);
  EXPECT_EQ(search.path(), std::vector<NodeId>{0});
}

TEST(BidirectionalDijkstra, HugeWeightsDoNotWrapAround) {
  const std::vector<Edge> edges{{0, 1, kInfinity - 1}, {1, 2, kInfinity - 1}};
  const Graph graph = Graph::from_edges(3, edges);
  const Graph backward = graph.reversed();
  BidirectionalDijkstra search(graph, backward);
  EXPECT_EQ(search.query(0, 1), kInfinity - 1);
  EXPECT_EQ(search.query(0, 2), kInfinity);
  EXPECT_TRUE(search.path().empty());
}

TEST(BidirectionalDijkstra, RejectsBadArguments) {
  const Graph graph = Graph::from_edges(2, {});
  const Graph other = Graph::from_edges(3, {});
  EXPECT_THROW(BidirectionalDijkstra(graph, other), std::invalid_argument);
  BidirectionalDijkstra search(graph, graph);
  EXPECT_THROW(search.query(0, 2), std::out_of_range);
  EXPECT_THROW(search.query(2, 0), std::out_of_range);
}

TEST(BidirectionalDijkstra, MatchesDijkstraOnRandomGraphs) {
  std::mt19937 rng(4);
  for (int round = 0; round < 300; ++round) {
    const Graph graph = testing_utils::random_graph(rng, 30, round % 2 ? 1000 : 3);
    const Graph backward = graph.reversed();
    Dijkstra dijkstra(graph);
    BidirectionalDijkstra search(graph, backward);
    for (NodeId s = 0; s < graph.num_nodes(); ++s) {
      for (NodeId t = 0; t < graph.num_nodes(); ++t) {
        ASSERT_NO_FATAL_FAILURE(testing_utils::expect_correct(
            graph, search, s, t, dijkstra.query(s, t)));
      }
    }
  }
}

}  // namespace
}  // namespace routing
