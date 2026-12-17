#!/usr/bin/env bash
# Put a firmware release next to the installer page: <out>/firmware/manifest.json and the UF2s.
#
#   installer/build-payload.sh <out-dir> <version> <release-url> <published-iso-date> <uf2-dir>
#
# <uf2-dir> holds picocart-rev0.1.uf2 and picocart-rev0.3.uf2 (the release assets). Rev 0.2
# boards haven't been made, so there's no rev 0.2 build.
# The page fetches everything same-origin: GitHub release downloads send no CORS headers.
set -euo pipefail
out=$1 version=$2 url=$3 published=$4 uf2dir=$5
mkdir -p "$out/firmware"
boards=""
for rev in rev0.1 rev0.3; do
    f="picocart-$rev.uf2"
    # releases before rev 0.3 have no picocart-rev0.3.uf2: leave that board out (the page greys it)
    [ -f "$uf2dir/$f" ] || { echo "no $f in this release: leaving $rev out" >&2; continue; }
    cp "$uf2dir/$f" "$out/firmware/$f"
    size=$(wc -c < "$uf2dir/$f" | tr -d ' ')
    sha=$(shasum -a 256 "$uf2dir/$f" | cut -d' ' -f1)
    boards="$boards${boards:+,}\"$rev\":{\"file\":\"$f\",\"size\":$size,\"sha256\":\"$sha\"}"
done
[ -n "$boards" ] || { echo "no UF2s in $uf2dir" >&2; exit 1; }
printf '{"version":"%s","url":"%s","published":"%s","boards":{%s}}\n' \
    "$version" "$url" "$published" "$boards" > "$out/firmware/manifest.json"
cat "$out/firmware/manifest.json"
