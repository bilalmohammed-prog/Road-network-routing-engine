#include "routing/ch/hierarchy_io.hpp"

#include <algorithm>

#include "binary_io.hpp"

namespace routing::ch {
namespace {

constexpr binary::Magic kMagic{'R', 'O', 'A', 'D', 'C', 'H', '\0', '\0'};
constexpr std::uint32_t kVersion = 1;

/// 64-bit FNV-1a over 32-bit words. Catches mix-ups, not deliberate tampering.
std::uint64_t fingerprint(const Graph& graph) {
  std::uint64_t hash = 0xcbf29ce484222325;
  const auto add = [&](std::span<const std::uint32_t> words) {
    for (const std::uint32_t word : words) hash = (hash ^ word) * 0x100000001b3;
  };
  add(graph.offsets());
  add(graph.targets());
  add(graph.weights());
  return hash;
}

void write_table(std::ofstream& out, const ArcTable& table) {
  binary::write_array(out, std::span(table.offsets));
  binary::write_array(out, std::span(table.arcs));
  binary::write_array(out, std::span(table.middle));
}

ArcTable read_table(binary::Input& in, std::size_t num_nodes) {
  ArcTable table;
  table.offsets = in.array<EdgeId>();
  table.arcs = in.array<Arc>();
  table.middle = in.array<Rank>();
  if (table.offsets.size() != num_nodes + 1 || table.offsets.front() != 0 ||
      table.offsets.back() != table.arcs.size() ||
      table.middle.size() != table.arcs.size() ||
      !std::ranges::is_sorted(table.offsets)) {
    in.fail("inconsistent hierarchy");
  }
  for (Rank u = 0; u < num_nodes; ++u) {
    for (EdgeId i = table.offsets[u]; i < table.offsets[u + 1]; ++i) {
      // Arcs must climb, and a shortcut must skip a node below both its ends.
      // The latter also guarantees that unpacking terminates.
      if (table.arcs[i].higher <= u || table.arcs[i].higher >= num_nodes ||
          (table.middle[i] != kInvalidNode && table.middle[i] >= u)) {
        in.fail("inconsistent hierarchy");
      }
    }
  }
  return table;
}

}  // namespace

void save_hierarchy(const Hierarchy& hierarchy, const Graph& graph,
                    const std::filesystem::path& file) {
  std::ofstream out = binary::create(file, kMagic, kVersion);
  binary::write_value(out, fingerprint(graph));
  binary::write_array(out, std::span(hierarchy.node_at));
  write_table(out, hierarchy.up);
  write_table(out, hierarchy.down);
  binary::finish(out, file);
}

Hierarchy load_hierarchy(const std::filesystem::path& file, const Graph& graph) {
  binary::Input in(file);
  in.expect_header(kMagic, kVersion);
  if (in.value<std::uint64_t>() != fingerprint(graph)) {
    in.fail("hierarchy was built from a different graph");
  }

  Hierarchy hierarchy;
  hierarchy.node_at = in.array<NodeId>();
  const std::size_t n = graph.num_nodes();
  if (hierarchy.node_at.size() != n) in.fail("inconsistent hierarchy");
  hierarchy.rank_of.assign(n, kInvalidNode);
  for (Rank r = 0; r < n; ++r) {
    const NodeId u = hierarchy.node_at[r];
    if (u >= n || hierarchy.rank_of[u] != kInvalidNode) in.fail("inconsistent hierarchy");
    hierarchy.rank_of[u] = r;
  }
  hierarchy.up = read_table(in, n);
  hierarchy.down = read_table(in, n);
  in.expect_end();
  return hierarchy;
}

}  // namespace routing::ch
