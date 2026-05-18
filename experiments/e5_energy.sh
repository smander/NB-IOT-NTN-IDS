#!/bin/bash
set -e
echo "=== E5: Energy Analysis ==="
cd "$(dirname "$0")/.."
mkdir -p results/e5
./build/tq_ids_sim --config experiments/configs/e5_energy.cfg \
    > results/e5/battery_only.json 2>/dev/null
echo "Results saved to results/e5/"
