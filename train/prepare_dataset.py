"""
prepare_dataset.py — CICIoT2023 data preparation for TurboQuant IDS
=====================================================================
Reads raw CSV files from data/ciciot2023/, selects 46 flow features,
encodes 34 classes (33 attacks + benign), performs a stratified 70/15/15
split, computes per-feature min/max from the training set only, and saves:
  - train.npz, val.npz, test.npz
  - norm_params.json
to data/ciciot2023/.
"""

import json
import os
import sys
import glob

import numpy as np
import pandas as pd
from sklearn.model_selection import train_test_split
from sklearn.preprocessing import LabelEncoder

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------

SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT = os.path.dirname(SCRIPT_DIR)
DATA_DIR = os.path.join(PROJECT_ROOT, "data", "ciciot2023")

FEATURES = [
    "flow_duration",
    "Header_Length",
    "Protocol Type",
    "Duration",
    "Rate",
    "Srate",
    "Drate",
    "fin_flag_number",
    "syn_flag_number",
    "rst_flag_number",
    "psh_flag_number",
    "ack_flag_number",
    "ece_flag_number",
    "cwr_flag_number",
    "ack_count",
    "syn_count",
    "fin_count",
    "urg_count",
    "rst_count",
    "HTTP",
    "HTTPS",
    "DNS",
    "Telnet",
    "SMTP",
    "SSH",
    "IRC",
    "TCP",
    "UDP",
    "DHCP",
    "ARP",
    "ICMP",
    "IPv",
    "LLC",
    "Tot sum",
    "Min",
    "Max",
    "AVG",
    "Std",
    "Tot size",
    "IAT",
    "Number",
    "Magnitue",
    "Radius",
    "Covariance",
    "Variance",
    "Weight",
]

# Candidate column names for the label, tried in order
LABEL_CANDIDATES = ["label", "Label", "attack_type", "class"]

RANDOM_STATE = 42
VAL_RATIO = 0.15   # fraction of full dataset reserved for validation
TEST_RATIO = 0.15  # fraction of full dataset reserved for test


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def find_label_column(columns):
    """Return the first matching label column name, or None."""
    col_lower = {c.lower(): c for c in columns}
    for candidate in LABEL_CANDIDATES:
        if candidate in columns:
            return candidate
        if candidate.lower() in col_lower:
            return col_lower[candidate.lower()]
    return None


def load_csvs(data_dir):
    """Load all CSV files in data_dir into a single DataFrame."""
    pattern = os.path.join(data_dir, "*.csv")
    csv_files = sorted(glob.glob(pattern))

    if not csv_files:
        print(
            "\nERROR: No CSV files found in:\n"
            f"  {data_dir}\n\n"
            "Please download the CICIoT2023 dataset from:\n"
            "  https://www.unb.ca/cic/datasets/iotdataset-2023.html\n"
            "and place the CSV files in the directory above, then re-run "
            "this script.\n"
        )
        sys.exit(1)

    frames = []
    for path in csv_files:
        print(f"  Loading {os.path.basename(path)} ...", end=" ", flush=True)
        df = pd.read_csv(path, low_memory=False)
        print(f"{len(df):,} rows")
        frames.append(df)

    combined = pd.concat(frames, ignore_index=True)
    print(f"\nTotal rows loaded: {len(combined):,}")
    return combined


def select_features(df, features):
    """
    Return a DataFrame containing only the requested feature columns that
    are actually present in df.  Warn about any that are missing.
    """
    available = set(df.columns)
    selected = [f for f in features if f in available]
    missing = [f for f in features if f not in available]

    if missing:
        print(
            f"\nWARNING: {len(missing)} feature(s) not found in CSV and will "
            "be skipped:"
        )
        for m in missing:
            print(f"  - {m}")

    print(f"\nUsing {len(selected)} / {len(features)} requested features.")
    return df[selected], selected


def clean(df):
    """Cast to float32, replace NaN and inf with 0."""
    df = df.apply(pd.to_numeric, errors="coerce")
    df = df.astype(np.float32)
    df.replace([np.inf, -np.inf], np.nan, inplace=True)
    df.fillna(0.0, inplace=True)
    return df


def compute_norm_params(X_train, feature_names):
    """
    Compute per-feature min/max from the training set only.
    If min == max for a feature, set max = min + 1 to avoid division by zero.
    Returns a dict mapping feature name -> {"min": float, "max": float}.
    """
    params = {}
    for i, name in enumerate(feature_names):
        col = X_train[:, i]
        fmin = float(col.min())
        fmax = float(col.max())
        if fmax == fmin:
            fmax = fmin + 1.0
        params[name] = {"min": fmin, "max": fmax}
    return params


def normalize(X, norm_params, feature_names):
    """Apply min-max normalization using precomputed params."""
    X_norm = X.copy()
    for i, name in enumerate(feature_names):
        fmin = norm_params[name]["min"]
        fmax = norm_params[name]["max"]
        X_norm[:, i] = (X_norm[:, i] - fmin) / (fmax - fmin)
    return X_norm


