#pragma once

#include <span>
#include <vector>

#include "routing/road_network.hpp"

namespace routing {

struct RouteShape {
  std::vector<Coordinate> points;  // the route as drawn on a map
  double length_m = 0;
};

/// Follows a node path along the bends of its roads. Throws
/// std::invalid_argument if two consecutive nodes are not connected.
[[nodiscard]] RouteShape route_shape(const RoadNetwork& network,
                                     std::span<const NodeId> path);

}  // namespace routing
