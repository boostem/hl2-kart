#!/usr/bin/env python3
"""Laps count only with every checkpoint in order, wrong way is flagged, and the last lap finishes the race."""
from _common import SPOTS, expect, hold, place, run

LANE = -SPOTS["lane_y"]
# Where to cross: (x, y, yaw) of the finish line and the checkpoints 1 to 3.
GATES = [(SPOTS["finish_x"], -LANE, 0), (1536, -LANE, 0), (1536, LANE, 180), (-1536, LANE, 180)]


def cross(server, kart, gate):
    """Drives the kart through gate `gate` (0: the finish line). Returns its state after it."""
    x, y, yaw = GATES[gate]
    back = -150 if yaw == 0 else 150
    place(server, kart, x + back, y, yaw=yaw, speed=500)
    return hold(server, kart, 0.6, throttle=1.0)[-1]


def body(server, kart):
    race = server.start_race()
    expect(race.laps == 2 and race.checkpoints == 4, f"the map has {race.laps} laps and {race.checkpoints} checkpoints with the line, expected 2 and 4")
    state = race.kart(kart.index)
    expect(state.lap == 0 and state.racing, f"on the grid: lap {state.lap}, racing {state.racing}")

    state = cross(server, kart, 0)
    expect((state.lap, state.checkpoint) == (1, 1), f"over the line: lap {state.lap}, next checkpoint {state.checkpoint}")
    # Against the track (the line to checkpoint 1 runs east) for longer than kart_wrongway_time.
    wrongway = float(server.get("kart_wrongway_time"))
    place(server, kart, 1000, -LANE, yaw=180, speed=400)
    states = hold(server, kart, wrongway + 1.0, throttle=1.0)
    expect(not states[int(wrongway * 0.5 / server.tick_interval / 2)].wrong_way, "wrong way flagged at once")
    expect(states[-1].wrong_way, "driving against the track isn't flagged as the wrong way")
    place(server, kart, -1000, -LANE, yaw=0, speed=400)
    states = hold(server, kart, 3.0, throttle=1.0)
    expect(not states[-1].wrong_way, "still flagged as the wrong way after turning round")

    state = cross(server, kart, 1)
    expect(state.checkpoint == 2, f"after checkpoint 1 the next is {state.checkpoint}")
    before = state.progress

    # Skipping checkpoint 2: neither 3 nor the line count.
    state = cross(server, kart, 3)
    expect(state.checkpoint == 2, f"checkpoint 3 counted without 2: next is {state.checkpoint}")
    state = cross(server, kart, 0)
    expect(state.lap == 1 and state.checkpoint == 2, f"the line counted without checkpoints 2 and 3: lap {state.lap}")

    # The rest of lap 1 in order, then lap 2.
    for gate in (2, 3):
        state = cross(server, kart, gate)
    expect(state.checkpoint == 0 and state.progress > before, f"after checkpoint 3 the next is {state.checkpoint}")
    state = cross(server, kart, 0)
    expect(state.lap == 2 and not state.finished, f"second time over the line: lap {state.lap}, finished {state.finished}")
    expect(state.best_lap > 0 and abs(state.finish_time - state.best_lap) < 0.01, f"lap time {state.best_lap}, total {state.finish_time}")
    for gate in (1, 2, 3, 0):
        state = cross(server, kart, gate)
    expect(state.finished and not state.dnf, f"after lap 2: finished {state.finished}, dnf {state.dnf}")
    expect(state.position == 1, f"finished alone in position {state.position}")
    expect(state.finish_time > state.best_lap > 0, f"total {state.finish_time}, best lap {state.best_lap}")
    expect(server.state().state in ("finishing", "results"), f"race state {server.state().state} after the only kart finished")
    return f"2 laps, total {state.finish_time:.2f} s"


run("laps", body)
