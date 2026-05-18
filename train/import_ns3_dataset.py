#!/usr/bin/env python3
"""Import ns-3 NB-IoT NTN dataset CSV into train/val/test .npz format.

Reads the CSV output from ns-3 IdsFeatureTracer and produces the same
format as generate_nbiot_ntn_dataset.py for pipeline compatibility.

Usage: python import_ns3_dataset.py <path_to_dataset.csv>

Input:  CSV with 20 feature columns + 1 label column
Output: data/ciciot2023/{train,val,test}.npz, norm_params.json
"""

import json
import sys
import numpy as np
import pandas as pd
from pathlib import Path
from sklearn.model_selection import train_test_split

DATA_DIR = Path(__file__).parent.parent / "data" / "ciciot2023"

FEATURE_NAMES = [
    "ip_payload_length", "ip_next_header", "ip_hop_limit",
    "udp_src_port", "udp_dst_port", "udp_length",
    "coap_type", "coap_code", "coap_tkl", "direction",
    "nrsrp", "nrsrq", "ce_level", "timing_advance", "tx_power",
    "ta_common", "k_offset",
    "window_pkt_count", "window_byte_count", "window_conn_attempts"
]

CLASS_NAMES = [
    "Benign", "Flood", "C2_Beacon",
    "RACH_Flood", "Spoofing_Replay", "Data_Exfiltration"
]


def main():
    if len(sys.argv) < 2:
        print("Usage: python import_ns3_dataset.py <dataset.csv>")
        sys.exit(1)

    csv_path = sys.argv[1]
    print(f"Loading {csv_path}...")
    df = pd.read_csv(csv_path)

    X = df[FEATURE_NAMES].values.astype(np.float32)
    y = df["label"].values.astype(np.int32)

    X = np.nan_to_num(X, nan=0.0, posinf=0.0, neginf=0.0)

    print(f"Loaded {len(X)} samples, {X.shape[1]} features")
    print(f"Class distribution: {np.bincount(y, minlength=len(CLASS_NAMES))}")

    X_train, X_temp, y_train, y_temp = train_test_split(
        X, y, test_size=0.3, random_state=42, stratify=y
    )
    X_val, X_test, y_val, y_test = train_test_split(
        X_temp, y_temp, test_size=0.5, random_state=42, stratify=y_temp
    )

    feat_min = X_train.min(axis=0).tolist()
    feat_max = X_train.max(axis=0).tolist()
    for i in range(len(feat_max)):
        if feat_max[i] <= feat_min[i]:
            feat_max[i] = feat_min[i] + 1.0

    DATA_DIR.mkdir(parents=True, exist_ok=True)
    np.savez(DATA_DIR / "train.npz", X=X_train, y=y_train)
    np.savez(DATA_DIR / "val.npz", X=X_val, y=y_val)
    np.savez(DATA_DIR / "test.npz", X=X_test, y=y_test)

    meta = {
        "min": feat_min,
        "max": feat_max,
        "num_features": len(FEATURE_NAMES),
        "num_classes": len(CLASS_NAMES),
        "class_names": CLASS_NAMES,
        "feature_names": FEATURE_NAMES,
    }
    with open(DATA_DIR / "norm_params.json", "w") as f:
        json.dump(meta, f, indent=2)

    print(f"\nSaved to {DATA_DIR}:")
    print(f"  Train: {X_train.shape}")
    print(f"  Val:   {X_val.shape}")
    print(f"  Test:  {X_test.shape}")


if __name__ == "__main__":
    main()
