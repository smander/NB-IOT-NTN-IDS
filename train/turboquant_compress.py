#!/usr/bin/env python3
"""Apply TurboQuant (PolarQuant + QJL) compression to trained IDS model.

For each layer:
1. Generate random orthogonal matrix Pi via QR decomposition
2. Rotate weights: W_tilde = W @ Pi^T
3. Compute Lloyd-Max codebook for target bit-width
4. Quantize each scalar to nearest centroid index
5. Extract QJL sign bits from quantization residuals

Input:  train/model_fp32.pt
Output: train/model_tq{N}bit.npz       (packed indices, codebooks, rotations, biases)
        train/model_tq{N}bit_qjl.npz   (same with QJL sign bits)
"""

import numpy as np
import torch
from pathlib import Path

MODEL_PATH = Path(__file__).parent / "model_fp32.pt"
OUTPUT_DIR = Path(__file__).parent


def generate_orthogonal_matrix(dim, seed):
    """Generate random orthogonal matrix via QR decomposition of Gaussian matrix."""
    rng = np.random.RandomState(seed)
    G = rng.randn(dim, dim).astype(np.float32)
    Q, R = np.linalg.qr(G)
    # Ensure det(Q) = +1 (proper rotation)
    d = np.sign(np.diag(R))
    Q = Q * d
    return Q


def lloyd_max_quantize(data, n_bits, max_iter=100):
    """Lloyd-Max optimal scalar quantizer.

    Finds 2^n_bits centroids that minimize MSE for the given data distribution.
    """
    n_levels = 2 ** n_bits
    data_flat = data.flatten()

    lo, hi = data_flat.min(), data_flat.max()
    centroids = np.linspace(lo, hi, n_levels).astype(np.float32)

    for _ in range(max_iter):
        diffs = np.abs(data_flat[:, None] - centroids[None, :])
        indices = diffs.argmin(axis=1)

        new_centroids = np.zeros_like(centroids)
        for i in range(n_levels):
            mask = indices == i
            if mask.any():
                new_centroids[i] = data_flat[mask].mean()
            else:
                new_centroids[i] = centroids[i]

        if np.allclose(centroids, new_centroids, atol=1e-7):
            break
        centroids = new_centroids

    diffs = np.abs(data_flat[:, None] - centroids[None, :])
    indices = diffs.argmin(axis=1).astype(np.uint8)

    return centroids, indices.reshape(data.shape)


def pack_4bit(indices):
    """Pack 4-bit indices into uint8 array (2 per byte)."""
    flat = indices.flatten().astype(np.uint8)
    if len(flat) % 2 != 0:
        flat = np.append(flat, 0)
    packed = (flat[0::2] << 4) | flat[1::2]
    return packed.astype(np.uint8)


def pack_3bit(indices):
    """Pack 3-bit indices into uint8 array (8 indices per 3 bytes)."""
    flat = indices.flatten().astype(np.uint32)
    pad_len = (8 - len(flat) % 8) % 8
    if pad_len:
        flat = np.append(flat, np.zeros(pad_len, dtype=np.uint32))

    packed = []
    for i in range(0, len(flat), 8):
        val = 0
        for j in range(8):
            val |= int(flat[i + j] & 0x7) << (j * 3)
        packed.append(val & 0xFF)
        packed.append((val >> 8) & 0xFF)
        packed.append((val >> 16) & 0xFF)
    return np.array(packed, dtype=np.uint8)


def extract_qjl_signs(weights, centroids, indices):
    """Extract QJL sign bits: sign of quantization residual per weight."""
    reconstructed = centroids[indices]
    residuals = weights - reconstructed
    signs = (residuals >= 0).astype(np.uint8)
    flat = signs.flatten()
    pad_len = (8 - len(flat) % 8) % 8
    if pad_len:
        flat = np.append(flat, np.zeros(pad_len, dtype=np.uint8))
    packed = np.zeros(len(flat) // 8, dtype=np.uint8)
    for i in range(len(flat)):
        packed[i // 8] |= flat[i] << (i % 8)
    return packed


def compress_model(bit_width, seed_base=42, enable_qjl=True):
    """Compress all layers of the FP32 model at given bit-width."""
    checkpoint = torch.load(MODEL_PATH, weights_only=True)
    state_dict = checkpoint["model_state_dict"]

    result = {
        "bit_width": bit_width,
        "qjl_enabled": enable_qjl,
        "layers": [],
    }

    layer_names = ["fc1", "fc2", "fc3"]
    for i, name in enumerate(layer_names):
        W = state_dict[f"{name}.weight"].numpy()
        b = state_dict[f"{name}.bias"].numpy()
        out_dim, in_dim = W.shape

        Pi = generate_orthogonal_matrix(in_dim, seed=seed_base + i)
        W_rot = W @ Pi.T
        centroids, indices = lloyd_max_quantize(W_rot, bit_width)

        if bit_width == 4:
            packed = pack_4bit(indices)
        elif bit_width == 3:
            packed = pack_3bit(indices)
        elif bit_width == 8:
            packed = indices.flatten().astype(np.uint8)
        else:
            raise ValueError(f"Unsupported bit_width: {bit_width}")

        layer_data = {
            "name": name,
            "out_dim": out_dim,
            "in_dim": in_dim,
            "rotation_matrix": Pi,
            "centroids": centroids,
            "packed_weights": packed,
            "bias": b,
            "indices_shape": indices.shape,
        }

        if enable_qjl:
            qjl_signs = extract_qjl_signs(W_rot, centroids, indices)
            layer_data["qjl_signs"] = qjl_signs

        result["layers"].append(layer_data)

        reconstructed = centroids[indices]
        mse = np.mean((W_rot - reconstructed) ** 2)
        print(f"  {name} [{out_dim}x{in_dim}]: "
              f"packed={len(packed)}B, "
              f"codebook={len(centroids)*4}B, "
              f"MSE={mse:.6f}"
              + (f", QJL signs={len(layer_data.get('qjl_signs', []))}B" if enable_qjl else ""))

    return result


def save_compressed(result, suffix=""):
    """Save compressed model to .npz file."""
    arrays = {}
    arrays["bit_width"] = np.array([result["bit_width"]])
    arrays["qjl_enabled"] = np.array([result["qjl_enabled"]])

    for i, layer in enumerate(result["layers"]):
        prefix = f"layer{i}"
        arrays[f"{prefix}_rotation"] = layer["rotation_matrix"]
        arrays[f"{prefix}_centroids"] = layer["centroids"]
        arrays[f"{prefix}_packed"] = layer["packed_weights"]
        arrays[f"{prefix}_bias"] = layer["bias"]
        arrays[f"{prefix}_out_dim"] = np.array([layer["out_dim"]])
        arrays[f"{prefix}_in_dim"] = np.array([layer["in_dim"]])
        if "qjl_signs" in layer:
            arrays[f"{prefix}_qjl_signs"] = layer["qjl_signs"]

    path = OUTPUT_DIR / f"model_tq{result['bit_width']}bit{suffix}.npz"
    np.savez(path, **arrays)
    print(f"Saved: {path}")


def main():
    print("=== TurboQuant Compression ===\n")

    for bit_width in [3, 4, 8]:
        print(f"\n--- TQ-{bit_width}bit + QJL ---")
        result = compress_model(bit_width, enable_qjl=True)
        save_compressed(result, "_qjl")

        if bit_width == 4:
            print(f"\n--- TQ-{bit_width}bit (no QJL) ---")
            result = compress_model(bit_width, enable_qjl=False)
            save_compressed(result)


if __name__ == "__main__":
    main()
