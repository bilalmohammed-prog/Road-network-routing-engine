#include "routing/car_profile.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <utility>

namespace routing {
namespace {

constexpr double kMinSpeedKmh = 5;
constexpr double kMaxSpeedKmh = 140;

// Speeds assumed when a way has no usable maxspeed. Road types that are not
// listed (footway, cycleway, track, construction, ...) are not drivable.
constexpr std::array<std::pair<std::string_view, double>, 15> kDefaultSpeeds{{
    {"motorway", 110},
    {"motorway_link", 60},
    {"trunk", 90},
    {"trunk_link", 50},
    {"primary", 65},
    {"primary_link", 45},
    {"secondary", 55},
    {"secondary_link", 40},
    {"tertiary", 45},
    {"tertiary_link", 35},
    {"unclassified", 40},
    {"residential", 30},
    {"road", 30},
    {"service", 15},
    {"living_street", 10},
}};

template <typename... Options>
bool is_any_of(std::string_view value, Options... options) {
  return ((value == options) || ...);
}

bool access_allowed(const TagLookup& tag) {
  // The most specific tag wins, so motorcar=yes overrides access=no.
  for (const char* key : {"motorcar", "motor_vehicle", "vehicle", "access"}) {
    if (const char* value = tag(key)) {
      return !is_any_of(value, "no", "private", "agricultural", "forestry",
                        "agricultural;forestry", "delivery", "emergency",
                        "psv", "bus", "military");
    }
  }
  return true;
}

}  // namespace

std::optional<double> parse_maxspeed_kmh(std::string_view text) {
  if (text == "none") return kMaxSpeedKmh;
  if (text == "walk") return kMinSpeedKmh;

  double value = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), value,
                      std::chars_format::fixed);
  if (error != std::errc{}) return std::nullopt;

  std::string_view unit = text.substr(static_cast<std::size_t>(end - text.data()));
  while (unit.starts_with(' ')) unit.remove_prefix(1);
  if (unit == "mph") {
    value *= 1.609344;
  } else if (unit == "knots") {
    value *= 1.852;
  } else if (!is_any_of(unit, "", "km/h", "kmh", "kph")) {
    return std::nullopt;
  }
  // from_chars also accepts "inf" and "nan".
  if (!std::isfinite(value) || value <= 0) return std::nullopt;
  return std::clamp(value, kMinSpeedKmh, kMaxSpeedKmh);
}

CarAccess car_access(const TagLookup& tag) {
  const auto value_of = [&](const char* key) -> std::string_view {
    const char* value = tag(key);
    return value ? value : "";
  };

  const std::string_view highway = value_of("highway");
  const auto* type = std::ranges::find(
      kDefaultSpeeds, highway, &std::pair<std::string_view, double>::first);
  if (type == kDefaultSpeeds.end()) return {};
  if (value_of("area") == "yes") return {};
  if (value_of("service") == "emergency_access") return {};
  if (!access_allowed(tag)) return {};

  const double both_ways =
      parse_maxspeed_kmh(value_of("maxspeed")).value_or(type->second);
  const double forward =
      parse_maxspeed_kmh(value_of("maxspeed:forward")).value_or(both_ways);
  const double backward =
      parse_maxspeed_kmh(value_of("maxspeed:backward")).value_or(both_ways);

  const std::string_view oneway = value_of("oneway");
  if (is_any_of(oneway, "yes", "true", "1")) return {forward, std::nullopt};
  if (is_any_of(oneway, "-1", "reverse")) return {std::nullopt, backward};
  // The direction changes with the time of day, which we do not model.
  if (oneway == "reversible") return {};
  // Roundabouts and motorways are one-way unless tagged otherwise.
  if (!is_any_of(oneway, "no", "false", "0") &&
      (is_any_of(value_of("junction"), "roundabout", "circular") ||
       highway == "motorway")) {
    return {forward, std::nullopt};
  }
  return {forward, backward};
}

}  // namespace routing
