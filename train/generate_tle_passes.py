"""
generate_tle_passes.py
======================
Computes Iridium NEXT satellite passes visible from Kyiv, Ukraine over a
7-day simulation window and writes the merged pass schedule to a CSV file.

Usage:
    python train/generate_tle_passes.py

Input:
    data/tle/iridium_next.tle   (CelesTrak two-line or three-line TLE format)

Output:
    data/passes/iridium_kyiv_7days.csv

Columns:
    pass_start_sec    – seconds after simulation epoch (2026-01-01 00:00:00 UTC)
    pass_end_sec      – seconds after simulation epoch
    max_elevation_deg – peak elevation angle during the pass (degrees)
    duration_sec      – pass_end_sec - pass_start_sec

Coordinate notes:
    ECI-to-topocentric elevation is computed with ~2° accuracy using a
    spherical Earth model and the Greenwich Mean Sidereal Time (GMST) at
    simulation epoch plus elapsed time.  Accuracy is sufficient for
    connectivity-window simulation.

Dependencies:
    sgp4 >= 2.22  (pip install sgp4)
    numpy, pandas  (already in requirements.txt)
"""

import math
import os
import sys
import numpy as np
import pandas as pd
from sgp4.api import Satrec, jday

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------
SCRIPT_DIR    = os.path.dirname(os.path.abspath(__file__))
PROJECT_ROOT  = os.path.dirname(SCRIPT_DIR)

TLE_PATH      = os.path.join(PROJECT_ROOT, "data", "tle", "iridium_next.tle")
OUTPUT_PATH   = os.path.join(PROJECT_ROOT, "data", "passes", "iridium_kyiv_7days.csv")

# Observer – Kyiv, Ukraine
OBS_LAT_DEG   =  50.45   # degrees North
OBS_LON_DEG   =  30.52   # degrees East
OBS_ALT_KM    =   0.180  # ~180 m above sea level

# Pass filter
MIN_ELEV_DEG  = 10.0     # minimum elevation to count as "visible"
MIN_DURATION  = 30.0     # seconds – discard shorter contacts

# Simulation window
SIM_DAYS      = 7
TIME_STEP_SEC = 10.0     # seconds between samples

# Simulation epoch: 2026-01-01 00:00:00 UTC
EPOCH_YEAR, EPOCH_MON, EPOCH_DAY = 2026, 1, 1
EPOCH_HR, EPOCH_MIN, EPOCH_SEC   = 0, 0, 0.0

# Earth radius (km) – WGS-72 mean (matches sgp4 convention)
RE_KM = 6378.135

# ---------------------------------------------------------------------------
# Helper: Julian date of simulation epoch
# ---------------------------------------------------------------------------
def _epoch_jd():
    jd, fr = jday(EPOCH_YEAR, EPOCH_MON, EPOCH_DAY,
                  EPOCH_HR, EPOCH_MIN, EPOCH_SEC)
    return jd, fr


# ---------------------------------------------------------------------------
# GMST (radians) for a given Julian date
# ---------------------------------------------------------------------------
def gmst_rad(jd_full: float) -> float:
    """
    Approximate Greenwich Mean Sidereal Time in radians.
    Accurate to ~0.1 s over decades; more than sufficient here.
    Reference: Vallado, 'Fundamentals of Astrodynamics', 4th ed., eq. 3-45.
    """
    T = (jd_full - 2451545.0) / 36525.0
    theta_gmst_deg = (
        100.4606184
        + 36000.77004 * T
        + 0.000387933 * T * T
        - T * T * T / 38710000.0
    )
    return math.radians(theta_gmst_deg % 360.0)


# ---------------------------------------------------------------------------
# Observer ECI position (km)
# ---------------------------------------------------------------------------
def observer_eci(gmst: float) -> np.ndarray:
    """
    Convert observer geodetic position to ECI (km) using a spherical Earth.
    The ~2° accuracy from ignoring oblateness is acceptable for this task.
    """
    lat = math.radians(OBS_LAT_DEG)
    lon = math.radians(OBS_LON_DEG)
    lst = lon + gmst                          # Local Sidereal Time

    r_surface = RE_KM + OBS_ALT_KM
    cos_lat = math.cos(lat)
    return np.array([
        r_surface * cos_lat * math.cos(lst),
        r_surface * cos_lat * math.sin(lst),
        r_surface * math.sin(lat),
    ])


