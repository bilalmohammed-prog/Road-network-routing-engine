#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "routing/geo.hpp"

namespace routing {

/// Finds the point closest to a location in O(log n) on average.
///
/// Works on 3D positions rather than latitude and longitude, so distances are
/// not distorted near the poles and the date line needs no special case.
/// Immutable, so threads can share it.
class KdTree {
 public:
  struct Nearest {
    std::uint32_t index;  // position in the span given to the constructor
    double distance_m;
  };

  KdTree() = default;
  explicit KdTree(std::span<const Coordinate> points);

  /// Returns nullopt only if the tree is empty.
  [[nodiscard]] std::optional<Nearest> nearest(Coordinate location) const;

  [[nodiscard]] std::size_t memory_bytes() const { return nodes_.size() * sizeof(Node); }

 private:
  struct Node {
    Point3 position;
    std::uint32_t index;
    std::uint32_t axis;  // 0, 1, 2: the coordinate this node splits by
  };
  struct Best {
    double squared_distance;
    std::uint32_t index;
  };

  void build(std::size_t begin, std::size_t end);
  void search(std::size_t begin, std::size_t end, const Point3& p, Best& best) const;

  // No child pointers: the root of the subtree in [begin, end) is its middle
  // element, with smaller coordinates on the left and larger on the right.
  std::vector<Node> nodes_;
};

}  // namespace routing
