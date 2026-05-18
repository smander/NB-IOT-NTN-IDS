#!/usr/bin/env python3
"""Generate synthetic NB-IoT NTN dataset with 20 features and 6 classes.

For pipeline testing until ns-3 simulation produces real data.
Features match docs/dataset_readme.md specification.

Output: data/ciciot2023/{train,val,test}.npz, norm_params.json
(uses same directory for pipeline compatibility)
"""

import json
import numpy as np
from pathlib import Path

DATA_DIR = Path(__file__).parent.parent / "data" / "ciciot2023"

NUM_FEATURES = 20
NUM_CLASSES = 6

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


def generate_benign(rng, n):
    """Normal NB-IoT telemetry: CoAP POST, small payload, low rate."""
    X = np.zeros((n, NUM_FEATURES), dtype=np.float32)
    X[:, 0] = rng.normal(80, 30, n).clip(15, 317)
    X[:, 1] = 17
    X[:, 2] = rng.randint(60, 65, n)
    X[:, 3] = rng.randint(49152, 65535, n)
    X[:, 4] = 5683
    X[:, 5] = X[:, 0] + 8
    X[:, 6] = rng.choice([0, 1], n, p=[0.3, 0.7])
    X[:, 7] = 2
    X[:, 8] = rng.randint(1, 5, n)
    X[:, 9] = rng.choice([0, 1], n, p=[0.8, 0.2])
    X[:, 10] = rng.randint(40, 80, n)
    X[:, 11] = rng.randint(15, 30, n)
    X[:, 12] = rng.choice([0, 1, 2], n, p=[0.7, 0.2, 0.1])
    X[:, 13] = rng.normal(400, 100, n).clip(0, 1282)
    X[:, 14] = rng.normal(14, 3, n).clip(-40, 23)
    X[:, 15] = rng.normal(130000, 5000, n)
    X[:, 16] = rng.randint(10, 50, n)
    X[:, 17] = rng.poisson(2, n).clip(0, 20)
    X[:, 18] = (X[:, 17] * X[:, 0]).clip(0, 5000)
    X[:, 19] = rng.choice([0, 1], n, p=[0.95, 0.05])
    return X


def generate_flood(rng, n):
    """UDP flood: high packet rate, random ports, small packets."""
    X = generate_benign(rng, n)
    X[:, 0] = rng.normal(40, 10, n).clip(15, 100)
    X[:, 4] = rng.randint(1, 65535, n)
    X[:, 5] = X[:, 0] + 8
    X[:, 6] = 1
    X[:, 7] = rng.randint(0, 5, n)
    X[:, 17] = rng.poisson(40, n).clip(10, 200)
    X[:, 18] = (X[:, 17] * X[:, 0]).clip(0, 50000)
    return X


def generate_c2_beacon(rng, n):
    """C2 beacon: periodic small packets to unusual port."""
    X = generate_benign(rng, n)
    X[:, 0] = rng.normal(30, 5, n).clip(15, 60)
    X[:, 4] = rng.choice([4444, 8888, 31337, 12345], n)
    X[:, 5] = X[:, 0] + 8
    X[:, 7] = 1
    X[:, 9] = rng.choice([0, 1], n, p=[0.5, 0.5])
    X[:, 17] = rng.poisson(5, n).clip(1, 20)
    X[:, 18] = (X[:, 17] * X[:, 0]).clip(0, 2000)
    return X


def generate_rach_flood(rng, n):
    """RACH flood: many connection attempts, exhausting NPRACH slots."""
    X = generate_benign(rng, n)
    X[:, 0] = rng.normal(50, 10, n).clip(15, 100)
    X[:, 19] = rng.poisson(15, n).clip(5, 100)
    X[:, 17] = rng.poisson(8, n).clip(2, 50)
    X[:, 18] = (X[:, 17] * X[:, 0]).clip(0, 5000)
    return X


def generate_spoofing(rng, n):
    """Spoofing/replay: stale timing advance, duplicate patterns."""
    X = generate_benign(rng, n)
    X[:, 13] = rng.normal(800, 200, n).clip(0, 1282)
    X[:, 15] = rng.normal(100000, 20000, n)
    X[:, 8] = 0
    return X


def generate_exfiltration(rng, n):
    """Data exfiltration: large payloads, high uplink volume."""
    X = generate_benign(rng, n)
    X[:, 0] = rng.normal(800, 300, n).clip(300, 1600)
    X[:, 4] = rng.randint(8000, 9000, n)
    X[:, 5] = X[:, 0] + 8
    X[:, 9] = 0
    X[:, 17] = rng.poisson(10, n).clip(3, 30)
    X[:, 18] = (X[:, 17] * X[:, 0]).clip(0, 50000)
    return X


GENERATORS = [
    generate_benign,
    generate_flood,
    generate_c2_beacon,
    generate_rach_flood,
    generate_spoofing,
    generate_exfiltration,
]


def generate_dataset(rng, total_samples, benign_ratio=0.6):
    """Generate dataset with specified benign/attack ratio."""
    n_benign = int(total_samples * benign_ratio)
    n_per_attack = (total_samples - n_benign) // 5
    n_remainder = total_samples - n_benign - 5 * n_per_attack

    counts = [n_benign, n_per_attack, n_per_attack, n_per_attack,
              n_per_attack, n_per_attack + n_remainder]

    X_parts = []
    y_parts = []
    for class_id, (gen, count) in enumerate(zip(GENERATORS, counts)):
        X_parts.append(gen(rng, count))
        y_parts.append(np.full(count, class_id, dtype=np.int32))

    X = np.concatenate(X_parts)
    y = np.concatenate(y_parts)

    perm = rng.permutation(len(X))
    return X[perm], y[perm]


def main():
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    rng = np.random.RandomState(42)

    X_train, y_train = generate_dataset(rng, 300000, benign_ratio=0.6)
    X_val, y_val = generate_dataset(rng, 50000, benign_ratio=0.6)
    X_test, y_test = generate_dataset(rng, 50000, benign_ratio=0.9)

    feat_min = X_train.min(axis=0).tolist()
    feat_max = X_train.max(axis=0).tolist()
    for i in range(len(feat_max)):
        if feat_max[i] <= feat_min[i]:
            feat_max[i] = feat_min[i] + 1.0

    np.savez(DATA_DIR / "train.npz", X=X_train, y=y_train)
    np.savez(DATA_DIR / "val.npz", X=X_val, y=y_val)
    np.savez(DATA_DIR / "test.npz", X=X_test, y=y_test)

    meta = {
        "min": feat_min,
        "max": feat_max,
        "num_features": NUM_FEATURES,
        "num_classes": NUM_CLASSES,
        "class_names": CLASS_NAMES,
        "feature_names": FEATURE_NAMES,
    }
    with open(DATA_DIR / "norm_params.json", "w") as f:
        json.dump(meta, f, indent=2)

    print(f"NB-IoT NTN synthetic dataset created in {DATA_DIR}:")
    print(f"  Train: {X_train.shape} (benign: {(y_train==0).sum()}, attacks: {(y_train>0).sum()})")
    print(f"  Val:   {X_val.shape}")
    print(f"  Test:  {X_test.shape} (benign: {(y_test==0).sum()}, attacks: {(y_test>0).sum()})")
    print(f"  Classes: {CLASS_NAMES}")
    print(f"  Features: {NUM_FEATURES}")


if __name__ == "__main__":
    main()
