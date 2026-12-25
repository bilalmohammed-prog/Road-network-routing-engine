#pragma once

#include <gtest/gtest.h>

#include <cstdint>
#include <random>
#include <vector>

#include "routing/graph.hpp"

namespace routing::testing_utils {

/// Uniform value in [0, bound). Unlike std::uniform_int_distribution it gives
/// the same sequence with every standard library.
inline std::uint32_t random_below(std::mt19937& rng, std::uint32_t bound) {
  return static_cast<std::uint32_t>(rng() % bound);
}

/// Random graph that may contain self-loops, parallel edges, zero weights and
/// unreachable nodes.
inline Graph random_graph(std::mt19937& rng, NodeId max_nodes, Weight max_weight) {
  const NodeId n = 1 + random_below(rng, max_nodes);
  std::vector<Edge> edges(random_below(rng, 4 * n));
  for (Edge& e : edges) {
    e = {random_below(rng, n), random_below(rng, n), random_below(rng, max_weight + 1)};
  }
  return Graph::from_edges(n, edges);
}

/// Checks distance and path of every algorithm in the same way.
template <typename Algorithm>
void expect_correct(const Graph& graph, Algorithm& algorithm, NodeId s, NodeId t,
                    Weight expected) {
  ASSERT_EQ(algorithm.query(s, t), expected) << s << " -> " << t;
  const std::vector<NodeId> path = algorithm.path();
  if (expected == kInfinity) {
    ASSERT_TRUE(path.empty());
    return;
  }
  ASSERT_FALSE(path.empty());
  ASSERT_EQ(path.front(), s);
  ASSERT_EQ(path.back(), t);
  ASSERT_EQ(path_length(graph, path), expected);
}

}  // namespace routing::testing_utils
