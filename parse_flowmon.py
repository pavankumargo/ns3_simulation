#!/usr/bin/env python3

import sys
import glob
import re
import xml.etree.ElementTree as ET


TIME_RE = re.compile(r"([+-]?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?)ns")


def parse_time_ns(s):
    if s is None:
        return 0.0
    m = TIME_RE.match(s)
    return float(m.group(1)) if m else 0.0


def load_flow_stats(path):
    """Returns (rxPackets, lostPackets, delaySum_ns, jitterSum_ns) SUMMED
    across every <Flow> element in the file (see note 2 above)."""
    tree = ET.parse(path)
    root = tree.getroot()
    flows = root.findall(".//FlowStats/Flow")

    rx = lost = 0
    delay_sum = jitter_sum = 0.0
    for flow in flows:
        rx += int(flow.get("rxPackets", 0))
        lost += int(flow.get("lostPackets", 0))
        delay_sum += parse_time_ns(flow.get("delaySum"))
        jitter_sum += parse_time_ns(flow.get("jitterSum"))

    return (rx, lost, delay_sum, jitter_sum)


def main():
    raw_files = sys.argv[1:] if len(sys.argv) > 1 else glob.glob(
        "interas-partD-snapshot-*.xml")
    if not raw_files:
        print("No snapshot files found/given.")
        sys.exit(1)


    def snapshot_num(f):
        m = re.search(r"-(\d+)\.xml", f)
        return int(m.group(1)) if m else -1

    files = sorted(raw_files, key=snapshot_num)

    print(f"{'t(s)':>6} {'rx_pkts':>8} {'lost_pkts':>10} "
          f"{'avg_delay(ms)':>14} {'avg_jitter(ms)':>15}")

    prev = (0, 0, 0.0, 0.0)
    for f in files:
        t = snapshot_num (f)
        rx, lost, dsum, jsum = load_flow_stats(f)
        d_rx = rx - prev[0]
        d_lost = lost - prev[1]
        d_dsum = dsum - prev[2]
        d_jsum = jsum - prev[3]

        avg_delay_ms = (d_dsum / d_rx / 1e6) if d_rx > 0 else 0.0
        avg_jitter_ms = (d_jsum / d_rx / 1e6) if d_rx > 0 else 0.0

        print(f"{t:>6} {d_rx:>8} {d_lost:>10} "
              f"{avg_delay_ms:>14.3f} {avg_jitter_ms:>15.3f}")

        prev = (rx, lost, dsum, jsum)


if __name__ == "__main__":
    main()
