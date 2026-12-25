#include "routing/kd_tree.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace routing {

KdTree::KdTree(std::span<const Coordinate> points) {
  if (points.size() > std::numeric_limits<std::uint32_t>::max()) {
    throw std::invalid_argument("too many points for 32-bit indices");
  }
  nodes_.reserve(points.size());
  for (std::size_t i = 0; i < points.size(); ++i) {
    nodes_.push_back({to_point3(points[i]), static_cast<std::uint32_t>(i), 0});
  }
  build(0, nodes_.size());
}

void KdTree::build(std::size_t begin, std::size_t end) {
  if (end - begin < 2) return;

  // Splitting the widest axis keeps the regions compact.
  constexpr double kMax = std::numeric_limits<double>::max();
  std::array<double, 3> low{kMax, kMax, kMax};
  std::array<double, 3> high{-kMax, -kMax, -kMax};
  for (std::size_t i = begin; i < end; ++i) {
    for (std::size_t a = 0; a < 3; ++a) {
      low[a] = std::min(low[a], nodes_[i].position[a]);
      high[a] = std::max(high[a], nodes_[i].position[a]);
    }
  }
  std::uint32_t axis = 0;
  for (std::uint32_t a = 1; a < 3; ++a) {
    if (high[a] - low[a] > high[axis] - low[axis]) axis = a;
  }

  const std::size_t middle = begin + (end - begin) / 2;
  const auto at = [&](std::size_t i) {
    return nodes_.begin() + static_cast<std::ptrdiff_t>(i);
  };
  std::nth_element(at(begin), at(middle), at(end), [axis](const Node& a, const Node& b) {
    return a.position[axis] < b.position[axis];
  });
  nodes_[middle].axis = axis;
  build(begin, middle);
  build(middle + 1, end);
}

std::optional<KdTree::Nearest> KdTree::nearest(Coordinate location) const {
  if (nodes_.empty()) return std::nullopt;
  Best best{std::numeric_limits<double>::infinity(), 0};
  search(0, nodes_.size(), to_point3(location), best);
  return Nearest{best.index, arc_length_m(std::sqrt(best.squared_distance))};
}

void KdTree::search(std::size_t begin, std::size_t end, const Point3& p,
                    Best& best) const {
  if (begin == end) return;
  const std::size_t middle = begin + (end - begin) / 2;
  const Node& node = nodes_[middle];

  const double squared = squared_chord(node.position, p);
  if (squared < best.squared_distance) best = {squared, node.index};

  const double offset = p[node.axis] - node.position[node.axis];
  const bool left_first = offset < 0;
  if (left_first) {
    search(begin, middle, p, best);
  } else {
    search(middle + 1, end, p, best);
  }
  // The other side can only win if the splitting plane is closer than the best
  // point so far.
  if (offset * offset >= best.squared_distance) return;
  if (left_first) {
    search(middle + 1, end, p, best);
  } else {
    search(begin, middle, p, best);
  }
}

}  // namespace routing
