#!/usr/bin/env python3
"""Export CICIoT2023 test set as compact binary for C simulator.

Format: header (2 x uint32) + sequential records of [46 x float32, 1 x uint8]
Header: num_samples, num_features
Per sample: 46*4 + 1 = 185 bytes

Input:  data/ciciot2023/test.npz
Output: data/ciciot2023/test_set.bin
"""

import struct
import numpy as np
from pathlib import Path

DATA_DIR = Path(__file__).parent.parent / "data" / "ciciot2023"


def main():
    d = np.load(DATA_DIR / "test.npz")
    X = d["X"].astype(np.float32)
    y = d["y"].astype(np.uint8)

    out_path = DATA_DIR / "test_set.bin"
    with open(out_path, "wb") as f:
        f.write(struct.pack("<II", len(X), X.shape[1]))
        for i in range(len(X)):
            f.write(X[i].tobytes())
            f.write(struct.pack("B", y[i]))

    size_mb = out_path.stat().st_size / (1024 * 1024)
    print(f"Written: {out_path} ({len(X)} samples, {size_mb:.1f} MB)")


if __name__ == "__main__":
    main()
