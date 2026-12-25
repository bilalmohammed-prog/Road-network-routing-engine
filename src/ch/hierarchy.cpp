#include "routing/ch/hierarchy.hpp"

#include <algorithm>

namespace routing::ch {

std::size_t Hierarchy::num_shortcuts() const {
  return num_arcs() -
         static_cast<std::size_t>(std::ranges::count(up.middle, kInvalidNode) +
                                  std::ranges::count(down.middle, kInvalidNode));
}

std::size_t Hierarchy::memory_bytes() const {
  const auto table_bytes = [](const ArcTable& table) {
    return table.offsets.size() * sizeof(EdgeId) + table.arcs.size() * sizeof(Arc) +
           table.middle.size() * sizeof(Rank);
  };
  return rank_of.size() * sizeof(Rank) + node_at.size() * sizeof(NodeId) +
         table_bytes(up) + table_bytes(down);
}

}  // namespace routing::ch
