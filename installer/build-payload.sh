#!/usr/bin/env bash
# Put a firmware release next to the installer page: <out>/firmware/manifest.json and the UF2s.
#
#   installer/build-payload.sh <out-dir> <version> <release-url> <published-iso-date> <uf2-dir>
#
# <uf2-dir> holds picocart-rev0.1.uf2 (the release asset). Rev 0.2 boards aren't built yet.
# The page fetches everything same-origin: GitHub release downloads send no CORS headers.
set -euo pipefail
out=$1 version=$2 url=$3 published=$4 uf2dir=$5
mkdir -p "$out/firmware"
boards=""
for rev in rev0.1; do
    f="picocart-$rev.uf2"
    [ -f "$uf2dir/$f" ] || { echo "missing $uf2dir/$f" >&2; exit 1; }
    cp "$uf2dir/$f" "$out/firmware/$f"
    size=$(wc -c < "$uf2dir/$f" | tr -d ' ')
    sha=$(shasum -a 256 "$uf2dir/$f" | cut -d' ' -f1)
    boards="$boards${boards:+,}\"$rev\":{\"file\":\"$f\",\"size\":$size,\"sha256\":\"$sha\"}"
done
printf '{"version":"%s","url":"%s","published":"%s","boards":{%s}}\n' \
    "$version" "$url" "$published" "$boards" > "$out/firmware/manifest.json"
cat "$out/firmware/manifest.json"
