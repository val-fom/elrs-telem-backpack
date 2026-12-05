#!/usr/bin/env python3
"""Convert a telemetry CSV log (log_NNNN.csv) to a GPX track.

The board has no clock, so the CSV holds milliseconds since power-up.
Pass --start with the real power-up time to get proper timestamps in GPX.

    python3 csv_to_gpx.py log_0007.csv
    python3 csv_to_gpx.py log_0007.csv --start 2026-12-05T14:03:00+02:00 -o flight.gpx
"""
import argparse
import csv
import datetime as dt
import sys
from xml.sax.saxutils import escape


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv")
    ap.add_argument("-o", "--out", help="output .gpx (default: same name)")
    ap.add_argument("--start", help="power-up time, ISO 8601, e.g. 2026-12-05T14:03:00+02:00")
    ap.add_argument("--min-sats", type=int, default=5)
    args = ap.parse_args()

    start = dt.datetime.fromisoformat(args.start) if args.start else None
    out = args.out or args.csv.rsplit(".", 1)[0] + ".gpx"

    points = []
    last = None
    with open(args.csv, newline="") as f:
        for row in csv.DictReader(f):
            try:
                lat, lon = float(row["lat"]), float(row["lon"])
                sats, age = int(row["sats"]), int(row["gps_age_ms"])
            except (KeyError, ValueError):
                continue
            if sats < args.min_sats or age < 0 or age > 2000 or (lat == 0 and lon == 0):
                continue
            if (lat, lon) == last:
                continue
            last = (lat, lon)
            points.append((int(row["ms"]), lat, lon, row.get("gps_alt_m", ""),
                           row.get("speed_kmh", "")))

    if not points:
        print("no usable GPS fixes in", args.csv, file=sys.stderr)
        return 1

    with open(out, "w") as g:
        g.write('<?xml version="1.0" encoding="UTF-8"?>\n'
                '<gpx version="1.1" creator="elrs-telem-backpack" '
                'xmlns="http://www.topografix.com/GPX/1/1">\n'
                f'<trk><name>{escape(args.csv)}</name><trkseg>\n')
        for ms, lat, lon, alt, spd in points:
            g.write(f'<trkpt lat="{lat:.7f}" lon="{lon:.7f}">')
            if alt:
                g.write(f"<ele>{alt}</ele>")
            if start:
                t = start + dt.timedelta(milliseconds=ms)
                g.write(f"<time>{t.astimezone(dt.timezone.utc).strftime('%Y-%m-%dT%H:%M:%S.%f')[:-3]}Z</time>")
            if spd:
                g.write(f"<desc>{spd} km/h</desc>")
            g.write("</trkpt>\n")
        g.write("</trkseg></trk></gpx>\n")

    print(f"{len(points)} points -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
