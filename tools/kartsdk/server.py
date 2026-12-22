"""KartServer: a headless dedicated server with kart bots and agent karts, driven from Python."""
import atexit
import ctypes
import fcntl
import json
import os
import pty
import re
import secrets
import shutil
import signal
import socket
import subprocess
import termios
import threading
import time
from pathlib import Path

from .errors import (BuildMissing, CommandError, KartError, KartTimeout, PortInUse, ServerCrashed,
                     ServerNotInstalled)
from .rcon import Rcon, RconError
from .state import Race, Track

REPO = Path(__file__).resolve().parents[2]
PREFIX = "[kart_agent] "
PORTS = range(27200, 27400)
LOG_TAIL = 40
# Lines that mean the server is broken, wherever they are in its log.
FATAL = re.compile(r"Host_Error|Sys_Error|Segmentation fault|core dumped|map load failed|"
                   r"CModelLoader::Map_IsValid|couldn't exec|Unable to load|AN ERROR HAS OCCURR?ED", re.I)
BUTTONS = {"drift": 1, "item": 2, "lookback": 4, "respawn": 8}

_live = set()


INPUT_LOCK = 3.05   # game seconds


def _stop_all():
    for server in list(_live):
        server.stop()


atexit.register(_stop_all)


def _on_terminate(signum, frame):
    # As an exception, so `with KartServer()` blocks and the atexit hook stop and clean up.
    raise SystemExit(128 + signum)


def _catch_termination():
    """SIGTERM and SIGHUP (timeout, a closed terminal) would end Python without any cleanup: turn them
    into an exit, unless the program has its own handlers. Only possible from the main thread."""
    for signum in (signal.SIGTERM, signal.SIGHUP):
        try:
            if signal.getsignal(signum) is signal.SIG_DFL:
                signal.signal(signum, _on_terminate)
        except ValueError:
            return


def _child_setup():
    """In the server process: its own session (Ctrl-C goes to Python only), and killed when Python dies."""
    os.setsid()
    try:
        ctypes.CDLL(None).prctl(1, signal.SIGKILL)  # PR_SET_PDEATHSIG
    except (OSError, AttributeError):
        pass


def game_dir(build=None):
    """The game/ directory of a checkout: this one, or `build` (a checkout or its game/ directory)."""
    if build is None:
        return REPO / "game"
    build = Path(build).expanduser().resolve()
    for candidate in (build, build / "game"):
        if (candidate / "run_server.sh").is_file():
            return candidate
    raise BuildMissing(f"{build} is not a checkout of this mod: no game/run_server.sh in it")


def find_srcds():
    """The Source SDK Base 2013 Dedicated Server install, found the way game/run_server.sh finds it."""
    def ok(path):
        return (path / "srcds_linux64").is_file() and (path / "bin/linux64/dedicated_srv.so").is_file()

    home = Path.home()
    tried = []
    if os.environ.get("SRCDS_DIR"):
        candidates = [Path(os.environ["SRCDS_DIR"])]
    else:
        candidates = [Path(os.environ.get("HL2KART_HOME", home / ".local/share/hl2kart")) / "srcds"]
        for root in (home / ".local/share/Steam", home / ".steam/steam", home / ".steam/steamcmd", home / "Steam"):
            if not (root / "steamapps").is_dir():
                continue
            libraries = [root]
            vdf = root / "steamapps/libraryfolders.vdf"
            if vdf.is_file():
                libraries += [Path(p) for p in re.findall(r'^\s*"path"\s*"(.*)"\s*$', vdf.read_text(errors="replace"), re.M)]
            for library in libraries:
                for name in ("Source SDK Base 2013 Dedicated Server", "Source SDK Base 2013 Multiplayer"):
                    candidates.append(library / "steamapps/common" / name)
    for candidate in candidates:
        if ok(candidate):
            return candidate.resolve()
        tried.append(str(candidate))
    raise ServerNotInstalled("No Source SDK Base 2013 Dedicated Server (Steam app 244310) found. Install it with\n"
                             "  tools/setup_dedicated_server.sh\nor point SRCDS_DIR at it. Looked in: " + ", ".join(tried[:3]))


