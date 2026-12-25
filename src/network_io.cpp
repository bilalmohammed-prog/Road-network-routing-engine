#include "routing/network_io.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace routing {
namespace {

constexpr std::array<char, 8> kMagic{'R', 'O', 'A', 'D', 'N', 'E', 'T', '\0'};
constexpr std::uint32_t kVersion = 1;
// Reads back differently on a machine with the other byte order.
constexpr std::uint32_t kByteOrderMark = 0x01020304;

template <typename T>
void write_value(std::ofstream& out, const T& value) {
  static_assert(std::is_trivially_copyable_v<T>);
  out.write(reinterpret_cast<const char*>(&value), sizeof(T));
}

template <typename T>
void write_array(std::ofstream& out, std::span<const T> values) {
  static_assert(std::is_trivially_copyable_v<T>);
  write_value(out, static_cast<std::uint64_t>(values.size()));
  out.write(reinterpret_cast<const char*>(values.data()),
            static_cast<std::streamsize>(values.size_bytes()));
}

class Input {
 public:
  explicit Input(const std::filesystem::path& file)
      : name_(file.string()), in_(file, std::ios::binary) {
    std::error_code error;
    remaining_ = std::filesystem::file_size(file, error);
    if (error || !in_) fail("cannot open file");
  }

  [[noreturn]] void fail(const std::string& reason) const {
    throw std::runtime_error(name_ + ": " + reason);
  }

  template <typename T>
  T value() {
    static_assert(std::is_trivially_copyable_v<T>);
    T result{};
    read(&result, sizeof(T));
    return result;
  }

  template <typename T>
  std::vector<T> array() {
    static_assert(std::is_trivially_copyable_v<T>);
    const auto size = value<std::uint64_t>();
    // Check before allocating, so a corrupt size cannot exhaust memory.
    if (size > remaining_ / sizeof(T)) fail("file is truncated or corrupt");
    std::vector<T> result(size);
    read(result.data(), size * sizeof(T));
    return result;
  }

  void expect_end() const {
    if (remaining_ != 0) fail("unexpected data at end of file");
  }

 private:
  void read(void* destination, std::uint64_t bytes) {
    if (bytes > remaining_) fail("file is truncated or corrupt");
    if (bytes == 0) return;
    if (!in_.read(static_cast<char*>(destination),
                  static_cast<std::streamsize>(bytes))) {
      fail("read error");
    }
    remaining_ -= bytes;
  }

  std::string name_;
  std::ifstream in_;
  std::uint64_t remaining_ = 0;
};

}  // namespace

void save_network(const RoadNetwork& network, const std::filesystem::path& file) {
  std::ofstream out(file, std::ios::binary | std::ios::trunc);
  if (!out) throw std::runtime_error(file.string() + ": cannot create file");
  write_value(out, kMagic);
  write_value(out, kVersion);
  write_value(out, kByteOrderMark);
  write_value(out, network.max_speed_kmh);
  write_array(out, network.graph.offsets());
  write_array(out, network.graph.targets());
  write_array(out, network.graph.weights());
  write_array(out, std::span(network.coordinates));
  write_array(out, std::span(network.shape_offsets));
  write_array(out, std::span(network.shape_points));
  out.close();
  if (!out) throw std::runtime_error(file.string() + ": write failed");
}

RoadNetwork load_network(const std::filesystem::path& file) {
  Input in(file);
  if (in.value<std::array<char, 8>>() != kMagic) in.fail("not a road network file");
  if (in.value<std::uint32_t>() != kVersion) in.fail("unsupported file version");
  if (in.value<std::uint32_t>() != kByteOrderMark) in.fail("wrong byte order");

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
