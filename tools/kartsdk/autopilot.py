"""A simple driver that follows the map's racing line (the bots' kart_path_node line).

It is built on `kart.drive()` and the race state only, so it is a baseline to change one thing in
(the line, when to drift, when to use items) and measure the lap time:

    from kartsdk import KartServer
    from kartsdk.autopilot import drive_laps
    with KartServer(map="kart_arena") as s:
        print(drive_laps(s, laps=2).times)                 # baseline
    with KartServer(map="kart_arena") as s:
        print(drive_laps(s, laps=2, drift=False).times)    # the same, never drifting
"""
import math
from collections import namedtuple
from dataclasses import dataclass, field
from typing import List

from .errors import KartError, KartTimeout

Input = namedtuple("Input", "throttle steer drift item")


def _angle_diff(a, b):
    """a - b in degrees, wrapped to -180..180."""
    return (a - b + 180.0) % 360.0 - 180.0


class Autopilot:
    """Pure pursuit along the racing line. `update(kart_state)` returns an `Input` for `kart.drive()`.

    max_speed        the kart's top speed (kart_max_speed), for the look-ahead and the corner speeds
    lookahead        how far ahead on the line it aims at top speed, units (less when slower)
    lookahead_min    the same at a standstill
    steer_gain       degrees of aim error that give full steering
    offset           drives this far to the right of the line (negative: left), units, or a function
                     of the distance along the line returning that
    speed_scale      multiplies the line's speed hints (its nodes' speed_scale): below 1 is cautious
    drift            drift through sharp corners
    drift_angle      a corner turning more than this many degrees within drift_distance is drifted
    drift_distance   how far ahead it looks for such a corner, units
    use_items        use a held item as soon as the roulette has stopped
    stuck_time       game seconds without moving before `stuck` is set (server.autopilot() then
                     respawns the kart at its last checkpoint)
    """

    def __init__(self, track, max_speed=800.0, lookahead=384.0, lookahead_min=160.0, steer_gain=25.0, offset=0.0,
                 speed_scale=1.0, drift=True, drift_angle=55.0, drift_distance=512.0, use_items=True, stuck_time=2.0):
        if not track.line:
            raise KartError(f"{track.map} has no racing line (kart_path_node), so the autopilot can't drive it")
        self.track, self.max_speed = track, max_speed
        self.lookahead, self.lookahead_min, self.steer_gain = lookahead, lookahead_min, steer_gain
        self.offset, self.speed_scale = offset, speed_scale
        self.drift, self.drift_angle, self.drift_distance = drift, drift_angle, drift_distance
        self.use_items, self.stuck_time = use_items, stuck_time
        self.stuck = False        # hasn't moved for stuck_time: wants a respawn
        self.distance = None      # where it is along the line
        self._drifting = 0        # steer sign of the corner being drifted
        self._drift_released = 0.0
        self._still_since = None
        self._last_item_time = -10.0

    def _locate(self, kart):
        """The kart's distance along the line: near where it was, so it can't jump to another stretch
        of track passing close by; anywhere after a respawn or teleport."""
        line, length = self.track.line, self.track.line_length
        x, y = kart.origin[0], kart.origin[1]
        candidates = range(len(line))
        if self.distance is not None:
            near = [i for i in candidates if abs(_wrap(line[i].distance - self.distance, length)) < 600.0]
            if near and min(_dist2(line[i].pos, x, y) for i in near) < 700.0 ** 2:
                candidates = near
        best = min(candidates, key=lambda i: _dist2(line[i].pos, x, y))
        # Between that sample and its neighbours: project onto both segments.
        result, result_d2 = line[best].distance, _dist2(line[best].pos, x, y)
        for i in (best - 1, best):
            a, b = line[i % len(line)], line[(i + 1) % len(line)]
            ax, ay, bx, by = a.pos[0], a.pos[1], b.pos[0], b.pos[1]
            seg2 = (bx - ax) ** 2 + (by - ay) ** 2 or 1.0
            t = min(max(((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / seg2, 0.0), 1.0)
            d2 = (ax + (bx - ax) * t - x) ** 2 + (ay + (by - ay) * t - y) ** 2
            if d2 <= result_d2:
                result, result_d2 = (a.distance + math.sqrt(seg2) * t) % length, d2
        self.distance = result
        return result

    def _offset_at(self, distance):
        return self.offset(distance % self.track.line_length) if callable(self.offset) else self.offset

    def target(self, distance):
        """The point to aim at for a kart `distance` along the line: on the line, shifted by `offset`."""
        x, y, z = self.track.point_at(distance)
        offset = self._offset_at(distance)
        if offset:
            yaw = math.radians(self.track.heading_at(distance))
            x, y = x + math.sin(yaw) * offset, y - math.cos(yaw) * offset
        return x, y, z

    def update(self, kart, time=None):
        """The input for this kart state. `time` (game seconds) drives the stuck timer; without it the
        kart is never reported stuck."""
        track = self.track
        here = self._locate(kart)
        speed = max(kart.kart_speed, 0.0)
        fraction = min(speed / self.max_speed, 1.0)
        ahead = self.lookahead_min + (self.lookahead - self.lookahead_min) * fraction

        tx, ty, _ = self.target(here + ahead)
        want = math.degrees(math.atan2(ty - kart.origin[1], tx - kart.origin[0]))
        error = _angle_diff(want, kart.yaw)          # positive: the target is to the left
        steer = min(max(-error / self.steer_gain, -1.0), 1.0)

        # Speed: the lowest hint within braking distance, and slower the more the nose is off.
        braking = 200.0 + 600.0 * fraction
        scale = min(track.sample_at(here + d).speed_scale for d in (0.0, braking * 0.5, braking))
        target_speed = self.max_speed * scale * self.speed_scale
        if abs(error) > 60.0:
            target_speed = min(target_speed, self.max_speed * 0.45)
        if speed > target_speed * 1.15:
            throttle = -1.0
        elif speed > target_speed * 1.03:
            throttle = 0.0
        else:
            throttle = 1.0

        # Drift: hop into a sharp corner while steering into it, hold until the line straightens.
        drift = False
        if self.drift and kart.on_ground or self._drifting:
            turn = track.turn_ahead(here, self.drift_distance)
            if self._drifting:
                # Until the corner is behind: the line ahead no longer turns its way.
                if turn * self._drifting > self.drift_angle * 0.3:
                    drift = True
                    # Into the corner at least a little, so the drift keeps its direction.
                    if steer * -self._drifting > -0.2:
                        steer = -self._drifting * max(abs(steer), 0.4)
                else:
                    self._drifting = 0
                    self._drift_released = time if time is not None else 0.0
            elif (self.drift and abs(turn) > self.drift_angle and speed > self.max_speed * 0.6
                  and (time is None or time - self._drift_released > 0.5)):
                self._drifting = 1 if turn > 0 else -1   # 1: a left corner
                drift = True
                steer = -self._drifting * 1.0

        item = False
        if self.use_items and kart.item != "none" and kart.roulette <= 0 and time is not None \
                and time - self._last_item_time > 1.0:
            item = True
            self._last_item_time = time

        if time is not None:
            moving = kart.speed > 40.0 or kart.frozen or kart.spinning_out or not kart.racing or kart.finished
            if moving:
                self._still_since = None
            elif self._still_since is None:
                self._still_since = time
            self.stuck = self._still_since is not None and time - self._still_since > self.stuck_time
            if self.stuck:
                self._still_since = None
                self.distance = None
        return Input(throttle, steer, drift, item)


def _wrap(delta, length):
    return (delta + length / 2.0) % length - length / 2.0


def _dist2(pos, x, y):
    return (pos[0] - x) ** 2 + (pos[1] - y) ** 2


@dataclass
class LapResult:
    times: List[float] = field(default_factory=list)   # each completed lap, game seconds
    total: float = 0.0             # their sum
    finished: bool = False         # the kart finished the race
    position: int = 0
    top_speed: float = 0.0
    respawns: int = 0              # times the autopilot was stuck and put back
    ticks: int = 0                 # game ticks driven
    wrong_way_ticks: int = 0

    @property
    def best(self):
        return min(self.times) if self.times else 0.0


def drive_laps(server, kart=None, laps=1, step_ticks=4, timeout=300.0, on_step=None, **options):
    """Drives `kart` for `laps` laps with the autopilot and returns a `LapResult`.

    Without `kart`, an agent kart is added and the race is started. The game is stepped `step_ticks` at
    a time (frozen in between), so the same build and options give the same laps on every run.
    `timeout` is game seconds. `on_step(race, kart_state)` is called after every step. Other options
    are `Autopilot`'s.
    """
    # Frozen from here on, so the race runs tick for tick the same way every time.
    if not server.paused:
        server.pause()
    if kart is None:
        kart = server.add_agent("autopilot")
        server.start_race()
    elif server.state().state != "racing":
        server.start_race()

    state = kart.state
    if "max_speed" not in options:
        options["max_speed"] = float(server.get("kart_max_speed"))
    pilot = Autopilot(server.track, **options)
    result = LapResult()
    first_lap = max(state.lap, 1)
    start_total = state.finish_time
    race = server.state()
    start_time = race.time
    seen_total = start_total
    while True:
        state = race.kart(kart.index)
        if state is None:
            raise KartError(f"{kart.name} left the game")
        if state.finish_time > seen_total + 1e-6:
            result.times.append(round(state.finish_time - seen_total, 3))
            seen_total = state.finish_time
        result.top_speed = max(result.top_speed, state.speed)
        result.wrong_way_ticks += step_ticks * state.wrong_way
        if state.finished or len(result.times) >= laps:
            break
        if race.time - start_time > timeout:
            raise KartTimeout(f"drive_laps: {len(result.times)} of {laps} laps after {timeout:g} game seconds "
                              f"(lap {state.lap}, at {tuple(round(v) for v in state.origin)}, {result.respawns} respawns)")
        throttle, steer, drift, item = pilot.update(state, race.time)
        if pilot.stuck:
            result.respawns += 1
            kart.drive(0, 0, respawn=True, ticks=step_ticks)
        else:
            kart.drive(throttle, steer, drift, item, ticks=step_ticks * 4)
        race = server.step(ticks=step_ticks)
        result.ticks += step_ticks
        if on_step:
            on_step(race, race.kart(kart.index))
    kart.stop()
    result.total = round(seen_total - start_total, 3)
    result.finished, result.position = state.finished, state.position
    return result
