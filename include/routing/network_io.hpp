#pragma once

#include <filesystem>

#include "routing/road_network.hpp"

namespace routing {

/// Writes the network in a compact binary format. The format is a cache for
/// this machine, not for exchange: it uses the native byte order.
void save_network(const RoadNetwork& network, const std::filesystem::path& file);

/// Reads a file written by save_network(). Throws std::runtime_error if the
/// file is missing, truncated, from another version, or inconsistent.
[[nodiscard]] RoadNetwork load_network(const std::filesystem::path& file);

}  // namespace routing
