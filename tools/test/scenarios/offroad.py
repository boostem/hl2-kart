#!/usr/bin/env python3
"""Grass slows the kart to kart_offroad_speed_scale of its top speed; back on the road it recovers."""
from _common import GRASS, PAD, SPOTS, TUNING, hold, near, place, run


def body(server, kart):
    top = TUNING["kart_max_speed"]
    slow = top * TUNING["kart_offroad_speed_scale"]
    # North along the grass strip.
    place(server, kart, GRASS[0], SPOTS["grass"]["mins"][1] + 200, yaw=90)
    states = hold(server, kart, 4.0, throttle=1.0)
    near(max(s.kart_speed for s in states), slow, 0.02, "top speed on grass")

    # From the road onto the grass at full speed: slows down to the grass speed.
    place(server, kart, SPOTS["grass"]["mins"][0] - 300, PAD[1], yaw=0, speed=top)
    states = hold(server, kart, 2.0, throttle=1.0)
    near(states[-1].kart_speed, slow, 0.03, "speed after driving onto grass")

    # And off it again.
    place(server, kart, SPOTS["grass"]["mins"][0] + 100, PAD[1], yaw=180, speed=slow)
    states = hold(server, kart, 3.0, throttle=1.0)
    near(states[-1].kart_speed, top, 0.01, "speed back on the road")
    return f"grass {slow:.0f}, road {top:.0f}"


run("offroad", body)
