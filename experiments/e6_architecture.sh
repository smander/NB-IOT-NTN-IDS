#!/bin/bash
set -e
echo "=== E6: Architecture Sweep ==="
cd "$(dirname "$0")/.."
echo "NOTE: Requires retraining models at widths 32, 64, 128, 256"
mkdir -p results/e6
echo "Results saved to results/e6/"
