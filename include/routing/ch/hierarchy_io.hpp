#pragma once

#include <filesystem>

#include "routing/ch/hierarchy.hpp"
#include "routing/graph.hpp"

namespace routing::ch {

/// Writes a hierarchy together with a fingerprint of the graph it belongs to.
void save_hierarchy(const Hierarchy& hierarchy, const Graph& graph,
                    const std::filesystem::path& file);

/// Reads a file written by save_hierarchy(). Throws std::runtime_error if it is
/// unreadable, inconsistent, or was built from a different graph.
[[nodiscard]] Hierarchy load_hierarchy(const std::filesystem::path& file,
                                       const Graph& graph);

}  // namespace routing::ch
