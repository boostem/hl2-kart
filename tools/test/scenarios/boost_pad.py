#!/usr/bin/env python3
"""The boost pad in the west lane gives its own boost (1.0 s at 1.4) and has a cooldown per kart."""
from _common import SPOTS, TUNING, expect, hold, near, place, run

DURATION, SCALE, COOLDOWN = 1.0, 1.4, 1.0   # the pad's keyvalues in kart_test_scenarios.py


def body(server, kart):
    pad = SPOTS["boost_pad"]
    x = (pad["mins"][0] + pad["maxs"][0]) / 2 - 224     # the west lane is driven south
    top = TUNING["kart_max_speed"]
    place(server, kart, x, pad["maxs"][1] + 300, yaw=270, speed=top)
    states = hold(server, kart, 1.2, throttle=1.0, every=1)
    expect(all(s.boost == 0 for s in states), "boost beside the pad")

    x += 224
    place(server, kart, x, pad["maxs"][1] + 300, yaw=270, speed=top)
    states = hold(server, kart, 1.2, throttle=1.0, every=1)
    first = next((s for s in states if s.boost > 0), None)
    expect(first is not None, "no boost from the pad")
    near(max(s.boost for s in states), DURATION, 0.08, "pad boost seconds")
    near(first.boost_scale, SCALE, 0.01, "pad boost scale")
    near(max(s.kart_speed for s in states), top * SCALE, 0.03, "top speed off the pad")

    # Straight back onto it: still cooling down, so the running boost isn't renewed.
    kart.teleport(x, pad["maxs"][1] + 40, 8, yaw=270, speed=top)
    again = hold(server, kart, 0.3, throttle=1.0, every=1)
    expect(max(s.boost for s in again) < DURATION - 0.3, "the pad boosted again within its cooldown")
    server.step(seconds=COOLDOWN + 1.0)
    kart.teleport(x, pad["maxs"][1] + 40, 8, yaw=270, speed=top)
    again = hold(server, kart, 0.3, throttle=1.0, every=1)
    near(max(s.boost for s in again), DURATION, 0.08, "pad boost after the cooldown")
    return f"{first.boost:.2f} s at {first.boost_scale}"


run("boost_pad", body)
