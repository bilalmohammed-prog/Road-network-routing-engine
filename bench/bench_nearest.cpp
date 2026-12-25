// Measures k-d tree lookups for uniformly random locations in the bounding box
// of a network, and checks a sample of them against a linear scan.

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <limits>
#include <random>
#include <stdexcept>
#include <vector>

#include "routing/kd_tree.hpp"
#include "routing/network_io.hpp"
#include "statistics.hpp"

int main(int argc, char** argv) {
  using Clock = std::chrono::steady_clock;
  using Microseconds = std::chrono::duration<double, std::micro>;
  constexpr std::size_t kLookups = 100'000;
  constexpr std::size_t kChecked = 100;

  if (argc != 2) {
    std::fprintf(stderr, "usage: %s <file.graph>\n", argv[0]);
    return 2;
  }
  try {
    const routing::RoadNetwork network = routing::load_network(argv[1]);
    const auto& points = network.coordinates;
    if (points.empty()) throw std::runtime_error("the graph is empty");

    const auto build_start = Clock::now();
    const routing::KdTree tree(points);
    const std::chrono::duration<double> build_time = Clock::now() - build_start;

    const auto [south, north] = std::ranges::minmax(points, {}, &routing::Coordinate::lat_e7);
    const auto [west, east] = std::ranges::minmax(points, {}, &routing::Coordinate::lon_e7);
    std::mt19937_64 rng(42);
    std::uniform_int_distribution<std::int32_t> lat(south.lat_e7, north.lat_e7);
    std::uniform_int_distribution<std::int32_t> lon(west.lon_e7, east.lon_e7);

    std::vector<double> times;
    times.reserve(kLookups);
    for (std::size_t i = 0; i < kLookups; ++i) {
      const routing::Coordinate location{lat(rng), lon(rng)};
      const auto start = Clock::now();
      const auto nearest = tree.nearest(location);
      times.push_back(Microseconds(Clock::now() - start).count());

      if (i >= kChecked) continue;
      double expected = std::numeric_limits<double>::infinity();
      for (const auto& p : points) {
        expected = std::min(expected, routing::distance_m(p, location));
      }
      if (routing::distance_m(points[nearest->index], location) > expected + 1e-3) {
        throw std::runtime_error("k-d tree missed the nearest point");
      }
    }
    std::printf("%zu points, %zu lookups: build %.3f s, median %.2f us, p99 %.2f us, "
                "%.2f MiB\n",
                points.size(), kLookups, build_time.count(),
                routing::bench::percentile(times, 50),
                routing::bench::percentile(times, 99),
                static_cast<double>(tree.memory_bytes()) / (1024 * 1024));
  } catch (const std::exception& error) {
    std::fprintf(stderr, "error: %s\n", error.what());
    return 1;
  }
}
