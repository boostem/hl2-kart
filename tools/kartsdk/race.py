"""Whole races: run one and collect the results, and read the kart_log_race lines of a server log."""
import re
import time

from .errors import KartTimeout

EVENT = re.compile(r"\[kart_log\] (\w+) (.*)")
NAMED = re.compile(r'"(.*)" (.*)')
RESULTS = "[kart] Race results:"


def parse_log(text):
    """The races in a server log written with kart_log_race 1, oldest first:
    [{"laps", "grid", "done", "karts": {name: {"laps": [seconds], "respawns": [reason], "end": (kind,
    position, total, best lap) or None}}}]. kind is "finish" or "dnf"."""
    races = []
    for line in text.splitlines():
        line = line.strip()
        if RESULTS in line and races:
            races[-1]["done"] = True
        m = EVENT.search(line)
        if not m:
            continue
        kind, rest = m.groups()
        if kind == "start":
            races.append({"karts": {}, "grid": int(rest.split()[2]), "laps": int(rest.split()[0]), "done": False})
            continue
        # Karts drive freely before a race: only what happens in one counts.
        if not races or races[-1]["done"]:
            continue
        named = NAMED.match(rest)
        if not named:
            continue
        name, rest = named.groups()
        values = rest.split()
        kart = races[-1]["karts"].setdefault(name, {"laps": [], "respawns": [], "end": None})
        if kind == "lap":
            kart["laps"].append(float(values[1]))
        elif kind == "respawn":
            kart["respawns"].append(values[0])
        elif kind in ("finish", "dnf"):
            kart["end"] = (kind, int(values[0]), float(values[1]), float(values[2]))
    return races


def count_results(text):
    return text.count(RESULTS)


def run_race(server, timeout=600.0, start=True):
    """Runs one race to its results and returns them:

    {"map", "laps", "time": game seconds from GO to the results, "karts": [{"name", "kind", "position",
    "finished", "dnf", "total", "best_lap", "laps": [seconds], "respawns"}]} in finishing order.

    `timeout` is real seconds. With `start`, start_race() is called first (the grid must be full).
    On a build without the kart_agent commands the numbers come from the kart_log_race lines alone.
    """
    seen = count_results(server.log)
    deadline = time.monotonic() + timeout
    if server.supports_agent:
        begin = server.start_race(timeout=min(timeout, 60)) if start else server.state()
        last = begin
        while True:
            # Stepping while frozen, polling otherwise.
            last = server.step(seconds=0.5) if server.paused else server.state()
            if last.state == "results" or (last.state in ("waiting", "countdown") and last.tick > begin.tick + 10):
                break
            if time.monotonic() > deadline:
                raise KartTimeout(f"run_race: no results after {timeout:g}s (state {last.state}, "
                                  + ", ".join(f"{k.name} lap {k.lap}" for k in last.racers) + ")")
            if not server.paused:
                time.sleep(0.05)
    else:
        begin = last = None
        while count_results(server.log) <= seen:
            server._check_alive()
            if time.monotonic() > deadline:
                raise KartTimeout(f"run_race: no results after {timeout:g}s")
            time.sleep(0.1)
        time.sleep(0.3)  # the result lines follow

    logged = parse_log(server.log)
    logged = next((race for race in reversed(logged) if race["done"]), {"karts": {}, "laps": 0})
    karts = []
    if last is not None:
        for kart in last.karts:
            if not kart.racing and not kart.finished:
                continue
            log = logged["karts"].get(kart.name, {"laps": [], "respawns": []})
            karts.append({"name": kart.name, "kind": kart.kind, "position": kart.position,
                          "finished": kart.finished and not kart.dnf, "dnf": kart.dnf,
                          "total": round(kart.finish_time, 3), "best_lap": round(kart.best_lap, 3),
                          "laps": log["laps"], "respawns": len(log["respawns"])})
    else:
        for name, log in logged["karts"].items():
            kind, position, total, best = log["end"] or ("dnf", 0, 0.0, 0.0)
            karts.append({"name": name, "kind": "bot", "position": position, "finished": kind == "finish",
                          "dnf": kind != "finish", "total": total, "best_lap": best, "laps": log["laps"],
                          "respawns": len(log["respawns"])})
    karts.sort(key=lambda k: k["position"] or 99)
    return {"map": server.map, "laps": logged.get("laps") or (last.laps if last else 0),
            "time": round(last.time - begin.time, 3) if last is not None else None, "karts": karts}
