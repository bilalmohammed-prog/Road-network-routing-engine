#include "routing/geo.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace routing {

double distance_m(Coordinate a, Coordinate b) {
  constexpr double kEarthRadiusM = 6'371'008.8;
  constexpr double kRadPerDeg = std::numbers::pi / 180.0;

  const double sin_dlat = std::sin((b.lat() - a.lat()) * kRadPerDeg / 2);
  const double sin_dlon = std::sin((b.lon() - a.lon()) * kRadPerDeg / 2);
  const double h = sin_dlat * sin_dlat + std::cos(a.lat() * kRadPerDeg) *
                                             std::cos(b.lat() * kRadPerDeg) *
                                             sin_dlon * sin_dlon;
  return 2 * kEarthRadiusM * std::asin(std::sqrt(std::min(1.0, h)));
}

}  // namespace routing
