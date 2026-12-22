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
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from kartsdk.client import (CONSOLE_LOG, DONE, GAME, LAUNCHER, MOD, REPO, ClientError as ShotError,  # noqa: E402
                            KartClient, running_games)
from kartsdk.errors import KartError  # noqa: E402

LOG_TAIL = 40


def Game(map_name, hdr, window, deadline, work):
    """The client as this tool uses it: on foot with a free camera, no bots."""
    return KartClient(map_name, hdr, window, deadline, work, kart=False, agent=False)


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
        except KartError as error:
            if getattr(error, "tail", False):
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
    except KartError as error:
        sys.exit(f"ingame_shot: {error}")
    except KeyboardInterrupt:
        sys.exit("ingame_shot: interrupted")
