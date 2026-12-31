#!/usr/bin/env python3
"""Validate output of the Android production audio_decode_frame fixtures.

Run audio-entry-boundary and audio-entry-rates with output redirected to files,
then pass both paths here. Failure exits nonzero. No timing threshold is used.
"""
import itertools
import sys
from pathlib import Path


def records(path):
    return [dict(item.split("=", 1) for item in line.split())
            for line in Path(path).read_text().splitlines() if line.strip()]


def check(boundary, rates):
    controls = [r for r in records(boundary) if "boundary" in r]
    if (len(controls) != 3 or
            {r["boundary"]: int(r["old_peak"]) for r in controls}
            != {"0": 12000, "1": 0, "2": 0} or
            any(int(r["new_frames"]) <= 0 for r in controls)):
        raise ValueError("stale samples across seek/1x or missing continuity control")

    rows = records(rates)
    keys = ("fmt", "ch", "hz", "rate")
    by_key = {tuple(r[k] for k in keys): r for r in rows}
    expected = set(itertools.product(("s16", "fltp"), ("1", "2"),
                        ("44100", "48000"), ("0.50", "0.90", "1.00", "1.25", "2.00", "3.00")))
    if len(rows) != len(expected) or by_key.keys() != expected:
        raise ValueError("incomplete or duplicate format/channel/frequency/rate observations")
    for (fmt, channels, hz, speed), r in by_key.items():
        if fmt != "s16":
            continue
        reference = by_key["fltp", channels, hz, speed]
        if int(r["frames"]) <= 0 or (r["frames"], r["hash"]) != (reference["frames"], reference["hash"]):
            raise ValueError(f"PCM output differs from converted reference: {channels=} {hz=} {speed=}")
        if r["resampler"] != "0" or (speed == "1.00" and r["allocated"] != "0"):
            raise ValueError("matching direct PCM unexpectedly allocated or resampled")
    print("3/3 timeline boundaries and 48/48 PCM matrix rows verified")


if __name__ == "__main__":
    check(*sys.argv[1:])
