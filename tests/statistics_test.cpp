#include "statistics.hpp"

#include <gtest/gtest.h>

#include <numeric>
#include <stdexcept>
#include <vector>

namespace routing::bench {
namespace {

TEST(Percentile, UsesNearestRank) {
  std::vector<double> samples(1000);
  std::iota(samples.rbegin(), samples.rend(), 1.0);  // 1000, 999, ..., 1
  EXPECT_EQ(percentile(samples, 50), 500);
  EXPECT_EQ(percentile(samples, 99), 990);
  EXPECT_EQ(percentile(samples, 100), 1000);
  EXPECT_EQ(percentile({7}, 99), 7);
  EXPECT_EQ(percentile({3, 1, 2}, 50), 2);
}

TEST(Percentile, RejectsBadInput) {
  EXPECT_THROW((void)percentile({}, 50), std::invalid_argument);
  EXPECT_THROW((void)percentile({1}, 0), std::invalid_argument);
  EXPECT_THROW((void)percentile({1}, 101), std::invalid_argument);
}

TEST(Mean, Averages) { EXPECT_EQ(mean({1, 2, 6}), 3); }

}  // namespace
}  // namespace routing::bench