# ---------------------------------------------------------------------------
# ECI unit "up" vector at observer location
# ---------------------------------------------------------------------------
def obs_up_eci(gmst: float) -> np.ndarray:
    """
    Local zenith unit vector in ECI frame.
    For a spherical Earth this is simply the normalised observer ECI vector.
    """
    v = observer_eci(gmst)
    return v / np.linalg.norm(v)


# ---------------------------------------------------------------------------
# Elevation of a satellite ECI position as seen from observer (degrees)
# ---------------------------------------------------------------------------
def elevation_deg(sat_eci_km: np.ndarray, obs_eci_km: np.ndarray,
                  up_unit: np.ndarray) -> float:
    """
    Elevation angle in degrees.
    el = arcsin( dot(range_unit, up_unit) )
    """
    rng = sat_eci_km - obs_eci_km
    rng_norm = np.linalg.norm(rng)
    if rng_norm < 1.0:
        return -90.0
    el_rad = math.asin(float(np.dot(rng / rng_norm, up_unit)))
    return math.degrees(el_rad)


# ---------------------------------------------------------------------------
# Load TLE file → list of Satrec objects
# ---------------------------------------------------------------------------
def load_tles(path: str):
    if not os.path.isfile(path):
        print(
            "\nERROR: TLE file not found:\n"
            f"  {path}\n\n"
            "To download Iridium NEXT TLEs from CelesTrak (new GP data API):\n"
            "  curl -o data/tle/iridium_next.tle \\\n"
            "    'https://celestrak.org/NORAD/elements/gp.php?GROUP=iridium-NEXT&FORMAT=tle'\n\n"
            "  Or visit: https://celestrak.org/NORAD/elements/gp.php?GROUP=iridium-NEXT&FORMAT=tle\n"
            "  Save the raw text as:\n"
            f"      {path}\n"
            "  Then re-run this script.\n",
            file=sys.stderr,
        )
        sys.exit(1)

    satellites = []
    with open(path, "r") as fh:
        lines = [ln.rstrip() for ln in fh if ln.strip()]

    i = 0
    while i < len(lines):
        # Accept both 2-line (no name) and 3-line (name + 2 TLE lines) formats
        if lines[i].startswith("1 ") and len(lines[i]) >= 69:
            # bare TLE line 1 – shouldn't normally appear without context
            i += 1
            continue
        if lines[i].startswith("2 "):
            i += 1
            continue

        # Check if this line is a name (not starting with "1 " or "2 ")
        if (i + 2 < len(lines)
                and lines[i + 1].startswith("1 ")
                and lines[i + 2].startswith("2 ")):
            line1 = lines[i + 1]
            line2 = lines[i + 2]
            i += 3
        elif (i + 1 < len(lines)
              and lines[i].startswith("1 ")
              and lines[i + 1].startswith("2 ")):
            line1 = lines[i]
            line2 = lines[i + 1]
            i += 2
        else:
            i += 1
            continue

        try:
            sat = Satrec.twoline2rv(line1, line2)
            satellites.append(sat)
        except Exception as exc:
            print(f"  Warning: could not parse TLE pair – {exc}", file=sys.stderr)

    return satellites


# ---------------------------------------------------------------------------
# Main pass computation
# ---------------------------------------------------------------------------
def compute_passes(satellites):
    jd0, fr0 = _epoch_jd()
    total_steps = int(SIM_DAYS * 86400 / TIME_STEP_SEC)

    print(f"Loaded {len(satellites)} satellites.")
    print(f"Propagating {total_steps:,} time steps "
          f"({TIME_STEP_SEC:.0f}-s resolution, {SIM_DAYS}-day window) …")

    # For each satellite, record intervals where elevation > MIN_ELEV_DEG
    # Each interval: (start_sec, end_sec, max_elev)
    all_intervals = []

    for sat_idx, sat in enumerate(satellites):
        if (sat_idx + 1) % 10 == 0 or sat_idx == len(satellites) - 1:
            print(f"  Satellite {sat_idx + 1}/{len(satellites)} …", end="\r")

        in_pass     = False
        pass_start  = 0.0
        pass_max_el = 0.0

        for step in range(total_steps + 1):
            t_sec  = step * TIME_STEP_SEC
            t_days = t_sec / 86400.0

            # Julian date at this moment
            jd_frac = fr0 + t_days
            jd_int  = jd0
            # Keep fractional part manageable
            if jd_frac >= 1.0:
                jd_int  += int(jd_frac)
                jd_frac -= int(jd_frac)

            # SGP4 propagation
            e, r, _ = sat.sgp4(jd_int, jd_frac)
            if e != 0 or r is None:
                # Propagation error (e.g., decayed orbit) – treat as below horizon
                if in_pass:
                    dur = (step - 1) * TIME_STEP_SEC - pass_start
                    if dur >= MIN_DURATION:
                        all_intervals.append((pass_start,
                                              (step - 1) * TIME_STEP_SEC,
                                              pass_max_el))
                    in_pass = False
                continue

            sat_eci = np.array(r)

            # Observer ECI and up vector at this epoch offset
            gmst = gmst_rad(jd_int + jd_frac)
            obs_eci = observer_eci(gmst)
            up      = obs_up_eci(gmst)

            el = elevation_deg(sat_eci, obs_eci, up)

            if el >= MIN_ELEV_DEG:
                if not in_pass:
                    in_pass     = True
                    pass_start  = t_sec
                    pass_max_el = el
                else:
                    if el > pass_max_el:
                        pass_max_el = el
            else:
                if in_pass:
                    dur = t_sec - pass_start
                    if dur >= MIN_DURATION:
                        all_intervals.append((pass_start, t_sec, pass_max_el))
                    in_pass = False

        # Close any open pass at end of window
        if in_pass:
            t_end = total_steps * TIME_STEP_SEC
            dur = t_end - pass_start
            if dur >= MIN_DURATION:
                all_intervals.append((pass_start, t_end, pass_max_el))

    print()  # newline after \r progress
    return all_intervals


