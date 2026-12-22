"""The race as typed objects, parsed from the JSON that kart_agent_state and kart_agent_track print."""
import bisect
import math
from dataclasses import dataclass, field
from typing import List, Optional, Tuple

Vec = Tuple[float, float, float]

RACE_STATES = ("none", "waiting", "countdown", "racing", "finishing", "results")
ITEMS = ("hubcap", "oil_slick", "nitro_can", "seeker", "buffer")


def _fields(cls, data):
    names = cls.__dataclass_fields__
    return {k: (tuple(v) if isinstance(v, list) and k in ("origin", "angles", "velocity", "mins", "maxs") else v)
            for k, v in data.items() if k in names}


@dataclass
class Kart:
    """One player. Times are game seconds, distances are units, angles are degrees."""
    index: int = 0                 # entity index: what the kart_agent_* commands take
    userid: int = 0
    name: str = ""
    kind: str = "human"            # "agent", "bot" or "human"
    kart: bool = False             # in a kart (kart_enabled 1)
    alive: bool = False
    spectating: bool = False       # finished or joined late, watching
    frozen: bool = False           # held: countdown, results, just respawned
    ready: bool = False
    origin: Vec = (0.0, 0.0, 0.0)
    angles: Vec = (0.0, 0.0, 0.0)  # pitch, yaw (the kart's heading), roll
    velocity: Vec = (0.0, 0.0, 0.0)
    speed: float = 0.0             # length of velocity
    kart_speed: float = 0.0        # along the heading; negative in reverse
    on_ground: bool = False
    lap: int = 0                   # 0 before the first line crossing
    checkpoint: int = 0            # index of the checkpoint to hit next (0: the line)
    progress: float = 0.0          # laps driven, with fraction
    position: int = 0              # race position, 1 is first; 0 when not ranked
    racing: bool = False           # takes part in this race
    late_join: bool = False
    finished: bool = False
    dnf: bool = False
    finish_time: float = 0.0       # total race time (sum of laps so far)
    best_lap: float = 0.0
    lap_time: float = 0.0          # time into the current lap
    wrong_way: bool = False
    item: str = "none"
    item_count: int = 0
    roulette: float = 0.0          # seconds until the item can be used
    buffer: float = 0.0            # seconds of shield left
    drift: int = 0                 # -1 left, 1 right, 0 not drifting
    drift_time: float = 0.0
    drift_charge: float = 0.0
    drift_tier: int = 0            # mini-turbo tier reached, 0-3
    hop: float = 0.0               # seconds airborne since a hop
    boost: float = 0.0             # seconds of boost left
    boost_scale: float = 1.0
    draft: bool = False
    hit: str = "none"              # "spinout", "stun" or "none"
    hit_left: float = 0.0
    line_distance: Optional[float] = None  # along the bots' racing line; None on a map without one
    line_offset: Optional[float] = None    # to the right of it (negative: left)
    input_ticks: int = 0           # agents: ticks the last input still holds

    @property
    def yaw(self):
        return self.angles[1]

    @property
    def boosting(self):
        return self.boost > 0

    @property
    def drifting(self):
        return self.drift != 0

    @property
    def spinning_out(self):
        return self.hit == "spinout"

    @property
    def stunned(self):
        return self.hit == "stun"


@dataclass
class Item:
    """An item box, a projectile in flight or a hazard on the track (kart_agent_state full)."""
    cls: str = ""                  # kart_item_box, kart_proj_hubcap, kart_proj_seeker, kart_hazard_oil
    entindex: int = 0
    origin: Vec = (0.0, 0.0, 0.0)
    velocity: Vec = (0.0, 0.0, 0.0)
    available: Optional[bool] = None  # item boxes: not taken
    owner: Optional[int] = None       # entity index of the kart that used it

    @property
    def is_box(self):
        return self.cls == "kart_item_box"


