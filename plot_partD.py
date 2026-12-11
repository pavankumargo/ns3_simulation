#!/usr/bin/env python3

import sys
import glob
import re
import xml.etree.ElementTree as ET

try:
    import matplotlib.pyplot as plt
except ImportError:
    print("matplotlib not installed. Run:")
    print("  pip install matplotlib --break-system-packages")
    sys.exit(1)

TIME_RE = re.compile(r"([+-]?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)ns")


def parse_time_ns(s):
    if s is None:
        return 0.0
    m = TIME_RE.match(s)
    return float(m.group(1)) if m else 0.0


def load_flow_stats(path):
    tree = ET.parse(path)
    root = tree.getroot()
    flows = root.findall(".//FlowStats/Flow")
    rx = lost = 0
    delay_sum = 0.0
    for flow in flows:
        rx += int(flow.get("rxPackets", 0))
        lost += int(flow.get("lostPackets", 0))
        delay_sum += parse_time_ns(flow.get("delaySum"))
    return (rx, lost, delay_sum)


def snapshot_num(f):
    m = re.search(r"-(\d+)\.xml", f)
    return int(m.group(1)) if m else -1


def main():
    raw_files = sys.argv[1:] if len(sys.argv) > 1 else glob.glob(
        "interas-partD-snapshot-*.xml")
    if not raw_files:
        print("No snapshot files found/given.")
        sys.exit(1)

    files = sorted(raw_files, key=snapshot_num)

    times, delays, losses = [], [], []
    prev = (0, 0, 0.0)
    for f in files:
        t = snapshot_num(f)
        rx, lost, dsum = load_flow_stats(f)
        d_rx = rx - prev[0]
        d_lost = lost - prev[1]
        d_dsum = dsum - prev[2]
        avg_delay_ms = (d_dsum / d_rx / 1e6) if d_rx > 0 else 0.0

        times.append(t)
        delays.append(avg_delay_ms)
        losses.append(d_lost)
        prev = (rx, lost, dsum)

    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(9, 7), sharex=True)

    ax1.plot(times, delays, marker="o", color="tab:blue")
    ax1.axvspan(6, 9, color="red", alpha=0.15, label="link down (6s-9s)")
    ax1.set_ylabel("Avg one-way delay (ms)")
    ax1.set_title("Part D: Delay vs. Time (AS1-AS4 link failure/recovery)")
    ax1.legend()
    ax1.grid(True, alpha=0.3)

    ax2.bar(times, losses, color="tab:red")
    ax2.axvspan(6, 9, color="red", alpha=0.15)
    ax2.set_xlabel("Simulation time (s)")
    ax2.set_ylabel("Packets lost that second")
    ax2.grid(True, alpha=0.3)

    plt.tight_layout()
    plt.savefig("partD_delay_vs_time.png", dpi=150)
    print("Saved partD_delay_vs_time.png")


if __name__ == "__main__":
    main()
