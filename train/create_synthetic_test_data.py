#!/usr/bin/env python3
"""Create a small synthetic dataset mimicking CICIoT2023 structure for testing.

This is NOT for real experiments — only for verifying the pipeline works end-to-end.
Replace with real CICIoT2023 data for actual paper results.

Creates: data/ciciot2023/train.npz, val.npz, test.npz, norm_params.json
"""

import json
import numpy as np
from pathlib import Path

DATA_DIR = Path(__file__).parent.parent / "data" / "ciciot2023"

NUM_FEATURES = 46
NUM_CLASSES = 34
TRAIN_SIZE = 5000
VAL_SIZE = 1000
TEST_SIZE = 1000

FEATURE_NAMES = [
    "flow_duration", "Header_Length", "Protocol Type", "Duration",
    "Rate", "Srate", "Drate", "fin_flag_number", "syn_flag_number",
    "rst_flag_number", "psh_flag_number", "ack_flag_number",
    "ece_flag_number", "cwr_flag_number", "ack_count",
    "syn_count", "fin_count", "urg_count", "rst_count",
    "HTTP", "HTTPS", "DNS", "Telnet", "SMTP", "SSH", "IRC",
    "TCP", "UDP", "DHCP", "ARP", "ICMP", "IPv", "LLC",
    "Tot sum", "Min", "Max", "AVG", "Std", "Tot size",
    "IAT", "Number", "Magnitue", "Radius", "Covariance",
    "Variance", "Weight"
]

CLASS_NAMES = [
    "Benign",
    "DDoS-ICMP_Flood", "DDoS-UDP_Flood", "DDoS-TCP_Flood",
    "DDoS-PSHACK_Flood", "DDoS-SYN_Flood", "DDoS-RSTFINFlood",
    "DDoS-SynonymousIP_Flood", "DDoS-ICMP_Fragmentation",
    "DDoS-ACK_Fragmentation", "DDoS-HTTP_Flood",
    "DoS-UDP_Flood", "DoS-TCP_Flood", "DoS-SYN_Flood",
    "DoS-HTTP_Flood", "DoS-ICMP_Flood",
    "Mirai-greeth_flood", "Mirai-greip_flood", "Mirai-udpplain",
    "Mirai-ackflooding", "Mirai-hostbrute",
    "Recon-PingSweep", "Recon-OSScan", "Recon-PortScan",
    "Recon-HostDiscovery",
    "BruteForce-SSH", "BruteForce-FTP", "BruteForce-Telnet",
    "Spoofing-DNS", "Spoofing-ARP", "Spoofing-DHCP",
    "Web-BruteForce", "Web-XSS", "Web-SQLi"
]


def generate_split(rng, size):
    """Generate synthetic features with class-correlated patterns."""
    X = rng.randn(size, NUM_FEATURES).astype(np.float32)

    # Create class-dependent patterns so the NN can actually learn something
    y = rng.randint(0, NUM_CLASSES, size=size).astype(np.int32)

    for i in range(size):
        cls = y[i]
        # Add class-specific signal to first few features
        X[i, 0] += cls * 0.5  # flow_duration correlates with class
        X[i, 1] += (cls % 10) * 0.3  # Header_Length
        X[i, 2] += (1 if cls > 0 else -1) * 2.0  # Protocol Type: attack vs benign
        # Add noise-scaled class indicator
        X[i, cls % NUM_FEATURES] += 3.0

    # Make features positive (mimicking real network flow features)
    X = np.abs(X) + 0.1

    return X, y


def main():
    DATA_DIR.mkdir(parents=True, exist_ok=True)
    rng = np.random.RandomState(42)

    X_train, y_train = generate_split(rng, TRAIN_SIZE)
    X_val, y_val = generate_split(rng, VAL_SIZE)
    X_test, y_test = generate_split(rng, TEST_SIZE)

    # Compute normalization from training set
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

    print(f"Synthetic dataset created in {DATA_DIR}:")
    print(f"  Train: {X_train.shape}")
    print(f"  Val:   {X_val.shape}")
    print(f"  Test:  {X_test.shape}")
    print(f"  Classes: {NUM_CLASSES}")
    print(f"  Features: {NUM_FEATURES}")
    print("\nWARNING: This is synthetic data for pipeline testing only!")
    print("Replace with real CICIoT2023 for paper experiments.")


if __name__ == "__main__":
    main()
