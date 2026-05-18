#!/usr/bin/env python3
"""Compare accuracy of all quantization variants on CICIoT2023 test set.

Evaluates: FP32, INT8 PTQ, INT4 PTQ, TQ-4bit, TQ-4bit+QJL, TQ-3bit+QJL
Reports: overall accuracy, weighted F1, per-class F1, memory footprint.

Input:  train/model_fp32.pt, train/model_*.npz, data/ciciot2023/test.npz
Output: stdout (tables for paper)
"""

import json
import sys
import numpy as np
import torch
from pathlib import Path
from sklearn.metrics import f1_score, classification_report, accuracy_score

TRAIN_DIR = Path(__file__).parent
DATA_DIR = TRAIN_DIR.parent / "data" / "ciciot2023"

# Add train dir to path so we can import IDSModel
sys.path.insert(0, str(TRAIN_DIR))


def load_test_data():
    with open(DATA_DIR / "norm_params.json") as f:
        meta = json.load(f)
    feat_min = np.array(meta["min"], dtype=np.float32)
    feat_max = np.array(meta["max"], dtype=np.float32)

    d = np.load(DATA_DIR / "test.npz")
    X = d["X"].astype(np.float32)
    y = d["y"].astype(np.int64)
    X = (X - feat_min) / (feat_max - feat_min)
    X = np.clip(X, 0.0, 1.0)
    return X, y, meta["class_names"]


def eval_fp32(X):
    """Evaluate FP32 model."""
    from train_model import IDSModel
    checkpoint = torch.load(TRAIN_DIR / "model_fp32.pt", weights_only=True)
    model = IDSModel(
        input_dim=checkpoint["num_features"],
        num_classes=checkpoint["num_classes"],
    )
    model.load_state_dict(checkpoint["model_state_dict"])
    model.eval()

    with torch.no_grad():
        out = model(torch.tensor(X))
        preds = out.argmax(dim=1).numpy()

    return preds


def eval_quantized(X, model_path, has_rotation=True):
    """Evaluate quantized model by dequantizing and running forward pass in numpy."""
    d = np.load(model_path)
    bit_width = int(d["bit_width"][0])
    has_qjl = "layer0_qjl_signs" in d

    x = X.copy()
    for i in range(3):
        out_dim = int(d[f"layer{i}_out_dim"][0])
        in_dim = int(d[f"layer{i}_in_dim"][0])
        centroids = d[f"layer{i}_centroids"]
        packed = d[f"layer{i}_packed"]
        bias = d[f"layer{i}_bias"]

        # Unpack indices
        if bit_width == 4:
            flat = np.zeros(len(packed) * 2, dtype=np.uint8)
            flat[0::2] = (packed >> 4) & 0x0F
            flat[1::2] = packed & 0x0F
            indices = flat[:out_dim * in_dim].reshape(out_dim, in_dim)
        elif bit_width == 8:
            indices = packed[:out_dim * in_dim].reshape(out_dim, in_dim)
        elif bit_width == 3:
            flat = []
            for j in range(0, len(packed), 3):
                if j + 2 >= len(packed):
                    break
                val = int(packed[j]) | (int(packed[j+1]) << 8) | (int(packed[j+2]) << 16)
                for k in range(8):
                    flat.append((val >> (k * 3)) & 0x7)
            flat = np.array(flat[:out_dim * in_dim], dtype=np.uint8).reshape(out_dim, in_dim)
            indices = flat
        else:
            raise ValueError(f"Unsupported bit_width: {bit_width}")

        W = centroids[indices]

        if has_rotation and f"layer{i}_rotation" in d:
            Pi = d[f"layer{i}_rotation"].reshape(in_dim, in_dim)
            x_rot = x @ Pi.T
        else:
            x_rot = x

        out = x_rot @ W.T + bias

        if i < 2:
            out = np.maximum(out, 0)  # ReLU
        else:
            exp_out = np.exp(out - out.max(axis=1, keepdims=True))
            out = exp_out / exp_out.sum(axis=1, keepdims=True)

        x = out

    return x.argmax(axis=1)


def main():
    X, y, class_names = load_test_data()
    print(f"Test set: {X.shape[0]} samples, {X.shape[1]} features, {len(class_names)} classes\n")

    results = {}

    # FP32
    preds = eval_fp32(X)
    results["FP32 (8.2KB)"] = preds

    # Quantized variants
    variants = [
        ("INT8 PTQ (4.5KB)", "model_int8.npz", False),
        ("INT4 PTQ (2.5KB)", "model_int4.npz", False),
        ("TQ-4bit (2.6KB)", "model_tq4bit.npz", True),
        ("TQ-4bit+QJL (3.1KB)", "model_tq4bit_qjl.npz", True),
        ("TQ-3bit+QJL (2.3KB)", "model_tq3bit_qjl.npz", True),
    ]

    for label, filename, has_rot in variants:
        path = TRAIN_DIR / filename
        if path.exists():
            preds = eval_quantized(X, path, has_rotation=has_rot)
            results[label] = preds
        else:
            print(f"Skipping {label}: {path} not found")

    # Summary table
    print(f"\n{'Variant':<25} {'Accuracy':>10} {'Weighted F1':>12}")
    print("-" * 50)
    for label, preds in results.items():
        acc = accuracy_score(y, preds)
        f1 = f1_score(y, preds, average="weighted")
        print(f"{label:<25} {acc:>10.4f} {f1:>12.4f}")

    # Detailed per-class report for key variants
    for key in ["FP32 (8.2KB)", "TQ-4bit+QJL (3.1KB)", "INT4 PTQ (2.5KB)"]:
        if key in results:
            print(f"\n=== {key} Per-Class Report ===")
            print(classification_report(y, results[key], target_names=class_names))


if __name__ == "__main__":
    main()
