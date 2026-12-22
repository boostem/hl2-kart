"""In-game screenshots of a map from named cameras. Run it through ingame_shot.sh.

The game is driven through cfg files. The first one makes the console exec "step 1" over and over.
Each step file starts out empty; this script fills it in when the game is ready for it, and its last
line points the loop at the next step. Answers are read from console.log. So nothing depends on
guessed load times, and every camera is checked against what `getpos` says was really on screen.
"""
import argparse
import fcntl
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import time
import uuid
from pathlib import Path

from PIL import Image

REPO = Path(__file__).resolve().parents[2]
GAME = REPO / "game"
MOD = GAME / "mod_hl2mp"
LAUNCHER = GAME / "mod_hl2mp_linux64"
CONSOLE_LOG = MOD / "console.log"
SIZE = (1920, 1080)
EYE_HEIGHT = 64      # VEC_VIEW: setpos moves the feet, a camera is the eye
CFG = "ingame_shot"  # cfg/ingame_shot*.cfg, removed afterwards
DONE = "ingame_shot_done_"  # one word: the console prints echo word by word, other threads print in between
LOG_TAIL = 40
# Files the game rewrites when it quits: put back, so the next normal start isn't changed.
VIDEO_CONFIG = MOD / "videoconfig_linux.cfg"
USER_CONFIG = MOD / "cfg" / "config.cfg"
SETTINGS = [USER_CONFIG, VIDEO_CONFIG]
GAME_EXES = re.compile(r"^(hl2_linux(64)?|mod_\w+_linux64)( \(deleted\))?$")
NUMBER = r"(-?\d+(?:\.\d+)?)"
GETPOS = re.compile(rf"setpos {NUMBER} {NUMBER} {NUMBER};setang {NUMBER} {NUMBER} {NUMBER}")


class ShotError(Exception):
    """Something the user has to know about; the console log tail is printed with it if `tail`."""

    def __init__(self, message, tail=False):
        super().__init__(message)
        self.tail = tail


class Camera:
    def __init__(self, name, pos, pitch, yaw):
        self.name, self.pos, self.pitch, self.yaw = name, pos, pitch, yaw

    def __str__(self):
        return "%s (%s)" % (self.name, ",".join("%g" % v for v in (*self.pos, self.pitch, self.yaw)))


def parse_camera(text, index):
    name, sep, numbers = text.strip().rpartition("=")
    if sep and not re.fullmatch(r"[\w-]+", name):
        raise ShotError(f"camera name {name!r}: use letters, digits, _ and - only")
    try:
        x, y, z, pitch, yaw = (float(v) for v in numbers.split(","))
    except ValueError:
        raise ShotError(f"camera {text.strip()!r}: expected [name=]x,y,z,pitch,yaw") from None
    return Camera(name or "%02d" % index, (x, y, z), pitch, yaw)


def scene_cameras(map_name):
    """The objects of kind "camera" in assets_src/maps/<map>.scene.json."""
    path = REPO / "assets_src" / "maps" / f"{map_name}.scene.json"
    if not path.is_file():
        raise ShotError(f"--scene-cameras: {path.relative_to(REPO)} does not exist; use --camera")
    cameras = []
    try:
        scene = json.loads(path.read_text())
        for obj in scene["objects"] if isinstance(scene, dict) else scene:
            if obj["kind"] == "camera":
                x, y, z = obj["origin"]
                pitch, yaw = obj["angles"][:2]
                name = re.sub(r"[^\w-]+", "_", str(obj["id"]))
                cameras.append(Camera(name, (float(x), float(y), float(z)), float(pitch), float(yaw)))
    except (ValueError, KeyError, TypeError) as error:
        raise ShotError(f"{path.relative_to(REPO)}: can't read the cameras ({error!r})") from None
    if not cameras:
        raise ShotError(f"{path.relative_to(REPO)} has no object of kind \"camera\"")
    return cameras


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


