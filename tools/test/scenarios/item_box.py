#!/usr/bin/env python3
"""Driving through an item box: the roulette runs, an item comes out, the box is gone and comes back."""
from _common import SPOTS, expect, hold, place, run

RESPAWN = 3.0   # the box's respawn_time in kart_test_scenarios.py
ITEMS = ("nitro_can", "hubcap", "seeker", "oil_slick", "buffer")


def drive_through(server, kart):
    """Drives `kart` through the box. Returns its states, one per tick."""
    x, y, _ = SPOTS["item_box"]
    place(server, kart, x - 300, y, speed=400)
    # The box bobs 4 units up and down, and a kart only reaches it in the lower half of that (a game
    # bug these tests found, see docs/agent-sdk.md "Known limits"): pass while it is low.
    server.wait_for(lambda race: race.boxes[0].origin[2] < 47.5 and race.boxes[0].velocity[2] < 0, full=True, step_ticks=2)
    return hold(server, kart, 1.0, throttle=1.0, every=1)


def body(server, kart, other):
    x, y, _ = SPOTS["item_box"]
    box = server.state(full=True).boxes
    expect(len(box) == 1 and box[0].available, f"expected one available item box, found {box}")
    place(server, other, x + 800, y - 800)
    states = drive_through(server, kart)
    took = next((i for i, s in enumerate(states) if s.roulette > 0 or s.item != "none"), None)
    expect(took is not None, "drove through the box and got nothing")
    expect(abs(states[took].origin[0] - x) < 80, f"got the item at x {states[took].origin[0]:.0f}, the box is at {x}")
    expect(not server.state(full=True).boxes[0].available, "the box is still there after it was taken")

    # The item can't be used while the roulette runs.
    rolling = hold(server, kart, 0.1, throttle=0.0, item=True)[-1]
    expect(rolling.roulette > 0, "the roulette was over at once")
    state = server.wait_for(lambda race: race.kart(kart.index).roulette == 0, timeout=20).kart(kart.index)
    expect(state.item in ITEMS, f"the roulette gave {state.item!r}")
    expect(state.item_count >= 1, f"item count {state.item_count}")

    # A kart that holds an item leaves the box alone.
    server.step(seconds=RESPAWN + 0.5)
    expect(server.state(full=True).boxes[0].available, f"the box isn't back after {RESPAWN} s")
    drive_through(server, kart)
    expect(server.state(full=True).boxes[0].available, "a kart with an item took the box")
    expect(server.state().kart(kart.index).item == state.item, "the item changed on the second pass")

    # Another kart takes it.
    states = drive_through(server, other)
    expect(states[-1].roulette > 0 or states[-1].item != "none", "the second kart got nothing")
    return f"got {state.item}"


run("item_box", body, agents=2)