def save_split(path, X, y, label_classes):
    """Save a dataset split as a compressed .npz file."""
    np.savez_compressed(path, X=X, y=y, label_classes=label_classes)
    size_mb = os.path.getsize(path) / 1024 / 1024
    print(f"  Saved {os.path.basename(path)}  ({len(y):,} samples, {size_mb:.1f} MB)")


# ---------------------------------------------------------------------------
# Main pipeline
# ---------------------------------------------------------------------------

def main():
    print("=" * 60)
    print("CICIoT2023 Dataset Preparation")
    print("=" * 60)

    # ------------------------------------------------------------------
    # 1. Load raw CSVs
    # ------------------------------------------------------------------
    print("\n[1/6] Loading CSV files from:", DATA_DIR)
    df_raw = load_csvs(DATA_DIR)

    # ------------------------------------------------------------------
    # 2. Identify label column
    # ------------------------------------------------------------------
    print("\n[2/6] Identifying label column ...")
    label_col = find_label_column(df_raw.columns.tolist())
    if label_col is None:
        print(
            "ERROR: Could not find a label column.  Tried: "
            + ", ".join(LABEL_CANDIDATES)
        )
        print("Columns present:", df_raw.columns.tolist())
        sys.exit(1)
    print(f"  Using label column: '{label_col}'")

    labels_raw = df_raw[label_col].astype(str)
    unique_classes = sorted(labels_raw.unique())
    print(f"  Unique classes found: {len(unique_classes)}")
    for cls in unique_classes:
        count = (labels_raw == cls).sum()
        print(f"    {cls}: {count:,}")

    # ------------------------------------------------------------------
    # 3. Select and clean features
    # ------------------------------------------------------------------
    print("\n[3/6] Selecting features ...")
    df_feat, used_features = select_features(df_raw, FEATURES)

    print("\n[3/6] Cleaning feature matrix ...")
    X_df = clean(df_feat)
    X_all = X_df.values  # shape (N, F)

    # ------------------------------------------------------------------
    # 4. Encode labels
    # ------------------------------------------------------------------
    print("\n[4/6] Encoding labels ...")
    le = LabelEncoder()
    y_all = le.fit_transform(labels_raw).astype(np.int32)
    label_classes = le.classes_  # numpy array of string class names
    print(f"  Encoded {len(label_classes)} classes.")

    # ------------------------------------------------------------------
    # 5. Stratified split  70 / 15 / 15
    # ------------------------------------------------------------------
    print("\n[5/6] Performing stratified 70 / 15 / 15 split ...")

    # First split: train (70%) vs temp (30%)
    temp_ratio = VAL_RATIO + TEST_RATIO  # 0.30
    X_train, X_temp, y_train, y_temp = train_test_split(
        X_all,
        y_all,
        test_size=temp_ratio,
        stratify=y_all,
        random_state=RANDOM_STATE,
    )

    # Second split: val (15%) vs test (15%) — each is 50% of temp
    val_of_temp = VAL_RATIO / temp_ratio  # 0.5
    X_val, X_test, y_val, y_test = train_test_split(
        X_temp,
        y_temp,
        test_size=(1.0 - val_of_temp),
        stratify=y_temp,
        random_state=RANDOM_STATE,
    )

    print(f"  Train : {len(y_train):>8,} samples")
    print(f"  Val   : {len(y_val):>8,} samples")
    print(f"  Test  : {len(y_test):>8,} samples")

    # ------------------------------------------------------------------
    # 6. Compute normalization params from train only, then normalize
    # ------------------------------------------------------------------
    print("\n[6/6] Computing normalization parameters (train set only) ...")
    norm_params = compute_norm_params(X_train, used_features)

    X_train_n = normalize(X_train, norm_params, used_features)
    X_val_n   = normalize(X_val,   norm_params, used_features)
    X_test_n  = normalize(X_test,  norm_params, used_features)

    # ------------------------------------------------------------------
    # Save outputs
    # ------------------------------------------------------------------
    print("\nSaving outputs to:", DATA_DIR)

    save_split(os.path.join(DATA_DIR, "train.npz"), X_train_n, y_train, label_classes)
    save_split(os.path.join(DATA_DIR, "val.npz"),   X_val_n,   y_val,   label_classes)
    save_split(os.path.join(DATA_DIR, "test.npz"),  X_test_n,  y_test,  label_classes)

    norm_path = os.path.join(DATA_DIR, "norm_params.json")
    meta = {
        "features": used_features,
        "num_features": len(used_features),
        "num_classes": int(len(label_classes)),
        "classes": label_classes.tolist(),
        "norm": norm_params,
        "split": {
            "train": int(len(y_train)),
            "val":   int(len(y_val)),
            "test":  int(len(y_test)),
        },
        "random_state": RANDOM_STATE,
    }
    with open(norm_path, "w") as fh:
        json.dump(meta, fh, indent=2)
    print(f"  Saved norm_params.json")

    print("\nDone.")


if __name__ == "__main__":
    main()
