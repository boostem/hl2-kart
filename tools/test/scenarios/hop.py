#!/usr/bin/env python3
"""A tap on the drift button hops: the kart leaves the ground, comes back down and keeps its speed."""
from _common import PAD, TUNING, expect, hold, near, place, run


def body(server, kart):
    start = place(server, kart, PAD[0] - 1500, PAD[1], speed=500)
    hold(server, kart, 0.2, throttle=1.0)
    ground = server.state().kart(kart.index)
    expect(ground.on_ground, "not on the ground before the hop")
    states = hold(server, kart, 0.03, throttle=1.0, drift=True, every=1) + hold(server, kart, 1.0, throttle=1.0, every=1)
    air = [s for s in states if not s.on_ground]
    expect(air, "the kart never left the ground")
    peak = max(s.origin[2] for s in states) - ground.origin[2]
    gravity = float(server.get("sv_gravity"))
    highest = TUNING["kart_hop_velocity"] ** 2 / (2 * gravity)
    expect(2.0 < peak <= highest * 1.1, f"hop rose {peak:.1f} units, expected up to {highest:.1f}")
    seconds = len(air) * server.tick_interval
    expect(seconds < 2 * TUNING["kart_hop_velocity"] / gravity + 0.1, f"in the air for {seconds:.2f} s")
    expect(states[-1].on_ground and states[-1].hop == 0, "not back on the ground a second later")
    expect(states[-1].kart_speed > ground.kart_speed, "the hop cost speed")
    expect(states[-1].drift == 0, "a hop without steering started a drift")
    return f"rose {peak:.1f} units, {seconds:.2f} s in the air"


run("hop", body)
