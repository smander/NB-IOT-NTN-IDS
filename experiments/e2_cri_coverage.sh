#!/bin/bash
set -e
echo "=== E2: CRI under Iridium Coverage ==="
cd "$(dirname "$0")/.."
mkdir -p results/e2

for SEED in $(seq 1 30); do
    echo "  Seed $SEED/30"
    ./build/tq_ids_sim --config experiments/configs/e2_cri_iridium.cfg \
        > results/e2/seed_${SEED}.json 2>/dev/null
done

echo "Results saved to results/e2/"
