#include "routing/dijkstra.hpp"

#include <algorithm>
#include <functional>
#include <stdexcept>

namespace routing {

Dijkstra::Dijkstra(const Graph& graph)
    : graph_(&graph),
      distance_(graph.num_nodes(), kInfinity),
      parent_(graph.num_nodes(), kInvalidNode) {}

Weight Dijkstra::query(NodeId source, NodeId target) {
  check_node(source);
  check_node(target);
  search(source, target);
  return distance_[target];
}

std::span<const Weight> Dijkstra::all_distances(NodeId source) {
  check_node(source);
  search(source, kInvalidNode);
  return distance_;
}

std::vector<NodeId> Dijkstra::path() const {
  std::vector<NodeId> nodes;
  if (target_ == kInvalidNode || distance_[target_] == kInfinity) return nodes;
  for (NodeId u = target_; u != kInvalidNode; u = parent_[u]) nodes.push_back(u);
  std::ranges::reverse(nodes);
  return nodes;
}

void Dijkstra::search(NodeId source, NodeId target) {
  // Undo only what the previous search changed.
  for (const NodeId u : touched_) distance_[u] = kInfinity;
  touched_.clear();
  heap_.clear();
  settled_ = 0;
  target_ = target;

  distance_[source] = 0;
  parent_[source] = kInvalidNode;
  touched_.push_back(source);
  push(0, source);

  while (!heap_.empty()) {
    std::ranges::pop_heap(heap_, std::greater{});
    const std::uint64_t entry = heap_.back();
    heap_.pop_back();
    const auto u = static_cast<NodeId>(entry);
    const auto distance = static_cast<Weight>(entry >> 32);

    // Improving a node pushes a second entry instead of updating the first, so
    // an entry that no longer matches the distance is out of date.
    if (distance != distance_[u]) continue;

    ++settled_;
    if (u == target) return;

    for (const EdgeId e : graph_->out_edges(u)) {
      const NodeId v = graph_->target(e);
      // 64 bits, so that the sum cannot wrap around to a small value.
      const std::uint64_t candidate = std::uint64_t{distance} + graph_->weight(e);
      if (candidate >= distance_[v]) continue;
      if (distance_[v] == kInfinity) touched_.push_back(v);
      distance_[v] = static_cast<Weight>(candidate);
      parent_[v] = u;
      push(distance_[v], v);
    }
  }
}

void Dijkstra::check_node(NodeId node) const {
  if (node >= graph_->num_nodes()) throw std::out_of_range("unknown node id");
}

void Dijkstra::push(Weight distance, NodeId node) {
  heap_.push_back(std::uint64_t{distance} << 32 | node);
  std::ranges::push_heap(heap_, std::greater{});
}

std::size_t Dijkstra::memory_bytes() const {
  return distance_.capacity() * sizeof(Weight) + parent_.capacity() * sizeof(NodeId) +
         touched_.capacity() * sizeof(NodeId) + heap_.capacity() * sizeof(std::uint64_t);
}

}  // namespace routing
