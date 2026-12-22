"""KartClient: the real game client, headless in gamescope, driven through console commands.

It is for what a server can't show: the HUD, effects, menus, prediction. Needs Steam running and no
other game client. The game is driven through cfg files: the first one makes the console exec "step 1"
over and over; each step file starts out empty and is filled in when the game is ready for it, its last
line pointing the loop at the next step. Answers are read from console.log, so nothing depends on
guessed load times.

    from kartsdk import KartClient
    with KartClient(map="kart_arena", bots=3) as game:
        game.wait_for_map()
        game.hide_panel()
        game.cmd("kart_agent_give 1 seeker")      # the listen server has the kart_agent commands
        game.screenshot("/tmp/hud.png")
"""
import ctypes
import ctypes.util
import os
import re
import shutil
import signal
import struct
import subprocess
import tempfile
import time
import uuid
import zlib
from pathlib import Path

from .errors import BuildMissing, KartError, SteamNotRunning

REPO = Path(__file__).resolve().parents[2]
GAME = REPO / "game"
MOD = GAME / "mod_hl2mp"
LAUNCHER = GAME / "mod_hl2mp_linux64"
CONSOLE_LOG = MOD / "console.log"
SIZE = (1920, 1080)
EYE_HEIGHT = 64      # VEC_VIEW: setpos moves the feet, a camera is the eye
CFG = "ingame_shot"  # cfg/ingame_shot*.cfg, removed afterwards
DONE = "ingame_shot_done_"  # one word: the console prints echo word by word, other threads print in between
# Files the game rewrites when it quits: put back, so the next normal start isn't changed.
VIDEO_CONFIG = MOD / "videoconfig_linux.cfg"
USER_CONFIG = MOD / "cfg" / "config.cfg"
SETTINGS = [USER_CONFIG, VIDEO_CONFIG]
GAME_EXES = re.compile(r"^(hl2_linux(64)?|mod_\w+_linux64)( \(deleted\))?$")
NUMBER = r"(-?\d+(?:\.\d+)?)"
GETPOS = re.compile(rf"setpos {NUMBER} {NUMBER} {NUMBER};setang {NUMBER} {NUMBER} {NUMBER}")


class ClientError(KartError):
    """Something the user has to know about; the console log's tail belongs with it if `tail`."""

    def __init__(self, message, tail=False):
        super().__init__(message)
        self.tail = tail


def running_games():
    """(pid, exe) of every Source SDK 2013 client on the machine, whoever started it."""
    found = []
    for proc in Path("/proc").glob("[0-9]*"):
        try:
            exe = os.path.basename(os.readlink(proc / "exe"))
        except OSError:
            continue
        if GAME_EXES.match(exe):
            found.append((int(proc.name), exe))
    return found


def steam_running():
    for proc in Path("/proc").glob("[0-9]*"):
        try:
            if (proc / "comm").read_text().strip() == "steam":
                return True
        except OSError:
            continue
    return False


def tga_to_png(tga, png):
    """Converts a screenshot (uncompressed or run-length 24/32 bit TGA, what the engine writes) to PNG.
    Raises ValueError for a file that isn't complete yet."""
    data = Path(tga).read_bytes()
    if len(data) < 18:
        raise ValueError("short TGA")
    id_length, map_type, kind = data[0], data[1], data[2]
    width, height, depth, descriptor = struct.unpack_from("<HHBB", data, 12)
    if map_type or kind not in (2, 10) or depth not in (24, 32) or not width or not height:
        raise ValueError("not a true-color TGA")
    size, pos, count = depth // 8, 18 + id_length, width * height
    if kind == 2:
        pixels = data[pos:pos + count * size]
    else:
        out = bytearray()
        while len(out) < count * size:
            if pos >= len(data):
                raise ValueError("short TGA")
            head = data[pos]
            n = (head & 127) + 1
            if head & 128:
                out += data[pos + 1:pos + 1 + size] * n
                pos += 1 + size
            else:
                out += data[pos + 1:pos + 1 + n * size]
                pos += 1 + n * size
        pixels = bytes(out)
    if len(pixels) < count * size:
        raise ValueError("short TGA")
    rows = []
    for y in range(height):
        row = pixels[y * width * size:(y + 1) * width * size]
        rgb = bytearray(width * 3)
        rgb[0::3], rgb[1::3], rgb[2::3] = row[2::size], row[1::size], row[0::size]
        rows.append(b"\0" + bytes(rgb))
    if not descriptor & 0x20:  # stored bottom row first
        rows.reverse()

    def chunk(name, body):
        return struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))

    Path(png).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                          + chunk(b"IDAT", zlib.compress(b"".join(rows), 6)) + chunk(b"IEND", b""))


