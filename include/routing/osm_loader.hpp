#pragma once

#include <cstddef>
#include <filesystem>

#include "routing/road_network.hpp"

namespace routing {

struct LoadStats {
  std::size_t drivable_ways = 0;
  std::size_t missing_nodes = 0;     // referenced by a way, absent from the file
  std::size_t junctions = 0;         // before the component filter
  std::size_t directed_segments = 0; // before removing parallels and loops
};

/// Reads the drivable road network from an .osm.pbf or .osm file.
///
/// Ways are split where they meet, so nodes that only bend a road become shape
/// points rather than graph nodes. Turn restrictions and barriers are ignored.
/// Throws std::runtime_error if the file cannot be read or parsed.
[[nodiscard]] RoadNetwork load_osm(const std::filesystem::path& file,
                                   LoadStats* stats = nullptr);

}  // namespace routing