def server_installed():
    try:
        find_srcds()
        return True
    except ServerNotInstalled:
        return False


def _scratch_base():
    """Where run directories go: $TMPDIR, or a place without capital letters when its path has some
    (the engine can't load a map from a path with capitals)."""
    candidates = [os.environ.get("TMPDIR"), os.environ.get("XDG_RUNTIME_DIR"), "/tmp", "/var/tmp"]
    for candidate in candidates:
        if candidate and os.path.isdir(candidate):
            real = os.path.realpath(candidate)
            if real == real.lower() and os.access(real, os.W_OK):
                return Path(real)
    raise KartError("No writable directory with an all lowercase path for the server's files: "
                    "set TMPDIR to one (the engine can't load maps from a path with capital letters).")


def _port_free(port):
    for kind in (socket.SOCK_STREAM, socket.SOCK_DGRAM):
        with socket.socket(socket.AF_INET, kind) as s:
            try:
                if kind == socket.SOCK_STREAM:
                    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
                s.bind(("0.0.0.0", port))
            except OSError:
                return False
    return True


def _lock_port(port):
    """A lock file per port, held while the server runs, so two SDK processes can't pick the same one."""
    base = Path(os.environ.get("XDG_RUNTIME_DIR") or "/tmp") / "kartsdk-ports"
    base.mkdir(parents=True, exist_ok=True)
    handle = open(base / f"{port}.lock", "w")
    try:
        fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        handle.close()
        return None
    return handle


class PtyTransport:
    """Types the command on the server's terminal and reads its output up to a marker echoed after it.

    The default: the terminal is read every server frame, so it also answers while the game is frozen
    between steps. One line takes two server frames (about 16 ms; 30 ms at timescale 1).
    """

    name = "pty"

    def __init__(self, server):
        self._server = server
        self._count = 0

    def close(self):
        pass

    def command(self, text, timeout=5.0):
        if "\n" in text:
            raise CommandError("a console command can't contain a line break")
        self._count += 1
        marker = f"kartsdk_end_{self._count}_"
        start = self._server._write(f"{text};echo {marker}\n")
        # The echoed word alone on a line.
        m = self._server._wait_log(rb"^" + marker.encode() + rb"[ \r]*$", start, timeout, f"no answer to '{text}'")
        return bytes(self._server._log[start:m.start()]).decode(errors="replace").replace("\r\n", "\n")


class RconTransport:
    """Source RCON on 127.0.0.1. The server serves it on game ticks only: a command takes two ticks,
    and a frozen server (step(), pause()) doesn't answer at all, so those use the terminal anyway."""

    name = "rcon"

    def __init__(self, host, port, password):
        self._rcon = Rcon(host, port, password)

    def close(self):
        self._rcon.close()

    def command(self, text, timeout=5.0):
        return self._rcon.command(text, timeout)