class KartClient:
    """One run of the game client on one map (or in the main menu, with map=None).

    map        map to start as a listen server; None stays in the main menu
    kart       True: kart mode (kart_enabled 1). False: on foot, for free cameras
    bots       kart bots on the listen server
    agent      start with -kartagent, so cmd() can use the kart_agent_* commands
    hdr        0 LDR, 2 full HDR, None the game's setting
    window     a normal window instead of hidden in gamescope
    timeout    seconds until the whole run is killed and check() raises (or `deadline`, a monotonic time)
    args       extra launch arguments
    work       folder for the game's output; a temporary one by default
    """

    def __init__(self, map=None, hdr=None, window=False, deadline=None, work=None, kart=True, bots=0, agent=True,
                 timeout=180, args=()):
        self.map, self.hdr, self.window, self.work = map, hdr, window, work
        self.kart, self.bots, self.agent, self.extra_args = kart, bots, agent, list(args)
        self.deadline = deadline if deadline is not None else time.monotonic() + timeout
        self.step_number = 0
        self.marker = f"INGAME_SHOT_ID={uuid.uuid4().hex}"
        self.process = None
        self.settings = {}
        self.output = None
        self._own_work = None
        self._display = None
        self._graphs_before = (MOD / "maps" / "graphs").exists()
        self.log_start = CONSOLE_LOG.stat().st_size if CONSOLE_LOG.exists() else 0

    def __enter__(self):
        for path in (LAUNCHER, MOD / "bin/linux64/client.so", MOD / "bin/linux64/server.so"):
            if not path.is_file():
                raise BuildMissing(f"{path.relative_to(REPO)} is missing: build the mod first (README.md)")
        if not steam_running():
            raise SteamNotRunning("Steam is not running: the game client needs it. Start Steam and try again.")
        if not self.window and not shutil.which("gamescope"):
            raise KartError("gamescope is not installed: install it, or pass window=True for a normal window")
        if self.work is None:
            self._own_work = tempfile.TemporaryDirectory(prefix="kartclient_")
            self.work = Path(self._own_work.name)
        self.work = Path(self.work)
        self.settings = {path: path.read_bytes() if path.exists() else None for path in SETTINGS}
        if self.hdr is not None:
            self.set_hdr_level()
        cfg = "alias ingame_shot_poll \"ingame_shot_step; wait 10; ingame_shot_poll\"\n" \
              f"alias ingame_shot_step \"exec {CFG}_1\"\ningame_shot_poll\n"
        self.write_cfg(CFG, cfg)
        self.write_cfg(f"{CFG}_1", "// not yet\n")
        command = [str(LAUNCHER), "-condebug", "-windowed", "-w", str(SIZE[0]), "-h", str(SIZE[1]), "-novid",
                   "+sv_cheats", "1", "+kart_enabled", "1" if self.kart else "0", "+kart_bot_quota", str(self.bots)]
        if self.bots:
            command += ["+maxplayers", str(max(self.bots + 1, 12))]
        if self.agent:
            command.append("-kartagent")
        command += [str(a) for a in self.extra_args]
        if self.map:
            command += ["+map", self.map]
        command += ["+exec", CFG]
        if not self.window:
            size = [str(v) for v in SIZE]
            command = ["gamescope", "--backend", "headless", "-W", size[0], "-H", size[1], "-w", size[0], "-h", size[1],
                       "--", *command]
        key, value = self.marker.split("=")
        # Silent through SDL's dummy driver: with -nosound the game crashes every time it quits.
        env = {**os.environ, key: value, "SDL_AUDIODRIVER": "dummy", "SDL_AUDIO_DRIVER": "dummy"}
        self.output = open(self.work / "output.txt", "ab")
        self.output_start = self.output.tell()
        self.process = subprocess.Popen(command, cwd=GAME, stdin=subprocess.DEVNULL, stdout=self.output,
                                        stderr=subprocess.STDOUT, env=env, start_new_session=True)
        return self

    def __exit__(self, *_):
        if self.process is not None:
            self.kill()
        if self.output is not None:
            self.output.close()
        for path in (MOD / "cfg").glob(f"{CFG}*"):
            path.unlink()
        for path, data in self.settings.items():
            if data is None:
                path.unlink(missing_ok=True)
            else:
                path.write_bytes(data)
        # Node graphs the listen server writes for every map it loads.
        graphs = MOD / "maps" / "graphs"
        if not self._graphs_before and graphs.exists():
            shutil.rmtree(graphs, ignore_errors=True)
        if self._own_work is not None:
            self._own_work.cleanup()

    def write_cfg(self, name, text):
        path = MOD / "cfg" / f"{name}.cfg"
        partial = path.with_suffix(".partial")
        partial.write_text(text)
        partial.replace(path)

    def set_hdr_level(self):
        """In the video settings: with +mat_hdr_level on the command line the engine finds no map."""
        text = VIDEO_CONFIG.read_text() if VIDEO_CONFIG.exists() else ""
        text, found = re.subn(r'("mat_hdr_level"\s+)"\d+"', rf'\g<1>"{self.hdr}"', text)
        if not found:
            raise ClientError(f"{VIDEO_CONFIG.relative_to(REPO)} has no mat_hdr_level: start the game once without --hdr")
        VIDEO_CONFIG.write_text(text)
        if USER_CONFIG.exists():  # a line in here would win
            USER_CONFIG.write_text(re.sub(r"(?m)^mat_hdr_level .*\n", "", USER_CONFIG.read_text()))

    def log(self):
        """What the game's console has printed in this run."""
        try:
            with open(CONSOLE_LOG, "rb") as f:
                f.seek(self.log_start)
                return f.read().decode("utf-8", "replace")
        except FileNotFoundError:
            return ""

    def log_tail(self, lines=40):
        text = [line for line in self.log().splitlines() if DONE not in line and line.strip()]
        return "\n".join(text[-lines:])

    def crashed(self):
        # From the shell that starts the game (hl2.sh): gamescope's own exit code is 0 either way.
        return re.search(rb"Segmentation fault|Aborted|core dumped", (self.work / "output.txt").read_bytes()[self.output_start:])

    def check(self):
        """Raises when the game is gone or out of time."""
        if self.process.poll() is not None:
            raise ClientError("the game crashed" if self.crashed() else "the game quit by itself", tail=True)
        if time.monotonic() > self.deadline:
            raise ClientError("timed out: the game was killed (--timeout sets the limit)", tail=True)
        if "map load failed" in self.log():
            raise ClientError(f"the game could not load {self.map}", tail=True)

    def sleep(self, seconds):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.check()
            time.sleep(0.1)

    def cmd(self, *commands):
        """Runs console commands and returns what the console printed for them."""
        self.step_number += 1
        n = self.step_number
        self.write_cfg(f"{CFG}_{n + 1}", "// not yet\n")
        done = f"{DONE}{n}_"
        start = len(self.log())
        self.write_cfg(f"{CFG}_{n}", "\n".join([*commands, f"alias ingame_shot_step \"exec {CFG}_{n + 1}\"", f"echo {done}", ""]))
        while done not in self.log()[start:]:
            self.check()
            time.sleep(0.1)
        return self.log()[start:].split(done, 1)[0]

    step = cmd  # the name tools/mapedit/ingame_shot.py grew up with

    def view(self):
        """x, y, z, pitch, yaw, roll of the last frame drawn; zeros until the map is on screen."""
        while True:
            match = GETPOS.search(self.cmd("getpos"))
            if match:
                return [float(v) for v in match.groups()]

    def wait_for_map(self, free_camera=None):
        """Waits until the map is on screen. Returns True when it renders in HDR.

        With `free_camera` (the default on foot, kart=False) the HUD and the view model are hidden and
        the player flies (god, noclip), for shots from set cameras. In kart mode the HUD stays.
        """
        while not any(self.view()):
            self.sleep(0.5)
        if free_camera is None:
            free_camera = not self.kart
        # fps_max: the default lets a hidden window run the GPU flat out.
        if free_camera:
            self.cmd("fps_max 60", "r_drawvgui 0", "cl_drawhud 0", "r_drawviewmodel 0", "god", "noclip")
        else:
            self.cmd("fps_max 60")
        return "HDR Enabled" in self.cmd("mat_hdr_enabled")

    def hide_panel(self):
        """Closes the welcome (message of the day) panel, which covers the view and takes the keyboard."""
        self.cmd("hidepanel info")

    def aim(self, camera):
        x, y, z = camera.pos
        self.cmd(f"setpos_exact {x:f} {y:f} {z - EYE_HEIGHT:f}", f"setang_exact {camera.pitch:f} {camera.yaw:f} 0")

    def check_view(self, camera):
        view = self.view()
        off = max(abs(a - b) for a, b in zip(view, camera.pos))
        turned = max(abs((a - b + 180) % 360 - 180) for a, b in zip(view[3:5], (camera.pitch, camera.yaw)))
        if off > 1 or turned > 0.5:
            raise ClientError(f"camera {camera}: the game's view is at %g,%g,%g,%g,%g instead" % tuple(view[:5]), tail=True)

    def screenshot(self, target):
        """Writes what is on screen now to `target`, a PNG."""
        folder = MOD / "screenshots"
        before = set(folder.glob("*.tga"))
        self.cmd("screenshot")
        while True:
            for tga in set(folder.glob("*.tga")) - before:
                try:
                    tga_to_png(tga, target)
                except (OSError, ValueError):
                    continue  # still being written
                tga.unlink()
                return
            self.check()
            time.sleep(0.1)

    def shoot(self, camera, settle, target):
        """Moves the view to `camera`, waits `settle` seconds and takes the screenshot."""
        self.aim(camera)
        self.sleep(settle)
        self.check_view(camera)
        self.screenshot(target)

    def game_pid(self):
        """Process id of the game itself (not the launcher script or gamescope)."""
        for proc in Path("/proc").glob("[0-9]*"):
            try:
                if GAME_EXES.match(os.path.basename(os.readlink(proc / "exe"))) and \
                        self.marker.encode() in (proc / "environ").read_bytes().split(b"\0"):
                    return int(proc.name)
            except OSError:
                continue
        raise ClientError("the game process isn't there (yet)")

    def key(self, name, hold=0.05):
        """Presses a real key (an X keysym name: "Return", "space", "w", "Escape", "F1") for `hold`
        seconds, through the X test extension on the game's display. Works in menus too, where
        console commands like +forward don't."""
        if self._display is None:
            env = dict(item.split(b"=", 1) for item in
                       (Path("/proc") / str(self.game_pid()) / "environ").read_bytes().split(b"\0") if b"=" in item)
            if b"DISPLAY" not in env:
                raise ClientError("the game has no X display, so keys can't be pressed")
            x11, xtst = ctypes.util.find_library("X11"), ctypes.util.find_library("Xtst")
            if not x11 or not xtst:
                raise ClientError("libX11 and libXtst are needed to press keys")
            self._x11, self._xtst = ctypes.CDLL(x11), ctypes.CDLL(xtst)
            self._x11.XOpenDisplay.restype = ctypes.c_void_p
            self._x11.XOpenDisplay.argtypes = [ctypes.c_char_p]
            self._x11.XStringToKeysym.restype = ctypes.c_ulong
            self._x11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
            self._xtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
            self._x11.XFlush.argtypes = [ctypes.c_void_p]
            if b"XAUTHORITY" in env:
                os.environ.setdefault("XAUTHORITY", env[b"XAUTHORITY"].decode())
            self._display = self._x11.XOpenDisplay(env[b"DISPLAY"])
            if not self._display:
                raise ClientError(f"can't open the game's X display {env[b'DISPLAY'].decode()}")
        keysym = self._x11.XStringToKeysym(name.encode())
        code = self._x11.XKeysymToKeycode(self._display, keysym) if keysym else 0
        if not code:
            raise ClientError(f"no key named {name!r} (X keysym names: Return, space, Escape, w, F1, ...)")
        self._xtst.XTestFakeKeyEvent(self._display, code, 1, 0)
        self._x11.XFlush(self._display)
        time.sleep(hold)
        self._xtst.XTestFakeKeyEvent(self._display, code, 0, 0)
        self._x11.XFlush(self._display)

    def connect(self, server):
        """Joins a KartServer (or "host:port"). KNOWN NOT TO WORK on the machine this was written on:
        the client only prints "Retrying" and no packet reaches the server, for a dedicated server and
        for another client's listen server alike. Use the client's own listen server instead: it has
        the kart_agent commands too. Kept for machines where it does work."""
        address = server if isinstance(server, str) else f"127.0.0.1:{server.port}"
        return self.cmd(f"connect {address}")

    def quit(self):
        """Quits. A crash on the way out is only a note: everything asked for is already done."""
        try:
            self.cmd("quit")
        except ClientError:
            pass  # it can be gone before the step's end is logged
        try:
            self.process.wait(timeout=20)
        except subprocess.TimeoutExpired:
            print("note: the game hung while quitting and was killed; the results are complete")
            return
        if self.crashed():
            print("note: the game crashed while quitting; the results are complete")

    def kill(self):
        """Kills the launcher, gamescope and the game, also the ones that left the process group."""
        try:
            os.killpg(self.process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
        self.process.wait()
        for proc in Path("/proc").glob("[0-9]*"):
            try:
                if self.marker.encode() in (proc / "environ").read_bytes().split(b"\0"):
                    os.kill(int(proc.name), signal.SIGKILL)
            except OSError:
                pass
