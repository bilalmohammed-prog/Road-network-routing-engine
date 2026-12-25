# Road network routing engine

Shortest-path queries on OpenStreetMap data in C++20. Work in progress: the
OSM loader and the graph are done, the routing algorithms come next.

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

Map data © OpenStreetMap contributors, ODbL.
