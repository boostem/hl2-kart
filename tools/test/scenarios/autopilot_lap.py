#!/usr/bin/env python3
"""The SDK's autopilot drives a clean race on the test track, the same way twice, near the ideal time."""
from _common import TUNING, expect, run

from kartsdk.autopilot import drive_laps


def body(server, kart):
    result = drive_laps(server, kart, laps=2, use_items=False, timeout=120)
    expect(result.finished and len(result.times) == 2, f"finished {result.finished} with laps {result.times}")
    expect(result.respawns == 0 and result.wrong_way_ticks == 0, f"{result.respawns} respawns, {result.wrong_way_ticks} ticks the wrong way")
    ideal = server.track.line_length / TUNING["kart_max_speed"]
    for lap in result.times:
        expect(ideal * 0.8 < lap < ideal * 1.3, f"lap of {lap:.2f} s, the racing line at top speed takes {ideal:.2f}")

    # Stepped, the same inputs give the same race.
    server.start_race(restart=True)
    again = drive_laps(server, kart, laps=2, use_items=False, timeout=120)
    expect(again.times == result.times, f"two runs differ: {result.times} and {again.times}")
    return f"laps {result.times}, twice"


run("autopilot_lap", body)