# ---------------------------------------------------------------------------
# Merge overlapping/adjacent intervals (any satellite visible = connected)
# ---------------------------------------------------------------------------
def merge_intervals(intervals):
    """
    intervals: list of (start_sec, end_sec, max_elev)
    Returns merged list sorted by start_sec.
    """
    if not intervals:
        return []

    sorted_ivs = sorted(intervals, key=lambda x: x[0])
    merged = []
    cur_start, cur_end, cur_max = sorted_ivs[0]

    for start, end, max_el in sorted_ivs[1:]:
        if start <= cur_end:          # overlapping or adjacent
            cur_end  = max(cur_end, end)
            cur_max  = max(cur_max, max_el)
        else:
            merged.append((cur_start, cur_end, cur_max))
            cur_start, cur_end, cur_max = start, end, max_el

    merged.append((cur_start, cur_end, cur_max))
    return merged


# ---------------------------------------------------------------------------
# Entry point
# ---------------------------------------------------------------------------
def main():
    print("=" * 60)
    print("Iridium NEXT pass generator – Kyiv, Ukraine")
    print("=" * 60)

    satellites = load_tles(TLE_PATH)
    if not satellites:
        print("ERROR: No valid TLE records found in file.", file=sys.stderr)
        sys.exit(1)

    raw_intervals = compute_passes(satellites)
    print(f"Raw per-satellite pass intervals found: {len(raw_intervals)}")

    merged = merge_intervals(raw_intervals)
    print(f"Merged pass windows (any satellite visible): {len(merged)}")

    # Build DataFrame
    records = []
    for (start, end, max_el) in merged:
        dur = end - start
        records.append({
            "pass_start_sec":    round(start),
            "pass_end_sec":      round(end),
            "max_elevation_deg": round(max_el, 2),
            "duration_sec":      round(dur),
        })

    df = pd.DataFrame(records, columns=[
        "pass_start_sec", "pass_end_sec", "max_elevation_deg", "duration_sec"
    ])

    os.makedirs(os.path.dirname(OUTPUT_PATH), exist_ok=True)
    df.to_csv(OUTPUT_PATH, index=False)
    print(f"\nSaved {len(df)} passes to:\n  {OUTPUT_PATH}")

    # Summary statistics
    sim_total_sec   = SIM_DAYS * 86400
    total_conn_sec  = df["duration_sec"].sum()
    pct_connected   = 100.0 * total_conn_sec / sim_total_sec

    print("\n--- Summary ---")
    print(f"  Simulation window : {SIM_DAYS} days ({sim_total_sec:,} s)")
    print(f"  Number of passes  : {len(df)}")
    print(f"  Total connected   : {total_conn_sec:,} s  ({pct_connected:.1f}%)")
    if len(df) > 0:
        mean_gap = (sim_total_sec - total_conn_sec) / len(df)
        print(f"  Mean gap between  : {mean_gap:.0f} s  ({mean_gap/60:.1f} min)")
        print(f"  Min elevation cut : {MIN_ELEV_DEG}°")
        print(f"  Max elev recorded : {df['max_elevation_deg'].max():.1f}°")
        print(f"  Mean duration     : {df['duration_sec'].mean():.0f} s")
    print("=" * 60)


if __name__ == "__main__":
    main()
