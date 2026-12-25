#pragma once

#include <cstddef>
#include <vector>

#include "routing/graph.hpp"
#include "routing/search_space.hpp"

namespace routing {

/// Dijkstra from both ends at once. Two small searches that meet in the middle
/// cover less ground than one large search.
///
/// Both graphs must outlive the object. Not thread-safe.
class BidirectionalDijkstra {
 public:
  /// `backward` must be forward.reversed(). It is passed in so that several
  /// query objects can share it.
  BidirectionalDijkstra(const Graph& forward, const Graph& backward);
  BidirectionalDijkstra(const Graph&, Graph&&) = delete;  // would dangle

  /// Same contract as Dijkstra::query() and Dijkstra::path().
  Weight query(NodeId source, NodeId target);
  [[nodiscard]] std::vector<NodeId> path() const;

  /// Nodes settled by the last query, both directions added together.
  [[nodiscard]] std::size_t settled_nodes() const { return settled_; }
  [[nodiscard]] std::size_t memory_bytes() const {
    return forward_.memory_bytes() + backward_.memory_bytes();
  }

 private:
  void step(const Graph& graph, SearchSpace& space, const SearchSpace& other);
  void try_meeting_at(NodeId u);

  const Graph* forward_graph_;
  const Graph* backward_graph_;
  SearchSpace forward_;
  SearchSpace backward_;
  Weight best_ = kInfinity;        // shortest complete path so far
  NodeId meeting_ = kInvalidNode;  // where its two halves join
  std::size_t settled_ = 0;
};

}  // namespace routing
