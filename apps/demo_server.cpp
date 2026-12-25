// Local web server for the map demo. Listens on this machine only.
//
//   GET /api/info                          area covered by the network
//   GET /api/route?from=LAT,LON&to=LAT,LON fastest route, timed per algorithm

#include <httplib.h>

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <format>
#include <iterator>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "routing/astar.hpp"
#include "routing/bidirectional_dijkstra.hpp"
#include "routing/ch/hierarchy_io.hpp"
#include "routing/ch/query.hpp"
#include "routing/dijkstra.hpp"
#include "routing/kd_tree.hpp"
#include "routing/network_io.hpp"
#include "routing/route.hpp"

namespace {

using namespace routing;

std::optional<double> parse_double(std::string_view text) {
  double value = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) return std::nullopt;
  return value;
}

/// Parses "LAT,LON" in degrees.
std::optional<Coordinate> parse_location(std::string_view text) {
  const std::size_t comma = text.find(',');
  if (comma == std::string_view::npos) return std::nullopt;
  const auto lat = parse_double(text.substr(0, comma));
  const auto lon = parse_double(text.substr(comma + 1));
  // Written so that NaN fails too.
  if (!lat || !lon || !(*lat >= -90 && *lat <= 90) || !(*lon >= -180 && *lon <= 180)) {
    return std::nullopt;
  }
  return Coordinate{static_cast<std::int32_t>(*lat * 1e7),
                    static_cast<std::int32_t>(*lon * 1e7)};
}

std::string to_json(Coordinate c) { return std::format("[{:.7f},{:.7f}]", c.lat(), c.lon()); }

class Demo {
 public:
  Demo(const std::string& graph_file, const std::string& hierarchy_file)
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

  [[nodiscard]] std::string info() const {
    const auto [south, north] =
        std::ranges::minmax(network_.coordinates, {}, &Coordinate::lat_e7);
    const auto [west, east] =
        std::ranges::minmax(network_.coordinates, {}, &Coordinate::lon_e7);
    return std::format(R"({{"nodes":{},"edges":{},"bounds":[{},{}]}})",
                       network_.graph.num_nodes(), network_.graph.num_edges(),
                       to_json({south.lat_e7, west.lon_e7}),
                       to_json({north.lat_e7, east.lon_e7}));
  }

  std::string route(Coordinate from, Coordinate to) {
    const auto source = tree_.nearest(from);
    const auto target = tree_.nearest(to);

    // Requests arrive on several threads, but the query objects hold state.
    const std::lock_guard lock(mutex_);
    std::string timings;
    const Weight duration = run("Contraction hierarchies", ch_, *source, *target, timings);
    for (const Weight other :
         {run("Bidirectional Dijkstra", bidirectional_, *source, *target, timings),
          run("A*", astar_, *source, *target, timings),
          run("Dijkstra", dijkstra_, *source, *target, timings)}) {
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
        duration, shape.length_m, to_json(network_.coordinates[source->index]),
        to_json(network_.coordinates[target->index]), source->distance_m,
        target->distance_m, timings, points);
  }

 private:
  template <typename Algorithm>
  static Weight run(std::string_view name, Algorithm& algorithm, KdTree::Nearest source,
                    KdTree::Nearest target, std::string& json) {
    const auto start = std::chrono::steady_clock::now();
    const Weight distance = algorithm.query(source.index, target.index);
    const std::chrono::duration<double, std::micro> time =
        std::chrono::steady_clock::now() - start;
    if (!json.empty()) json += ',';
    std::format_to(std::back_inserter(json),
                   R"({{"name":"{}","time_us":{:.1f},"settled":{}}})", name,
                   time.count(), algorithm.settled_nodes());
    return distance;
  }

  RoadNetwork network_;
  Graph backward_;
  StraightLineBound bound_;
  ch::Hierarchy hierarchy_;
  KdTree tree_;

  std::mutex mutex_;  // guards the query objects below
  Dijkstra dijkstra_;
  BidirectionalDijkstra bidirectional_;
  AStar astar_;
  ch::Query ch_;
};

}  // namespace

int main(int argc, char** argv) {
  int port = 8080;
  if (argc == 4) {
    const std::string_view text = argv[3];
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), port);
    if (error != std::errc{} || end != text.data() + text.size()) port = 0;
  }
  if (argc < 3 || argc > 4 || port < 1 || port > 65535) {
    std::fprintf(stderr, "usage: %s <file.graph> <file.ch> [port]\n", argv[0]);
    return 2;
  }
  try {
    Demo demo(argv[1], argv[2]);

    httplib::Server server;
    // The library's default, SO_REUSEPORT, would let a second server start on
    // the same port and receive half of the requests.
    server.set_socket_options([](socket_t socket) {
      const int on = 1;
      setsockopt(socket, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    });
    if (!server.set_mount_point("/", WEB_DIR)) {
      throw std::runtime_error("cannot find the web page in " WEB_DIR);
    }
    server.Get("/api/info", [&](const httplib::Request&, httplib::Response& response) {
      response.set_content(demo.info(), "application/json");
    });
    server.Get("/api/route", [&](const httplib::Request& request, httplib::Response& response) {
      const auto from = parse_location(request.get_param_value("from"));
      const auto to = parse_location(request.get_param_value("to"));
      if (!from || !to) {
        response.status = 400;
        response.set_content(R"({"error":"from and to must be LAT,LON"})",
                             "application/json");
        return;
      }
      response.set_content(demo.route(*from, *to), "application/json");
    });

    if (!server.bind_to_port("127.0.0.1", port)) {
      throw std::runtime_error(std::format("port {} is not available", port));
    }
    std::printf("open http://localhost:%d (Ctrl+C to stop)\n", port);
    std::fflush(stdout);
    server.listen_after_bind();
  } catch (const std::exception& error) {
    std::fprintf(stderr, "error: %s\n", error.what());
    return 1;
  }
}
