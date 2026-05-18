#!/usr/bin/env python3
"""Train FP32 IDS MLP on CICIoT2023.

Architecture: 46 -> 128 (ReLU) -> 64 (ReLU) -> 34 (softmax)
Uses class-weighted cross-entropy to handle imbalanced attack types.
Early stopping on validation weighted F1.

Input:  data/ciciot2023/{train,val}.npz, norm_params.json
Output: train/model_fp32.pt
"""

import json
import numpy as np
import torch
import torch.nn as nn
from pathlib import Path
from sklearn.metrics import f1_score, classification_report
from torch.utils.data import DataLoader, TensorDataset

DATA_DIR = Path(__file__).parent.parent / "data" / "ciciot2023"
MODEL_PATH = Path(__file__).parent / "model_fp32.pt"


class IDSModel(nn.Module):
    """MLP IDS: configurable dimensions (default: 20 -> 64 -> 32 -> 6)."""

    def __init__(self, input_dim=20, hidden1=64, hidden2=32, num_classes=6):
        super().__init__()
        self.fc1 = nn.Linear(input_dim, hidden1)
        self.fc2 = nn.Linear(hidden1, hidden2)
        self.fc3 = nn.Linear(hidden2, num_classes)
        self.relu = nn.ReLU()

    def forward(self, x):
        x = self.relu(self.fc1(x))
        x = self.relu(self.fc2(x))
        x = self.fc3(x)  # raw logits; CE loss applies softmax
        return x


def load_data():
    """Load preprocessed splits and normalize features."""
    with open(DATA_DIR / "norm_params.json") as f:
        meta = json.load(f)

    feat_min = np.array(meta["min"], dtype=np.float32)
    feat_max = np.array(meta["max"], dtype=np.float32)
    num_features = meta["num_features"]
    num_classes = meta["num_classes"]

    def load_split(name):
        d = np.load(DATA_DIR / f"{name}.npz")
        X = d["X"].astype(np.float32)
        y = d["y"].astype(np.int64)
        # Normalize to [0, 1]
        X = (X - feat_min) / (feat_max - feat_min)
        X = np.clip(X, 0.0, 1.0)
        return torch.tensor(X), torch.tensor(y)

    X_train, y_train = load_split("train")
    X_val, y_val = load_split("val")

    return X_train, y_train, X_val, y_val, num_features, num_classes


def compute_class_weights(y_train, num_classes):
    """Inverse frequency class weights for imbalanced dataset."""
    counts = np.bincount(y_train.numpy(), minlength=num_classes).astype(np.float32)
    counts = np.maximum(counts, 1.0)  # avoid division by zero
    weights = len(y_train) / (num_classes * counts)
    return torch.tensor(weights)


def train():
    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    print(f"Device: {device}")

    X_train, y_train, X_val, y_val, num_features, num_classes = load_data()
    print(f"Train: {X_train.shape}, Val: {X_val.shape}")
    print(f"Features: {num_features}, Classes: {num_classes}")

    class_weights = compute_class_weights(y_train, num_classes).to(device)
    model = IDSModel(input_dim=num_features, num_classes=num_classes).to(device)

    criterion = nn.CrossEntropyLoss(weight=class_weights)
    optimizer = torch.optim.Adam(model.parameters(), lr=1e-3)
    scheduler = torch.optim.lr_scheduler.ReduceLROnPlateau(optimizer, patience=3, factor=0.5)

    train_loader = DataLoader(
        TensorDataset(X_train, y_train), batch_size=256, shuffle=True  # 256 per hyperparameter search
    )
    val_loader = DataLoader(
        TensorDataset(X_val, y_val), batch_size=4096, shuffle=False
    )

    best_f1 = 0.0
    patience_counter = 0
    max_patience = 20  # more patience for convergence

    for epoch in range(100):
        # Train
        model.train()
        total_loss = 0.0
        for X_batch, y_batch in train_loader:
            X_batch, y_batch = X_batch.to(device), y_batch.to(device)
            optimizer.zero_grad()
            out = model(X_batch)
            loss = criterion(out, y_batch)
            loss.backward()
            optimizer.step()
            total_loss += loss.item()

        # Validate
        model.eval()
        all_preds = []
        all_true = []
        with torch.no_grad():
            for X_batch, y_batch in val_loader:
                X_batch = X_batch.to(device)
                preds = model(X_batch).argmax(dim=1).cpu().numpy()
                all_preds.extend(preds)
                all_true.extend(y_batch.numpy())

        val_f1 = f1_score(all_true, all_preds, average="weighted")
        avg_loss = total_loss / len(train_loader)
        scheduler.step(val_f1)

        print(f"Epoch {epoch+1:3d} | loss={avg_loss:.4f} | val_f1={val_f1:.4f} | lr={optimizer.param_groups[0]['lr']:.6f}")

        if val_f1 > best_f1:
            best_f1 = val_f1
            patience_counter = 0
            torch.save({
                "model_state_dict": model.state_dict(),
                "num_features": num_features,
                "num_classes": num_classes,
                "hidden1": model.fc1.out_features,
                "hidden2": model.fc2.out_features,
                "best_f1": best_f1,
            }, MODEL_PATH)
            print(f"  -> Saved best model (F1={best_f1:.4f})")
        else:
            patience_counter += 1
            if patience_counter >= max_patience:
                print(f"Early stopping at epoch {epoch+1}")
                break

    # Final evaluation
    checkpoint = torch.load(MODEL_PATH, weights_only=True)
    model.load_state_dict(checkpoint["model_state_dict"])
    model.eval()
    all_preds = []
    all_true = []
    with torch.no_grad():
        for X_batch, y_batch in val_loader:
            X_batch = X_batch.to(device)
            preds = model(X_batch).argmax(dim=1).cpu().numpy()
            all_preds.extend(preds)
            all_true.extend(y_batch.numpy())

    print(f"\nBest validation weighted F1: {best_f1:.4f}")
    print("\nClassification report:")
    print(classification_report(all_true, all_preds))
    print(f"Model saved to {MODEL_PATH}")


if __name__ == "__main__":
    train()
