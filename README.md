# Road network routing engine

Shortest-path queries on OpenStreetMap data in C++20. Work in progress: the
engine, benchmarks and web demo are done; the full write-up comes next.

## Build

Needs a C++20 compiler, CMake 3.25+, Ninja, zlib and expat. On Ubuntu:

    sudo apt install g++ cmake ninja-build zlib1g-dev libexpat1-dev

CMake downloads pinned versions of libosmium, protozero and GoogleTest.

    cmake --preset debug && cmake --build --preset debug && ctest --preset debug
    cmake --preset release && cmake --build --preset release

`debug` enables AddressSanitizer and UBSan; use `release` for measurements.

## Build a graph

    scripts/download_data.sh europe/monaco
    build/release/build_graph data/monaco.osm.pbf data/monaco.graph
    build/release/build_hierarchy data/monaco.graph data/monaco.ch

## Web demo

    build/release/demo_server data/monaco.graph data/monaco.ch

Then open http://localhost:8080 and click two points on the map. The background
map comes from openstreetmap.org, so it needs an internet connection.

## Benchmark

    build/release/bench_queries data/monaco.graph --queries 1000 --seed 42

Reports median, p99, mean and maximum query time, settled nodes, preprocessing
time and memory, and fails if any algorithm disagrees with Dijkstra. `--csv file` writes every single query.

Map data © OpenStreetMap contributors, ODbL.
