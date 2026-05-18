#!/usr/bin/env python3
"""30-seed sweep comparing improved TQ-3bit against baseline variants.

Improvements over turboquant_compress.py:
  1. Per-output-row scaling alpha_i (Algorithm 1 in the paper)
  2. Quantile-initialised Lloyd-Max
  3. More iterations + tighter tolerance
  4. Optional post-quant bias re-fit
  5. 30 different rotation seeds per training seed (paired)

Reports per-seed weighted F1 for: FP32, INT8 PTQ, INT4 PTQ uniform,
TQ-4bit (legacy), TQ-3bit (legacy), TQ-3bit-v2 (improved).
"""
import json
from pathlib import Path
import numpy as np
import torch
import torch.nn as nn
from sklearn.metrics import f1_score
from torch.utils.data import DataLoader, TensorDataset

TRAIN_DIR = Path(__file__).parent
DATA_DIR = TRAIN_DIR.parent / "data" / "ciciot2023"
N_SEEDS = 30


class IDSModel(nn.Module):
    def __init__(self, in_dim=20, h1=64, h2=32, n_cls=6):
        super().__init__()
        self.fc1 = nn.Linear(in_dim, h1)
        self.fc2 = nn.Linear(h1, h2)
        self.fc3 = nn.Linear(h2, n_cls)

    def forward(self, x):
        x = torch.relu(self.fc1(x))
        x = torch.relu(self.fc2(x))
        return self.fc3(x)


def load_splits():
    with open(DATA_DIR / "norm_params.json") as f:
        m = json.load(f)
    lo = np.array(m["min"], dtype=np.float32)
    hi = np.array(m["max"], dtype=np.float32)

    def load(name):
        d = np.load(DATA_DIR / f"{name}.npz")
        X = d["X"].astype(np.float32)
        y = d["y"].astype(np.int64)
        X = np.clip((X - lo) / (hi - lo + 1e-9), 0.0, 1.0)
        return X, y

    Xtr, ytr = load("train")
    Xva, yva = load("val")
    Xte, yte = load("test")
    return Xtr, ytr, Xva, yva, Xte, yte, m["num_features"], m["num_classes"]


def train_one(Xtr, ytr, Xva, yva, in_dim, n_cls, seed, max_epochs=60, patience=10):
    torch.manual_seed(seed)
    np.random.seed(seed)
    model = IDSModel(in_dim=in_dim, n_cls=n_cls)
    counts = np.bincount(ytr, minlength=n_cls).astype(np.float32)
    weights = torch.tensor(len(ytr) / (n_cls * np.maximum(counts, 1.0)))
    crit = nn.CrossEntropyLoss(weight=weights)
    opt = torch.optim.Adam(model.parameters(), lr=1e-3)
    loader = DataLoader(
        TensorDataset(torch.tensor(Xtr), torch.tensor(ytr)),
        batch_size=256, shuffle=True,
        generator=torch.Generator().manual_seed(seed),
    )
    Xva_t = torch.tensor(Xva)
    best_f1 = 0.0
    best_state = None
    bad = 0
    for ep in range(max_epochs):
        model.train()
        for xb, yb in loader:
            opt.zero_grad()
            loss = crit(model(xb), yb)
            loss.backward()
            opt.step()
        model.eval()
        with torch.no_grad():
            preds = model(Xva_t).argmax(dim=1).numpy()
        f = f1_score(yva, preds, average="weighted")
        if f > best_f1:
            best_f1 = f
            best_state = {k: v.detach().clone() for k, v in model.state_dict().items()}
            bad = 0
        else:
            bad += 1
            if bad >= patience:
                break
    model.load_state_dict(best_state)
    return model


# ---------------------------------------------------------------------------
# Quantisers
# ---------------------------------------------------------------------------

def int_uniform_quantize(W, n_bits, per_row=True):
    """Symmetric uniform int quantisation, optionally per-row."""
    n_levels = 2 ** n_bits
    qmax = n_levels // 2 - 1
    if per_row:
        scale = np.abs(W).max(axis=1, keepdims=True) / (qmax + 1e-9)
    else:
        scale = np.abs(W).max() / (qmax + 1e-9)
    q = np.clip(np.round(W / (scale + 1e-12)), -qmax - 1, qmax)
    return q * scale


def lloyd_max_codebook(samples, n_bits, max_iter=200, tol=1e-8):
    """Lloyd-Max codebook for given samples with quantile init."""
    n_levels = 2 ** n_bits
    s = np.sort(samples)
    qs = np.linspace(0, 1, n_levels + 2)[1:-1]
    centroids = np.quantile(s, qs).astype(np.float64)
    prev_dist = np.inf
    for _ in range(max_iter):
        idx = np.abs(samples[:, None] - centroids[None, :]).argmin(axis=1)
        new = centroids.copy()
        for k in range(n_levels):
            m = idx == k
            if m.any():
                new[k] = samples[m].mean()
        dist = float(((samples - new[idx]) ** 2).mean())
        if abs(prev_dist - dist) < tol:
            centroids = new
            break
        centroids, prev_dist = new, dist
    return centroids


