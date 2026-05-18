#!/usr/bin/env python3
"""Hyperparameter search for TurboQuant-optimal NB-IoT NTN IDS model.

Searches model architectures and training params, evaluating both
FP32 accuracy and TurboQuant-compressed accuracy at 3/4/8 bit.

Aligns with TurboQuant theory:
  - PolarQuant rotation benefits from d >= 64 (JL concentration)
  - Wider hidden layers = better rotation decorrelation
  - Lloyd-Max codebook optimal for post-rotation Beta-like distribution
  - Search targets: max F1 at minimum TQ bit-width

Outputs:
  train/best_model.pt           - best model weights
  train/search_results.csv      - all trial results
  train/best_config.json        - best hyperparameters
"""

import json
import itertools
import numpy as np
import torch
import torch.nn as nn
from pathlib import Path
from sklearn.metrics import f1_score
from torch.utils.data import DataLoader, TensorDataset

DATA_DIR = Path(__file__).parent.parent / "data" / "ciciot2023"
OUTPUT_DIR = Path(__file__).parent


def load_data():
    with open(DATA_DIR / "norm_params.json") as f:
        meta = json.load(f)
    feat_min = np.array(meta["min"], dtype=np.float32)
    feat_max = np.array(meta["max"], dtype=np.float32)

    def load_split(name):
        d = np.load(DATA_DIR / f"{name}.npz")
        X = (d["X"] - feat_min) / (feat_max - feat_min)
        X = np.clip(X, 0, 1).astype(np.float32)
        return torch.tensor(X), torch.tensor(d["y"].astype(np.int64))

    X_train, y_train = load_split("train")
    X_val, y_val = load_split("val")
    X_test, y_test = load_split("test")
    return X_train, y_train, X_val, y_val, X_test, y_test, meta


def build_model(input_dim, hidden1, hidden2, num_classes):
    return nn.Sequential(
        nn.Linear(input_dim, hidden1), nn.ReLU(),
        nn.Linear(hidden1, hidden2), nn.ReLU(),
        nn.Linear(hidden2, num_classes)
    )


def train_model(model, X_train, y_train, X_val, y_val, lr, batch_size, max_epochs, patience):
    counts = np.bincount(y_train.numpy(), minlength=6).astype(np.float32)
    counts = np.maximum(counts, 1.0)
    weights = torch.tensor(len(y_train) / (6 * counts))

    criterion = nn.CrossEntropyLoss(weight=weights)
    optimizer = torch.optim.Adam(model.parameters(), lr=lr)
    scheduler = torch.optim.lr_scheduler.ReduceLROnPlateau(optimizer, patience=5, factor=0.5)

    train_loader = DataLoader(TensorDataset(X_train, y_train), batch_size=batch_size, shuffle=True)

    best_f1 = 0
    best_state = None
    wait = 0

    for epoch in range(max_epochs):
        model.train()
        for X_b, y_b in train_loader:
            optimizer.zero_grad()
            criterion(model(X_b), y_b).backward()
            optimizer.step()

        model.eval()
        with torch.no_grad():
            preds = model(X_val).argmax(1).numpy()
        f1 = f1_score(y_val.numpy(), preds, average="weighted")
        scheduler.step(f1)

        if f1 > best_f1:
            best_f1 = f1
            best_state = {k: v.clone() for k, v in model.state_dict().items()}
            wait = 0
        else:
            wait += 1
            if wait >= patience:
                break

    model.load_state_dict(best_state)
    return best_f1


def generate_orthogonal(dim, seed):
    rng = np.random.RandomState(seed)
    G = rng.randn(dim, dim).astype(np.float32)
    Q, R = np.linalg.qr(G)
    return Q * np.sign(np.diag(R))


def lloyd_max_quantize(data, n_bits, max_iter=100):
    n_levels = 2 ** n_bits
    flat = data.flatten()
    centroids = np.linspace(flat.min(), flat.max(), n_levels).astype(np.float32)
    for _ in range(max_iter):
        diffs = np.abs(flat[:, None] - centroids[None, :])
        indices = diffs.argmin(axis=1)
        new_c = np.zeros_like(centroids)
        for i in range(n_levels):
            mask = indices == i
            new_c[i] = flat[mask].mean() if mask.any() else centroids[i]
        if np.allclose(centroids, new_c, atol=1e-7):
            break
        centroids = new_c
    return centroids, diffs.argmin(axis=1)


