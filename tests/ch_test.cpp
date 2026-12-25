#include <gtest/gtest.h>
#include <unistd.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "graph_test_utils.hpp"
#include "routing/ch/contraction.hpp"
#include "routing/ch/hierarchy_io.hpp"
#include "routing/ch/query.hpp"
#include "routing/dijkstra.hpp"

namespace routing::ch {
namespace {

using testing_utils::random_below;
using testing_utils::random_graph;

/// Grid of two-way streets with random weights, shaped more like a city than a
/// uniformly random graph is.
Graph grid(std::mt19937& rng, NodeId side) {
  std::vector<Edge> edges;
  for (NodeId row = 0; row < side; ++row) {
    for (NodeId column = 0; column < side; ++column) {
      const NodeId u = row * side + column;
      const auto connect = [&](NodeId v) {
        edges.push_back({u, v, 1 + random_below(rng, 100)});
        if (random_below(rng, 5)) edges.push_back({v, u, 1 + random_below(rng, 100)});
      };
      if (column + 1 < side) connect(u + 1);
      if (row + 1 < side) connect(u + side);
    }
  }
  return Graph::from_edges(side * side, edges);
}

void expect_all_pairs_correct(const Graph& graph, const Hierarchy& hierarchy) {
  Dijkstra dijkstra(graph);
  Query query(hierarchy);
  for (NodeId s = 0; s < graph.num_nodes(); ++s) {
    const auto expected = dijkstra.all_distances(s);
    for (NodeId t = 0; t < graph.num_nodes(); ++t) {
      ASSERT_NO_FATAL_FAILURE(
          testing_utils::expect_correct(graph, query, s, t, expected[t]));
    }
  }
}

TEST(ContractionHierarchy, EmptyGraph) {
  const Hierarchy hierarchy = contract(Graph{});
  EXPECT_EQ(hierarchy.num_nodes(), 0u);
  EXPECT_EQ(hierarchy.num_arcs(), 0u);
}

TEST(ContractionHierarchy, AllPairsOnRandomGraphs) {
  std::mt19937 rng(7);
  for (int round = 0; round < 300; ++round) {
    const Graph graph = random_graph(rng, 30, round % 2 ? 1000 : 3);
    // A search that gives up at once must cost speed, never correctness.
    const std::size_t limits[] = {0, 1, 3, 500};
    const Hierarchy hierarchy =
        contract(graph, {.witness_settle_limit = limits[round % 4]});
    ASSERT_NO_FATAL_FAILURE(expect_all_pairs_correct(graph, hierarchy));
  }
}

TEST(ContractionHierarchy, AllPairsOnGrid) {
  std::mt19937 rng(8);
  const Graph graph = grid(rng, 15);
  ASSERT_NO_FATAL_FAILURE(expect_all_pairs_correct(graph, contract(graph)));
}

TEST(ContractionHierarchy, HugeWeightsDoNotWrapAround) {
  std::mt19937 rng(9);
  for (int round = 0; round < 50; ++round) {
    const Graph graph = random_graph(rng, 20, kInfinity - 1);
    ASSERT_NO_FATAL_FAILURE(expect_all_pairs_correct(graph, contract(graph)));
  }
}

TEST(ContractionHierarchy, StructureIsValid) {
  std::mt19937 rng(10);
  const Graph graph = grid(rng, 20);
  const Hierarchy hierarchy = contract(graph);
  std::vector<NodeId> nodes = hierarchy.node_at;
  std::ranges::sort(nodes);
  for (NodeId u = 0; u < graph.num_nodes(); ++u) {
    ASSERT_EQ(nodes[u], u);
    ASSERT_EQ(hierarchy.node_at[hierarchy.rank_of[u]], u);
  }
  for (const ArcTable* table : {&hierarchy.up, &hierarchy.down}) {
    for (Rank u = 0; u < hierarchy.num_nodes(); ++u) {
      for (const Arc& arc : table->of(u)) ASSERT_GT(arc.higher, u);
    }
  }
  EXPECT_GT(hierarchy.num_shortcuts(), 0u);
}

TEST(ContractionHierarchy, WitnessMakesShortcutUnnecessary) {
  // A triangle whose sides are all shorter than going round the other way.
  std::vector<Edge> edges;
  for (NodeId u = 0; u < 3; ++u) {
    for (NodeId v = 0; v < 3; ++v) {
      if (u != v) edges.push_back({u, v, 10});
    }
  }
  const Graph graph = Graph::from_edges(3, edges);
  EXPECT_EQ(contract(graph).num_shortcuts(), 0u);
}

TEST(ContractionHierarchy, QueryRejectsUnknownNodes) {
  const Hierarchy hierarchy = contract(Graph::from_edges(2, {}));
  Query query(hierarchy);
  EXPECT_THROW(query.query(0, 2), std::out_of_range);
  EXPECT_THROW(query.query(2, 0), std::out_of_range);
}

class HierarchyIo : public testing::Test {
 protected:
  std::filesystem::path file_ = std::filesystem::path(testing::TempDir()) /
                                ("hierarchy_io_" + std::to_string(getpid()) + ".ch");
  void TearDown() override { std::filesystem::remove(file_); }
};

TEST_F(HierarchyIo, RoundTrip) {
  std::mt19937 rng(11);
  const Graph graph = grid(rng, 10);
  const Hierarchy hierarchy = contract(graph);
  save_hierarchy(hierarchy, graph, file_);
  EXPECT_EQ(load_hierarchy(file_, graph), hierarchy);
}

TEST_F(HierarchyIo, RejectsAnotherGraph) {
  std::mt19937 rng(12);
  const Graph graph = grid(rng, 5);
  save_hierarchy(contract(graph), graph, file_);
  EXPECT_THROW((void)load_hierarchy(file_, grid(rng, 5)), std::runtime_error);
}

TEST_F(HierarchyIo, RejectsTruncationAndSurvivesCorruption) {
  std::mt19937 rng(13);
  const Graph graph = grid(rng, 3);
  save_hierarchy(contract(graph), graph, file_);
  std::ifstream in(file_, std::ios::binary);
  const std::string bytes{std::istreambuf_iterator<char>(in), {}};
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    std::ofstream(file_, std::ios::binary) << bytes.substr(0, i);
    EXPECT_THROW((void)load_hierarchy(file_, graph), std::runtime_error) << i;

    std::string corrupt = bytes;
    corrupt[i] = static_cast<char>(~corrupt[i]);
    std::ofstream(file_, std::ios::binary) << corrupt;
    try {
      (void)load_hierarchy(file_, graph);
    } catch (const std::runtime_error&) {
    }
  }
}

}  // namespace
}  // namespace routing::ch
