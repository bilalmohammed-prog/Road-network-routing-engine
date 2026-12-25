#include "routing/bidirectional_dijkstra.hpp"

#include <algorithm>
#include <stdexcept>

namespace routing {

BidirectionalDijkstra::BidirectionalDijkstra(const Graph& forward, const Graph& backward)
    : forward_graph_(&forward),
      backward_graph_(&backward),
      forward_(forward.num_nodes()),
      backward_(backward.num_nodes()) {
  if (forward.num_nodes() != backward.num_nodes() ||
      forward.num_edges() != backward.num_edges()) {
    throw std::invalid_argument("backward graph does not match forward graph");
  }
}

Weight BidirectionalDijkstra::query(NodeId source, NodeId target) {
  forward_graph_->check_node(source);
  forward_graph_->check_node(target);
  forward_.reset();
  backward_.reset();
  best_ = kInfinity;
  meeting_ = kInvalidNode;
  settled_ = 0;

  forward_.improve(source, 0, kInvalidNode);
  forward_.push(0, source);
  backward_.improve(target, 0, kInvalidNode);
  backward_.push(0, target);
  try_meeting_at(source);  // only succeeds if source == target

  // Meeting once is not enough: the first path found need not be the shortest.
  // A path not found yet still has to leave both searched areas, so it is at
  // least as long as the two smallest keys together. Once that reaches `best_`
  // nothing better can follow. If one queue runs empty, that search has seen
  // everything it can reach, so every path has been found.
  while (!forward_.empty() && !backward_.empty() &&
         std::uint64_t{forward_.min_key()} + backward_.min_key() < best_) {
    if (forward_.min_key() <= backward_.min_key()) {
      step(*forward_graph_, forward_, backward_);
    } else {
      step(*backward_graph_, backward_, forward_);
    }
  }
  return best_;
}

void BidirectionalDijkstra::step(const Graph& graph, SearchSpace& space,
                                 const SearchSpace& other) {
  const auto [distance, u] = space.pop();
  if (distance != space.distance(u)) return;  // out of date
  ++settled_;

  for (const EdgeId e : graph.out_edges(u)) {
    const NodeId v = graph.target(e);
    if (space.improve(v, std::uint64_t{distance} + graph.weight(e), u)) {
      space.push(space.distance(v), v);
      if (other.distance(v) != kInfinity) try_meeting_at(v);
    }
  }
}

void BidirectionalDijkstra::try_meeting_at(NodeId u) {
  const std::uint64_t length = std::uint64_t{forward_.distance(u)} + backward_.distance(u);
  if (length < best_) {
    best_ = static_cast<Weight>(length);
    meeting_ = u;
  }
}

std::vector<NodeId> BidirectionalDijkstra::path() const {
  if (meeting_ == kInvalidNode) return {};
  std::vector<NodeId> nodes = forward_.trace_back(meeting_);
  std::ranges::reverse(nodes);
  // The backward search's parents already lead towards the target.
  const std::vector<NodeId> rest = backward_.trace_back(meeting_);
  nodes.insert(nodes.end(), rest.begin() + 1, rest.end());
  return nodes;
}

}  // namespace routing