class Game:
    """One run of the client on one map."""

    def __init__(self, map_name, hdr, window, deadline, work):
        self.map, self.hdr, self.window, self.deadline, self.work = map_name, hdr, window, deadline, work
        self.step_number = 0
        self.marker = f"INGAME_SHOT_ID={uuid.uuid4().hex}"
        self.process = None
        self.log_start = CONSOLE_LOG.stat().st_size if CONSOLE_LOG.exists() else 0

    def __enter__(self):
        self.settings = {path: path.read_bytes() if path.exists() else None for path in SETTINGS}
        if self.hdr is not None:
            self.set_hdr_level()
        cfg = "alias ingame_shot_poll \"ingame_shot_step; wait 10; ingame_shot_poll\"\n" \
              f"alias ingame_shot_step \"exec {CFG}_1\"\ningame_shot_poll\n"
        self.write_cfg(CFG, cfg)
        self.write_cfg(f"{CFG}_1", "// not yet\n")
        command = [str(LAUNCHER), "-condebug", "-windowed", "-w", str(SIZE[0]), "-h", str(SIZE[1]), "-novid",
                   "+sv_cheats", "1", "+kart_enabled", "0", "+kart_bot_quota", "0",
                   "+map", self.map, "+exec", CFG]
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
        self.kill()
        self.output.close()
        for path in (MOD / "cfg").glob(f"{CFG}*"):
            path.unlink()
        for path, data in self.settings.items():
            if data is None:
                path.unlink(missing_ok=True)
            else:
                path.write_bytes(data)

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
            raise ShotError(f"{VIDEO_CONFIG.relative_to(REPO)} has no mat_hdr_level: start the game once without --hdr")
        VIDEO_CONFIG.write_text(text)
        if USER_CONFIG.exists():  # a line in here would win
            USER_CONFIG.write_text(re.sub(r"(?m)^mat_hdr_level .*\n", "", USER_CONFIG.read_text()))

    def log(self):
        try:
            with open(CONSOLE_LOG, "rb") as f:
                f.seek(self.log_start)
                return f.read().decode("utf-8", "replace")
        except FileNotFoundError:
            return ""

    def crashed(self):
        # From the shell that starts the game (hl2.sh): gamescope's own exit code is 0 either way.
        return re.search(rb"Segmentation fault|Aborted|core dumped", (self.work / "output.txt").read_bytes()[self.output_start:])

    def check(self):
        """Raises when the game is gone or out of time."""
        if self.process.poll() is not None:
            raise ShotError("the game crashed" if self.crashed() else "the game quit by itself", tail=True)
        if time.monotonic() > self.deadline:
            raise ShotError("timed out: the game was killed (--timeout sets the limit)", tail=True)
        if "map load failed" in self.log():
            raise ShotError(f"the game could not load {self.map}", tail=True)

    def sleep(self, seconds):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            self.check()
            time.sleep(0.1)

    def step(self, *commands):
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

    def view(self):
        """x, y, z, pitch, yaw, roll of the last frame drawn; zeros until the map is on screen."""
        while True:
            match = GETPOS.search(self.step("getpos"))
            if match:
                return [float(v) for v in match.groups()]

    def wait_for_map(self):
        while not any(self.view()):
            self.sleep(0.5)
        # fps_max: the default lets a hidden window run the GPU flat out.
        self.step("fps_max 60", "r_drawvgui 0", "cl_drawhud 0", "r_drawviewmodel 0", "god", "noclip")
        return "HDR Enabled" in self.step("mat_hdr_enabled")

    def aim(self, camera):
        x, y, z = camera.pos
        self.step(f"setpos_exact {x:f} {y:f} {z - EYE_HEIGHT:f}", f"setang_exact {camera.pitch:f} {camera.yaw:f} 0")

    def check_view(self, camera):
        view = self.view()
        off = max(abs(a - b) for a, b in zip(view, camera.pos))
        turned = max(abs((a - b + 180) % 360 - 180) for a, b in zip(view[3:5], (camera.pitch, camera.yaw)))
        if off > 1 or turned > 0.5:
            raise ShotError(f"camera {camera}: the game's view is at %g,%g,%g,%g,%g instead" % tuple(view[:5]), tail=True)

    def shoot(self, camera, settle, target):
        self.aim(camera)
        self.sleep(settle)
        self.check_view(camera)
        folder = MOD / "screenshots"
        before = set(folder.glob("*.tga"))
        self.step("screenshot")
        while True:
            for tga in set(folder.glob("*.tga")) - before:
                try:
                    with Image.open(tga) as image:
                        image.convert("RGB").save(target)
                except (OSError, SyntaxError):
                    continue  # still being written
                tga.unlink()
                return
            self.check()
            time.sleep(0.1)

    def quit(self):
        """Quits. A crash on the way out is only a note: everything asked for is already done."""
        try:
            self.step("quit")
        except ShotError:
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


