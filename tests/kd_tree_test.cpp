#include "routing/kd_tree.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <limits>
#include <random>
#include <vector>

#include "graph_test_utils.hpp"

namespace routing {
namespace {

using testing_utils::random_below;

double brute_force(const std::vector<Coordinate>& points, Coordinate location) {
  double best = std::numeric_limits<double>::infinity();
  for (const Coordinate p : points) best = std::min(best, distance_m(p, location));
  return best;
}

TEST(KdTree, EmptyTreeFindsNothing) {
  EXPECT_FALSE(KdTree{}.nearest({0, 0}));
  EXPECT_FALSE(KdTree(std::vector<Coordinate>{}).nearest({0, 0}));
}

TEST(KdTree, SinglePointAndDuplicates) {
  const std::vector<Coordinate> points(5, Coordinate{10, 10});
  const auto nearest = KdTree(points).nearest({10, 10});
  ASSERT_TRUE(nearest);
  EXPECT_LT(nearest->index, 5u);
  EXPECT_NEAR(nearest->distance_m, 0, 1e-6);
}

TEST(KdTree, FindsNeighboursAcrossTheDateLine) {
  const std::vector<Coordinate> points{{0, 1'799'999'000}, {0, 1'700'000'000}};
  EXPECT_EQ(KdTree(points).nearest({0, -1'799'999'000})->index, 0u);
}

TEST(KdTree, MatchesBruteForceFromCityToGlobe) {
  std::mt19937 rng(14);
  for (int round = 0; round < 100; ++round) {
    const bool globe = round % 2;
    const auto random_point = [&]() -> Coordinate {
      if (globe) {
        return {static_cast<std::int32_t>(random_below(rng, 1'800'000'000)) - 900'000'000,
                static_cast<std::int32_t>(random_below(rng, 3'600'000'000)  - 1'800'000'000u)};
      }
      return {525'000'000 + static_cast<std::int32_t>(random_below(rng, 1'000'000)),
              134'000'000 + static_cast<std::int32_t>(random_below(rng, 1'000'000))};
    };
    std::vector<Coordinate> points(1 + random_below(rng, 200));
    for (Coordinate& p : points) p = random_point();
    const KdTree tree(points);
    for (int i = 0; i < 100; ++i) {
      const Coordinate location = random_point();
      const auto nearest = tree.nearest(location);
      ASSERT_TRUE(nearest);
      // Compare distances, not indices: two points can be equally close.
      const double expected = brute_force(points, location);
      ASSERT_NEAR(distance_m(points[nearest->index], location), expected, 1e-3);
      ASSERT_NEAR(nearest->distance_m, expected, 1e-3 + expected * 1e-6);
    }
  }
}

}  // namespace
}  // namespace routing
