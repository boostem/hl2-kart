#!/usr/bin/env python3
"""What each item does to the kart that uses it and to the kart it hits: Nitro Can, Hubcap, Oil Slick, Buffer."""
from _common import PAD, TUNING, expect, hold, near, place, run


def loose(server, cls):
    return [i for i in server.state(full=True).loose_items if i.cls == cls]


def until_hit(server, kart, seconds):
    """Steps until `kart` is hit. Returns its state then, or None after `seconds`."""
    for _ in range(int(seconds / server.tick_interval / 2)):
        state = server.step(ticks=2).kart(kart.index)
        if state.hit != "none":
            return state
    return None


def body(server, kart, target):
    top = TUNING["kart_max_speed"]
    y = PAD[1]

    # Nitro Can: a boost at once, and the item is gone.
    place(server, target, PAD[0], y + 1200)
    place(server, kart, -2600, y, speed=top)
    kart.give("nitro_can")
    expect(kart.state.item == "nitro_can", f"gave a nitro_can, the kart holds {kart.state.item!r}")
    states = hold(server, kart, 1.0, throttle=1.0, item=True)
    expect(states[0].boost > 0, "no boost from the Nitro Can")
    expect(states[0].item == "none", f"the Nitro Can is still held: {states[0].item!r}")
    expect(states[0].boost_scale > TUNING["kart_boost_scale"], "the Nitro Can is no stronger than a mini-turbo")
    near(max(s.kart_speed for s in states), top * states[0].boost_scale, 0.03, "top speed on nitro")

    # Hubcap: flies straight ahead and spins out the kart it hits, for kart_spinout_time.
    place(server, target, -1000, y)
    place(server, kart, -1800, y)
    kart.give("hubcap")
    hold(server, kart, 0.05, item=True)
    hubcaps = loose(server, "kart_proj_hubcap")
    expect(len(hubcaps) == 1 and hubcaps[0].owner == kart.index, f"one hubcap of the thrower's expected, found {hubcaps}")
    near(hubcaps[0].velocity[0], float(server.get("kart_hubcap_speed")), 0.05, "hubcap speed")
    hit = until_hit(server, target, 2.0)
    expect(hit is not None and hit.hit == "spinout", "the hubcap didn't spin the kart ahead out")
    near(hit.hit_left, TUNING["kart_spinout_time"], 0.1, "spinout seconds")
    expect(not loose(server, "kart_proj_hubcap"), "the hubcap is still there after its hit")
    # Just hit: immune for kart_hit_immunity after the spinout.
    server.step(seconds=TUNING["kart_spinout_time"] + 0.1)
    expect(server.state().kart(target.index).hit == "none", "the spinout didn't end")
    try:
        target.hit("spin")
        raise AssertionError
    except AssertionError:
        expect(False, "hit again right after a spinout: no immunity")
    except Exception:
        pass
    server.step(seconds=TUNING["kart_hit_immunity"] + 0.2)

    # A spinout slows the kart down, a stun less so and for a shorter time.
    place(server, target, -2600, y, speed=top)
    target.hit("spin")
    spin = hold(server, target, TUNING["kart_spinout_time"] * 0.9, throttle=1.0)
    expect(min(s.speed for s in spin) < top * TUNING["kart_spinout_speed_scale"] + 20, f"a spinout at full throttle left {min(s.speed for s in spin):.0f}")
    server.step(seconds=TUNING["kart_hit_immunity"] + 0.5)
    place(server, target, -2600, y, speed=top)
    target.hit("stun")
    state = server.step(ticks=1).kart(target.index)
    expect(state.hit == "stun", f"hit is {state.hit!r} after a stun")
    near(state.hit_left, TUNING["kart_stun_time"], 0.1, "stun seconds")
    server.step(seconds=TUNING["kart_stun_time"] + TUNING["kart_hit_immunity"] + 0.5)

    # Oil Slick, with look back: dropped behind the kart, and the next kart through spins out.
    place(server, target, PAD[0], y + 1200)
    place(server, kart, -1000, y)
    kart.give("oil_slick")
    hold(server, kart, 0.05, item=True, lookback=True)
    server.step(seconds=0.6)
    slicks = loose(server, "kart_hazard_oil")
    expect(len(slicks) == 1, f"one oil slick expected, found {slicks}")
    oil = slicks[0].origin
    expect(-1000 - 140 < oil[0] < -1000 - 30 and abs(oil[1] - y) < 8, f"dropped at -1000 {y}, the slick lies at {oil[0]:.0f} {oil[1]:.0f}")
    place(server, kart, PAD[0], y - 1200)
    # Beside it is safe.
    place(server, target, oil[0] - 400, y + 120, speed=500)
    expect(all(s.hit == "none" for s in hold(server, target, 1.5, throttle=1.0)), "spun out beside the slick")
    place(server, target, oil[0] - 400, y, speed=500)
    target.drive(1.0, 0, ticks=200)
    hit = until_hit(server, target, 2.0)
    expect(hit is not None and hit.hit == "spinout", "drove through the oil slick unharmed")
    expect(abs(hit.origin[0] - oil[0]) < 90, f"spun out at x {hit.origin[0]:.0f}, the slick is at {oil[0]:.0f}")
    server.step(seconds=TUNING["kart_spinout_time"] + TUNING["kart_hit_immunity"] + 0.5)

    # Oil Slick thrown forward lands well ahead.
    place(server, kart, -1000, y - 600)
    kart.give("oil_slick")
    hold(server, kart, 0.05, item=True)
    server.step(seconds=1.5)
    ahead = [s for s in loose(server, "kart_hazard_oil") if s.origin[1] < y - 300]
    expect(len(ahead) == 1 and ahead[0].origin[0] > -1000 + 300, f"a slick thrown forward should land ahead, found {ahead}")

    # Buffer: a shield for a while that takes the hit.
    kart.give("buffer")
    state = hold(server, kart, 0.05, item=True)[-1]
    expect(state.buffer > 1.0 and state.item == "none", f"buffer {state.buffer}, item {state.item!r} after using a Buffer")
    place(server, target, -1800, y + 600)
    place(server, kart, -1000, y + 600)
    target.give("hubcap")
    hold(server, target, 0.05, item=True)
    hit = until_hit(server, kart, 1.5)
    expect(hit is None, "hit through the Buffer")
    expect(not loose(server, "kart_proj_hubcap"), "the hubcap went through the shielded kart")
    return "nitro, hubcap, spinout, stun, oil slick, buffer"


run("items", body, agents=2)
