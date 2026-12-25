#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "routing/road_network.hpp"
#include "routing/search_space.hpp"

namespace routing {

/// Lower bounds on travel time: straight-line distance at the top speed of the
/// network. Immutable, so query objects can share it.
///
/// The bound uses the chord through the Earth instead of the arc along its
/// surface. The chord is never longer, so the bound stays valid, and it needs
/// one square root where the arc needs trigonometry.
class StraightLineBound {
 public:
  explicit StraightLineBound(const RoadNetwork& network);

  /// Never more than the shortest travel time from u to v.
  [[nodiscard]] Weight operator()(NodeId u, NodeId v) const;

  [[nodiscard]] std::size_t memory_bytes() const {
    return points_.size() * sizeof(Point);
  }

 private:
  struct Point {
    double x, y, z;  // metres from the centre of the Earth
  };
  std::vector<Point> points_;
  double ms_per_metre_ = 0;
};

/// A* search: Dijkstra that explores nodes in order of distance so far plus a
/// lower bound on the distance remaining, which pulls it towards the target.
///
/// The graph and bound must outlive the object. Not thread-safe.
class AStar {
 public:
  AStar(const Graph& graph, const StraightLineBound& bound);
  AStar(const Graph&, StraightLineBound&&) = delete;  // would dangle

  /// Same contract as Dijkstra::query() and Dijkstra::path().
  Weight query(NodeId source, NodeId target);
  [[nodiscard]] std::vector<NodeId> path() const;

  [[nodiscard]] std::size_t settled_nodes() const { return settled_; }
  [[nodiscard]] std::size_t memory_bytes() const {
    return space_.memory_bytes() + remaining_.capacity() * sizeof(Weight);
  }

 private:
  void reach(NodeId u, std::uint64_t distance, NodeId parent);

  const Graph* graph_;
  const StraightLineBound* bound_;
  SearchSpace space_;
  std::vector<Weight> remaining_;  // cached bounds, valid for reached nodes
  NodeId target_ = kInvalidNode;
  std::size_t settled_ = 0;
};

}  // namespace routing
