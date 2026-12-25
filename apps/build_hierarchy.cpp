// Preprocesses a road network into a contraction hierarchy.

#include <chrono>
#include <cstdio>
#include <exception>

#include "routing/ch/contraction.hpp"
#include "routing/ch/hierarchy_io.hpp"
#include "routing/network_io.hpp"

int main(int argc, char** argv) {
  if (argc != 3) {
    std::fprintf(stderr, "usage: %s <input.graph> <output.ch>\n", argv[0]);
    return 2;
  }
  try {
    const routing::RoadNetwork network = routing::load_network(argv[1]);
    const auto start = std::chrono::steady_clock::now();
    const routing::ch::Hierarchy hierarchy = routing::ch::contract(network.graph);
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
    routing::ch::save_hierarchy(hierarchy, network.graph, argv[2]);

    std::printf("nodes               %zu\n", hierarchy.num_nodes());
    std::printf("graph edges         %zu\n", network.graph.num_edges());
    std::printf("hierarchy arcs      %zu\n", hierarchy.num_arcs());
    std::printf("of which shortcuts  %zu\n", hierarchy.num_shortcuts());
    std::printf("contraction time    %.2f s\n", elapsed.count());
    std::printf("hierarchy memory    %.2f MiB\n",
                static_cast<double>(hierarchy.memory_bytes()) / (1024 * 1024));
  } catch (const std::exception& error) {
    std::fprintf(stderr, "error: %s\n", error.what());
    return 1;
  }
}
