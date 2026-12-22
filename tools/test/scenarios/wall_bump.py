#!/usr/bin/env python3
"""Driving into a wall: the kart stops at it, stays inside the map and can reverse away."""
from _common import PAD, SPOTS, TUNING, expect, hold, near, place, run


def body(server, kart):
    wall = SPOTS["pad_west_wall_x"]
    top = TUNING["kart_max_speed"]
    # Head on at top speed.
    place(server, kart, wall + 500, PAD[1], yaw=180, speed=top)
    states = hold(server, kart, 2.0, throttle=1.0, every=1)
    expect(min(s.origin[0] for s in states) > wall, f"went through the wall: x {min(s.origin[0] for s in states):.0f}")
    hit = next((i for i, s in enumerate(states) if s.speed < top * 0.5), None)
    expect(hit is not None, "the wall didn't slow the kart")
    expect(states[hit].origin[0] < wall + 120, f"slowed down at x {states[hit].origin[0]:.0f}, away from the wall")
    expect(states[-1].speed < 30, f"still doing {states[-1].speed:.0f} into the wall")
    expect(abs(states[-1].origin[2] - states[10].origin[2]) < 4, "the kart climbed or sank at the wall")

    back = hold(server, kart, 2.5, throttle=-1.0)
    near(back[-1].kart_speed, -TUNING["kart_reverse_speed"], 0.05, "reverse speed away from the wall")
    expect(back[-1].origin[0] > states[-1].origin[0] + 100, "didn't get away from the wall")

    # A glancing touch below kart_bump_threshold costs little: along the wall the kart keeps going.
    place(server, kart, wall + 60, PAD[1] + 800, yaw=268, speed=top)
    glance = hold(server, kart, 1.5, throttle=1.0)
    expect(min(s.origin[0] for s in glance) > wall, "went through the wall sideways")
    expect(glance[-1].speed > top * 0.7, f"sliding along the wall left only {glance[-1].speed:.0f}")
    return f"stopped at x {states[-1].origin[0]:.0f} (wall {wall})"


run("wall_bump", body)
