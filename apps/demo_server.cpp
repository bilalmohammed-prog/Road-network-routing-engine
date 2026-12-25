// Local web server for the map demo. Listens on this machine only.
//
//   GET /api/info                          area covered by the network
//   GET /api/route?from=LAT,LON&to=LAT,LON fastest route, timed per algorithm

#include <httplib.h>

#include <charconv>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <format>
#include <optional>
#include <stdexcept>
#include <string_view>

#include "demo.hpp"

namespace {

using routing::Coordinate;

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
    routing::Demo demo(argv[1], argv[2]);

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
