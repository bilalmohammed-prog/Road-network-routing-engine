#!/usr/bin/env bash
# Downloads an OpenStreetMap extract from Geofabrik into data/.
#   scripts/download_data.sh europe/monaco
#   scripts/download_data.sh europe/germany/berlin
set -euo pipefail

region="${1:?usage: $0 <geofabrik region, e.g. europe/monaco>}"
data_dir="$(cd "$(dirname "$0")/.." && pwd)/data"
name="$(basename "$region")"
file="$data_dir/$name.osm.pbf"
url="https://download.geofabrik.de/$region-latest.osm.pbf"

mkdir -p "$data_dir"
if [[ -f "$file" ]]; then
  echo "already present: $file"
  exit 0
fi
trap 'rm -f "$file.part"' EXIT
curl -fL --retry 3 -o "$file.part" "$url"
expected="$(curl -fsSL --retry 3 "$url.md5" | cut -d' ' -f1)"
actual="$(md5sum < "$file.part" | cut -d' ' -f1)"
if [[ "$expected" != "$actual" ]]; then
  echo "checksum mismatch for $url" >&2
  exit 1
fi
mv "$file.part" "$file"
echo "saved $file"
