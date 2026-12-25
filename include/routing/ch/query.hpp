#pragma once

#include <cstddef>
#include <vector>

#include "routing/ch/hierarchy.hpp"
#include "routing/search_space.hpp"

namespace routing::ch {

/// Shortest-path queries on a contraction hierarchy: one search from each end,
/// both only climbing in rank, so they skip almost the whole graph.
///
/// The hierarchy must outlive the object. Not thread-safe.
class Query {
 public:
  explicit Query(const Hierarchy& hierarchy);
  explicit Query(Hierarchy&&) = delete;  // would dangle

  /// Same contract as Dijkstra::query(). Nodes are ids of the original graph.
  Weight query(NodeId source, NodeId target);

  /// Same contract as Dijkstra::path(): shortcuts are unpacked, so consecutive
  /// nodes are joined by an edge of the original graph.
  [[nodiscard]] std::vector<NodeId> path() const;

  /// Nodes settled by the last query, both directions added together.
  [[nodiscard]] std::size_t settled_nodes() const { return settled_; }
  [[nodiscard]] std::size_t memory_bytes() const {
    return forward_.memory_bytes() + backward_.memory_bytes();
  }

 private:
  void step(SearchSpace& space, const SearchSpace& other, const ArcTable& arcs,
            const ArcTable& opposite_arcs);
  void append_unpacked(Rank from, Rank to, std::vector<NodeId>& nodes) const;

  const Hierarchy* hierarchy_;
  SearchSpace forward_;  // both indexed by rank
  SearchSpace backward_;
  Weight best_ = kInfinity;
  Rank meeting_ = kInvalidNode;
  std::size_t settled_ = 0;
};

}  // namespace routing::ch
