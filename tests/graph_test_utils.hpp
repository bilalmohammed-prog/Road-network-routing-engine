#pragma once

#include <cstdint>
#include <optional>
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

/// Length of a node path using the cheapest edge at each step, or nullopt if
/// two consecutive nodes are not connected.
inline std::optional<std::uint64_t> path_length(const Graph& graph,
                                                const std::vector<NodeId>& path) {
  std::uint64_t total = 0;
  for (std::size_t i = 1; i < path.size(); ++i) {
    std::optional<Weight> best;
    for (const EdgeId e : graph.out_edges(path[i - 1])) {
      if (graph.target(e) == path[i] && (!best || graph.weight(e) < *best)) {
        best = graph.weight(e);
      }
    }
    if (!best) return std::nullopt;
    total += *best;
  }
  return total;
}

}  // namespace routing::testing_utils
