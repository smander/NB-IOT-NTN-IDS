#!/bin/bash
set -e
echo "=== E1: Quantization Comparison ==="
cd "$(dirname "$0")/.."
cd train
python evaluate_accuracy.py > ../results/e1_results.txt
echo "Results saved to results/e1_results.txt"
