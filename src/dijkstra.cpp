#include "routing/dijkstra.hpp"

#include <algorithm>

namespace routing {

Dijkstra::Dijkstra(const Graph& graph) : graph_(&graph), space_(graph.num_nodes()) {}

Weight Dijkstra::query(NodeId source, NodeId target) {
  graph_->check_node(source);
  graph_->check_node(target);
  search(source, target);
  return space_.distance(target);
}

std::span<const Weight> Dijkstra::all_distances(NodeId source) {
  graph_->check_node(source);
  search(source, kInvalidNode);
  return space_.distances();
}

std::vector<NodeId> Dijkstra::path() const {
  if (target_ == kInvalidNode || space_.distance(target_) == kInfinity) return {};
  std::vector<NodeId> nodes = space_.trace_back(target_);
  std::ranges::reverse(nodes);
  return nodes;
}

void Dijkstra::search(NodeId source, NodeId target) {
  space_.reset();
  settled_ = 0;
  target_ = target;

  space_.improve(source, 0, kInvalidNode);
  space_.push(0, source);

  while (!space_.empty()) {
    const auto [distance, u] = space_.pop();
    if (distance != space_.distance(u)) continue;  // out of date

    ++settled_;
    if (u == target) return;

    for (const EdgeId e : graph_->out_edges(u)) {
      const NodeId v = graph_->target(e);
      if (space_.improve(v, std::uint64_t{distance} + graph_->weight(e), u)) {
        space_.push(space_.distance(v), v);
      }
    }
  }
}

}  // namespace routing
