// Functions the web page calls in the WebAssembly build. Each returns JSON that
// stays valid until the next call; errors come back as {"error": "..."}.

#include <emscripten/emscripten.h>

#include <cmath>
#include <cstdint>
#include <exception>
#include <memory>
#include <stdexcept>
#include <string>

#include "demo.hpp"

namespace {

std::unique_ptr<routing::Demo> demo;
std::string result;

template <typename F>
const char* to_result(F&& work) {
  try {
    result = work();
  } catch (const std::exception& error) {
    // Our messages contain no characters that JSON would need escaped.
    result = std::string(R"({"error":")") + error.what() + R"("})";
  }
  return result.c_str();
}

routing::Coordinate location(double lat, double lon) {
  if (!(std::abs(lat) <= 90) || !(std::abs(lon) <= 180)) {
    throw std::invalid_argument("location out of range");
  }
  return {static_cast<std::int32_t>(lat * 1e7), static_cast<std::int32_t>(lon * 1e7)};
}

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE const char* demo_load(const char* graph_file,
                                           const char* hierarchy_file) {
  return to_result([&] {
    demo = std::make_unique<routing::Demo>(graph_file, hierarchy_file);
    return demo->info();
  });
}

EMSCRIPTEN_KEEPALIVE const char* demo_route(double from_lat, double from_lon,
                                            double to_lat, double to_lon) {
  return to_result([&] {
    if (!demo) throw std::logic_error("no network loaded");
    return demo->route(location(from_lat, from_lon), location(to_lat, to_lon));
  });
}

EMSCRIPTEN_KEEPALIVE const char* demo_benchmark(std::uint32_t routes,
                                                std::uint32_t slow_routes,
                                                std::uint32_t seed) {
  return to_result([&] {
    if (!demo) throw std::logic_error("no network loaded");
    return demo->benchmark(routes, slow_routes, seed);
  });
}

}  // extern "C"
