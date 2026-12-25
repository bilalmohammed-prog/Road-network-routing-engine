# Road network routing engine

Exact fastest routes on real OpenStreetMap data, written in C++20. On the road
network of Switzerland (1.17 million junctions), contraction hierarchies answer
a random query in a median of **12.3 µs**, against 49.8 ms for Dijkstra's
algorithm: about 4,000 times faster, with identical travel times on all 10,000
routes compared.

**[Try it in your browser](https://road-network-routing-engine.vercel.app)**: the
C++ engine compiled to WebAssembly, on the road network of Berlin.

![Web demo: a route across Switzerland, timed with four algorithms](docs/images/demo.png)

## Results

Every algorithm answers the same 10,000 uniformly random routes on each map
(fixed seed 42).

### Query performance

**Switzerland**: 1,170,859 nodes, 2,481,737 edges

| Algorithm | Median | p99 | Nodes settled (mean) | Speedup (median) |
|---|--:|--:|--:|--:|
| Dijkstra | 49.8 ms | 106.4 ms | 581,565 | 1× |
| Bidirectional Dijkstra | 34.1 ms | 91.0 ms | 418,246 | 1.5× |
| A* | 28.5 ms | 111.9 ms | 346,945 | 1.7× |
| **Contraction hierarchies** | **12.3 µs** | **20.6 µs** | **179** | **4,049×** |

**Berlin**: 239,496 nodes, 486,019 edges

| Algorithm | Median | p99 | Nodes settled (mean) | Speedup (median) |
|---|--:|--:|--:|--:|
| Dijkstra | 6.09 ms | 12.5 ms | 119,105 | 1× |
| Bidirectional Dijkstra | 3.96 ms | 10.6 ms | 66,996 | 1.5× |
| A* | 4.40 ms | 16.6 ms | 68,599 | 1.4× |
| **Contraction hierarchies** | **11.3 µs** | **17.2 µs** | **159** | **541×** |

**Monaco**: 1,134 nodes, 1,938 edges

| Algorithm | Median | p99 | Nodes settled (mean) | Speedup (median) |
|---|--:|--:|--:|--:|
| Dijkstra | 19.7 µs | 39.6 µs | 572 | 1× |
| Bidirectional Dijkstra | 11.6 µs | 33.4 µs | 329 | 1.7× |
| A* | 14.2 µs | 49.2 µs | 361 | 1.4× |
| **Contraction hierarchies** | **0.9 µs** | **1.8 µs** | **25** | **22×** |

- **Contraction hierarchies scale.** From Berlin to Switzerland the network grows
  4.9 times and Dijkstra's median 8.2 times, but that of contraction hierarchies
  only 1.1 times.
- **A\* helps the median but not the slowest queries.** Its lower bound assumes
  a straight road at the network's top speed. Real roads are far slower, so on
  long routes it rules out little, while each node costs more to process.

### Preprocessing cost

| | Monaco | Berlin | Switzerland |
|---|--:|--:|--:|
| Contraction time | < 0.01 s | 1.7 s | 10.6 s |
| Edges in the graph | 1,938 | 486,019 | 2,481,737 |
| Shortcuts in the hierarchy | 1,524 | 307,384 | 1,364,885 |
| Memory before (graph) | 0.02 MiB | 4.6 MiB | 23.4 MiB |
| Memory after (hierarchy) | 0.06 MiB | 12.7 MiB | 61.9 MiB |
| OpenStreetMap file | 0.7 MB | 100.6 MB | 554.2 MB |
| Graph file, with road shapes | 0.09 MB | 12.8 MB | 114.4 MB |
| Hierarchy file, added by preprocessing | 0.06 MB | 12.4 MB | 60.2 MB |

### Correctness

The travel time of every route is compared with Dijkstra's.

| Map | Routes | Bidirectional | A* | Contraction hierarchies |
|---|--:|--:|--:|--:|
| Monaco | 10,000 | 0 mismatches | 0 mismatches | 0 mismatches |
| Berlin | 10,000 | 0 mismatches | 0 mismatches | 0 mismatches |
| Switzerland | 10,000 | 0 mismatches | 0 mismatches | 0 mismatches |

### Nearest junction (k-d tree)

100,000 random locations per map:

| Map | Build | Median | p99 | Memory |
|---|--:|--:|--:|--:|
| Berlin | 0.04 s | 0.61 µs | 54 µs | 7.3 MiB |
| Switzerland | 0.20 s | 1.92 µs | 224 µs | 35.7 MiB |

### Browser demo

Berlin, in Chrome 158 on the same laptop:

| | Result |
|---|--:|
| Download, compressed | 13.4 MB |
| Load time of the public site, empty cache (5 visits) | 2.4 to 4.1 s |
| Contraction hierarchies, mean of 10,000 routes (3 runs) | 12.9 to 13.4 µs |
| Dijkstra, mean of 100 routes (3 runs) | 7.1 to 7.7 ms |

Load time depends mostly on the connection. To measure your own device, open the
[demo with `?benchmark`](https://road-network-routing-engine.vercel.app/?benchmark).

### Conditions

Measured on 25 December 2026, one run per map:

- **Hardware:** laptop with an Intel Core 5 210H and 14 GiB of usable
  memory, on mains power in performance mode.
- **Software:** Ubuntu 26.04.1, Linux 7.0, GCC 15.2, CMake Release build. Other
  desktop programs were open.
- **Method:** one thread, pinned to one core (except in the browser). Query times
  cover the travel time only, not path unpacking. Memory excludes each query
  object's working memory (at most 26 MiB).

Timings vary between runs: an [earlier run](docs/results/2026-12-25.txt) with
1,000 routes gave a speedup of about 3,600 on Switzerland and 530 on Berlin. The
[raw output](docs/results/2026-12-25-10000-routes.txt) has every number. To
reproduce the tables after [building](#build-and-run):

```sh
scripts/download_data.sh europe/monaco
scripts/download_data.sh europe/germany/berlin
scripts/download_data.sh europe/switzerland
CPU=2 scripts/run_benchmarks.sh monaco berlin switzerland
```

This took about half an hour. Geofabrik updates its extracts daily, so graph
sizes will differ slightly.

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

The benchmark fails if any algorithm disagrees with Dijkstra on any query. During development, the Berlin and Monaco graphs were also rebuilt by an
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

To repeat the measurements, see [Conditions](#conditions).

## Data

Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright),
available under the Open Database License, which also covers the road network
files in `site/data`. Extracts by
[Geofabrik](https://download.geofabrik.de).
