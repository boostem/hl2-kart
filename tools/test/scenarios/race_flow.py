#!/usr/bin/env python3
"""A race from start to end: waiting, countdown on the grid, racing, finishing with its timeout, results."""
from _common import SPOTS, expect, hold, near, place, run


def body(server, first, second):
    track = server.track
    countdown = float(server.get("kart_countdown_time"))
    timeout = float(server.get("kart_finish_timeout"))
    results = float(server.get("kart_results_time"))

    # Waiting: free to drive, and it stays that way until every agent is ready.
    race = server.state()
    expect(race.state == "waiting", f"state {race.state} before anyone is ready")
    place(server, first, 0, SPOTS["lane_y"])
    states = hold(server, first, 1.0, throttle=1.0)
    expect(states[-1].kart_speed > 200, "can't drive while waiting")
    first.ready()
    race = server.step(seconds=float(server.get("kart_waiting_time")) + 3.0)
    expect(race.state == "waiting", f"state {race.state} with one of two agents ready")

    # Countdown: both on grid slots, held.
    second.ready()
    race = server.wait_for(lambda race: race.state == "countdown", timeout=20, step_ticks=1)
    near(race.state_left, countdown, 0.05, "countdown seconds")
    slots = {(round(s.origin[0]), round(s.origin[1])) for s in track.grid}
    for kart in (first, second):
        state = race.kart(kart.index)
        expect((round(state.origin[0]), round(state.origin[1])) in slots, f"{kart.name} is at {state.origin}, not on a grid slot")
        expect(state.frozen and state.racing and state.lap == 0, f"{kart.name} on the grid: frozen {state.frozen}, racing {state.racing}, lap {state.lap}")
    grid = race.kart(first.index).origin
    states = hold(server, first, countdown * 0.6, throttle=1.0)
    expect(states[-1].origin[0] - grid[0] < 1, "drove off the grid during the countdown")

    # Racing.
    race = server.wait_for(lambda race: race.state == "racing", timeout=20, step_ticks=1)
    near(race.time - server.state().time + countdown, countdown, 0.02, "countdown length")
    first.drive(1.0, 0, ticks=100)
    race = server.step(seconds=1.5)
    state = race.kart(first.index)
    expect(state.lap == 1 and state.kart_speed > 300, f"after GO: lap {state.lap}, speed {state.kart_speed:.0f}")
    expect((state.position, race.kart(second.index).position) == (1, 2), "the kart that drove off isn't first")

    # The first kart finishes: the other gets kart_finish_timeout, then is finished for it.
    first.checkpoint(race.laps, race.checkpoints - 1)    # last lap, only the line left
    place(server, first, SPOTS["finish_x"] - 150, SPOTS["lane_y"], speed=500)
    hold(server, first, 0.6, throttle=1.0)
    race = server.state()
    expect(race.state == "finishing", f"state {race.state} after the first kart finished")
    expect(race.kart(first.index).finished, "the first kart isn't finished")
    near(race.state_left, timeout, 0.05, "finish timeout seconds")
    race = server.step(seconds=race.state_left + 0.2)
    expect(race.state == "results", f"state {race.state} after the finish timeout")
    late = race.kart(second.index)
    expect(late.dnf and not race.kart(first.index).dnf, f"the kart that never finished: dnf {late.dnf}")
    near(race.state_left, results, 0.05, "results seconds")
    return "waiting, countdown, racing, finishing, results"


# hold=False: each agent holds the grid until it is ready, as people do, not until "ready all".
run("race_flow", body, agents=2, hold=False)
