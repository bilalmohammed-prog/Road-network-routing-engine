#pragma once

#include <cstddef>
#include <cstdint>

#include "remaining_graph.hpp"
#include "routing/search_space.hpp"

namespace routing::ch {

/// Looks for paths that make a shortcut unnecessary: a limited Dijkstra that
/// avoids the node about to be contracted.
class WitnessSearch {
 public:
  WitnessSearch(const RemainingGraph& graph, std::size_t num_nodes,
                std::size_t settle_limit)
      : graph_(&graph), space_(num_nodes), settle_limit_(settle_limit) {}

  /// Searches from `source` without entering `avoided`, ignoring paths longer
  /// than `max_length`.
  void run(NodeId source, NodeId avoided, std::uint64_t max_length) {
    space_.reset();
    space_.improve(source, 0, kInvalidNode);
    space_.push(0, source);
    std::size_t settled = 0;
    while (!space_.empty() && settled < settle_limit_) {
      const auto [distance, u] = space_.pop();
      if (distance != space_.distance(u)) continue;  // out of date
      if (distance >= max_length) break;
      ++settled;
      for (const RemainingGraph::Arc& arc : graph_->out(u)) {
        if (arc.node == avoided) continue;
        const std::uint64_t candidate = std::uint64_t{distance} + arc.weight;
        if (candidate <= max_length && space_.improve(arc.node, candidate, u)) {
          space_.push(space_.distance(arc.node), arc.node);
        }
      }
    }
  }

  /// Length of the best path run() found. It belongs to a real path even if
  /// the search gave up early, so it always counts as a witness.
  [[nodiscard]] Weight distance(NodeId u) const { return space_.distance(u); }

 private:
  const RemainingGraph* graph_;
  SearchSpace space_;
  std::size_t settle_limit_;
};

}  // namespace routing::ch
