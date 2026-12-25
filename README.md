# Road network routing engine

Exact fastest routes on real OpenStreetMap data, written in C++20. On the road
network of Switzerland (1.17 million junctions), contraction hierarchies answer
a random query in a median of **12.9 µs**, against 46.2 ms for Dijkstra's
algorithm: about 3,600 times faster, with identical distances.

![Web demo: a route across Switzerland, timed with four algorithms](docs/images/demo.png)

## Results

Each table uses the same 1,000 uniformly random queries for every algorithm.

**Switzerland**: 1,170,859 nodes, 2,481,737 edges (one run)

| Algorithm | Median | p99 | Nodes settled (mean) | Preprocessing | Graph and index |
|---|--:|--:|--:|--:|--:|
| Dijkstra | 46.2 ms | 90.9 ms | 585,344 | none | 23.4 MiB |
| Bidirectional Dijkstra | 37.0 ms | 94.6 ms | 432,265 | 0.04 s | 46.8 MiB |
| A* | 29.4 ms | 108.7 ms | 350,983 | 0.02 s | 50.2 MiB |
| **Contraction hierarchies** | **0.0129 ms** | **0.0210 ms** | **180** | 10.5 s | 61.9 MiB |

**Berlin**: 239,496 nodes, 486,019 edges (middle value of three runs)

| Algorithm | Median | p99 | Nodes settled (mean) | Preprocessing | Graph and index |
|---|--:|--:|--:|--:|--:|
| Dijkstra | 6.11 ms | 12.8 ms | 117,943 | none | 4.6 MiB |
| Bidirectional Dijkstra | 3.60 ms | 10.2 ms | 65,448 | 0.01 s | 9.2 MiB |
| A* | 4.05 ms | 15.5 ms | 67,029 | < 0.01 s | 10.1 MiB |
| **Contraction hierarchies** | **0.0115 ms** | **0.0168 ms** | **159** | 1.7 s | 12.7 MiB |

- **Contraction hierarchies scale.** Switzerland has 4.9 times as many nodes as
  Berlin. Dijkstra's median grows 7.6 times, that of contraction hierarchies
  only 1.1 times.
- **A\* helps the median but not the slowest queries.** Its lower bound assumes
  a straight road at the network's top speed. Real roads are far slower, so on
  long routes it rules out little, while each node costs more to process.

Nearest-junction lookups in the k-d tree, for 100,000 random locations:

| Map | Build | Median | p99 | Memory |
|---|--:|--:|--:|--:|
| Berlin | 0.04 s | 0.68 µs | 56 µs | 7.3 MiB |
| Switzerland | 0.26 s | 2.26 µs | 253 µs | 35.7 MiB |

Measured on 25 December 2026 on a laptop with an Intel Core 5 210H, on mains
power in performance mode, single-threaded and pinned to one core, built with
GCC 15.2 in CMake's Release configuration. Other desktop programs were open.
Query times cover the distance only, not path unpacking. Memory excludes each
query object's working memory (at most 26 MiB). The
[raw output](docs/results/2026-12-25.txt) has every number.

## How it works

```
 .osm.pbf ──> OSM loader ──> CSR graph ──> contraction ──> hierarchy
                                 │                             │
                     Dijkstra, bidirectional, A*           CH queries
                                 └──────── web demo ───────────┘
```

**Contraction** removes nodes one at a time, least important first. If a
shortest path between two neighbours ran through the removed node, a *shortcut*
edge replaces it. A **query** searches from both ends at once and only ever moves
to more important nodes, so it climbs from side streets to major roads within a
few steps and skips nearly everything else. Each shortcut remembers the node it
skipped, so the result **unpacks** into the original roads.

| Code | Contents |
|---|---|
| `src/osm_loader.cpp`, `src/car_profile.cpp` | Parsing, tag rules, splitting ways at junctions |
| `src/road_network.cpp`, `src/graph.cpp` | Cleanup and CSR graph |
| `src/dijkstra.cpp`, `src/bidirectional_dijkstra.cpp`, `src/astar.cpp` | Baseline algorithms |
| `src/ch/` | Node ordering, witness search, contraction, queries, unpacking |
| `src/kd_tree.cpp` | Nearest junction to a location |
| `apps/`, `bench/` | Command-line tools and demo server, benchmarks |
| `web/`, `wasm/` | Map page, WebAssembly build |
| `site/` | Generated public demo, see below |

## Design decisions

- **Compressed sparse row graph.** The edges of a node sit next to each other in
  memory, so scanning them needs no pointer chasing. The price is that the graph
  cannot change, so contraction uses a separate adjacency-list structure.
