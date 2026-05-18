#!/bin/bash
set -e
echo "=== E4: Per-Class Analysis ==="
cd "$(dirname "$0")/.."
mkdir -p results/e4
./build/tq_ids_sim --config experiments/configs/e4_per_class.cfg \
    > results/e4/per_class.json 2>/dev/null
echo "Results saved to results/e4/"
