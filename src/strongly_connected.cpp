#include "routing/strongly_connected.hpp"

#include <algorithm>

namespace routing {

StronglyConnectedComponents strongly_connected_components(const Graph& graph) {
  struct Frame {
    NodeId node;
    EdgeId next_edge;
  };

  const std::size_t n = graph.num_nodes();
  const auto offsets = graph.offsets();

  StronglyConnectedComponents result;
  result.component.assign(n, kInvalidNode);

  std::vector<NodeId> index(n, kInvalidNode);  // order of discovery
  std::vector<NodeId> low(n, 0);  // smallest index known to be reachable
  std::vector<NodeId> open;       // discovered, not yet in a component
  std::vector<Frame> call_stack;
  NodeId next_index = 0;

  const auto discover = [&](NodeId u) {
    index[u] = low[u] = next_index++;
    open.push_back(u);
    call_stack.push_back({u, offsets[u]});
  };

  for (NodeId root = 0; root < n; ++root) {
    if (index[root] != kInvalidNode) continue;
    discover(root);

    while (!call_stack.empty()) {
      Frame& frame = call_stack.back();
      const NodeId u = frame.node;

      if (frame.next_edge < offsets[u + 1]) {
        const NodeId v = graph.target(frame.next_edge++);
        if (index[v] == kInvalidNode) {
          discover(v);  // invalidates `frame`
        } else if (result.component[v] == kInvalidNode) {
          low[u] = std::min(low[u], index[v]);
        }
        continue;
      }

      call_stack.pop_back();
      if (!call_stack.empty()) {
        const NodeId parent = call_stack.back().node;
        low[parent] = std::min(low[parent], low[u]);
      }
      if (low[u] == index[u]) {  // u is the first node of its component
        const auto id = static_cast<NodeId>(result.sizes.size());
        std::size_t size = 0;
        NodeId v = kInvalidNode;
        do {
          v = open.back();
          open.pop_back();
          result.component[v] = id;
          ++size;
        } while (v != u);
        result.sizes.push_back(size);
      }
    }
  }
  return result;
}

}  // namespace routing
