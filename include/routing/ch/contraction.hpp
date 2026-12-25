#pragma once

#include <cstddef>

#include "routing/ch/hierarchy.hpp"
#include "routing/graph.hpp"

namespace routing::ch {

struct ContractionOptions {
  /// Nodes a witness search may settle before giving up. Giving up is safe: it
  /// can only add a shortcut that was not needed. A higher limit gives fewer
  /// shortcuts and slower preprocessing.
  std::size_t witness_settle_limit = 500;
};

/// Contracts all nodes, least important first. To contract a node, it is
/// removed from the graph, and wherever a shortest path ran through it, a
/// shortcut between two of its neighbours takes its place.
[[nodiscard]] Hierarchy contract(const Graph& graph,
                                 const ContractionOptions& options = {});

}  // namespace routing::ch