class AgentKart:
    """A kart in the game, by entity index. `drive` needs an agent kart; the rest works on any kart."""

    def __init__(self, server, index, name):
        self.server, self.index, self.name = server, index, name

    def __repr__(self):
        return f"AgentKart({self.index}, {self.name!r})"

    @property
    def state(self):
        """This kart's fresh state (a `Kart`)."""
        kart = self.server.state().kart(self.index)
        if kart is None:
            raise KartError(f"{self.name} (player {self.index}) is no longer in the game")
        return kart

    def drive(self, throttle=0.0, steer=0.0, drift=False, item=False, ticks=None, lookback=False, respawn=False):
        """Sets the input: throttle -1..1 (negative brakes, then reverses), steer -1 left..1 right.

        It holds for `ticks` (default 33, half a second) and then goes neutral, so call it again before
        that. `drift` held hops and then drifts while steering; let go and press again to hop again.
        `item` and `respawn` are one press per call. `lookback` with `item` uses the item backward.
        """
        buttons = (BUTTONS["drift"] * bool(drift) | BUTTONS["item"] * bool(item)
                   | BUTTONS["lookback"] * bool(lookback) | BUTTONS["respawn"] * bool(respawn))
        self.server.agent_cmd(f"kart_agent_input {self.index} {throttle:.3f} {steer:.3f} {buttons}"
                              + (f" {int(ticks)}" if ticks is not None else ""), defer=True)

    def stop(self):
        self.drive(0, 0, ticks=0)

    def teleport(self, x, y=None, z=None, yaw=0.0, speed=0.0):
        """Moves the kart: teleport(x, y, z, yaw, speed) or teleport((x, y, z), yaw=, speed=)."""
        if y is None:
            x, y, z = x
        self.server.agent_cmd(f"kart_agent_teleport {self.index} {x:.2f} {y:.2f} {z:.2f} {yaw:.2f} {speed:.2f}")

    def give(self, item, uses=1):
        """Gives the item ('hubcap', 'oil_slick', 'nitro_can', 'seeker', 'buffer'; 'none' takes it away)."""
        self.server.agent_cmd(f"kart_agent_give {self.index} {item} {int(uses)}")

    def hit(self, kind="spin"):
        """Hits the kart as an item would: 'spin' or 'stun'."""
        self.server.agent_cmd(f"kart_agent_hit {self.index} {kind}")

    def checkpoint(self, lap, checkpoint):
        """Puts the kart on `lap`, having last hit `checkpoint` (0: the start/finish line)."""
        self.server.agent_cmd(f"kart_agent_checkpoint {self.index} {int(lap)} {int(checkpoint)}")

    def ready(self, ready=True):
        self.server.agent_cmd(f"kart_agent_ready {self.index} {int(bool(ready))}")

    def kick(self):
        self.server.agent_cmd(f"kart_agent_kick {self.index}")
        self.server.agents = [a for a in self.server.agents if a.index != self.index]


