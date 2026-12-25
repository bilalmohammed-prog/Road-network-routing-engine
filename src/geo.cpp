#include "routing/geo.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace routing {

namespace {
constexpr double kRadPerDeg = std::numbers::pi / 180.0;
}

double distance_m(Coordinate a, Coordinate b) {
  const double sin_dlat = std::sin((b.lat() - a.lat()) * kRadPerDeg / 2);
  const double sin_dlon = std::sin((b.lon() - a.lon()) * kRadPerDeg / 2);
  const double h = sin_dlat * sin_dlat + std::cos(a.lat() * kRadPerDeg) *
                                             std::cos(b.lat() * kRadPerDeg) *
                                             sin_dlon * sin_dlon;
  return 2 * kEarthRadiusM * std::asin(std::sqrt(std::min(1.0, h)));
}

Point3 to_point3(Coordinate c) {
  const double lat = c.lat() * kRadPerDeg;
  const double lon = c.lon() * kRadPerDeg;
  return {kEarthRadiusM * std::cos(lat) * std::cos(lon),
          kEarthRadiusM * std::cos(lat) * std::sin(lon), kEarthRadiusM * std::sin(lat)};
}

double arc_length_m(double chord_m) {
  return 2 * kEarthRadiusM * std::asin(std::min(1.0, chord_m / (2 * kEarthRadiusM)));
}

}  // namespace routing
