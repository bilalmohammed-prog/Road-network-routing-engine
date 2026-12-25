#include "demo.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <format>
#include <iterator>
#include <random>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>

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

using Queries = std::vector<std::pair<NodeId, NodeId>>;

/// Times all queries together, because browser clocks are too coarse to time
/// one. Appends the mean to a JSON list and returns the distances.
template <typename Algorithm>
std::vector<Weight> run_all(std::string_view name, Algorithm& algorithm,
                            const Queries& queries, std::size_t count,
                            std::string& json) {
  std::vector<Weight> distances(count);
  const auto start = std::chrono::steady_clock::now();
  for (std::size_t i = 0; i < count; ++i) {
    distances[i] = algorithm.query(queries[i].first, queries[i].second);
  }
  const std::chrono::duration<double, std::micro> elapsed =
      std::chrono::steady_clock::now() - start;
  if (!json.empty()) json += ',';
  std::format_to(std::back_inserter(json), R"({{"name":"{}","routes":{},"mean_us":{:.1f}}})",
                 name, count, elapsed.count() / static_cast<double>(count));
  return distances;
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

std::string Demo::benchmark(std::size_t routes, std::size_t slow_routes,
                            std::uint32_t seed) {
  if (slow_routes == 0 || slow_routes > routes) {
    throw std::invalid_argument("invalid number of routes");
  }
  std::mt19937_64 rng(seed);
  Queries queries(routes);
  for (auto& [s, t] : queries) {
    s = static_cast<NodeId>(rng() % network_.graph.num_nodes());
    t = static_cast<NodeId>(rng() % network_.graph.num_nodes());
  }

  const std::lock_guard lock(mutex_);
  std::string json;
  const auto fast = run_all("Contraction hierarchies", ch_, queries, routes, json);
  const auto bidirectional =
      run_all("Bidirectional Dijkstra", bidirectional_, queries, slow_routes, json);
  const auto astar = run_all("A*", astar_, queries, slow_routes, json);
  const auto expected = run_all("Dijkstra", dijkstra_, queries, slow_routes, json);
  std::size_t mismatches = 0;
  for (std::size_t i = 0; i < slow_routes; ++i) {
    for (const Weight distance : {fast[i], bidirectional[i], astar[i]}) {
      if (distance != expected[i]) ++mismatches;
    }
  }
  return std::format(R"({{"algorithms":[{}],"mismatches":{}}})", json, mismatches);
}

}  // namespace routing
