#include "routing/road_network.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <tuple>

#include "routing/strongly_connected.hpp"

namespace routing {
namespace {

struct Candidate {
  Edge edge;
  std::uint32_t segment;
};

std::vector<Edge> edges_of(std::span<const Candidate> candidates) {
  std::vector<Edge> edges;
  edges.reserve(candidates.size());
  for (const Candidate& c : candidates) edges.push_back(c.edge);
  return edges;
}

}  // namespace

std::size_t RoadNetwork::memory_bytes() const {
  return graph.memory_bytes() + coordinates.size() * sizeof(Coordinate) +
         shape_offsets.size() * sizeof(std::uint32_t) +
         shape_points.size() * sizeof(Coordinate);
}

Weight travel_time(double length_m, double speed_kmh) {
  if (!(length_m >= 0) || !(speed_kmh > 0)) {
    throw std::invalid_argument("invalid segment length or speed");
  }
  const double ms = std::ceil(length_m * 3600.0 / speed_kmh);
  if (!(ms < static_cast<double>(kInfinity))) {
    throw std::invalid_argument("segment travel time does not fit in 32 bits");
  }
  return std::max<Weight>(1, static_cast<Weight>(ms));
}

RoadNetwork build_network(std::span<const Coordinate> coordinates,
                          std::span<const RoadSegment> segments,
                          std::span<const Coordinate> shapes) {
  if (segments.size() > std::numeric_limits<std::uint32_t>::max()) {
    throw std::invalid_argument("too many road segments");
  }

  std::vector<Candidate> candidates;
  candidates.reserve(segments.size());
  for (std::size_t i = 0; i < segments.size(); ++i) {
    const RoadSegment& s = segments[i];
    if (s.shape_begin > s.shape_end || s.shape_end > shapes.size()) {
      throw std::invalid_argument("segment shape out of range");
    }
    if (s.from == s.to) continue;
    candidates.push_back({{s.from, s.to, travel_time(s.length_m, s.speed_kmh)},
                          static_cast<std::uint32_t>(i)});
  }

  // Sorting puts parallel edges next to each other, fastest first. The segment
  // index breaks ties so that the result is deterministic.
  std::ranges::sort(candidates, {}, [](const Candidate& c) {
    return std::tuple(c.edge.source, c.edge.target, c.edge.weight, c.segment);
  });
  const auto duplicates = std::ranges::unique(candidates, {}, [](const Candidate& c) {
    return std::pair(c.edge.source, c.edge.target);
  });
  candidates.erase(duplicates.begin(), duplicates.end());

  RoadNetwork network;
  if (candidates.empty()) return network;

  const auto components = strongly_connected_components(
      Graph::from_edges(coordinates.size(), edges_of(candidates)));
  const auto largest = static_cast<NodeId>(
      std::ranges::max_element(components.sizes) - components.sizes.begin());
  if (components.sizes[largest] < 2) return network;  // nothing to route on

  // Renumber the surviving nodes without changing their order, which keeps the
  // candidates sorted by source.
  std::vector<NodeId> new_id(coordinates.size(), kInvalidNode);
  for (std::size_t u = 0; u < coordinates.size(); ++u) {
    if (components.component[u] != largest) continue;
    new_id[u] = static_cast<NodeId>(network.coordinates.size());
    network.coordinates.push_back(coordinates[u]);
  }
  std::erase_if(candidates, [&](Candidate& c) {
    c.edge.source = new_id[c.edge.source];
    c.edge.target = new_id[c.edge.target];
    return c.edge.source == kInvalidNode || c.edge.target == kInvalidNode;
  });

  // Edge ids equal positions in `candidates`, because it is sorted by source
  // and from_edges() is stable. Shapes can therefore be stored in this order.
  network.graph = Graph::from_edges(network.coordinates.size(), edges_of(candidates));

  std::size_t num_points = 0;
  for (const Candidate& c : candidates) {
    num_points += segments[c.segment].shape_end - segments[c.segment].shape_begin;
  }
  if (num_points > std::numeric_limits<std::uint32_t>::max()) {
    throw std::invalid_argument("too many shape points");
  }
  network.shape_points.reserve(num_points);
  network.shape_offsets.reserve(candidates.size() + 1);
  for (const Candidate& c : candidates) {
    const RoadSegment& s = segments[c.segment];
    const auto shape = shapes.subspan(s.shape_begin, s.shape_end - s.shape_begin);
    if (s.shape_reversed) {
      network.shape_points.insert(network.shape_points.end(), shape.rbegin(),
                                  shape.rend());
    } else {
      network.shape_points.insert(network.shape_points.end(), shape.begin(),
                                  shape.end());
    }
    network.shape_offsets.push_back(
        static_cast<std::uint32_t>(network.shape_points.size()));
    network.max_speed_kmh = std::max(network.max_speed_kmh, s.speed_kmh);
  }
  return network;
}

}  // namespace routing