@dataclass
class Race:
    tick: int = 0
    time: float = 0.0              # server time, game seconds
    tick_interval: float = 0.015
    paused: bool = False           # frozen between steps (step(), pause())
    settling: bool = False         # being frozen: a tick or two may still run
    step_left: int = 0             # ticks the running step still has
    step_overshoot: int = 0        # ticks that ever ran beyond a step: 0 unless the engine misbehaved
    map: str = ""
    state: str = "none"            # one of RACE_STATES
    state_left: float = 0.0        # seconds until the state ends, 0 when it has no deadline
    laps: int = 0
    checkpoints: int = 0
    line_length: float = 0.0       # 0: no racing line
    karts: List[Kart] = field(default_factory=list)
    items: List[Item] = field(default_factory=list)  # only with full=True

    @classmethod
    def from_json(cls, data):
        race = cls(**{k: v for k, v in data.items() if k in cls.__dataclass_fields__ and k not in ("karts", "items")})
        race.karts = [Kart(**_fields(Kart, k)) for k in data.get("karts", [])]
        race.items = [Item(**_fields(Item, dict(i, cls=i.get("class", "")))) for i in data.get("items", [])]
        return race

    def kart(self, who):
        """The kart with this entity index or name; None when it isn't in the game."""
        for kart in self.karts:
            if kart.index == who or kart.name == who:
                return kart
        return None

    @property
    def racers(self):
        """Karts taking part, in race order."""
        return sorted((k for k in self.karts if k.racing), key=lambda k: k.position or 99)

    @property
    def boxes(self):
        return [i for i in self.items if i.is_box]

    @property
    def loose_items(self):
        return [i for i in self.items if not i.is_box]


@dataclass
class LinePoint:
    pos: Vec
    distance: float
    width: float
    speed_scale: float
    drift: bool


@dataclass
class Checkpoint:
    index: int = 0
    origin: Vec = (0.0, 0.0, 0.0)
    mins: Vec = (0.0, 0.0, 0.0)
    maxs: Vec = (0.0, 0.0, 0.0)


@dataclass
class GridSlot:
    grid: int = 0
    origin: Vec = (0.0, 0.0, 0.0)
    yaw: float = 0.0


@dataclass
class Track:
    """The map's race setup: checkpoints, grid and the bots' racing line."""
    map: str = ""
    name: str = ""
    laps: int = 0
    checkpoints: List[Checkpoint] = field(default_factory=list)
    grid: List[GridSlot] = field(default_factory=list)
    line_length: float = 0.0
    line: List[LinePoint] = field(default_factory=list)

    @classmethod
    def from_json(cls, data):
        track = cls(map=data.get("map", ""), name=data.get("name", ""), laps=data.get("laps", 0),
                    line_length=data.get("line_length", 0.0))
        track.checkpoints = [Checkpoint(**_fields(Checkpoint, c)) for c in data.get("checkpoints", [])]
        track.grid = sorted((GridSlot(**_fields(GridSlot, g)) for g in data.get("grid", [])), key=lambda g: g.grid)
        track.line = [LinePoint((p[0], p[1], p[2]), p[3], p[4], p[5], bool(p[6])) for p in data.get("line", [])]
        track._distances = [p.distance for p in track.line]
        return track

    def checkpoint(self, index):
        for checkpoint in self.checkpoints:
            if checkpoint.index == index:
                return checkpoint
        return None

    def point_at(self, distance):
        """The racing line point `distance` along the lap (wrapping): (x, y, z)."""
        return self.sample_at(distance).pos

    def sample_at(self, distance):
        """Position, width, speed scale and drift hint `distance` along the line, between its samples."""
        if not self.line:
            raise ValueError(f"{self.map} has no racing line (kart_path_node)")
        distance %= self.line_length
        i = bisect.bisect_right(self._distances, distance) - 1
        a, b = self.line[i], self.line[(i + 1) % len(self.line)]
        span = (b.distance - a.distance) % self.line_length or 1.0
        t = min(max((distance - a.distance) / span, 0.0), 1.0)
        pos = tuple(a.pos[k] + (b.pos[k] - a.pos[k]) * t for k in range(3))
        return LinePoint(pos, distance, a.width + (b.width - a.width) * t,
                         a.speed_scale + (b.speed_scale - a.speed_scale) * t, a.drift)

    def heading_at(self, distance, span=32.0):
        """Yaw of the line at `distance`, degrees."""
        a, b = self.point_at(distance), self.point_at(distance + span)
        return math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))

    def turn_ahead(self, distance, ahead):
        """How far the line turns within `ahead` units, degrees: positive left, negative right."""
        turn = self.heading_at(distance + ahead) - self.heading_at(distance)
        return (turn + 180.0) % 360.0 - 180.0