def build_cubemaps(options, deadline, work):
    """Builds the map's cubemaps for LDR, then HDR. The engine writes them into the .bsp itself."""
    bsp = MOD / "maps" / f"{options.map}.bsp"
    backup = work / "before.bsp"
    shutil.copy2(bsp, backup)
    try:
        build_cubemap_passes(options, bsp, deadline, work)
    except BaseException:
        shutil.copy2(backup, bsp)  # it may have been killed while writing
        print(f"cubemaps: stopped, {bsp.relative_to(REPO)} is back as it was", file=sys.stderr)
        raise
    finally:
        # The engine leaves empty work folders behind; rmdir only removes empty ones.
        for root in (MOD / "materials", MOD / "materialsrc"):
            for folder in (root / "maps" / options.map, root / "maps", root):
                try:
                    folder.rmdir()
                except OSError:
                    break


def build_cubemap_passes(options, bsp, deadline, work):
    for hdr, label in ((0, "LDR"), (2, "HDR")):
        with Game(options.map, hdr, options.window, deadline, work) as game:
            is_hdr = game.wait_for_map()
            if hdr and not is_hdr:
                print("cubemaps: skipped HDR, the map has no HDR lighting (compile it with --final)")
                continue
            before = bsp.stat().st_mtime_ns
            game.step("mat_specular 1", "buildcubemaps")
            while bsp.stat().st_mtime_ns == before:
                game.sleep(0.5)
            game.sleep(2)
            game.quit()
        print(f"cubemaps: built {label} into {bsp.relative_to(REPO)}")


def print_tail(work):
    lines = [line for line in (work / "console.txt").read_text().splitlines() if DONE not in line and line.strip()]
    print(f"--- last {LOG_TAIL} lines of the console log ---", *lines[-LOG_TAIL:], sep="\n", file=sys.stderr)


