#!/usr/bin/env python3

import sys
import csv

try:
    import matplotlib.pyplot as plt
except ImportError:
    print("matplotlib not installed. Run:")
    print("  pip install matplotlib --break-system-packages")
    sys.exit(1)

FAILURE_TIME = 6.0
RESTORE_TIME = 9.0
SIM_END = 15.0


def load_rx_log(path="partE-rx-log.txt"):
    times = []
    with open(path, newline="") as f:
        reader = csv.DictReader(f)
        for row in reader:
            times.append(float(row["time_s"]))
    return sorted(times)


def convergence_time(times, event_time, label):
    """Gap between `event_time` and the next packet arrival after it."""
    after = [t for t in times if t > event_time]
    before = [t for t in times if t <= event_time]
    if not after:
        print(f"{label}: no packets arrived after t={event_time}s")
        return None
    gap = after[0] - event_time
    print(f"{label}: last delivery before event at "
          f"t={before[-1] if before else float('nan'):.5f}s, "
          f"first delivery after event at t={after[0]:.5f}s "
          f"-> convergence time = {gap*1000:.2f} ms")
    return gap


def per_second_counts(times):
    counts = {}
    for t in times:
        bucket = int(t)
        counts[bucket] = counts.get(bucket, 0) + 1
    return counts


def main():
    try:
        times = load_rx_log()
    except FileNotFoundError:
        print("partE-rx-log.txt not found in the current directory. "
              "Run bgp_partE.cc first (from ~/ns-3.48), then re-run this "
              "script from the same directory.")
        sys.exit(1)

    print(f"Total packets delivered to R5: {len(times)}")
    print()

    print("--- Convergence time ---")
    convergence_time(times, FAILURE_TIME, "Failure  (link down @ 6s)")
    convergence_time(times, RESTORE_TIME, "Restore  (link up   @ 9s)")
    print()

    counts = per_second_counts(times)
    print("--- Per-second delivery table (paste into your report) ---")
    print(f"{'t(s)':>6} {'packets_received':>18}")
    for t in range(0, int(SIM_END) + 1):
        print(f"{t:>6} {counts.get(t, 0):>18}")

    fig, ax = plt.subplots(figsize=(9, 4.5))
    seconds = list(range(0, int(SIM_END) + 1))
    values = [counts.get(t, 0) for t in seconds]
    ax.bar(seconds, values, color="tab:blue", width=0.8)
    ax.axvspan(FAILURE_TIME, RESTORE_TIME, color="red", alpha=0.15,
               label="R1-R4 link down (6s-9s)")
    ax.axvline(FAILURE_TIME, color="red", linestyle="--", linewidth=1)
    ax.axvline(RESTORE_TIME, color="green", linestyle="--", linewidth=1)
    ax.set_xlabel("Simulation time (s)")
    ax.set_ylabel("Packets received that second")
    ax.set_title("Part E: Packet delivery rate at R5 (per second)")
    ax.legend(loc="lower right")
    ax.grid(True, alpha=0.3, axis="y")

    conv_fail = [t for t in times if t > FAILURE_TIME]
    conv_rest = [t for t in times if t > RESTORE_TIME]
    ann = ""
    if conv_fail:
        ann += f"Failure convergence: {(conv_fail[0]-FAILURE_TIME)*1000:.1f} ms\n"
    if conv_rest:
        ann += f"Restore convergence: {(conv_rest[0]-RESTORE_TIME)*1000:.1f} ms"
    if ann:
        ax.text(0.02, 0.95, ann, transform=ax.transAxes, va="top",
                 fontsize=9, bbox=dict(boxstyle="round", fc="white", alpha=0.8))

    plt.tight_layout()
    plt.savefig("partE_delivery_timeline.png", dpi=150)
    print()
    print("Saved partE_delivery_timeline.png")


if __name__ == "__main__":
    main()
