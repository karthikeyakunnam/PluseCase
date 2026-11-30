#!/usr/bin/env bash
set -euo pipefail

BENCHMARK="$1"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

"$BENCHMARK" --frames 200 --jitter-ms 80 --loss 0.05 --seed 42 --output "$TMP/a.csv" >/dev/null
"$BENCHMARK" --frames 200 --jitter-ms 80 --loss 0.05 --seed 42 --output "$TMP/b.csv" >/dev/null
cmp "$TMP/a.csv" "$TMP/b.csv"
echo "seeded benchmark is reproducible: OK"
