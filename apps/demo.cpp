#include "demo.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <format>
#include <iterator>
#include <stdexcept>
#include <string_view>

#include "routing/ch/hierarchy_io.hpp"
#include "routing/network_io.hpp"
#include "routing/route.hpp"

namespace routing {
namespace {

std::string to_json(Coordinate c) { return std::format("[{:.7f},{:.7f}]", c.lat(), c.lon()); }

/// Runs one query and appends its timing to a JSON list.
///
/// Browsers round their clock to as much as a millisecond, far longer than a
/// fast query. The query is therefore repeated for a while and averaged.
template <typename Algorithm>
Weight run(std::string_view name, Algorithm& algorithm, NodeId source, NodeId target,
           std::string& json) {
  using Clock = std::chrono::steady_clock;
  constexpr std::chrono::milliseconds kMinimum{20};
  const auto start = Clock::now();
  Clock::duration elapsed{};
  std::size_t runs = 0;
  Weight distance = 0;
  do {
    distance = algorithm.query(source, target);
    ++runs;
    elapsed = Clock::now() - start;
  } while (elapsed < kMinimum);

  const double time_us = std::chrono::duration<double, std::micro>(elapsed).count() /
                         static_cast<double>(runs);
  if (!json.empty()) json += ',';
  std::format_to(std::back_inserter(json),
                 R"({{"name":"{}","time_us":{:.1f},"settled":{}}})", name, time_us,
                 algorithm.settled_nodes());
  return distance;
}

}  // namespace

Demo::Demo(const std::string& graph_file, const std::string& hierarchy_file)
    : network_(load_network(graph_file)),
      backward_(network_.graph.reversed()),
      bound_(network_),
      hierarchy_(ch::load_hierarchy(hierarchy_file, network_.graph)),
      tree_(network_.coordinates),
      dijkstra_(network_.graph),
      bidirectional_(network_.graph, backward_),
      astar_(network_.graph, bound_),
      ch_(hierarchy_) {
  if (network_.graph.num_nodes() == 0) throw std::runtime_error("the graph is empty");
}

std::string Demo::info() const {
  const auto [south, north] =
      std::ranges::minmax(network_.coordinates, {}, &Coordinate::lat_e7);
  const auto [west, east] =
      std::ranges::minmax(network_.coordinates, {}, &Coordinate::lon_e7);
  return std::format(R"({{"nodes":{},"edges":{},"bounds":[{},{}]}})",
                     network_.graph.num_nodes(), network_.graph.num_edges(),
                     to_json({south.lat_e7, west.lon_e7}),
                     to_json({north.lat_e7, east.lon_e7}));
}

std::string Demo::route(Coordinate from, Coordinate to) {
  const KdTree::Nearest source = *tree_.nearest(from);
  const KdTree::Nearest target = *tree_.nearest(to);
  const NodeId s = source.index;
  const NodeId t = target.index;

  const std::lock_guard lock(mutex_);
  std::string timings;
  const Weight duration = run("Contraction hierarchies", ch_, s, t, timings);
  for (const Weight other :
       {run("Bidirectional Dijkstra", bidirectional_, s, t, timings),
        run("A*", astar_, s, t, timings), run("Dijkstra", dijkstra_, s, t, timings)}) {
    if (other != duration) throw std::logic_error("algorithms disagree");
  }

  const RouteShape shape = route_shape(network_, ch_.path());
  std::string points;
  for (const Coordinate c : shape.points) {
    if (!points.empty()) points += ',';
    points += to_json(c);
  }
  return std::format(
      R"({{"duration_ms":{},"length_m":{:.1f},"from":{},"to":{},)"
      R"("from_offset_m":{:.1f},"to_offset_m":{:.1f},"algorithms":[{}],"points":[{}]}})",
      duration, shape.length_m, to_json(network_.coordinates[s]),
      to_json(network_.coordinates[t]), source.distance_m, target.distance_m, timings,
      points);
}

}  // namespace routing
