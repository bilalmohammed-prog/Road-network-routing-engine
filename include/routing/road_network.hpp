#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "routing/geo.hpp"
#include "routing/graph.hpp"

namespace routing {

/// A routable graph plus what is needed to place it on a map.
///
/// Networks from build_network() are strongly connected (every node can reach
/// every other) and have no self-loops or parallel edges.
struct RoadNetwork {
  Graph graph;
  std::vector<Coordinate> coordinates;  // one per node

  /// Shape of edge e between its endpoints, which are not included:
  /// shape_points[shape_offsets[e]] .. shape_points[shape_offsets[e + 1] - 1]
  std::vector<std::uint32_t> shape_offsets{0};
  std::vector<Coordinate> shape_points;

  /// No edge is faster than this, so straight-line distance divided by it is a
  /// lower bound on travel time (needed by A*).
  double max_speed_kmh = 0;

  [[nodiscard]] std::span<const Coordinate> shape(EdgeId e) const {
    return std::span(shape_points)
        .subspan(shape_offsets[e], shape_offsets[e + 1] - shape_offsets[e]);
  }
  [[nodiscard]] std::size_t memory_bytes() const;

  friend bool operator==(const RoadNetwork&, const RoadNetwork&) = default;
};

/// One direction of a road between two junctions, as found by the loader.
struct RoadSegment {
  NodeId from = kInvalidNode;
  NodeId to = kInvalidNode;
  double length_m = 0;
  double speed_kmh = 0;
  /// Range of interior points in the shared shape array, stored in from -> to
  /// order unless shape_reversed is set.
  std::uint32_t shape_begin = 0;
  std::uint32_t shape_end = 0;
  bool shape_reversed = false;
};

/// Travel time rounded up to whole milliseconds, and at least 1. Rounding up
/// means an edge is never cheaper than its true duration.
[[nodiscard]] Weight travel_time(double length_m, double speed_kmh);

/// Turns raw segments into a network: drops self-loops, keeps the fastest of
/// any parallel segments, then keeps the largest strongly connected component.
[[nodiscard]] RoadNetwork build_network(std::span<const Coordinate> coordinates,
                                        std::span<const RoadSegment> segments,
                                        std::span<const Coordinate> shapes);

}  // namespace routing
