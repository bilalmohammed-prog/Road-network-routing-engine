#pragma once

#include <functional>
#include <optional>
#include <string_view>

namespace routing {

/// How a car may use a way. A missing speed means that direction is closed;
/// "forward" is the order in which the way lists its nodes.
struct CarAccess {
  std::optional<double> forward_kmh;
  std::optional<double> backward_kmh;

  [[nodiscard]] bool drivable() const { return forward_kmh || backward_kmh; }
};

/// Returns the value of an OSM tag, or nullptr if the way does not have it.
using TagLookup = std::function<const char*(const char* key)>;

/// Interprets the tags of a way for an ordinary private car.
[[nodiscard]] CarAccess car_access(const TagLookup& tag);

/// Parses a maxspeed value such as "50", "30 mph" or "none" into km/h.
/// Returns nullopt for anything it does not understand.
[[nodiscard]] std::optional<double> parse_maxspeed_kmh(std::string_view text);

}  // namespace routing
