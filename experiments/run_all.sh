#!/bin/bash
set -e
echo "=== Running all experiments ==="
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
mkdir -p results

bash "$SCRIPT_DIR/e1_quantization.sh"
bash "$SCRIPT_DIR/e2_cri_coverage.sh"
bash "$SCRIPT_DIR/e3_gap_stress.sh"
bash "$SCRIPT_DIR/e4_per_class.sh"
bash "$SCRIPT_DIR/e5_energy.sh"
bash "$SCRIPT_DIR/e6_architecture.sh"

echo "=== All experiments complete. Results in results/ ==="
