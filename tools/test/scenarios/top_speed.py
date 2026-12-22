#!/usr/bin/env python3
"""Full throttle on the flat: acceleration, top speed, coasting, braking and reverse follow the tuning."""
from _common import PAD, TUNING, expect, hold, near, place, run


def body(server, kart):
    top = TUNING["kart_max_speed"]
    place(server, kart, -2600, PAD[1])
    states = hold(server, kart, 6.0, throttle=1.0)
    dt = 2 * server.tick_interval
    # Two accelerations: kart_accel_low up to its threshold, kart_accel above.
    low = TUNING["kart_accel_low_threshold"]
    want = low / TUNING["kart_accel_low"] + (top - low) / TUNING["kart_accel"]
    reached = next(((i + 1) * dt for i, s in enumerate(states) if s.kart_speed >= top * 0.995), None)
    expect(reached is not None, f"never reached the top speed of {top:.0f}: {max(s.kart_speed for s in states):.0f}")
    near(reached, want, 0.08, "seconds to top speed")
    near(max(s.kart_speed for s in states), top, 0.01, "top speed")
    near(states[-1].speed, top, 0.01, "speed held at the end")
    expect(abs(states[-1].origin[1] - PAD[1]) < 8, f"drove straight, but y moved to {states[-1].origin[1]:.0f}")

    coast = hold(server, kart, 1.0)
    near(states[-1].kart_speed - coast[-1].kart_speed, TUNING["kart_coast_decel"], 0.1, "speed lost coasting 1 s")
    before = coast[-1].kart_speed
    brake = hold(server, kart, 0.5, throttle=-1.0)
    near(before - brake[-1].kart_speed, TUNING["kart_brake_decel"] * 0.5, 0.1, "speed lost braking 0.5 s")

    place(server, kart, 0, PAD[1])
    back = hold(server, kart, 3.0, throttle=-1.0)
    near(back[-1].kart_speed, -TUNING["kart_reverse_speed"], 0.03, "reverse speed")
    return f"top {max(s.kart_speed for s in states):.0f} in {reached:.2f} s, reverse {back[-1].kart_speed:.0f}"


run("top_speed", body)
