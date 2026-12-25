// Measures query times of the routing algorithms on uniformly random queries.
//
// Every algorithm answers the same queries, one at a time on one thread, and
// its distances must equal Dijkstra's or the benchmark fails.

#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <fstream>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "routing/astar.hpp"
#include "routing/bidirectional_dijkstra.hpp"
#include "routing/ch/contraction.hpp"
#include "routing/ch/query.hpp"
#include "routing/dijkstra.hpp"
#include "routing/network_io.hpp"
#include "statistics.hpp"

namespace {

using Clock = std::chrono::steady_clock;

struct Query {
  routing::NodeId source;
  routing::NodeId target;
};

struct Result {
  std::string name;
  double preprocessing_s = 0;
  std::size_t index_bytes = 0;      // data shared by all queries, graph included
  std::size_t workspace_bytes = 0;  // working memory of one query object
  std::vector<routing::Weight> distances;
  std::vector<double> times_us;
  std::vector<double> settled;
};

struct Options {
  std::string graph_file;
  std::string csv_file;
  std::uint32_t queries = 1000;
  std::uint32_t seed = 42;
};

std::uint32_t parse_number(std::string_view text) {
  std::uint32_t value = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
  if (error != std::errc{} || end != text.data() + text.size()) {
    throw std::invalid_argument("not a number: " + std::string(text));
  }
  return value;
}

Options parse_options(int argc, char** argv) {
  Options options;
  for (int i = 1; i < argc; ++i) {
    const std::string_view arg = argv[i];
    const auto next = [&]() -> const char* {
      if (++i == argc) throw std::invalid_argument(std::string(arg) + " needs a value");
      return argv[i];
    };
    if (arg == "--queries") {
      options.queries = parse_number(next());
    } else if (arg == "--seed") {
      options.seed = parse_number(next());
    } else if (arg == "--csv") {
      options.csv_file = next();
    } else if (!arg.starts_with("--") && options.graph_file.empty()) {
      options.graph_file = arg;
    } else {
      throw std::invalid_argument("unexpected argument: " + std::string(arg));
    }
  }
  if (options.graph_file.empty()) throw std::invalid_argument("no graph file given");
  if (options.queries == 0) throw std::invalid_argument("--queries must be positive");
  return options;
}

std::vector<Query> random_queries(std::size_t num_nodes, const Options& options) {
  std::mt19937_64 rng(options.seed);
  std::vector<Query> queries(options.queries);
  for (Query& q : queries) {
    q.source = static_cast<routing::NodeId>(rng() % num_nodes);
    q.target = static_cast<routing::NodeId>(rng() % num_nodes);
  }
  return queries;
}

template <typename F>
double seconds(F&& work) {
  const auto start = Clock::now();
  work();
  return std::chrono::duration<double>(Clock::now() - start).count();
}

/// Works for any class with query(), path(), settled_nodes(), memory_bytes().
template <typename Algorithm>
void measure(Algorithm& algorithm, const std::vector<Query>& queries, Result& result,
             const routing::Graph& graph) {
  // An untimed round first. It checks the paths, and it keeps page faults and
  // heap growth out of the measurements.
  const std::size_t warmup = std::min<std::size_t>(queries.size(), 100);
  for (std::size_t i = 0; i < warmup; ++i) {
    const auto [source, target] = queries[i];
    const routing::Weight distance = algorithm.query(source, target);
    const std::vector<routing::NodeId> path = algorithm.path();
    const bool valid = distance == routing::kInfinity
                           ? path.empty()
                           : !path.empty() && path.front() == source &&
                                 path.back() == target &&
                                 routing::path_length(graph, path) == distance;
    if (!valid) throw std::runtime_error(result.name + " returned a wrong path");
  }

  for (const Query& q : queries) {
    const auto start = Clock::now();
    const routing::Weight distance = algorithm.query(q.source, q.target);
    const auto stop = Clock::now();
    result.distances.push_back(distance);
    result.times_us.push_back(
        std::chrono::duration<double, std::micro>(stop - start).count());
    result.settled.push_back(static_cast<double>(algorithm.settled_nodes()));
  }
  result.workspace_bytes = algorithm.memory_bytes();
}

/// Prints how many distances differ from the reference and returns that number.
std::size_t count_mismatches(const Result& reference, const Result& result) {
  std::size_t mismatches = 0;
  for (std::size_t i = 0; i < reference.distances.size(); ++i) {
    if (result.distances[i] != reference.distances[i]) ++mismatches;
  }
  std::printf("%s: %zu routes compared with %s, %zu mismatches\n", result.name.c_str(),
              reference.distances.size(), reference.name.c_str(), mismatches);
  return mismatches;
}

void print(const std::vector<Result>& results) {
  using routing::bench::mean;
  using routing::bench::percentile;
  constexpr double kMiB = 1024 * 1024;
  std::printf("%-14s %11s %8s %11s %11s %11s %12s %10s %10s %10s\n",
              "algorithm", "median us", "speedup", "p99 us", "mean us", "max us", "avg settled", "prep s",
              "index MiB", "work MiB");
  const double reference = percentile(results.front().times_us, 50);
  for (const Result& r : results) {
    const double median = percentile(r.times_us, 50);
    std::printf("%-14s %11.1f %8.1f %11.1f %11.1f %11.1f %12.0f %10.3f %10.2f %10.2f\n",
                r.name.c_str(), median, reference / median, percentile(r.times_us, 99),
                mean(r.times_us), percentile(r.times_us, 100), mean(r.settled),
                r.preprocessing_s, static_cast<double>(r.index_bytes) / kMiB,
                static_cast<double>(r.workspace_bytes) / kMiB);
  }
}

void write_csv(const std::string& file, const std::vector<Result>& results,
               const std::vector<Query>& queries) {
  std::ofstream out(file);
  out << "algorithm,source,target,distance_ms,time_us,settled\n";
  for (const Result& r : results) {
    for (std::size_t i = 0; i < queries.size(); ++i) {
      out << r.name << ',' << queries[i].source << ',' << queries[i].target << ','
          << r.distances[i] << ',' << r.times_us[i] << ',' << r.settled[i] << '\n';
    }
  }
  out.close();
  if (!out) throw std::runtime_error("cannot write " + file);
}

}  // namespace

