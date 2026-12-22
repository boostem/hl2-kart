"""Shared by the scenario tests in this folder (docs/agent-sdk.md, "Scenario tests").

Each test is a script: it starts its own server on the flat test map, sets up one situation with an
agent kart, steps the game and checks what happened. Exit status 0 passed, 1 failed, 2 couldn't run.

What the karts should do is taken from the shipped tuning (game/mod_hl2mp/cfg/kart_tuning.cfg), so a
deliberate tuning change needs no change here, while game code that stops following the tuning fails.
KART_SCENARIO_SET="convar=value,..." sets console variables on the test servers, to see the tests fail.
"""
import json
import os
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(REPO / "tools"))
from kartsdk import KartError, KartServer  # noqa: E402

MAP = "kart_test_scenarios"
SPOTS = json.loads((REPO / "assets_src" / "maps" / f"{MAP}.json").read_text())
GROUND = 8          # z to teleport to: just above the floor
PAD = SPOTS["pad"]["center"]
GRASS = SPOTS["grass"]["center"]


class Failed(Exception):
    pass


def tuning():
    """The shipped kart_tuning.cfg as {convar: float}."""
    values = {}
    for line in (REPO / "game/mod_hl2mp/cfg/kart_tuning.cfg").read_text().splitlines():
        m = re.match(r'\s*(\w+)\s+"?(-?[\d.]+)"?', line)
        if m:
            values[m.group(1)] = float(m.group(2))
    return values


TUNING = tuning()


def expect(condition, message):
    if not condition:
        raise Failed(message)


def near(value, want, tolerance, what):
    """Fails unless value is within `tolerance` (a fraction of want) of want."""
    if abs(value - want) > abs(want) * tolerance:
        raise Failed(f"{what}: {value:.2f}, expected {want:.2f} (within {tolerance:.0%})")


def hold(server, kart, seconds, throttle=0.0, steer=0.0, drift=False, item=False, lookback=False, respawn=False, every=2):
    """Holds an input for `seconds` of game time. Returns the kart's state after every `every` ticks."""
    ticks = max(int(round(seconds / server.tick_interval)), 1)
    kart.drive(throttle, steer, drift=drift, item=item, lookback=lookback, respawn=respawn, ticks=ticks + 1)
    states = []
    while ticks > 0:
        n = min(every, ticks)
        ticks -= n
        states.append(server.step(ticks=n).kart(kart.index))
    return states


def place(server, kart, x, y, yaw=0.0, speed=0.0):
    """Puts the kart on the ground at x, y and lets it settle for a tick. Returns its state."""
    kart.teleport(x, y, GROUND, yaw=yaw, speed=speed)
    kart.drive(0, 0, ticks=0)
    return server.step(ticks=2).kart(kart.index)


def run(name, body, agents=1, **options):
    """Runs body(server, kart, ...) on a fresh, frozen server of the test map and exits with the result.
    body returns a short text for the PASS line."""
    convars = dict(options.pop("convars", {}))
    for item in filter(None, os.environ.get("KART_SCENARIO_SET", "").split(",")):
        key, _, value = item.partition("=")
        convars[key.strip()] = value.strip()
    try:
        with KartServer(map=options.pop("map", MAP), agents=agents, convars=convars, **options) as server:
            server.pause()
            detail = body(server, *server.agents)
    except Failed as error:
        print(f"FAIL {name}: {error}")
        sys.exit(1)
    except KartError as error:
        print(f"FAIL {name}: {type(error).__name__}: {error}")
        sys.exit(1)
    print(f"PASS {name}" + (f": {detail}" if detail else ""))
    sys.exit(0)
