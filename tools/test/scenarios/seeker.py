#!/usr/bin/env python3
"""A Seeker in a race follows the track to the kart one place ahead and stuns it."""
from _common import SPOTS, TUNING, expect, hold, near, place, run


def body(server, kart, target):
    server.start_race()
    lane = SPOTS["lane_y"]
    # Both over the line into lap 1; the target then waits round the first corner, out of sight.
    for who, x in ((target, 400), (kart, 0)):
        place(server, who, SPOTS["finish_x"] - 100, lane, speed=500)
        hold(server, who, 0.5, throttle=1.0)
        place(server, who, x, lane)
    place(server, target, 2688, 0, yaw=90)
    race = server.step(ticks=2)
    me, them = race.kart(kart.index), race.kart(target.index)
    expect((them.position, me.position) == (1, 2), f"positions {them.position} and {me.position}, expected 1 and 2")

    kart.give("seeker")
    hold(server, kart, 0.05, item=True)
    seekers = [i for i in server.state(full=True).loose_items if i.cls == "kart_proj_seeker"]
    expect(len(seekers) == 1, f"one seeker expected, found {seekers}")
    speed = float(server.get("kart_seeker_speed"))
    near(seekers[0].velocity[0], speed, 0.05, "seeker speed")
    distance = (2688 - 0) + abs(lane)      # along the lane and up the east one, corner not cut
    hit = None
    for _ in range(int(distance / speed * 1.5 / server.tick_interval / 2)):
        state = server.step(ticks=2).kart(target.index)
        if state.hit != "none":
            hit = state
            break
    expect(hit is not None, "the seeker never reached the kart ahead")
    expect(hit.hit == "stun", f"the seeker's hit is {hit.hit!r}, expected a stun")
    near(hit.hit_left, TUNING["kart_stun_time"], 0.1, "stun seconds")
    expect(server.state().kart(kart.index).hit == "none", "the seeker hit its thrower")

    # The leader's seeker has nobody ahead: it runs along the track and hits nobody.
    server.step(seconds=TUNING["kart_spinout_time"] + TUNING["kart_hit_immunity"] + 0.5)
    place(server, kart, 0, lane)
    target.give("seeker")
    hold(server, target, 0.05, item=True)
    for _ in range(100):
        race = server.step(ticks=4)
        expect(all(k.hit == "none" for k in race.karts), "the leader's seeker hit somebody")
    return "round the corner to the kart ahead"


run("seeker", body, agents=2)