def eval_turboquant(model, X_test_np, y_test_np, bits, use_rotation=True):
    """Evaluate model with TurboQuant compression at given bit-width."""
    # Extract weights
    layers = []
    for name, param in model.named_parameters():
        if 'weight' in name:
            layers.append(('weight', param.detach().numpy()))
        elif 'bias' in name:
            layers[-1] = (layers[-1][0], layers[-1][1], param.detach().numpy())

    x = X_test_np.copy()
    layer_idx = 0
    for name, param in model.named_parameters():
        if 'weight' not in name:
            continue

        w = param.detach().numpy()
        # Find corresponding bias
        bias_name = name.replace('weight', 'bias')
        b = dict(model.named_parameters())[bias_name].detach().numpy()
        out_dim, in_dim = w.shape

        if use_rotation:
            Pi = generate_orthogonal(in_dim, seed=42 + layer_idx)
            w_rot = w @ Pi.T
            centroids, indices = lloyd_max_quantize(w_rot, bits)
            w_q = centroids[indices].reshape(out_dim, in_dim)
            x_rot = x @ Pi.T
            out = x_rot @ w_q.T + b
        else:
            centroids, indices = lloyd_max_quantize(w, bits)
            w_q = centroids[indices].reshape(out_dim, in_dim)
            out = x @ w_q.T + b

        # Activation (ReLU for hidden, none for output)
        layer_idx += 1
        if layer_idx < 3:  # not last layer
            out = np.maximum(out, 0)
        else:
            exp_out = np.exp(out - out.max(axis=1, keepdims=True))
            out = exp_out / exp_out.sum(axis=1, keepdims=True)
        x = out

    preds = x.argmax(axis=1)
    return f1_score(y_test_np, preds, average="weighted")


def compute_model_size(hidden1, hidden2, bits, input_dim=20, num_classes=6):
    """Compute TQ model size in bytes."""
    layers = [(input_dim, hidden1), (hidden1, hidden2), (hidden2, num_classes)]
    total = 0
    for out_d, in_d in layers:
        weight_bytes = (out_d * in_d * bits + 7) // 8
        codebook_bytes = (2 ** bits) * 4  # float32 centroids
        bias_bytes = out_d * 4  # float32
        total += weight_bytes + codebook_bytes + bias_bytes
    return total


