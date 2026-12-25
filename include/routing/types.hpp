#pragma once

#include <cstdint>
#include <limits>

namespace routing {

using NodeId = std::uint32_t;
using EdgeId = std::uint32_t;

/// Travel time in milliseconds. Used for single edges and whole paths; 32 bits
/// cover about 49 days, far beyond any road trip.
using Weight = std::uint32_t;

inline constexpr NodeId kInvalidNode = std::numeric_limits<NodeId>::max();
inline constexpr EdgeId kInvalidEdge = std::numeric_limits<EdgeId>::max();

/// Distance of an unreached node. Never add to it: unsigned addition wraps.
inline constexpr Weight kInfinity = std::numeric_limits<Weight>::max();

}  // namespace routing
