#pragma once

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>

#include "routing/astar.hpp"
#include "routing/bidirectional_dijkstra.hpp"
#include "routing/ch/hierarchy.hpp"
#include "routing/ch/query.hpp"
#include "routing/dijkstra.hpp"
#include "routing/kd_tree.hpp"
#include "routing/road_network.hpp"

namespace routing {

/// What the map demo needs from the engine. Shared by the local web server and
/// the WebAssembly build; both pass the JSON on to the same page.
class Demo {
 public:
  Demo(const std::string& graph_file, const std::string& hierarchy_file);
  Demo(const Demo&) = delete;  // the query objects point into this object
  Demo& operator=(const Demo&) = delete;

  /// Size of the network and the area it covers.
  [[nodiscard]] std::string info() const;

  /// Fastest route between the junctions nearest to two locations, timed with
  /// every algorithm. Thread-safe.
  [[nodiscard]] std::string route(Coordinate from, Coordinate to);

  /// Mean query times over random routes, for devices without the native tools.
  /// Contraction hierarchies answer `routes` of them, the slow algorithms only
  /// the first `slow_routes`; those are also compared with Dijkstra.
  [[nodiscard]] std::string benchmark(std::size_t routes, std::size_t slow_routes,
                                      std::uint32_t seed);

 private:
  RoadNetwork network_;
  Graph backward_;
  StraightLineBound bound_;
  ch::Hierarchy hierarchy_;
  KdTree tree_;

  std::mutex mutex_;  // guards the query objects below
  Dijkstra dijkstra_;
  BidirectionalDijkstra bidirectional_;
  AStar astar_;
  ch::Query ch_;
};

}  // namespace routing
