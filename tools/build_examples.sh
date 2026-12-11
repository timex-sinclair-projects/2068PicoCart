#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
for spec in '4 terrain-v2' '3 terrain-detail-v2'; do
  read -r quality name <<< "$spec"
  bash tools/build_flight_v2.sh "$quality" "build/$name"
  python3 tools/module_v2.py "build/$name.elf" "build/$name.mbp"
  python3 tools/algorithm.py wrap "build/$name.mbp" --target picocart --requires 129 --output "build/$name.apc"
done
bash tools/build_module_v2.sh modules/pattern_v2.c build/pattern-v2
python3 tools/algorithm.py bundle build/terrain-v2.apc --output 'build/Terrain Flight Demo'
python3 tools/algorithm.py bundle build/terrain-detail-v2.apc --output 'build/Terrain Flight Detail'
python3 tools/algorithm.py bundle build/pattern-v2.apc --output 'build/Pattern Demo'