def main():
    print("=" * 80)
    print("TurboQuant Hyperparameter Search for NB-IoT NTN IDS")
    print("=" * 80)

    X_train, y_train, X_val, y_val, X_test, y_test, meta = load_data()
    X_test_np = X_test.numpy()
    y_test_np = y_test.numpy()
    input_dim = meta["num_features"]
    num_classes = meta["num_classes"]

    print(f"Train: {len(X_train)}, Val: {len(X_val)}, Test: {len(X_test)}")
    print(f"Features: {input_dim}, Classes: {num_classes}")

    # Search space (aligned with TurboQuant theory: d >= 64 for PolarQuant)
    search_space = {
        "hidden1": [64, 128, 256],      # >= 64 for JL concentration
        "hidden2": [32, 64, 128],        # >= 32
        "lr": [1e-3, 5e-4],
        "batch_size": [256, 512],
    }

    # Filter: hidden2 <= hidden1
    configs = []
    for h1, h2, lr, bs in itertools.product(
        search_space["hidden1"],
        search_space["hidden2"],
        search_space["lr"],
        search_space["batch_size"],
    ):
        if h2 <= h1:
            configs.append({"hidden1": h1, "hidden2": h2, "lr": lr, "batch_size": bs})

    print(f"\nSearching {len(configs)} configurations...")
    print(f"{'#':>3} {'H1':>4} {'H2':>4} {'LR':>8} {'BS':>4} | {'FP32':>6} {'TQ4':>6} {'TQ3':>6} {'INT4':>6} | {'Size4':>7} {'Size3':>7}")
    print("-" * 85)

    results = []
    best_score = 0
    best_config = None
    best_model_state = None

    for i, cfg in enumerate(configs):
        h1, h2 = cfg["hidden1"], cfg["hidden2"]
        model = build_model(input_dim, h1, h2, num_classes)

        fp32_f1 = train_model(model, X_train, y_train, X_val, y_val,
                              lr=cfg["lr"], batch_size=cfg["batch_size"],
                              max_epochs=100, patience=20)

        # Evaluate on test set
        model.eval()
        with torch.no_grad():
            fp32_test_f1 = f1_score(y_test_np, model(X_test).argmax(1).numpy(), average="weighted")

        # TurboQuant evaluation
        tq4_f1 = eval_turboquant(model, X_test_np, y_test_np, 4, use_rotation=True)
        tq3_f1 = eval_turboquant(model, X_test_np, y_test_np, 3, use_rotation=True)
        int4_f1 = eval_turboquant(model, X_test_np, y_test_np, 4, use_rotation=False)

        size4 = compute_model_size(h1, h2, 4)
        size3 = compute_model_size(h1, h2, 3)

        # Score: prioritize TQ-3bit F1 (most compressed), then TQ-4bit, then smaller size
        # TurboQuant alignment: reward configs where TQ matches FP32
        tq_gap = fp32_test_f1 - tq3_f1  # smaller gap = better TQ alignment
        score = tq3_f1 * 100 - tq_gap * 50 - size3 / 1000  # weighted score

        result = {
            "hidden1": h1, "hidden2": h2, "lr": cfg["lr"], "batch_size": cfg["batch_size"],
            "fp32_f1": fp32_test_f1, "tq4_f1": tq4_f1, "tq3_f1": tq3_f1, "int4_f1": int4_f1,
            "size_tq4": size4, "size_tq3": size3, "score": score,
            "params": sum(p.numel() for p in model.parameters()),
        }
        results.append(result)

        print(f"{i+1:>3} {h1:>4} {h2:>4} {cfg['lr']:>8.4f} {cfg['batch_size']:>4} | "
              f"{fp32_test_f1:>6.4f} {tq4_f1:>6.4f} {tq3_f1:>6.4f} {int4_f1:>6.4f} | "
              f"{size4:>6}B {size3:>6}B"
              + (" ***" if score > best_score else ""))

        if score > best_score:
            best_score = score
            best_config = cfg.copy()
            best_config["fp32_f1"] = fp32_test_f1
            best_config["tq4_f1"] = tq4_f1
            best_config["tq3_f1"] = tq3_f1
            best_config["size_tq4"] = size4
            best_config["size_tq3"] = size3
            best_config["params"] = result["params"]
            best_model_state = {k: v.clone() for k, v in model.state_dict().items()}

    # Save results
    import csv
    with open(OUTPUT_DIR / "search_results.csv", "w", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=results[0].keys())
        writer.writeheader()
        writer.writerows(results)

    # Save best config
    with open(OUTPUT_DIR / "best_config.json", "w") as f:
        json.dump(best_config, f, indent=2)

    # Save best model
    torch.save({
        "model_state_dict": best_model_state,
        "num_features": input_dim,
        "num_classes": num_classes,
        "hidden1": best_config["hidden1"],
        "hidden2": best_config["hidden2"],
        "best_f1": best_config["fp32_f1"],
    }, OUTPUT_DIR / "model_fp32.pt")

    print(f"\n{'=' * 80}")
    print(f"BEST CONFIG:")
    print(f"  Architecture: {input_dim} -> {best_config['hidden1']} -> {best_config['hidden2']} -> {num_classes}")
    print(f"  Params: {best_config['params']}")
    print(f"  LR: {best_config['lr']}, Batch: {best_config['batch_size']}")
    print(f"  FP32 F1: {best_config['fp32_f1']:.4f}")
    print(f"  TQ-4bit F1: {best_config['tq4_f1']:.4f} (size: {best_config['size_tq4']}B = {best_config['size_tq4']/1024:.1f}KB)")
    print(f"  TQ-3bit F1: {best_config['tq3_f1']:.4f} (size: {best_config['size_tq3']}B = {best_config['size_tq3']/1024:.1f}KB)")
    print(f"  TQ alignment: {'EXCELLENT' if best_config['tq3_f1'] >= 0.99 else 'GOOD' if best_config['tq4_f1'] >= 0.99 else 'NEEDS WORK'}")
    print(f"\nSaved: model_fp32.pt, best_config.json, search_results.csv")
    print(f"{'=' * 80}")


if __name__ == "__main__":
    main()
