#include "routing/route.hpp"

#include <algorithm>
#include <stdexcept>

namespace routing {

RouteShape route_shape(const RoadNetwork& network, std::span<const NodeId> path) {
  RouteShape route;
  const auto append = [&](Coordinate point) {
    if (!route.points.empty()) route.length_m += distance_m(route.points.back(), point);
    route.points.push_back(point);
  };
  for (std::size_t i = 0; i < path.size(); ++i) {
    if (i > 0) {
      const auto edges = network.graph.out_edges(path[i - 1]);
      const auto edge = std::ranges::find_if(
          edges, [&](EdgeId e) { return network.graph.target(e) == path[i]; });
      if (edge == edges.end()) throw std::invalid_argument("path is not connected");
      for (const Coordinate point : network.shape(*edge)) append(point);
    }
    append(network.coordinates[path[i]]);
  }
  return route;
}

}  // namespace routing