int main(int argc, char** argv) {
  Options options;
  try {
    options = parse_options(argc, argv);
  } catch (const std::exception& error) {
    std::fprintf(stderr,
                 "error: %s\nusage: %s <file.graph> [--queries N] [--seed N] "
                 "[--csv file]\n",
                 error.what(), argv[0]);
    return 2;
  }
  try {
#ifndef NDEBUG
    std::fprintf(stderr, "warning: debug build, timings are meaningless\n");
#endif
    const routing::RoadNetwork network = routing::load_network(options.graph_file);
    const routing::Graph& graph = network.graph;
    if (graph.num_nodes() == 0) throw std::runtime_error("the graph is empty");
    const std::vector<Query> queries = random_queries(graph.num_nodes(), options);
    std::printf("%s: %zu nodes, %zu edges, %zu queries, seed %u\n",
                options.graph_file.c_str(), graph.num_nodes(), graph.num_edges(),
                queries.size(), options.seed);

    std::vector<Result> results;
    {
      Result result;
      result.name = "dijkstra";
      result.index_bytes = graph.memory_bytes();
      routing::Dijkstra dijkstra(graph);
      measure(dijkstra, queries, result, graph);
      results.push_back(std::move(result));
    }
    {
      Result result;
      result.name = "bidirectional";
      routing::Graph backward;
      result.preprocessing_s = seconds([&] { backward = graph.reversed(); });
      result.index_bytes = graph.memory_bytes() + backward.memory_bytes();
      routing::BidirectionalDijkstra bidirectional(graph, backward);
      measure(bidirectional, queries, result, graph);
      results.push_back(std::move(result));
    }
    {
      Result result;
      result.name = "astar";
      std::optional<routing::StraightLineBound> bound;
      result.preprocessing_s = seconds([&] { bound.emplace(network); });
      result.index_bytes = graph.memory_bytes() + bound->memory_bytes();
      routing::AStar astar(graph, *bound);
      measure(astar, queries, result, graph);
      results.push_back(std::move(result));
    }
    {
      Result result;
      result.name = "ch";
      routing::ch::Hierarchy hierarchy;
      result.preprocessing_s =
          seconds([&] { hierarchy = routing::ch::contract(graph); });
      // Queries do not need the original graph.
      result.index_bytes = hierarchy.memory_bytes();
      routing::ch::Query query(hierarchy);
      measure(query, queries, result, graph);
      results.push_back(std::move(result));
    }
    print(results);
    std::size_t mismatches = 0;
    for (std::size_t i = 1; i < results.size(); ++i) {
      mismatches += count_mismatches(results.front(), results[i]);
    }
    if (!options.csv_file.empty()) write_csv(options.csv_file, results, queries);
    if (mismatches > 0) throw std::runtime_error("an algorithm returned a wrong distance");
  } catch (const std::exception& error) {
    std::fprintf(stderr, "error: %s\n", error.what());
    return 1;
  }
}
