#include "routing/osm_loader.hpp"

#include <algorithm>
#include <limits>
#include <osmium/io/pbf_input.hpp>
#include <osmium/io/xml_input.hpp>
#include <osmium/osm/node.hpp>
#include <osmium/osm/way.hpp>
#include <stdexcept>
#include <vector>

#include "routing/car_profile.hpp"

namespace routing {
namespace {

using OsmId = osmium::object_id_type;

struct RawWay {
  std::size_t begin;  // range in RawWays::refs
  std::size_t end;
  CarAccess access;
};

struct RawWays {
  std::vector<RawWay> ways;
  std::vector<OsmId> refs;
};

struct NodeTable {
  std::vector<OsmId> ids;  // sorted and unique
  std::vector<Coordinate> coordinates;
  std::vector<char> found;
  std::vector<char> junction;

  /// Position of an id that is known to be in the table.
  [[nodiscard]] std::size_t index_of(OsmId id) const {
    return static_cast<std::size_t>(std::ranges::lower_bound(ids, id) - ids.begin());
  }
};

RawWays read_ways(const std::filesystem::path& file) {
  RawWays result;
  osmium::io::Reader reader{file.string(), osmium::osm_entity_bits::way};
  while (const osmium::memory::Buffer buffer = reader.read()) {
    for (const auto& way : buffer.select<osmium::Way>()) {
      if (!way.visible()) continue;
      const CarAccess access = car_access(
          [&](const char* key) { return way.tags().get_value_by_key(key); });
      if (!access.drivable()) continue;

      const std::size_t begin = result.refs.size();
      for (const auto& node : way.nodes()) {
        // Repeating a node back to back is a common mapping mistake.
        if (result.refs.size() > begin && result.refs.back() == node.ref()) continue;
        result.refs.push_back(node.ref());
      }
      if (result.refs.size() - begin < 2) {
        result.refs.resize(begin);
        continue;
      }
      result.ways.push_back({begin, result.refs.size(), access});
    }
  }
  reader.close();
  return result;
}

/// Lists every node used by the ways. A node is a junction if it is used more
/// than once or ends a way.
NodeTable find_junctions(const RawWays& raw) {
  NodeTable table;
  std::vector<OsmId> sorted = raw.refs;
  std::ranges::sort(sorted);
  for (std::size_t i = 0; i < sorted.size();) {
    std::size_t next = i + 1;
    while (next < sorted.size() && sorted[next] == sorted[i]) ++next;
    table.ids.push_back(sorted[i]);
    table.junction.push_back(next - i > 1);
    i = next;
  }
  for (const RawWay& way : raw.ways) {
    table.junction[table.index_of(raw.refs[way.begin])] = true;
    table.junction[table.index_of(raw.refs[way.end - 1])] = true;
  }
  table.coordinates.resize(table.ids.size());
  table.found.assign(table.ids.size(), false);
  return table;
}

void read_coordinates(const std::filesystem::path& file, NodeTable& table) {
  osmium::io::Reader reader{file.string(), osmium::osm_entity_bits::node};
  while (const osmium::memory::Buffer buffer = reader.read()) {
    for (const auto& node : buffer.select<osmium::Node>()) {
      if (!node.visible() || !node.location().valid()) continue;
      const std::size_t i = table.index_of(node.id());
      if (i == table.ids.size() || table.ids[i] != node.id()) continue;
      table.coordinates[i] = {node.location().y(), node.location().x()};
      table.found[i] = true;
    }
  }
  reader.close();
}

}  // namespace

RoadNetwork load_osm(const std::filesystem::path& file, LoadStats* stats) {
  // Ways come after nodes in the file, so the first pass finds out which nodes
  // matter and the second fetches only their coordinates.
  const RawWays raw = read_ways(file);
  NodeTable table = find_junctions(raw);
  read_coordinates(file, table);

  // Extracts can cut a way at the boundary. A gap ends the segment before it
  // and starts a new one after it, so the nodes around it become junctions.
  std::vector<std::size_t> path(raw.refs.size());
  for (std::size_t i = 0; i < raw.refs.size(); ++i) {
    path[i] = table.index_of(raw.refs[i]);
  }
  for (const RawWay& way : raw.ways) {
    for (std::size_t i = way.begin; i < way.end; ++i) {
      if (table.found[path[i]]) continue;
      if (i > way.begin) table.junction[path[i - 1]] = true;
      if (i + 1 < way.end) table.junction[path[i + 1]] = true;
    }
  }

  std::vector<NodeId> node_id(table.ids.size(), kInvalidNode);
  std::vector<Coordinate> coordinates;
  for (std::size_t i = 0; i < table.ids.size(); ++i) {
    if (!table.junction[i] || !table.found[i]) continue;
    if (coordinates.size() >= kInvalidNode) {
      throw std::runtime_error("too many junctions for 32-bit node ids");
    }
    node_id[i] = static_cast<NodeId>(coordinates.size());
    coordinates.push_back(table.coordinates[i]);
  }

  std::vector<RoadSegment> segments;
  std::vector<Coordinate> shapes;
  for (const RawWay& way : raw.ways) {
    NodeId start = kInvalidNode;  // junction that began the current segment
    double length_m = 0;
    std::size_t shape_begin = shapes.size();

    for (std::size_t i = way.begin; i < way.end; ++i) {
      const std::size_t node = path[i];
      if (!table.found[node]) {
        start = kInvalidNode;
        continue;
      }
      const Coordinate here = table.coordinates[node];
      if (start != kInvalidNode) {
        length_m += distance_m(table.coordinates[path[i - 1]], here);
      }
      if (!table.junction[node]) {
        shapes.push_back(here);
        continue;
      }
      if (start != kInvalidNode) {
        if (shapes.size() > std::numeric_limits<std::uint32_t>::max()) {
          throw std::runtime_error("too many shape points");
        }
        const auto begin = static_cast<std::uint32_t>(shape_begin);
        const auto end = static_cast<std::uint32_t>(shapes.size());
        if (way.access.forward_kmh) {
          segments.push_back({start, node_id[node], length_m,
                              *way.access.forward_kmh, begin, end, false});
        }
        if (way.access.backward_kmh) {
          segments.push_back({node_id[node], start, length_m,
                              *way.access.backward_kmh, begin, end, true});
        }
      }
      start = node_id[node];
      length_m = 0;
      shape_begin = shapes.size();
    }
  }

  if (stats) {
    stats->drivable_ways = raw.ways.size();
    stats->missing_nodes =
        static_cast<std::size_t>(std::ranges::count(table.found, char{false}));
    stats->junctions = coordinates.size();
    stats->directed_segments = segments.size();
  }
  return build_network(coordinates, segments, shapes);
}

}  // namespace routing
