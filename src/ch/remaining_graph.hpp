#pragma once

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

#include "routing/graph.hpp"

namespace routing::ch {

/// The graph during contraction: nodes not contracted yet, with the roads and
/// shortcuts between them. At most one arc per ordered pair and no self-loops.
class RemainingGraph {
 public:
  struct Arc {
    NodeId node;  // the other end
    Weight weight;
    NodeId middle;       // skipped node, or kInvalidNode for a road
    std::uint32_t hops;  // number of roads the arc stands for
  };

  explicit RemainingGraph(const Graph& graph)
      : out_(graph.num_nodes()), in_(graph.num_nodes()) {
    for (NodeId u = 0; u < graph.num_nodes(); ++u) {
      for (const EdgeId e : graph.out_edges(u)) {
        if (graph.target(e) != u && graph.weight(e) != kInfinity) {
          add(u, graph.target(e), graph.weight(e), kInvalidNode, 1);
        }
      }
    }
  }

  [[nodiscard]] const std::vector<Arc>& out(NodeId u) const { return out_[u]; }
  [[nodiscard]] const std::vector<Arc>& in(NodeId u) const { return in_[u]; }

  /// Adds an arc, or replaces the existing one if the new one is shorter.
  void add(NodeId from, NodeId to, Weight weight, NodeId middle, std::uint32_t hops) {
    put(out_[from], {to, weight, middle, hops});
    put(in_[to], {from, weight, middle, hops});
  }

  /// Disconnects u from its neighbours and hands over its {out, in} arcs.
  std::pair<std::vector<Arc>, std::vector<Arc>> remove(NodeId u) {
    for (const Arc& arc : out_[u]) erase(in_[arc.node], u);
    for (const Arc& arc : in_[u]) erase(out_[arc.node], u);
    return {std::exchange(out_[u], {}), std::exchange(in_[u], {})};
  }

 private:
  static void put(std::vector<Arc>& arcs, const Arc& arc) {
    const auto existing = std::ranges::find(arcs, arc.node, &Arc::node);
    if (existing == arcs.end()) {
      arcs.push_back(arc);
    } else if (arc.weight < existing->weight) {
      *existing = arc;
    }
  }
  static void erase(std::vector<Arc>& arcs, NodeId node) {
    const auto it = std::ranges::find(arcs, node, &Arc::node);
    *it = arcs.back();
    arcs.pop_back();
  }

  std::vector<std::vector<Arc>> out_;
  std::vector<std::vector<Arc>> in_;
};

}  // namespace routing::ch
