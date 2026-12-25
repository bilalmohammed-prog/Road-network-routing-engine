#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "routing/types.hpp"

namespace routing {

/// Working memory of one search direction: tentative distances, parents and a
/// priority queue. Resetting it costs time in proportion to the nodes reached
/// since the last reset, not to the size of the graph.
class SearchSpace {
 public:
  struct Entry {
    Weight key;
    NodeId node;
  };

  explicit SearchSpace(std::size_t num_nodes)
      : distance_(num_nodes, kInfinity), parent_(num_nodes, kInvalidNode) {}

  void reset() {
    for (const NodeId u : reached_) distance_[u] = kInfinity;
    reached_.clear();
    heap_.clear();
  }

  [[nodiscard]] Weight distance(NodeId u) const { return distance_[u]; }
  [[nodiscard]] const std::vector<Weight>& distances() const { return distance_; }
  /// Only meaningful for nodes that have been reached.
  [[nodiscard]] NodeId parent(NodeId u) const { return parent_[u]; }

  /// Records a path to u if it beats the best one so far. The candidate has 64
  /// bits so that callers can add two weights without wrapping around.
  bool improve(NodeId u, std::uint64_t candidate, NodeId parent) {
    if (candidate >= distance_[u]) return false;
    if (distance_[u] == kInfinity) reached_.push_back(u);
    distance_[u] = static_cast<Weight>(candidate);
    parent_[u] = parent;
    return true;
  }

  // The queue has no decrease-key. Improving a node pushes another entry, and
  // the caller skips entries whose key is out of date when they are popped.
  void push(Weight key, NodeId u) {
    heap_.push_back(std::uint64_t{key} << 32 | u);
    std::ranges::push_heap(heap_, std::greater{});
  }
  [[nodiscard]] bool empty() const { return heap_.empty(); }
  [[nodiscard]] Weight min_key() const { return static_cast<Weight>(heap_.front() >> 32); }
  Entry pop() {
    std::ranges::pop_heap(heap_, std::greater{});
    const std::uint64_t entry = heap_.back();
    heap_.pop_back();
    return {static_cast<Weight>(entry >> 32), static_cast<NodeId>(entry)};
  }

  /// The nodes from u back to the start of the search, u first.
  [[nodiscard]] std::vector<NodeId> trace_back(NodeId u) const {
    std::vector<NodeId> nodes;
    for (; u != kInvalidNode; u = parent_[u]) nodes.push_back(u);
    return nodes;
  }

  [[nodiscard]] std::size_t memory_bytes() const {
    return distance_.capacity() * sizeof(Weight) + parent_.capacity() * sizeof(NodeId) +
           reached_.capacity() * sizeof(NodeId) +
           heap_.capacity() * sizeof(std::uint64_t);
  }

 private:
  std::vector<Weight> distance_;
  std::vector<NodeId> parent_;
  std::vector<NodeId> reached_;
  // Binary min-heap. An entry packs the key into the high half and the node
  // into the low half, so comparing entries compares keys first.
  std::vector<std::uint64_t> heap_;
};

}  // namespace routing
