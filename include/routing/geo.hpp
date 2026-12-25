#pragma once

#include <array>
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

/// Position in metres from the centre of the Earth.
using Point3 = std::array<double, 3>;
[[nodiscard]] Point3 to_point3(Coordinate c);

/// Squared straight-line distance through the Earth.
[[nodiscard]] inline double squared_chord(const Point3& a, const Point3& b) {
  const double dx = a[0] - b[0];
  const double dy = a[1] - b[1];
  const double dz = a[2] - b[2];
  return dx * dx + dy * dy + dz * dz;
}

/// Distance along the surface between two points a given chord apart.
[[nodiscard]] double arc_length_m(double chord_m);

}  // namespace routing
