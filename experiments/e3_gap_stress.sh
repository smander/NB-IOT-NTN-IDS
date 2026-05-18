#!/bin/bash
set -e
echo "=== E3: Gap Stress Test ==="
cd "$(dirname "$0")/.."
mkdir -p results/e3

for GAP_HOURS in 0 1 2 4 8 12 24; do
    echo "  Gap: ${GAP_HOURS}h"
    ./build/tq_ids_sim --config experiments/configs/e3_gap_stress.cfg \
        > results/e3/gap_${GAP_HOURS}h.json 2>/dev/null
done

echo "Results saved to results/e3/"
