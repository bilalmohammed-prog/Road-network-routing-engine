#pragma once

#include <cstddef>
#include <optional>
#include <ranges>
#include <span>
#include <vector>

#include "routing/types.hpp"

namespace routing {

struct Edge {
  NodeId source = kInvalidNode;
  NodeId target = kInvalidNode;
  Weight weight = 0;

  friend bool operator==(const Edge&, const Edge&) = default;
};

/// Immutable directed graph in compressed sparse row form.
///
/// The edges leaving node u have the consecutive ids
/// offsets[u] .. offsets[u + 1] - 1, so scanning them reads adjacent memory:
///
///   for (EdgeId e : graph.out_edges(u)) relax(graph.target(e), graph.weight(e));
class Graph {
 public:
  Graph() = default;

  /// Builds the graph with a counting sort in O(nodes + edges). The sort is
  /// stable: edges sharing a source keep their input order.
  /// Throws std::invalid_argument if an endpoint is out of range.
  static Graph from_edges(std::size_t num_nodes, std::span<const Edge> edges);

  /// Adopts existing CSR arrays; throws std::invalid_argument if inconsistent.
  static Graph from_csr(std::vector<EdgeId> offsets, std::vector<NodeId> targets,
                        std::vector<Weight> weights);

  [[nodiscard]] std::size_t num_nodes() const { return offsets_.size() - 1; }
  [[nodiscard]] std::size_t num_edges() const { return targets_.size(); }

  /// Ids of the edges leaving u. Requires u < num_nodes().
  [[nodiscard]] auto out_edges(NodeId u) const {
    return std::views::iota(offsets_[u], offsets_[u + 1]);
  }
  [[nodiscard]] std::size_t out_degree(NodeId u) const {
    return offsets_[u + 1] - offsets_[u];
  }
  [[nodiscard]] NodeId target(EdgeId e) const { return targets_[e]; }
  [[nodiscard]] Weight weight(EdgeId e) const { return weights_[e]; }

  /// Throws std::out_of_range unless u < num_nodes().
  void check_node(NodeId u) const;

  /// Graph with every edge flipped, for searching backwards from a target.
  /// Its edge ids are unrelated to the ids in this graph.
  [[nodiscard]] Graph reversed() const;

  [[nodiscard]] std::span<const EdgeId> offsets() const { return offsets_; }
  [[nodiscard]] std::span<const NodeId> targets() const { return targets_; }
  [[nodiscard]] std::span<const Weight> weights() const { return weights_; }

  /// Bytes used by the three arrays.
  [[nodiscard]] std::size_t memory_bytes() const;

  friend bool operator==(const Graph&, const Graph&) = default;

 private:
  std::vector<EdgeId> offsets_{0};  // num_nodes + 1 entries
  std::vector<NodeId> targets_;
  std::vector<Weight> weights_;
};

/// Length of a node path using the cheapest edge at each step, or nullopt if
/// two consecutive nodes are not connected.
[[nodiscard]] std::optional<std::uint64_t> path_length(const Graph& graph,
                                                       std::span<const NodeId> path);

}  // namespace routing
