#include "routing/ch/contraction.hpp"

#include <algorithm>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

#include "remaining_graph.hpp"
#include "witness_search.hpp"

namespace routing::ch {
namespace {

using RemainingArc = RemainingGraph::Arc;

struct Shortcut {
  NodeId from;
  NodeId to;
  Weight weight;
  std::uint32_t hops;
};

class Contractor {
 public:
  Contractor(const Graph& graph, const ContractionOptions& options)
      : num_nodes_(graph.num_nodes()),
        graph_(graph),
        witness_(graph_, num_nodes_, options.witness_settle_limit),
        level_(num_nodes_, 0),
        priority_(num_nodes_) {}

  Hierarchy run() {
    Hierarchy hierarchy;
    hierarchy.rank_of.resize(num_nodes_);
    hierarchy.node_at.reserve(num_nodes_);
    std::vector<std::vector<RemainingArc>> up;  // indexed by rank
    std::vector<std::vector<RemainingArc>> down;
    up.reserve(num_nodes_);
    down.reserve(num_nodes_);

    for (NodeId u = 0; u < num_nodes_; ++u) update_priority(u);

    while (!queue_.empty()) {
      const auto [priority, u] = queue_.top();
      queue_.pop();
      if (done(u) || priority != priority_[u]) continue;  // out of date

      find_shortcuts(u);
      // From now on every neighbour of u ranks higher than u, so these arcs
      // are exactly u's arcs in the hierarchy.
      auto [out, in] = graph_.remove(u);
      for (const Shortcut& s : shortcuts_) {
        graph_.add(s.from, s.to, s.weight, u, s.hops);
      }
      hierarchy.rank_of[u] = static_cast<Rank>(hierarchy.node_at.size());
      hierarchy.node_at.push_back(u);
      priority_[u] = kDone;

      neighbours_.clear();
      for (const RemainingArc& arc : out) neighbours_.push_back(arc.node);
      for (const RemainingArc& arc : in) neighbours_.push_back(arc.node);
      std::ranges::sort(neighbours_);
      const auto repeated = std::ranges::unique(neighbours_);
      neighbours_.erase(repeated.begin(), repeated.end());
      for (const NodeId v : neighbours_) {
        level_[v] = std::max(level_[v], level_[u] + 1);
        update_priority(v);
      }
      up.push_back(std::move(out));
      down.push_back(std::move(in));
    }

    hierarchy.up = to_table(up, hierarchy.rank_of);
    hierarchy.down = to_table(down, hierarchy.rank_of);
    return hierarchy;
  }

 private:
  static constexpr std::uint64_t kDone = ~std::uint64_t{0};

  [[nodiscard]] bool done(NodeId u) const { return priority_[u] == kDone; }

  /// Fills shortcuts_ with what contracting u would need.
  void find_shortcuts(NodeId u) {
    shortcuts_.clear();
    for (const RemainingArc& in : graph_.in(u)) {
      // One search from each predecessor covers all successors.
      std::uint64_t max_length = 0;
      bool has_target = false;
      for (const RemainingArc& out : graph_.out(u)) {
        if (out.node == in.node) continue;
        has_target = true;
        max_length = std::max(max_length, std::uint64_t{in.weight} + out.weight);
      }
      if (!has_target) continue;
      witness_.run(in.node, u, max_length);
      for (const RemainingArc& out : graph_.out(u)) {
        if (out.node == in.node) continue;
        const std::uint64_t length = std::uint64_t{in.weight} + out.weight;
        // Longer than any distance we can represent counts as no path.
        if (length >= kInfinity || witness_.distance(out.node) <= length) continue;
        shortcuts_.push_back({in.node, out.node, static_cast<Weight>(length),
                              in.hops + out.hops});
      }
    }
  }

  /// Lower means contracted earlier. Three goals, combined with equal weight:
  /// a low level spreads contraction evenly over the map and keeps the
  /// hierarchy flat; few new arcs per removed arc keep the graph sparse; few
  /// new hops per removed hop avoid shortcuts that stand for long detours.
  void update_priority(NodeId u) {
    find_shortcuts(u);
    std::uint64_t new_hops = 0;
    for (const Shortcut& s : shortcuts_) new_hops += s.hops;
    std::uint64_t old_hops = 0;
    for (const RemainingArc& arc : graph_.out(u)) old_hops += arc.hops;
    for (const RemainingArc& arc : graph_.in(u)) old_hops += arc.hops;
    const std::uint64_t old_arcs = graph_.out(u).size() + graph_.in(u).size();

    constexpr std::uint64_t kScale = 1000;  // keeps fractions in integers
    std::uint64_t priority = kScale * level_[u];
    if (old_arcs > 0) {
      priority += kScale * shortcuts_.size() / old_arcs + kScale * new_hops / old_hops;
    }
    priority_[u] = priority;
    queue_.emplace(priority, u);
  }

  static ArcTable to_table(const std::vector<std::vector<RemainingArc>>& arcs_of,
                           const std::vector<Rank>& rank_of) {
    ArcTable table;
    std::size_t total = 0;
    for (const auto& arcs : arcs_of) total += arcs.size();
    table.offsets.reserve(arcs_of.size() + 1);
    table.arcs.reserve(total);
    table.middle.reserve(total);
    for (const auto& arcs : arcs_of) {
      for (const RemainingArc& arc : arcs) {
        table.arcs.push_back({rank_of[arc.node], arc.weight});
        table.middle.push_back(arc.middle == kInvalidNode ? kInvalidNode
                                                          : rank_of[arc.middle]);
      }
      table.offsets.push_back(static_cast<EdgeId>(table.arcs.size()));
    }
    return table;
  }

  using QueueEntry = std::pair<std::uint64_t, NodeId>;

  std::size_t num_nodes_;
  RemainingGraph graph_;
  WitnessSearch witness_;
  std::vector<std::uint32_t> level_;
  std::vector<std::uint64_t> priority_;
  std::priority_queue<QueueEntry, std::vector<QueueEntry>, std::greater<>> queue_;
  std::vector<Shortcut> shortcuts_;
  std::vector<NodeId> neighbours_;
};

}  // namespace

Hierarchy contract(const Graph& graph, const ContractionOptions& options) {
  return Contractor(graph, options).run();
}

}  // namespace routing::ch
