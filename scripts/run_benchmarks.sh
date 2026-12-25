#!/usr/bin/env bash
# Measures everything reported in the README, one step at a time.
#   scripts/run_benchmarks.sh berlin switzerland
# Set CPU=n to pin the benchmark to one core, RUNS=n to change the repetitions.
set -euo pipefail
cd "$(dirname "$0")/.."

run() { if [[ -n "${CPU:-}" ]]; then taskset -c "$CPU" "$@"; else "$@"; fi; }

echo "date      $(date -I)"
echo "commit    $(git rev-parse --short HEAD)"
echo "cpu       $(lscpu | sed -n 's/^Model name: *//p')${CPU:+ (pinned to core $CPU)}"
echo "compiler  $(c++ --version | head -1)"
echo "power     $(cat /sys/class/power_supply/A*/online 2>/dev/null | head -1 | sed 's/1/mains/;s/0/battery/')"

profile() { powerprofilesctl get 2>/dev/null || echo unknown; }
start_profile="$(profile)"
echo "profile   $start_profile"

for region in "$@"; do
  echo
  echo "=== $region"
  run build/release/build_graph "data/$region.osm.pbf" "data/$region.graph"
  run build/release/build_hierarchy "data/$region.graph" "data/$region.ch"
  run build/release/bench_nearest "data/$region.graph"
  for _ in $(seq "${RUNS:-3}"); do
    run build/release/bench_queries "data/$region.graph" --queries 1000 --seed 42
    # A laptop may change its power profile halfway, which ruins the comparison.
    if [[ "$(profile)" != "$start_profile" ]]; then
      echo "error: power profile changed to $(profile), discard these results" >&2
      exit 1
    fi
  done
done