- **Integer weights.** Travel times are whole milliseconds in 32 bits. Results
  can be compared exactly, with no floating-point tolerance to hide bugs. Sums
  are computed in 64 bits, so they cannot wrap around.
- **Rounding that keeps A\* exact.** Edge times round up and the lower bound
  rounds down, so the bound never exceeds the true remaining time. It uses the
  straight line through the Earth, which is never longer than the way along the
  surface and is cheaper to compute.
- **Only junctions are nodes.** Points that merely bend a road are stored
  separately for drawing. In Switzerland that keeps 8.8 million stored points out
  of the search.
- **Largest strongly connected component.** Everything else is dropped, so every
  pair of remaining nodes has a route.
- **No decrease-key.** A node that improves is pushed onto the binary heap again
  and stale entries are skipped. Key and node share one 64-bit integer, so
  comparing entries is a single integer comparison.
- **Cheap resets.** Each search undoes only the entries it touched. Clearing
  arrays for a million nodes would dwarf a query that settles 180.
- **Node order.** Priority combines three equally weighted terms: hierarchy
  depth, shortcuts added per edge removed, and original edges covered by new
  shortcuts per edge covered by the old ones. Neighbours are re-evaluated after
  every contraction.
- **Limited witness searches.** They stop after 500 settled nodes. Giving up
  early can add an unnecessary shortcut but never a wrong distance.
- **Nodes stored by rank.** The important nodes that nearly every query visits
  are neighbours in memory.
- **Stall-on-demand.** A query does not expand a node if it is reachable more
  cheaply through a more important one.

## Testing

77 tests, run both optimised and with AddressSanitizer and UBSan:

- Dijkstra is checked against Bellman-Ford on every pair of nodes in 200 random
  graphs. The faster algorithms are then checked against Dijkstra on every pair
  in 200 or more random graphs or networks each. Every returned path is checked
  edge by edge.
- Contraction hierarchies are also tested with witness searches cut off after 0,
  1 and 3 nodes, and with weights close to the 32-bit limit.
- The binary file loaders are fed every possible truncation and corrupted bytes.

The benchmark stops with an error if any algorithm disagrees with Dijkstra on any
query. During development, the Berlin and Monaco graphs were also rebuilt by an
independent Python script and matched exactly, and 1,000 Berlin distances matched
SciPy's Dijkstra.

## Limitations

- Turn restrictions, turn costs and barriers such as bollards are ignored, so a
  route may occasionally be illegal or blocked.
- Speeds are legal limits, or typical values where no limit is mapped. There is
  no traffic data, so real journeys take longer.
- Locations snap to the nearest junction, not the nearest point on a road.
- Changing any edge weight means preprocessing again.

## Build and run

Needs a C++20 compiler, CMake 3.25+, Ninja, zlib and expat. On Ubuntu:

```sh
sudo apt install g++ cmake ninja-build zlib1g-dev libexpat1-dev curl
```

CMake downloads pinned versions of libosmium, protozero, cpp-httplib and
GoogleTest.

```sh
cmake --preset release && cmake --build --preset release

scripts/download_data.sh europe/monaco     # any Geofabrik region
build/release/build_graph data/monaco.osm.pbf data/monaco.graph
build/release/build_hierarchy data/monaco.graph data/monaco.ch
build/release/demo_server data/monaco.graph data/monaco.ch
```

Then open http://localhost:8080 and click two points on the map. The background
map needs an internet connection.

### Browser version

The public demo is a static site: the same C++ code, compiled to WebAssembly,
answers the queries in the visitor's browser on Berlin's road network. `site/`
holds the built files, so the host needs no build step. To rebuild it, install
[Emscripten](https://emscripten.org), prepare the Berlin files as above, then:

```sh
source /path/to/emsdk/emsdk_env.sh
scripts/build_site.sh berlin
python3 -m http.server -d site
```

Browsers round their clocks, so the page repeats each query for 20 ms and shows
the average. Repeating one query keeps its data in the processor's cache, so those
times flatter the fast algorithms and are not comparable with the results above.

### Tests and benchmarks

Run the tests:

```sh
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
```

Reproduce the results (`CPU` pins the benchmark to one core):

```sh
scripts/download_data.sh europe/germany/berlin
scripts/download_data.sh europe/switzerland
CPU=2 RUNS=3 scripts/run_benchmarks.sh berlin
CPU=2 RUNS=1 scripts/run_benchmarks.sh switzerland
```

Geofabrik updates its extracts daily, so graph sizes will differ slightly.

## Data

Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright),
available under the Open Database License, which also covers the road network
files in `site/data`. Extracts by
[Geofabrik](https://download.geofabrik.de).
