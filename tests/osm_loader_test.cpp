#include "routing/osm_loader.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <stdexcept>
#include <vector>

namespace routing {
namespace {

const std::filesystem::path kData = TEST_DATA_DIR;

// Nodes of small.osm that should survive, in OSM id order: 1, 2, 3, 4.
constexpr Coordinate kNode5{10'000, 10'000};
constexpr Coordinate kNode6{10'000, 20'000};

TEST(OsmLoader, SplitsWaysAtJunctions) {
  LoadStats stats;
  const RoadNetwork network = load_osm(kData / "small.osm", &stats);

  EXPECT_EQ(stats.drivable_ways, 4u);  // the footway is ignored
  EXPECT_EQ(stats.missing_nodes, 1u);
  EXPECT_EQ(stats.junctions, 6u);          // 1, 2, 3, 4, 8, 9
  EXPECT_EQ(stats.directed_segments, 9u);  // 3 * 2 street, 1 detour, 2 island

  EXPECT_EQ(network.coordinates,
            (std::vector<Coordinate>{{0, 0}, {0, 10'000}, {0, 20'000}, {0, 30'000}}));
  // 1-2, 2-1, 2-3, 3-2, 3-4, 4-3. The one-way detour 2 -> 3 is three times as
  // long at twice the speed, so the direct street wins.
  const Weight w = travel_time(distance_m({0, 0}, {0, 10'000}), 36);
  const std::vector<Edge> expected{{0, 1, w}, {1, 0, w}, {1, 2, w},
                                   {2, 1, w}, {2, 3, w}, {3, 2, w}};
  EXPECT_EQ(network.graph, Graph::from_edges(4, expected));
  EXPECT_TRUE(network.shape_points.empty());
}

TEST(OsmLoader, KeepsBendsAsShapePoints) {
  const RoadNetwork network = load_osm(kData / "bend.osm");
  ASSERT_EQ(network.graph.num_nodes(), 2u);
  ASSERT_EQ(network.graph.num_edges(), 2u);
  const auto there = network.shape(0);
  const auto back = network.shape(1);
  EXPECT_EQ(std::vector(there.begin(), there.end()),
            (std::vector<Coordinate>{kNode5, kNode6}));
  EXPECT_EQ(std::vector(back.begin(), back.end()),
            (std::vector<Coordinate>{kNode6, kNode5}));

  const double length = distance_m({0, 10'000}, kNode5) + distance_m(kNode5, kNode6) +
                        distance_m(kNode6, {0, 20'000});
  EXPECT_EQ(network.graph.weight(0), travel_time(length, 72));
}

TEST(OsmLoader, FileWithoutRoadsGivesEmptyNetwork) {
  EXPECT_EQ(load_osm(kData / "no_roads.osm"), RoadNetwork{});
}

TEST(OsmLoader, BadFilesThrow) {
  EXPECT_THROW((void)load_osm(kData / "does_not_exist.osm"), std::runtime_error);
  EXPECT_THROW((void)load_osm(kData / "malformed.osm"), std::runtime_error);
}

}  // namespace
}  // namespace routing