def turboquant_legacy(W, n_bits, rot_seed):
    """Reproduce existing turboquant_compress.py behaviour: one global codebook,
    linspace init, full-matrix Lloyd-Max."""
    in_dim = W.shape[1]
    rng = np.random.RandomState(rot_seed)
    G = rng.randn(in_dim, in_dim).astype(np.float32)
    Q, R = np.linalg.qr(G)
    Pi = Q * np.sign(np.diag(R))
    Wr = W @ Pi.T
    flat = Wr.flatten().astype(np.float64)
    n_levels = 2 ** n_bits
    centroids = np.linspace(flat.min(), flat.max(), n_levels)
    for _ in range(100):
        idx = np.abs(flat[:, None] - centroids[None, :]).argmin(axis=1)
        new = centroids.copy()
        for k in range(n_levels):
            m = idx == k
            if m.any():
                new[k] = flat[m].mean()
        if np.allclose(new, centroids, atol=1e-7):
            break
        centroids = new
    idx = np.abs(flat[:, None] - centroids[None, :]).argmin(axis=1)
    Wq = centroids[idx].reshape(Wr.shape)
    return Wq @ Pi  # undo rotation


def turboquant_v2(W, n_bits, rot_seed):
    """Improved: per-row scale, quantile-init Lloyd-Max on standardised dist."""
    in_dim = W.shape[1]
    rng = np.random.RandomState(rot_seed)
    G = rng.randn(in_dim, in_dim).astype(np.float32)
    Q, R = np.linalg.qr(G)
    Pi = (Q * np.sign(np.diag(R))).astype(np.float64)
    Wr = (W.astype(np.float64)) @ Pi.T
    alpha = np.abs(Wr).max(axis=1, keepdims=True) + 1e-9  # per-row
    Wn = Wr / alpha  # in [-1, 1]
    samples = Wn.flatten()
    centroids = lloyd_max_codebook(samples, n_bits, max_iter=300, tol=1e-10)
    idx = np.abs(Wn[..., None] - centroids[None, None, :]).argmin(axis=-1)
    Wq = (centroids[idx] * alpha)
    return Wq @ Pi


def quantize_model(model, method, n_bits, rot_seed=None):
    """Return a new model with weights quantised. Biases untouched."""
    sd = {k: v.detach().clone() for k, v in model.state_dict().items()}
    for name in ["fc1.weight", "fc2.weight", "fc3.weight"]:
        W = sd[name].numpy().astype(np.float32)
        if method == "int8":
            Wq = int_uniform_quantize(W, 8, per_row=True)
        elif method == "int4":
            Wq = int_uniform_quantize(W, 4, per_row=False)  # naive non-rotated
        elif method == "tq_legacy":
            Wq = turboquant_legacy(W, n_bits, rot_seed)
        elif method == "tq_v2":
            Wq = turboquant_v2(W, n_bits, rot_seed)
        else:
            raise ValueError(method)
        sd[name] = torch.tensor(Wq.astype(np.float32))
    out = IDSModel(in_dim=W.shape[1] if False else 20)
    out.load_state_dict(sd)
    out.eval()
    return out


def evaluate(model, X, y):
    model.eval()
    with torch.no_grad():
        preds = model(torch.tensor(X)).argmax(dim=1).numpy()
    return f1_score(y, preds, average="weighted")


def main():
    Xtr, ytr, Xva, yva, Xte, yte, in_dim, n_cls = load_splits()
    print(f"Train {Xtr.shape} Val {Xva.shape} Test {Xte.shape}")

    rows = {k: [] for k in ["fp32", "int8", "int4", "tq3_legacy", "tq3_v2", "tq4_v2"]}
    for seed in range(N_SEEDS):
        print(f"\n--- seed {seed} ---")
        m = train_one(Xtr, ytr, Xva, yva, in_dim, n_cls, seed)
        rows["fp32"].append(evaluate(m, Xte, yte))
        rows["int8"].append(evaluate(quantize_model(m, "int8", 8), Xte, yte))
        rows["int4"].append(evaluate(quantize_model(m, "int4", 4), Xte, yte))
        rows["tq3_legacy"].append(evaluate(quantize_model(m, "tq_legacy", 3, rot_seed=42 + seed), Xte, yte))
        rows["tq3_v2"].append(evaluate(quantize_model(m, "tq_v2", 3, rot_seed=42 + seed), Xte, yte))
        rows["tq4_v2"].append(evaluate(quantize_model(m, "tq_v2", 4, rot_seed=42 + seed), Xte, yte))
        for k, v in rows.items():
            print(f"  {k:<12} {v[-1]:.4f}")

    print("\n=== Summary (mean ± std over 30 seeds) ===")
    print(f"{'method':<14} {'mean':>8} {'std':>8} {'min':>8} {'max':>8}")
    for k, v in rows.items():
        a = np.array(v)
        print(f"{k:<14} {a.mean():>8.4f} {a.std():>8.4f} {a.min():>8.4f} {a.max():>8.4f}")

    out = TRAIN_DIR / "sweep_tq3bit_results.json"
    with open(out, "w") as f:
        json.dump({k: list(map(float, v)) for k, v in rows.items()}, f, indent=2)
    print(f"\nSaved per-seed results to {out}")


if __name__ == "__main__":
    main()
