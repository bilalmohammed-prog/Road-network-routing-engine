#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace routing::bench {

/// Nearest-rank percentile, 0 < p <= 100: the smallest sample that is at least
/// as large as p percent of all samples. Always returns a measured value.
inline double percentile(std::vector<double> samples, double p) {
  if (samples.empty() || !(p > 0) || p > 100) {
    throw std::invalid_argument("percentile needs samples and 0 < p <= 100");
  }
  const auto rank = static_cast<std::size_t>(
      std::ceil(p * static_cast<double>(samples.size()) / 100));
  const auto nth = samples.begin() + static_cast<std::ptrdiff_t>(rank - 1);
  std::ranges::nth_element(samples, nth);
  return *nth;
}

inline double mean(const std::vector<double>& samples) {
  if (samples.empty()) throw std::invalid_argument("mean needs samples");
  return std::accumulate(samples.begin(), samples.end(), 0.0) /
         static_cast<double>(samples.size());
}

}  // namespace routing::bench