class KartServer:
    """Runs srcds through game/run_server.sh in a scratch directory and stops it on exit.

        with KartServer(map="kart_arena", bots=3, laps=1, timescale=4) as s:
            me = s.add_agent("agent")
            s.start_race()

    map            map name (game/mod_hl2mp/maps/<map>.bsp of the build)
    bots           kart bots (kart_bot_quota); bot_difficulty 0 easy, 1 normal, 2 hard
    agents         agent karts added at the start, in `server.agents`
    laps           laps per race; None keeps the map's
    timescale      host_timescale: game seconds per real second
    convars        dict of extra console variables, set at every map start after everything else
    build          another checkout (or its game/ directory) to run, for old/new comparisons
    port           a fixed port; by default a free one is picked
    public         False binds 127.0.0.1 only; True lets other machines join
    agent          False starts without -kartagent: a plain server (cmd, log and bots only)
    args           extra srcds arguments
    start_timeout  real seconds the server has to load the map
    keep           keep the scratch directory (with console.log) after the server stops
    transport      "pty" (default) or "rcon" for cmd(); see PtyTransport and RconTransport
    hold           True (default) keeps a race from starting until start_race(); False lets the game
                   start it by itself once kart_min_players karts are in
    """

    def __init__(self, map="kart_arena", bots=0, bot_difficulty=1, agents=0, laps=None, timescale=1, convars=None,
                 build=None, port=None, public=False, agent=True, args=(), maxplayers=None, start_timeout=60, keep=False,
                 transport="pty", hold=True):
        if transport not in ("pty", "rcon"):
            raise ValueError("transport is 'pty' or 'rcon'")
        self.transport_name, self.hold = transport, hold
        self.map, self.bots, self.bot_difficulty, self.laps = map, int(bots), int(bot_difficulty), laps
        self.timescale, self.convars, self.public, self.agent_mode = timescale, dict(convars or {}), public, agent
        self.extra_args, self.start_timeout, self.keep = list(args), start_timeout, keep
        self._agents_wanted = int(agents)
        self.maxplayers = maxplayers or max(self.bots + self._agents_wanted + 2, 12)
        self.game = game_dir(build)
        self.port = port
        self.agents = []
        self.transport = None
        self.dir = None           # scratch directory
        self.log_path = None      # the console output, in the scratch directory
        self.supports_agent = False  # the build has the kart_agent commands
        self._proc = self._master = self._port_lock = self._reader = None
        self._log = bytearray()
        self._log_changed = threading.Condition()
        self._pending = []        # commands waiting to go out with the next one, see agent_cmd(defer=True)
        self._last = None         # the newest state seen
        self._log_file = None
        self._io = threading.RLock()
        self._password = secrets.token_hex(8)
        self._frozen = False
        self._track = None
        self._autopilots = {}
        self._recorders = []
        self._stopped = False
        self._graphs_before = False

    # -- starting and stopping ------------------------------------------------------------------------

    def __enter__(self):
        try:
            self.start()
        except BaseException:
            self.stop()
            raise
        return self

    def __exit__(self, *exc):
        self.stop()
        return False

    def start(self):
        mod = self.game / "mod_hl2mp"
        if not (mod / "bin/linux64/server.so").is_file():
            raise BuildMissing(f"{mod}/bin/linux64/server.so is missing: build the mod first "
                               "(tools/kart.py build, or tools/check.sh --only build).")
        if not (mod / "maps" / f"{self.map}.bsp").is_file():
            raise KartError(f"no map {mod}/maps/{self.map}.bsp")
        srcds = find_srcds()

        if self.port is None:
            for port in PORTS:
                lock = _lock_port(port)
                if lock and _port_free(port):
                    self.port, self._port_lock = port, lock
                    break
                if lock:
                    lock.close()
            else:
                raise PortInUse(f"no free port in {PORTS.start}-{PORTS.stop - 1}")
        else:
            self._port_lock = _lock_port(self.port)
            if not self._port_lock or not _port_free(self.port):
                raise PortInUse(f"port {self.port} is in use: stop what holds it or leave the port to the SDK")

        self.dir = _scratch_base() / f"kartsdk-{os.getpid()}-{self.port}-{secrets.token_hex(3)}"
        cfg_dir = self.dir / "run" / str(self.port) / "mod_hl2mp" / "cfg"
        cfg_dir.mkdir(parents=True)
        # The engine runs servercfgfile at every map start, after the + arguments. The stock server.cfg
        # would override the settings here, so this file takes its place.
        settings = {
            "sv_lan": 1, "sv_cheats": 1, "mp_timelimit": 0, "kart_races_per_map": 1000, "kart_log_race": 1,
            "kart_bot_quota": self.bots, "kart_bot_difficulty": self.bot_difficulty,
            "kart_min_players": max(self.bots + self._agents_wanted, 1), "host_timescale": self.timescale,
        }
        if self.laps is not None:
            settings["kart_laps"] = self.laps
        if self.agent_mode and self.hold:
            settings["kart_agent_hold"] = 1
        settings.update(self.convars)
        (cfg_dir / "kartsdk.cfg").write_text(
            "exec kart_tuning.cfg\n" + "".join(f'{name} "{value}"\n' for name, value in settings.items())
            + f'rcon_password "{self._password}"\n')
        steamcmd = Path(os.environ.get("HL2KART_HOME", Path.home() / ".local/share/hl2kart")) / "steamcmd"
        if steamcmd.is_dir():
            os.symlink(steamcmd, self.dir / "steamcmd")

        self._graphs = self.game / "mod_hl2mp/maps/graphs"
        self._graphs_before = self._graphs.exists()

        env = dict(os.environ, HL2KART_HOME=str(self.dir), SRCDS_DIR=str(srcds), KART_MAP=self.map,
                   KART_PORT=str(self.port), KART_MAXPLAYERS=str(self.maxplayers))
        command = [str(self.game / "run_server.sh"), "-insecure", "+sv_lan", "1", "+servercfgfile", "kartsdk.cfg",
                   "+rcon_password", self._password]
        if not self.public:
            command += ["-ip", "127.0.0.1"]
        if self.agent_mode:
            command.append("-kartagent")
        command += [str(a) for a in self.extra_args]

        # Without a terminal the server buffers its output and ignores its input.
        self._master, slave = pty.openpty()
        attrs = termios.tcgetattr(slave)
        attrs[3] &= ~termios.ECHO
        termios.tcsetattr(slave, termios.TCSANOW, attrs)
        self.log_path = self.dir / "console.log"
        self._log_file = open(self.log_path, "wb")
        _live.add(self)
        _catch_termination()
        self._proc = subprocess.Popen(command, stdin=slave, stdout=slave, stderr=slave, env=env, cwd=str(self.dir),
                                      preexec_fn=_child_setup, close_fds=True)
        os.close(slave)
        self._reader = threading.Thread(target=self._read_log, daemon=True)
        self._reader.start()

        self._wait_for_map()
        if self.agent_mode:
            self.supports_agent = PREFIX in self.cmd("kart_agent_state")
        else:
            self.supports_agent = False
        for i in range(self._agents_wanted):
            self.add_agent(f"Agent {i + 1}")
        if self.supports_agent and (self.bots or self.agents):
            self._skip_input_lock()
        return self

    def _read_log(self):
        while True:
            try:
                data = os.read(self._master, 65536)
            except OSError:
                break
            if not data:
                break
            with self._log_changed:
                self._log += data
                self._log_changed.notify_all()
            try:
                self._log_file.write(data)
                self._log_file.flush()
            except ValueError:
                break
        with self._log_changed:
            self._log_changed.notify_all()

    def _write(self, text):
        """Types on the server's terminal. Returns where its answer starts in the log."""
        with self._log_changed:
            start = len(self._log)
        os.write(self._master, text.encode())
        return start

    def _wait_log(self, pattern, start, timeout, what):
        """Waits for a line matching `pattern` (bytes, multiline) in the log after `start`."""
        pattern = re.compile(pattern, re.M)
        deadline = time.monotonic() + timeout
        with self._log_changed:
            while True:
                m = pattern.search(self._log, start)
                if m:
                    return m
                left = deadline - time.monotonic()
                if left <= 0:
                    raise KartTimeout(f"{what} in {timeout:g}s")
                if self._proc.poll() is not None:
                    self._log_changed.wait(0.2)
                    if not pattern.search(self._log, start):
                        self._check_alive()
                self._log_changed.wait(min(left, 0.25))

    @property
    def log(self):
        """Everything the server has printed so far."""
        return bytes(self._log).decode(errors="replace").replace("\r\n", "\n")

    def log_tail(self, lines=LOG_TAIL):
        return "\n".join(self.log.rstrip().split("\n")[-lines:])

    def _check_alive(self):
        if self._proc is None:
            raise KartError("the server isn't running")
        code = self._proc.poll()
        if code is not None:
            time.sleep(0.1)  # the reader thread's last lines
            raise ServerCrashed(f"the server exited by itself (status {code})", self.log_tail())

    def _wait_for_map(self):
        deadline = time.monotonic() + self.start_timeout
        pty_transport = PtyTransport(self)
        seen = 0
        while True:
            self._check_alive()
            log = self.log
            m = FATAL.search(log, seen)
            if m:
                raise ServerCrashed(f"the server failed to start: {log[m.start():].splitlines()[0][:200]}", self.log_tail())
            seen = max(len(log) - 200, 0)
            left = deadline - time.monotonic()
            if left <= 0:
                raise KartTimeout(f"the server didn't load {self.map} in {self.start_timeout}s\n"
                                  f"--- end of the log ---\n{self.log_tail()}")
            # The terminal is read once the engine runs; the map is up when status names it.
            try:
                status = pty_transport.command("status", timeout=min(1.0, left))
            except KartTimeout:
                continue
            if re.search(rf"^map\s*:\s*{re.escape(self.map)}\b", status, re.M):
                break
            time.sleep(0.1)
        self.transport = pty_transport
        if self.transport_name == "rcon":
            try:
                self.transport = RconTransport("127.0.0.1", self.port, self._password)
            except RconError as e:
                raise KartError(f"transport='rcon': {e}") from e

    def stop(self):
        """Stops the server and removes everything it left. Safe to call twice."""
        if self._stopped:
            return
        self._stopped = True
        _live.discard(self)
        for recorder in list(self._recorders):
            recorder.close()
        proc = self._proc
        if proc is not None and proc.poll() is None:
            try:
                os.killpg(proc.pid, signal.SIGTERM)
                proc.wait(timeout=3)
            except (OSError, subprocess.TimeoutExpired):
                pass
            if proc.poll() is None:
                try:
                    os.killpg(proc.pid, signal.SIGKILL)
                except OSError:
                    pass
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    pass
        if self.transport is not None:
            self.transport.close()
        if self._master is not None:
            try:
                os.close(self._master)
            except OSError:
                pass
        if self._reader is not None:
            self._reader.join(timeout=2)
        if self._log_file is not None:
            self._log_file.close()
        if self.dir is not None and not self.keep:
            shutil.rmtree(self.dir, ignore_errors=True)
        # The engine's AI node graph cache: never wanted, and it would show up in git status.
        graphs = getattr(self, "_graphs", None)
        if graphs is not None and not self._graphs_before and graphs.is_dir():
            shutil.rmtree(graphs, ignore_errors=True)
        if self._port_lock is not None:
            self._port_lock.close()

    # -- commands -------------------------------------------------------------------------------------

    def cmd(self, text, timeout=5.0):
        """Runs a console command and returns what it printed."""
        with self._io:
            self._check_alive()
            pending, self._pending = self._pending, []
            # A frozen server serves no rcon: its terminal still answers.
            transport = self.transport
            if self._frozen and transport.name == "rcon":
                transport = PtyTransport(self)
            try:
                out = transport.command(";".join(pending + [text]), timeout)
            except RconError as e:
                self._check_alive()
                raise CommandError(str(e)) from e
            if pending:
                # Their answers come first, one line each.
                lines = out.split("\n")
                for command in pending:
                    while lines:
                        line = lines.pop(0)
                        if line.startswith(PREFIX):
                            if line.startswith(PREFIX + "error "):
                                raise CommandError(f"{command.split()[0]}: {line[len(PREFIX) + 6:]}")
                            break
                out = "\n".join(lines)
            return out

    def agent_cmd(self, text, timeout=5.0, defer=False):
        """Runs a kart_agent_* command and returns its answer after '[kart_agent] ok '. Raises
        CommandError with the server's message when it answers with an error.

        With `defer`, while the game is frozen between steps, the command goes out together with the
        next one (nothing can happen in between, and a round trip is saved); an error then shows there.
        """
        if defer and self._frozen:
            with self._io:
                self._pending.append(text)
            return None
        out = self.cmd(text, timeout)
        for line in out.split("\n"):
            if line.startswith(PREFIX):
                kind, _, rest = line[len(PREFIX):].partition(" ")
                if kind == "error":
                    raise CommandError(f"{text.split()[0]}: {rest}")
                return rest
        if not self.agent_mode:
            raise CommandError(f"{text.split()[0]}: this server was started with agent=False (no -kartagent)")
        raise CommandError(f"{text.split()[0]}: no answer. This build has no kart_agent commands: "
                           f"it is older than the agent SDK. The server said: {out.strip()[:200]!r}")

    def _json(self, text, kind):
        out = self.cmd(text)
        start = out.find(PREFIX + kind + " ")
        if start < 0:
            self.agent_cmd(text)  # raises with the reason
            raise CommandError(f"{text}: unexpected answer {out[:200]!r}")
        line = out[start + len(PREFIX) + len(kind) + 1:].split("\n", 1)[0]
        try:
            return json.loads(line)
        except ValueError as e:
            raise CommandError(f"{text}: bad JSON ({e}): {line[:200]!r}") from e

    def state(self, full=False):
        """The race now, as a `Race`. `full` adds item boxes, projectiles and hazards (`race.items`)."""
        return self._seen(Race.from_json(self._json("kart_agent_state full" if full else "kart_agent_state", "state")))

    def _seen(self, race):
        self._last = race
        self._frozen = race.paused
        for recorder in self._recorders:
            recorder.sample(race)
        return race

    @property
    def track(self):
        """The map's checkpoints, grid and racing line (a `Track`), read once."""
        if self._track is None:
            self._track = Track.from_json(self._json("kart_agent_track", "track"))
        return self._track

    def set(self, **convars):
        """Sets console variables now: server.set(kart_max_speed=900). They last until the map changes;
        pass `convars=` to KartServer for ones that must hold from the start."""
        for name, value in convars.items():
            self.cmd(f'{name} "{value}"')

    def get(self, name):
        """A console variable's value, as a string."""
        m = re.search(rf'"{re.escape(name)}" = "([^"]*)"', self.cmd(name))
        if not m:
            raise CommandError(f"no console variable {name}")
        return m.group(1)

    # -- karts ----------------------------------------------------------------------------------------

    def add_agent(self, name=None):
        """Adds an agent kart and returns it. It holds the grid until `start_race()` (or `kart.ready()`)."""
        answer = self.agent_cmd("kart_agent_add" + (f' "{name}"' if name else ""))
        data = json.loads(answer.partition(" ")[2])
        kart = AgentKart(self, data["index"], data["name"])
        self.agents.append(kart)
        if self.state().time < INPUT_LOCK:
            # The first kart on an empty server, which doesn't run without players.
            self._skip_input_lock()
        return kart

    def _skip_input_lock(self):
        """The engine ignores every player's input for the first 3 game seconds of a map, and one bot joins
        per game second. Stepped, both take a moment instead of seconds."""
        was_frozen = self._frozen
        self.pause()
        self.wait_for(lambda race: race.time >= INPUT_LOCK and sum(k.kind == "bot" for k in race.karts) >= self.bots,
                      timeout=30 + 2 * self.bots, step_ticks=22)
        if not was_frozen:
            self.resume()

    def kart(self, who):
        """A handle on any kart in the game (bot, agent or person) by name or entity index."""
        kart = self.state().kart(who)
        if kart is None:
            raise KartError(f"no player {who!r} in the game")
        return AgentKart(self, kart.index, kart.name)

    def start_race(self, timeout=30, restart=False):
        """Makes every agent ready and waits for GO. Returns the race state at the start.

        With `restart`, a race that is running or over is restarted first (clean map, grid, countdown).
        """
        if restart:
            self.cmd("kart_race_restart")
            self.wait_for(lambda race: race.state in ("waiting", "countdown"), timeout=timeout)
        self.agent_cmd("kart_agent_ready all 1")
        return self.wait_for(lambda race: race.state == "racing", timeout=timeout)

    def autopilot(self, kart, **options):
        """The racing-line driver's input for `kart` now: (throttle, steer, drift, item), ready for
        `kart.drive(*server.autopilot(kart))`. Options are those of `kartsdk.autopilot.Autopilot`."""
        from .autopilot import Autopilot
        pilot = self._autopilots.get(kart.index)
        if pilot is None or options:
            options.setdefault("max_speed", float(self.get("kart_max_speed")))
            pilot = self._autopilots[kart.index] = Autopilot(self.track, **options)
        race = self.state()
        state = race.kart(kart.index)
        if state is None:
            raise KartError(f"{kart.name} (player {kart.index}) is no longer in the game")
        wanted = pilot.update(state, race.time)
        if pilot.stuck:
            # Hasn't moved for a while: back to the last checkpoint.
            kart.drive(0, 0, respawn=True, ticks=1)
        return wanted

    # -- time -----------------------------------------------------------------------------------------

    def step(self, ticks=None, seconds=None, timeout=30, full=False):
        """Runs the game for exactly `ticks` (or `seconds` of game time) and returns the state after them.

        The game is then frozen until the next step(), wait_for() or resume(): what a script does between
        steps takes no game time, so a run is repeatable. Stepping runs as fast as the server can, whatever
        the timescale. `timeout` is real seconds.
        """
        if (ticks is None) == (seconds is None):
            raise ValueError("step() takes ticks= or seconds=")
        if ticks is None:
            ticks = max(int(round(seconds / self.tick_interval)), 1)
        ticks = int(ticks)
        if ticks < 1:
            raise ValueError("step() needs at least one tick")

        # Every recorded tick has to be seen: step from one to the next.
        every = min((r.every for r in self._recorders), default=ticks)
        race = None
        while ticks > 0:
            n = min(every, ticks)
            ticks -= n
            with self._io:
                self._check_alive()
                pending, self._pending = self._pending, []
                command = ";".join(pending + [f"kart_agent_step {n}" + (" full" if full else "")])
                start = self._write(command + "\n")
                found = self._wait_log(rb"^\[kart_agent\] (stepped \{.*\}|error .*?)[ \r]*$", start, timeout,
                                       f"step({n} ticks) didn't finish")
                line = found.group(1).decode(errors="replace")
                if line.startswith("error "):
                    raise CommandError(f"{command}: {line[6:]}")
                race = self._seen(Race.from_json(json.loads(line[len("stepped "):])))
        return race

    @property
    def tick_interval(self):
        """Seconds of game time per tick."""
        if self._last is None:
            self.state()
        return self._last.tick_interval

    @property
    def paused(self):
        """True while the game is frozen (after step() or pause())."""
        return self._frozen

    def pause(self, timeout=10):
        """Freezes the game. Commands still work. Freezing takes a moment (about 0.3 s) and lets a tick or
        two more run; from then on step() is exact."""
        self.agent_cmd("kart_agent_pause 1")
        self._frozen = True
        self.wait_for(lambda race: not race.settling, timeout=timeout, poll=0.01, advance=False)

    def resume(self):
        """Lets the game run freely again after step() or pause()."""
        self.agent_cmd("kart_agent_pause 0")
        self._frozen = False

    def wait_for(self, predicate, timeout=30, full=False, poll=0.02, step_ticks=4, advance=True):
        """Waits until predicate(race) is true and returns that state. `timeout` is real seconds.

        While the game is frozen from step() or pause(), it is advanced `step_ticks` at a time instead.
        """
        deadline = time.monotonic() + timeout
        race = self.state(full)
        while not predicate(race):
            if time.monotonic() > deadline:
                karts = ", ".join(f"{k.name} lap {k.lap} pos {k.position}" for k in race.karts)
                raise KartTimeout(f"wait_for: not true after {timeout}s (state {race.state}, tick {race.tick}, {karts or 'no karts'})")
            if self._frozen and advance:
                self.step(ticks=step_ticks)
            else:
                time.sleep(poll)
            race = self.state(full)
        return race

    def record(self, path, every=1):
        """Writes the race state as JSON lines to `path`, every `every` ticks, until the returned
        recorder is closed (or the server stops). See `kartsdk.record`."""
        from .record import Recorder
        recorder = Recorder(self, path, every)
        self._recorders.append(recorder)
        return recorder
