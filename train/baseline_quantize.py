#!/usr/bin/env python3
"""Standard INT8 and INT4 post-training quantization (min-max, no rotation).

Input:  train/model_fp32.pt
Output: train/model_int8.npz
        train/model_int4.npz
"""

import numpy as np
import torch
from pathlib import Path

MODEL_PATH = Path(__file__).parent / "model_fp32.pt"
OUTPUT_DIR = Path(__file__).parent


def minmax_quantize(weights, n_bits):
    """Simple min-max uniform quantization."""
    n_levels = 2 ** n_bits
    w_min = weights.min()
    w_max = weights.max()
    scale = (w_max - w_min) / (n_levels - 1)
    if scale == 0:
        scale = 1.0
    indices = np.round((weights - w_min) / scale).astype(np.uint8)
    indices = np.clip(indices, 0, n_levels - 1)
    centroids = w_min + np.arange(n_levels, dtype=np.float32) * scale
    return centroids, indices


def main():
    checkpoint = torch.load(MODEL_PATH, weights_only=True)
    state_dict = checkpoint["model_state_dict"]

    for n_bits, label in [(8, "int8"), (4, "int4")]:
        print(f"\n=== {label.upper()} PTQ ({n_bits}-bit) ===")
        arrays = {"bit_width": np.array([n_bits])}

        for i, name in enumerate(["fc1", "fc2", "fc3"]):
            W = state_dict[f"{name}.weight"].numpy()
            b = state_dict[f"{name}.bias"].numpy()
            out_dim, in_dim = W.shape

            centroids, indices = minmax_quantize(W, n_bits)

            if n_bits == 4:
                flat = indices.flatten()
                if len(flat) % 2:
                    flat = np.append(flat, 0)
                packed = ((flat[0::2] << 4) | flat[1::2]).astype(np.uint8)
            else:
                packed = indices.flatten().astype(np.uint8)

            reconstructed = centroids[indices]
            mse = np.mean((W - reconstructed) ** 2)

            arrays[f"layer{i}_centroids"] = centroids
            arrays[f"layer{i}_packed"] = packed
            arrays[f"layer{i}_bias"] = b
            arrays[f"layer{i}_out_dim"] = np.array([out_dim])
            arrays[f"layer{i}_in_dim"] = np.array([in_dim])

            print(f"  {name} [{out_dim}x{in_dim}]: packed={len(packed)}B, MSE={mse:.6f}")

        path = OUTPUT_DIR / f"model_{label}.npz"
        np.savez(path, **arrays)
        print(f"Saved: {path}")


if __name__ == "__main__":
    main()
