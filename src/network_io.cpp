#include "routing/network_io.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "binary_io.hpp"

namespace routing {
namespace {

constexpr binary::Magic kMagic{'R', 'O', 'A', 'D', 'N', 'E', 'T', '\0'};
constexpr std::uint32_t kVersion = 1;

}  // namespace

void save_network(const RoadNetwork& network, const std::filesystem::path& file) {
  std::ofstream out = binary::create(file, kMagic, kVersion);
  binary::write_value(out, network.max_speed_kmh);
  binary::write_array(out, network.graph.offsets());
  binary::write_array(out, network.graph.targets());
  binary::write_array(out, network.graph.weights());
  binary::write_array(out, std::span(network.coordinates));
  binary::write_array(out, std::span(network.shape_offsets));
  binary::write_array(out, std::span(network.shape_points));
  binary::finish(out, file);
}

RoadNetwork load_network(const std::filesystem::path& file) {
  binary::Input in(file);
  in.expect_header(kMagic, kVersion);

  RoadNetwork network;
  network.max_speed_kmh = in.value<double>();
  auto offsets = in.array<EdgeId>();
  auto targets = in.array<NodeId>();
  auto weights = in.array<Weight>();
  network.coordinates = in.array<Coordinate>();
  network.shape_offsets = in.array<std::uint32_t>();
  network.shape_points = in.array<Coordinate>();
  in.expect_end();

  try {
    network.graph =
        Graph::from_csr(std::move(offsets), std::move(targets), std::move(weights));
  } catch (const std::invalid_argument& error) {
    in.fail(error.what());
  }
  const auto& shape_offsets = network.shape_offsets;
  if (network.coordinates.size() != network.graph.num_nodes() ||
      shape_offsets.size() != network.graph.num_edges() + 1 ||
      shape_offsets.front() != 0 ||
      shape_offsets.back() != network.shape_points.size() ||
      !std::ranges::is_sorted(shape_offsets) ||
      !std::isfinite(network.max_speed_kmh) || network.max_speed_kmh < 0) {
    in.fail("inconsistent road network");
  }
  return network;
}

}  // namespace routing