def main():
    parser = argparse.ArgumentParser(prog="ingame_shot.sh", description=(
        "Real in-game screenshots of a compiled map. Starts the game; needs Steam running and a local build of the mod."))
    parser.add_argument("map", help="map name, for example kart_arena (game/mod_hl2mp/maps/<map>.bsp)")
    parser.add_argument("--camera", nargs="+", action="extend", default=[], metavar="[NAME=]X,Y,Z,PITCH,YAW",
                        help="eye position and angles; positive pitch looks down. Give as many as you like")
    parser.add_argument("--scene-cameras", action="store_true",
                        help="use the cameras in assets_src/maps/<map>.scene.json")
    parser.add_argument("-o", "--out", type=Path, default=None,
                        help="directory for <map>_<camera>.png (default ~/.cache/hl2kart-shots/<map>)")
    parser.add_argument("--hdr", type=int, choices=(0, 2), help="0: LDR, 2: full HDR (default: the game's setting)")
    parser.add_argument("--buildcubemaps", action="store_true",
                        help="first build the map's cubemaps, LDR and HDR; this changes the .bsp")
    parser.add_argument("--settle", type=float, default=3, metavar="SECONDS",
                        help="wait at each camera before the shot, for HDR exposure and effects (default 3)")
    parser.add_argument("--timeout", type=float, default=180, metavar="SECONDS",
                        help="kill the game when the whole run takes longer (default 180)")
    parser.add_argument("--window", action="store_true",
                        help="open a normal window instead of running hidden in gamescope")
    # argparse takes "-1536,..." for an option; a leading space makes it a value.
    options = parser.parse_args([" " + a if re.match(r"-[\d.]", a) else a for a in sys.argv[1:]])
    if not (options.camera or options.scene_cameras or options.buildcubemaps):
        parser.error("give --camera, --scene-cameras or --buildcubemaps")
    if not re.fullmatch(r"\w+", options.map):
        parser.error("the map is a plain name such as kart_arena, without folder or .bsp")

    cameras = [parse_camera(text, i) for i, text in enumerate(options.camera, 1)]
    if options.scene_cameras:
        cameras += scene_cameras(options.map)
    names = [camera.name for camera in cameras]
    if len(set(names)) != len(names):
        raise ShotError("two cameras have the same name")
    if not (MOD / "maps" / f"{options.map}.bsp").is_file():
        raise ShotError(f"game/mod_hl2mp/maps/{options.map}.bsp does not exist: compile the map first")
    for path in (LAUNCHER, MOD / "bin/linux64/client.so", MOD / "bin/linux64/server.so"):
        if not path.is_file():
            raise ShotError(f"{path.relative_to(REPO)} is missing: build the mod first (README.md)")
    if not options.window and not shutil.which("gamescope"):
        print("gamescope is not installed: using a normal window")
        options.window = True

    # One harness at a time, and never next to a game someone is playing.
    lock = open(Path(os.environ.get("XDG_RUNTIME_DIR", tempfile.gettempdir())) / "hl2kart-ingame-shot.lock", "w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        raise ShotError("another ingame_shot.sh is running") from None
    games = running_games()
    if games:
        raise ShotError("the game is already running (%s): close it first" % ", ".join("%s, pid %d" % (e, p) for p, e in games))

    out = options.out or Path(os.environ.get("XDG_CACHE_HOME", Path.home() / ".cache")) / "hl2kart-shots" / options.map
    out.mkdir(parents=True, exist_ok=True)
    graphs = MOD / "maps" / "graphs"
    had_graphs = graphs.exists()
    log_start = CONSOLE_LOG.stat().st_size if CONSOLE_LOG.exists() else 0
    deadline = time.monotonic() + options.timeout

    with tempfile.TemporaryDirectory(prefix="ingame_shot_") as folder:
        work = Path(folder)
        try:
            if options.buildcubemaps:
                build_cubemaps(options, deadline, work)
            if cameras:
                with Game(options.map, options.hdr, options.window, deadline, work) as game:
                    hdr = game.wait_for_map()
                    print("%s is up, %s, %s" % (options.map, "HDR" if hdr else "LDR",
                                               "in a window" if options.window else "headless gamescope"))
                    if options.hdr and not hdr:
                        print("warning: --hdr 2, but the map has no HDR lighting (compile it with --final)")
                    for camera in cameras:
                        target = out / f"{options.map}_{camera.name}.png"
                        game.shoot(camera, options.settle, target)
                        print(f"wrote {target}")
                    game.quit()
        except ShotError as error:
            if error.tail:
                log = CONSOLE_LOG.read_bytes()[log_start:] if CONSOLE_LOG.exists() else b""
                (work / "console.txt").write_text(log.decode("utf-8", "replace"))
                print_tail(work)
            raise
        finally:
            if not had_graphs and graphs.exists():
                shutil.rmtree(graphs)  # node graphs the server writes for every map it loads


if __name__ == "__main__":
    for signum in (signal.SIGTERM, signal.SIGHUP):
        signal.signal(signum, lambda *_: sys.exit(130))  # so the finally blocks close the game
    try:
        main()
    except ShotError as error:
        sys.exit(f"ingame_shot: {error}")
    except KeyboardInterrupt:
        sys.exit("ingame_shot: interrupted")
