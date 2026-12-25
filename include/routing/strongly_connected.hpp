#pragma once

#include <cstddef>
#include <vector>

#include "routing/graph.hpp"

namespace routing {

struct StronglyConnectedComponents {
  std::vector<NodeId> component;   // component index of each node
  std::vector<std::size_t> sizes;  // number of nodes in each component
};

/// Tarjan's algorithm in O(nodes + edges). Iterative, because recursion would
/// overflow the call stack on long roads.
[[nodiscard]] StronglyConnectedComponents strongly_connected_components(
    const Graph& graph);

}  // namespace routing
