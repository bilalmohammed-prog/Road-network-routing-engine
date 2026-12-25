#include "routing/astar.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace routing {

StraightLineBound::StraightLineBound(const RoadNetwork& network) {
  constexpr double kRadPerDeg = std::numbers::pi / 180.0;
  points_.reserve(network.coordinates.size());
  for (const Coordinate& c : network.coordinates) {
    const double lat = c.lat() * kRadPerDeg;
    const double lon = c.lon() * kRadPerDeg;
    points_.push_back({kEarthRadiusM * std::cos(lat) * std::cos(lon),
                       kEarthRadiusM * std::cos(lat) * std::sin(lon),
                       kEarthRadiusM * std::sin(lat)});
  }
  if (network.max_speed_kmh > 0) {
    // Slightly too small, to absorb floating-point error over long distances.
    ms_per_metre_ = 3600.0 / network.max_speed_kmh * (1 - 1e-9);
  }
}

Weight StraightLineBound::operator()(NodeId u, NodeId v) const {
  const Point& a = points_[u];
  const Point& b = points_[v];
  const double dx = a.x - b.x;
  const double dy = a.y - b.y;
  const double dz = a.z - b.z;
  const double ms = std::sqrt(dx * dx + dy * dy + dz * dz) * ms_per_metre_;
  // The subtraction absorbs floating-point error over short distances. Edge
  // weights are rounded up and this is rounded down, so it stays a lower bound.
  return static_cast<Weight>(std::max(0.0, ms - 1e-3));
}

AStar::AStar(const Graph& graph, const StraightLineBound& bound)
    : graph_(&graph),
      bound_(&bound),
      space_(graph.num_nodes()),
      remaining_(graph.num_nodes()) {}

Weight AStar::query(NodeId source, NodeId target) {
  graph_->check_node(source);
  graph_->check_node(target);
  space_.reset();
  target_ = target;
  settled_ = 0;

  reach(source, 0, kInvalidNode);
  while (!space_.empty()) {
    const auto [key, u] = space_.pop();
    const Weight distance = space_.distance(u);
    if (key != distance + remaining_[u]) continue;  // out of date

    ++settled_;
    if (u == target) return distance;

    for (const EdgeId e : graph_->out_edges(u)) {
      reach(graph_->target(e), std::uint64_t{distance} + graph_->weight(e), u);
    }
  }
  return kInfinity;
}

void AStar::reach(NodeId u, std::uint64_t distance, NodeId parent) {
  const bool first_time = space_.distance(u) == kInfinity;
  if (!space_.improve(u, distance, parent)) return;
  if (first_time) remaining_[u] = (*bound_)(u, target_);
  const std::uint64_t key = distance + remaining_[u];
  // At kInfinity or more, no path through u can be short enough to report.
  if (key < kInfinity) space_.push(static_cast<Weight>(key), u);
}

std::vector<NodeId> AStar::path() const {
  if (target_ == kInvalidNode || space_.distance(target_) == kInfinity) return {};
  std::vector<NodeId> nodes = space_.trace_back(target_);
  std::ranges::reverse(nodes);
  return nodes;
}

}  // namespace routing
