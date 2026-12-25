#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "routing/graph.hpp"

namespace routing {

/// Dijkstra's algorithm: the reference that faster algorithms are checked against.
///
/// The object owns its working memory and reuses it, so a query costs time in
/// proportion to the nodes it touches, not to the size of the graph. The graph
/// must outlive it. Not thread-safe; use one object per thread.
class Dijkstra {
 public:
  explicit Dijkstra(const Graph& graph);
  explicit Dijkstra(Graph&&) = delete;  // would dangle

  /// Shortest distance from source to target, or kInfinity if there is no path
  /// (or none shorter than kInfinity). Stops as soon as the target is settled.
  /// Throws std::out_of_range for unknown nodes.
  Weight query(NodeId source, NodeId target);

  /// Nodes of the path found by the last query(), both ends included. Empty if
  /// there was no path.
  [[nodiscard]] std::vector<NodeId> path() const;

  /// Distances from source to every node. The span is valid until the next call.
  std::span<const Weight> all_distances(NodeId source);

  /// Nodes settled by the last search: a machine-independent measure of work.
  [[nodiscard]] std::size_t settled_nodes() const { return settled_; }

  /// Bytes of working memory, excluding the graph.
  [[nodiscard]] std::size_t memory_bytes() const;

 private:
  void search(NodeId source, NodeId target);
  void check_node(NodeId node) const;
  void push(Weight distance, NodeId node);

  const Graph* graph_;
  std::vector<Weight> distance_;
  std::vector<NodeId> parent_;
  std::vector<NodeId> touched_;  // nodes whose distance must be reset

  // Binary min-heap. An entry packs the distance into the high half and the
  // node into the low half, so comparing entries compares distances first.
  std::vector<std::uint64_t> heap_;

  NodeId target_ = kInvalidNode;
  std::size_t settled_ = 0;
};

}  // namespace routing
