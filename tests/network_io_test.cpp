#include "routing/network_io.hpp"

#include <gtest/gtest.h>
#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>

namespace routing {
namespace {

class NetworkIo : public testing::Test {
 protected:
  // The process id keeps tests that run in parallel apart.
  std::filesystem::path file_ = std::filesystem::path(testing::TempDir()) /
                                ("network_io_" + std::to_string(getpid()) + ".graph");

  void TearDown() override { std::filesystem::remove(file_); }

  static RoadNetwork sample() {
    const std::vector<Coordinate> nodes{{10, 20}, {30, 40}};
    const std::vector<Coordinate> shapes{{15, 25}};
    const std::vector<RoadSegment> segments{{0, 1, 100, 50, 0, 1, false},
                                            {1, 0, 100, 40, 0, 1, true}};
    return build_network(nodes, segments, shapes);
  }

  [[nodiscard]] std::string read_bytes() const {
    std::ifstream in(file_, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
  }
  void write_bytes(const std::string& bytes) const {
    std::ofstream(file_, std::ios::binary) << bytes;
  }
};

TEST_F(NetworkIo, RoundTrip) {
  save_network(sample(), file_);
  EXPECT_EQ(load_network(file_), sample());
}

TEST_F(NetworkIo, EmptyNetworkRoundTrip) {
  save_network({}, file_);
  EXPECT_EQ(load_network(file_), RoadNetwork{});
}

TEST_F(NetworkIo, MissingFile) {
  EXPECT_THROW((void)load_network(file_), std::runtime_error);
}

TEST_F(NetworkIo, EveryTruncationIsRejected) {
  save_network(sample(), file_);
  const std::string bytes = read_bytes();
  for (std::size_t size = 0; size < bytes.size(); ++size) {
    write_bytes(bytes.substr(0, size));
    EXPECT_THROW((void)load_network(file_), std::runtime_error) << size;
  }
  write_bytes(bytes + '\0');
  EXPECT_THROW((void)load_network(file_), std::runtime_error);
}

TEST_F(NetworkIo, CorruptBytesNeverCauseAnotherKindOfFailure) {
  save_network(sample(), file_);
  const std::string bytes = read_bytes();
  for (std::size_t i = 0; i < bytes.size(); ++i) {
    std::string corrupt = bytes;
    corrupt[i] = static_cast<char>(~corrupt[i]);
    write_bytes(corrupt);
    try {
      (void)load_network(file_);  // a changed weight or coordinate is still valid
    } catch (const std::runtime_error&) {
    }
  }
}

}  // namespace
}  // namespace routing
