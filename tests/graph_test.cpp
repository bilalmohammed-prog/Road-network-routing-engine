#include "routing/graph.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <random>
#include <stdexcept>
#include <tuple>
#include <vector>

namespace routing {
namespace {

std::vector<Edge> edges_of(const Graph& graph) {
  std::vector<Edge> edges;
  for (NodeId u = 0; u < graph.num_nodes(); ++u) {
    for (const EdgeId e : graph.out_edges(u)) {
      edges.push_back({u, graph.target(e), graph.weight(e)});
    }
  }
  return edges;
}

std::vector<Edge> sorted(std::vector<Edge> edges) {
  std::ranges::sort(edges, {}, [](const Edge& e) {
    return std::tuple(e.source, e.target, e.weight);
  });
  return edges;
}

TEST(Graph, DefaultAndEmptyGraphs) {
  EXPECT_EQ(Graph{}.num_nodes(), 0u);
  EXPECT_EQ(Graph{}.num_edges(), 0u);
  EXPECT_EQ(Graph::from_edges(0, {}), Graph{});
  EXPECT_EQ(Graph{}.reversed(), Graph{});
}

TEST(Graph, GroupsEdgesBySourceInInputOrder) {
  const std::vector<Edge> edges{{2, 0, 7}, {0, 2, 5}, {0, 1, 3}, {2, 1, 9}};
  const Graph graph = Graph::from_edges(4, edges);
  EXPECT_EQ(graph.num_nodes(), 4u);
  EXPECT_EQ(edges_of(graph),
            (std::vector<Edge>{{0, 2, 5}, {0, 1, 3}, {2, 0, 7}, {2, 1, 9}}));
  EXPECT_EQ(graph.out_degree(0), 2u);
  EXPECT_EQ(graph.out_degree(1), 0u);
  EXPECT_EQ(graph.out_degree(3), 0u);
}

TEST(Graph, KeepsParallelEdgesAndSelfLoops) {
  const std::vector<Edge> edges{{0, 1, 4}, {0, 1, 2}, {1, 1, 1}};
  EXPECT_EQ(edges_of(Graph::from_edges(2, edges)), edges);
}

TEST(Graph, RejectsEndpointsOutOfRange) {
  const std::vector<Edge> bad_target{{0, 2, 1}};
  const std::vector<Edge> bad_source{{2, 0, 1}};
  EXPECT_THROW((void)Graph::from_edges(2, bad_target), std::invalid_argument);
  EXPECT_THROW((void)Graph::from_edges(2, bad_source), std::invalid_argument);
}

TEST(Graph, FromCsrRejectsInconsistentArrays) {
  EXPECT_NO_THROW((void)Graph::from_csr({0, 1, 1}, {1}, {5}));
  EXPECT_THROW((void)Graph::from_csr({}, {}, {}), std::invalid_argument);
  EXPECT_THROW((void)Graph::from_csr({0, 2, 1}, {1}, {5}), std::invalid_argument);
  EXPECT_THROW((void)Graph::from_csr({0, 1, 2}, {1}, {5}), std::invalid_argument);
  EXPECT_THROW((void)Graph::from_csr({0, 1, 1}, {2}, {5}), std::invalid_argument);
  EXPECT_THROW((void)Graph::from_csr({0, 1, 1}, {1}, {}), std::invalid_argument);
}

TEST(Graph, RandomGraphsKeepAllEdgesAndReverseCorrectly) {
  std::mt19937 rng(1);
  for (int round = 0; round < 50; ++round) {
    const auto n = static_cast<NodeId>(1 + rng() % 40);
    std::vector<Edge> edges(rng() % 200);
    for (Edge& e : edges) {
      e = {static_cast<NodeId>(rng() % n), static_cast<NodeId>(rng() % n),
           static_cast<Weight>(rng() % 100)};
    }
    const Graph graph = Graph::from_edges(n, edges);
    EXPECT_EQ(sorted(edges_of(graph)), sorted(edges));

    std::vector<Edge> flipped;
    for (const Edge& e : edges) flipped.push_back({e.target, e.source, e.weight});
    EXPECT_EQ(sorted(edges_of(graph.reversed())), sorted(flipped));
  }
}

}  // namespace
}  // namespace routing
