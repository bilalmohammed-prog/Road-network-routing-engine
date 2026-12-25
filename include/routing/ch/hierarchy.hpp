#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "routing/types.hpp"

namespace routing::ch {

/// Where a node stands in the contraction order: 0 was contracted first and is
/// least important. The hierarchy stores nodes by rank, which puts the
/// important nodes that nearly every query visits next to each other in memory.
using Rank = std::uint32_t;

/// An arc as seen from its lower-ranked end.
struct Arc {
  Rank higher = 0;  // the other end
  Weight weight = 0;

  friend bool operator==(const Arc&, const Arc&) = default;
};

/// For every node, its arcs to or from higher-ranked nodes, in CSR form.
struct ArcTable {
  std::vector<EdgeId> offsets{0};
  std::vector<Arc> arcs;
  /// The node a shortcut skips, or kInvalidNode for an arc that is a road.
  /// Kept apart from `arcs` because only path unpacking needs it.
  std::vector<Rank> middle;

  [[nodiscard]] std::span<const Arc> of(Rank u) const {
    return std::span(arcs).subspan(offsets[u], offsets[u + 1] - offsets[u]);
  }

  friend bool operator==(const ArcTable&, const ArcTable&) = default;
};

/// A contraction hierarchy. Any shortest path can be replaced by one of equal
/// length that first only climbs in rank and then only descends.
struct Hierarchy {
  std::vector<Rank> rank_of;     // graph node -> rank
  std::vector<NodeId> node_at;   // rank -> graph node
  ArcTable up;                   // up.of(u): arcs leaving u
  ArcTable down;                 // down.of(u): arcs entering u

  [[nodiscard]] std::size_t num_nodes() const { return node_at.size(); }
  [[nodiscard]] std::size_t num_arcs() const {
    return up.arcs.size() + down.arcs.size();
  }
  [[nodiscard]] std::size_t num_shortcuts() const;
  [[nodiscard]] std::size_t memory_bytes() const;

  friend bool operator==(const Hierarchy&, const Hierarchy&) = default;
};

}  // namespace routing::ch
