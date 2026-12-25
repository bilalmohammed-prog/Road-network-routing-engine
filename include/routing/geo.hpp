#pragma once

#include <cstdint>

namespace routing {

/// Position in units of 1e-7 degrees, the native resolution of OSM.
struct Coordinate {
  std::int32_t lat_e7 = 0;
  std::int32_t lon_e7 = 0;

  [[nodiscard]] double lat() const { return lat_e7 * 1e-7; }
  [[nodiscard]] double lon() const { return lon_e7 * 1e-7; }

  friend bool operator==(const Coordinate&, const Coordinate&) = default;
};

inline constexpr double kEarthRadiusM = 6'371'008.8;

/// Great-circle distance in metres (haversine, spherical Earth).
[[nodiscard]] double distance_m(Coordinate a, Coordinate b);

}  // namespace routing
