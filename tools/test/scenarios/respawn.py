#!/usr/bin/env python3
"""A kart_respawn_zone and the respawn button put the kart back on the track at its last checkpoint."""
import math

from _common import SPOTS, expect, hold, place, run


def body(server, kart):
    server.start_race()
    lane = SPOTS["lane_y"]
    # Over the line and through checkpoint 1 (x 1536 in the south lane).
    for x in (SPOTS["finish_x"], 1536):
        place(server, kart, x - 150, lane, speed=500)
        state = hold(server, kart, 0.6, throttle=1.0)[-1]
    expect((state.lap, state.checkpoint) == (1, 2), f"lap {state.lap}, next checkpoint {state.checkpoint} before the test")

    def back_at_checkpoint(state, what):
        away = math.hypot(state.origin[0] - 1536, state.origin[1] - lane)
        expect(away < 400, f"{what}: put back at {state.origin[0]:.0f} {state.origin[1]:.0f}, checkpoint 1 is at 1536 {lane}")
        expect(state.speed < 5, f"{what}: put back with speed {state.speed:.0f}")
        expect((state.lap, state.checkpoint) == (1, 2), f"{what}: lap {state.lap}, next checkpoint {state.checkpoint}")

    zone = SPOTS["respawn_zone"]
    x, y = (zone["mins"][0] + zone["maxs"][0]) / 2, (zone["mins"][1] + zone["maxs"][1]) / 2
    kart.teleport(x, y + 200, 8, yaw=270, speed=300)
    hold(server, kart, 1.0)
    back_at_checkpoint(server.state().kart(kart.index), "respawn zone")

    # Held for a moment, then free to drive.
    # (It faces checkpoint 2, straight across the island here, so not for long.)
    states = hold(server, kart, 2.0, throttle=1.0)
    expect(max(s.kart_speed for s in states) > 200, "can't drive after the respawn")

    place(server, kart, 2688, 0, yaw=90, speed=300)
    hold(server, kart, 0.05, respawn=True)
    server.step(seconds=0.5)
    back_at_checkpoint(server.state().kart(kart.index), "respawn button")
    return "zone and button, back at checkpoint 1"


run("respawn", body)
