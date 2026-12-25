#include "routing/strongly_connected.hpp"

#include <gtest/gtest.h>

#include <numeric>
#include <random>
#include <vector>

namespace routing {
namespace {

std::vector<bool> reachable_from(const Graph& graph, NodeId start) {
  std::vector<bool> seen(graph.num_nodes());
  std::vector<NodeId> stack{start};
  seen[start] = true;
  while (!stack.empty()) {
    const NodeId u = stack.back();
    stack.pop_back();
    for (const EdgeId e : graph.out_edges(u)) {
      if (!seen[graph.target(e)]) {
        seen[graph.target(e)] = true;
        stack.push_back(graph.target(e));
      }
    }
  }
  return seen;
}

TEST(StronglyConnected, EmptyGraph) {
  EXPECT_TRUE(strongly_connected_components(Graph{}).sizes.empty());
}

TEST(StronglyConnected, MatchesMutualReachabilityOnRandomGraphs) {
  std::mt19937 rng(2);
  for (int round = 0; round < 200; ++round) {
    const auto n = static_cast<NodeId>(1 + rng() % 25);
    std::vector<Edge> edges(rng() % (3 * n));
    for (Edge& e : edges) {
      e = {static_cast<NodeId>(rng() % n), static_cast<NodeId>(rng() % n),
           1};
    }
    const Graph graph = Graph::from_edges(n, edges);
    const auto result = strongly_connected_components(graph);

    std::vector<std::vector<bool>> reach;
    for (NodeId u = 0; u < n; ++u) reach.push_back(reachable_from(graph, u));
    std::vector<std::size_t> sizes(result.sizes.size());
    for (NodeId u = 0; u < n; ++u) {
      ++sizes.at(result.component[u]);
      for (NodeId v = 0; v < n; ++v) {
        EXPECT_EQ(result.component[u] == result.component[v],
                  reach[u][v] && reach[v][u]);
      }
    }
    EXPECT_EQ(sizes, result.sizes);
  }
}

TEST(StronglyConnected, LongPathDoesNotOverflowTheStack) {
  constexpr NodeId kNodes = 1'000'000;
  std::vector<Edge> edges;
  for (NodeId u = 0; u + 1 < kNodes; ++u) edges.push_back({u, u + 1, 1});
  EXPECT_EQ(strongly_connected_components(Graph::from_edges(kNodes, edges)).sizes.size(),
            kNodes);
  edges.push_back({kNodes - 1, 0, 1});
  EXPECT_EQ(strongly_connected_components(Graph::from_edges(kNodes, edges)).sizes,
            std::vector<std::size_t>{kNodes});
}

}  // namespace
}  // namespace routing
