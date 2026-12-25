#include "routing/ch/query.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace routing::ch {

Query::Query(const Hierarchy& hierarchy)
    : hierarchy_(&hierarchy),
      forward_(hierarchy.num_nodes()),
      backward_(hierarchy.num_nodes()) {}

Weight Query::query(NodeId source, NodeId target) {
  if (source >= hierarchy_->num_nodes() || target >= hierarchy_->num_nodes()) {
    throw std::out_of_range("unknown node id");
  }
  forward_.reset();
  backward_.reset();
  best_ = kInfinity;
  meeting_ = kInvalidNode;
  settled_ = 0;

  const Rank s = hierarchy_->rank_of[source];
  const Rank t = hierarchy_->rank_of[target];
  forward_.improve(s, 0, kInvalidNode);
  forward_.push(0, s);
  backward_.improve(t, 0, kInvalidNode);
  backward_.push(0, t);

  // Unlike in bidirectional Dijkstra, the sum of both keys proves nothing: the
  // searches run on different arcs, and the best path may meet at a node that
  // one side reaches long before the other. A direction is only finished when
  // its own smallest key can no longer beat the best path.
  while (true) {
    const bool forward_open = !forward_.empty() && forward_.min_key() < best_;
    const bool backward_open = !backward_.empty() && backward_.min_key() < best_;
    if (!forward_open && !backward_open) return best_;
    if (forward_open &&
        (!backward_open || forward_.min_key() <= backward_.min_key())) {
      step(forward_, backward_, hierarchy_->up, hierarchy_->down);
    } else {
      step(backward_, forward_, hierarchy_->down, hierarchy_->up);
    }
  }
}

void Query::step(SearchSpace& space, const SearchSpace& other, const ArcTable& arcs,
                 const ArcTable& opposite_arcs) {
  const auto [distance, u] = space.pop();
  if (distance != space.distance(u)) return;  // out of date
  ++settled_;

  const std::uint64_t length = std::uint64_t{distance} + other.distance(u);
  if (length < best_) {
    best_ = static_cast<Weight>(length);
    meeting_ = u;
  }

  // Stall-on-demand: climbing can reach u by a detour. If going through a
  // higher node and back down to u is shorter, no shortest path climbs through
  // u this way, and its arcs need not be searched.
  for (const Arc& arc : opposite_arcs.of(u)) {
    if (std::uint64_t{space.distance(arc.higher)} + arc.weight < distance) return;
  }

  for (const Arc& arc : arcs.of(u)) {
    if (space.improve(arc.higher, std::uint64_t{distance} + arc.weight, u)) {
      space.push(space.distance(arc.higher), arc.higher);
    }
  }
}

std::vector<NodeId> Query::path() const {
  if (meeting_ == kInvalidNode) return {};
  std::vector<Rank> climb = forward_.trace_back(meeting_);
  std::ranges::reverse(climb);
  const std::vector<Rank> descent = backward_.trace_back(meeting_);

  std::vector<NodeId> nodes{hierarchy_->node_at[climb.front()]};
  for (std::size_t i = 1; i < climb.size(); ++i) {
    append_unpacked(climb[i - 1], climb[i], nodes);
  }
  for (std::size_t i = 1; i < descent.size(); ++i) {
    append_unpacked(descent[i - 1], descent[i], nodes);
  }
  return nodes;
}

/// Appends the nodes after `from` up to and including `to`. Uses its own stack
/// because shortcuts can be nested deeply.
void Query::append_unpacked(Rank from, Rank to, std::vector<NodeId>& nodes) const {
  std::vector<std::pair<Rank, Rank>> pending{{from, to}};
  while (!pending.empty()) {
    const auto [a, b] = pending.back();
    pending.pop_back();

    // An arc is stored at its lower end.
    const ArcTable& table = a < b ? hierarchy_->up : hierarchy_->down;
    const auto arcs = table.of(std::min(a, b));
    const auto arc = std::ranges::find(arcs, std::max(a, b), &Arc::higher);
    if (arc == arcs.end()) throw std::logic_error("hierarchy lacks an arc");
    const auto index = table.offsets[std::min(a, b)] +
                       static_cast<std::size_t>(arc - arcs.begin());
    const Rank middle = table.middle[index];

    if (middle == kInvalidNode) {
      nodes.push_back(hierarchy_->node_at[b]);
    } else {
      pending.emplace_back(middle, b);
      pending.emplace_back(a, middle);  // on top, so handled first
    }
  }
}

}  // namespace routing::ch
