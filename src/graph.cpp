#include "routing/graph.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace routing {

Graph Graph::from_edges(std::size_t num_nodes, std::span<const Edge> edges) {
  if (num_nodes >= kInvalidNode || edges.size() >= kInvalidEdge) {
    throw std::invalid_argument("graph too large for 32-bit ids");
  }

  Graph graph;
  graph.offsets_.assign(num_nodes + 1, 0);
  graph.targets_.resize(edges.size());
  graph.weights_.resize(edges.size());

  // Count the out-degree of u in offsets[u + 1].
  for (const Edge& edge : edges) {
    if (edge.source >= num_nodes || edge.target >= num_nodes) {
      throw std::invalid_argument("edge endpoint out of range");
    }
    ++graph.offsets_[edge.source + 1];
  }
  // A prefix sum turns the counts into start positions.
  for (std::size_t u = 0; u < num_nodes; ++u) {
    graph.offsets_[u + 1] += graph.offsets_[u];
  }
  // Put each edge into the next free slot of its source.
  std::vector<EdgeId> next(graph.offsets_.begin(), graph.offsets_.end() - 1);
  for (const Edge& edge : edges) {
    const EdgeId slot = next[edge.source]++;
    graph.targets_[slot] = edge.target;
    graph.weights_[slot] = edge.weight;
  }
  return graph;
}

Graph Graph::from_csr(std::vector<EdgeId> offsets, std::vector<NodeId> targets,
                      std::vector<Weight> weights) {
  if (offsets.empty() || offsets.front() != 0 ||
      offsets.back() != targets.size() || targets.size() != weights.size() ||
      !std::ranges::is_sorted(offsets)) {
    throw std::invalid_argument("inconsistent CSR arrays");
  }
  const std::size_t num_nodes = offsets.size() - 1;
  if (std::ranges::any_of(targets, [&](NodeId v) { return v >= num_nodes; })) {
    throw std::invalid_argument("CSR target out of range");
  }
  Graph graph;
  graph.offsets_ = std::move(offsets);
  graph.targets_ = std::move(targets);
  graph.weights_ = std::move(weights);
  return graph;
}

void Graph::check_node(NodeId u) const {
  if (u >= num_nodes()) throw std::out_of_range("unknown node id");
}

Graph Graph::reversed() const {
  std::vector<Edge> edges;
  edges.reserve(num_edges());
  for (NodeId u = 0; u < num_nodes(); ++u) {
    for (const EdgeId e : out_edges(u)) {
      edges.push_back({target(e), u, weight(e)});
    }
  }
  return from_edges(num_nodes(), edges);
}

std::size_t Graph::memory_bytes() const {
  return offsets_.size() * sizeof(EdgeId) + targets_.size() * sizeof(NodeId) +
         weights_.size() * sizeof(Weight);
}

std::optional<std::uint64_t> path_length(const Graph& graph,
                                         std::span<const NodeId> path) {
  std::uint64_t total = 0;
  for (std::size_t i = 1; i < path.size(); ++i) {
    std::optional<Weight> best;
    for (const EdgeId e : graph.out_edges(path[i - 1])) {
      if (graph.target(e) == path[i] && (!best || graph.weight(e) < *best)) {
        best = graph.weight(e);
      }
    }
    if (!best) return std::nullopt;
    total += *best;
  }
  return total;
}

}  // namespace routing
