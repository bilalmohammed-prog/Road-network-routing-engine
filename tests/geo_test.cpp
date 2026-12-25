#include "routing/geo.hpp"

#include <gtest/gtest.h>

namespace routing {
namespace {

TEST(Distance, OneDegreeOfLatitude) {
  EXPECT_NEAR(distance_m({0, 0}, {10'000'000, 0}), 111'195, 1);
}

TEST(Distance, LongitudeShrinksWithLatitude) {
  // cos(60 degrees) = 0.5
  EXPECT_NEAR(distance_m({600'000'000, 0}, {600'000'000, 100'000}), 555.97, 0.1);
}

TEST(Distance, SymmetricAndZeroForSamePoint) {
  const Coordinate a{437'384'000, 74'246'000};
  const Coordinate b{437'311'000, 74'197'000};
  EXPECT_DOUBLE_EQ(distance_m(a, b), distance_m(b, a));
  EXPECT_EQ(distance_m(a, a), 0);
}

}  // namespace
}  // namespace routing
