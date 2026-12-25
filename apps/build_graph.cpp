// Converts an OpenStreetMap extract into a binary road network.

#include <sys/resource.h>

#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>

#include "routing/network_io.hpp"
#include "routing/osm_loader.hpp"

namespace {

template <typename F>
double seconds(F&& work) {
  const auto start = std::chrono::steady_clock::now();
  work();
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

double peak_memory_mib() {
  rusage usage{};
  getrusage(RUSAGE_SELF, &usage);
  return static_cast<double>(usage.ru_maxrss) / 1024;  // Linux reports KiB
}

double mib(std::size_t bytes) { return static_cast<double>(bytes) / (1024 * 1024); }

}  // namespace

int main(int argc, char** argv) {
  if (argc != 3) {
    std::fprintf(stderr, "usage: %s <input.osm.pbf> <output.graph>\n", argv[0]);
    return 2;
  }
  try {
    const std::filesystem::path input = argv[1];
    const std::filesystem::path output = argv[2];

    routing::LoadStats stats;
    routing::RoadNetwork network;
    const double parse_s = seconds([&] { network = routing::load_osm(input, &stats); });
    const double parse_peak = peak_memory_mib();
    if (network.graph.num_nodes() == 0) {
      std::fprintf(stderr, "error: no routable roads in %s\n", argv[1]);
      return 1;
    }
    const double save_s = seconds([&] { routing::save_network(network, output); });

    routing::RoadNetwork reloaded;
    const double load_s = seconds([&] { reloaded = routing::load_network(output); });
    if (reloaded != network) {
      std::fprintf(stderr, "error: %s does not match what was written\n", argv[2]);
      return 1;
    }

    std::printf("drivable ways       %zu\n", stats.drivable_ways);
    std::printf("missing nodes       %zu\n", stats.missing_nodes);
    std::printf("junctions found     %zu\n", stats.junctions);
    std::printf("directed segments   %zu\n", stats.directed_segments);
    std::printf("graph nodes         %zu\n", network.graph.num_nodes());
    std::printf("graph edges         %zu\n", network.graph.num_edges());
    std::printf("shape points        %zu\n", network.shape_points.size());
    std::printf("max speed           %.1f km/h\n", network.max_speed_kmh);
    std::printf("OSM build time      %.3f s\n", parse_s);
    std::printf("OSM build peak RSS  %.1f MiB\n", parse_peak);
    std::printf("save time           %.3f s\n", save_s);
    std::printf("binary load time    %.3f s\n", load_s);
    std::printf("CSR memory          %.2f MiB\n", mib(network.graph.memory_bytes()));
    std::printf("network memory      %.2f MiB\n", mib(network.memory_bytes()));
  } catch (const std::exception& error) {
    std::fprintf(stderr, "error: %s\n", error.what());
    return 1;
  }
}
