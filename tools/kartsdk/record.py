"""Telemetry: the race state of every tick (or every N ticks) as JSON lines, and a plot of it.

    with KartServer(map="kart_arena") as s:
        with s.record("/tmp/lap.jsonl"):
            drive_laps(s, laps=1)
    # tools/kart.py plot /tmp/lap.jsonl -o /tmp/lap.svg

The first line is a header with the track (racing line, checkpoints); every other line is one state:
the fields of `Race`, with `karts` a list of the fields of `Kart`.

With step() every tick asked for is recorded exactly. While the game runs freely the recorder polls
from a thread and writes the ticks it catches (a command takes about two server frames).
"""
import dataclasses
import json
import math
import shutil
import subprocess
import threading
import time
from pathlib import Path

from .errors import KartError


class Recorder:
    def __init__(self, server, path, every=1):
        self.server, self.path, self.every = server, Path(path), max(int(every), 1)
        self.samples = 0
        self._last_tick = None
        self._closed = False
        self._lock = threading.Lock()
        self._file = open(self.path, "w")
        try:
            track = dataclasses.asdict(server.track)
        except KartError:
            track = None
        self._file.write(json.dumps({"header": 1, "map": server.map, "every": self.every, "track": track},
                                    separators=(",", ":")) + "\n")
        self._thread = threading.Thread(target=self._poll, daemon=True)
        self._thread.start()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()
        return False

    def sample(self, race):
        """Called by the server for every state it reads."""
        with self._lock:
            if self._closed or (self._last_tick is not None and race.tick < self._last_tick + self.every):
                return
            self._last_tick = race.tick
            self.samples += 1
            self._file.write(json.dumps(dataclasses.asdict(race), separators=(",", ":")) + "\n")

    def _poll(self):
        while not self._closed:
            server = self.server
            if server.paused or server._stopped:
                time.sleep(0.02)
                continue
            try:
                server.state()
            except KartError:
                time.sleep(0.05)
            time.sleep(0.002)

    def close(self):
        with self._lock:
            if self._closed:
                return
            self._closed = True
            self._file.close()
        if self in self.server._recorders:
            self.server._recorders.remove(self)


def load(path):
    """(header, [state dict, ...]) of a recording."""
    header, states = {}, []
    with open(path) as f:
        for line in f:
            if not line.strip():
                continue
            data = json.loads(line)
            if data.get("header"):
                header = data
            else:
                states.append(data)
    return header, states


COLORS = ["#e6194b", "#3cb44b", "#4363d8", "#f58231", "#911eb4", "#008080", "#9a6324", "#800000", "#808000",
          "#000075", "#f032e6", "#469990"]


def _series(states, name):
    """[(time, kart dict)] of one kart."""
    out = []
    for state in states:
        for kart in state["karts"]:
            if kart["name"] == name:
                out.append((state["time"], kart))
    return out


def plot_svg(recordings, karts=None, overview=None, title=None):
    """An SVG with speed over time (top) and the driven line over the track (bottom).

    recordings   [(label, header, states)], from load(): several are drawn over each other to compare
    karts        names to draw; by default the agents, or everyone when there is none
    overview     (image path, x of its left edge, y of its top edge, units per pixel): a top-down picture
                 of the map to draw under the line (the engine's overview convention)
    """
    width, pad, speed_h, map_h = 1000, 50, 260, 640
    curves = []
    for label, header, states in recordings:
        names = karts
        if not names:
            seen = {k["name"]: k["kind"] for s in states for k in s["karts"]}
            names = [n for n, kind in seen.items() if kind == "agent"] or list(seen)
        for name in names:
            series = _series(states, name)
            if series:
                curves.append((f"{label}: {name}" if len(recordings) > 1 else name, series))
    if not curves:
        raise KartError("nothing to plot: the recordings have none of the karts asked for")

    t0 = min(series[0][0] for _, series in curves)
    t1 = max(series[-1][0] for _, series in curves)
    top = max(max(k["speed"] for _, k in series) for _, series in curves) or 1.0
    top = math.ceil(top / 100.0) * 100.0
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="{width}" '
           f'height="{speed_h + map_h + 3 * pad}" font-family="sans-serif" font-size="13">',
           '<rect width="100%" height="100%" fill="white"/>']
    if title:
        out.append(f'<text x="{pad}" y="24" font-size="17">{_esc(title)}</text>')

    # Speed over time, each curve from its own start.
    x0, y0, w, h = pad, pad, width - 2 * pad, speed_h
    span = max(max(series[-1][0] - series[0][0] for _, series in curves), 1e-6)
    out.append(f'<rect x="{x0}" y="{y0}" width="{w}" height="{h}" fill="none" stroke="#888"/>')
    for i in range(5):
        v = top * i / 4
        y = y0 + h - h * i / 4
        out.append(f'<line x1="{x0}" y1="{y:.1f}" x2="{x0 + w}" y2="{y:.1f}" stroke="#ddd"/>'
                   f'<text x="{x0 - 6}" y="{y + 4:.1f}" text-anchor="end">{v:.0f}</text>')
    for i in range(6):
        t = span * i / 5
        x = x0 + w * i / 5
        out.append(f'<text x="{x:.1f}" y="{y0 + h + 16}" text-anchor="middle">{t:.1f}s</text>')
    out.append(f'<text x="{x0}" y="{y0 - 6}">speed (units/s) over game time</text>')
    for n, (label, series) in enumerate(curves):
        color = COLORS[n % len(COLORS)]
        start = series[0][0]
        points = " ".join(f"{x0 + w * (t - start) / span:.1f},{y0 + h - h * min(k['speed'], top) / top:.1f}" for t, k in series)
        out.append(f'<polyline points="{points}" fill="none" stroke="{color}" stroke-width="1.5"/>')
        out.append(f'<rect x="{x0 + w - 200}" y="{y0 + 8 + 18 * n}" width="12" height="12" fill="{color}"/>'
                   f'<text x="{x0 + w - 182}" y="{y0 + 19 + 18 * n}">{_esc(label)}</text>')

    # The driven line from above. World x to the right, world y up.
    track = next((header.get("track") for _, header, _ in recordings if header.get("track")), None)
    xs = [k["origin"][0] for _, series in curves for _, k in series]
    ys = [k["origin"][1] for _, series in curves for _, k in series]
    if track and track.get("line"):
        xs += [p["pos"][0] for p in track["line"]]
        ys += [p["pos"][1] for p in track["line"]]
    minx, maxx, miny, maxy = min(xs), max(xs), min(ys), max(ys)
    margin = 0.04 * max(maxx - minx, maxy - miny, 1.0)
    minx, maxx, miny, maxy = minx - margin, maxx + margin, miny - margin, maxy + margin
    my0 = speed_h + 2 * pad
    scale = min((width - 2 * pad) / (maxx - minx), map_h / (maxy - miny))

    def px(x, y):
        return pad + (x - minx) * scale, my0 + (maxy - y) * scale

    out.append(f'<text x="{pad}" y="{my0 - 6}">driven line, from above ({_esc(recordings[0][1].get("map", ""))})</text>')
    if overview:
        import base64
        image, left, upper, units = overview
        data = base64.b64encode(Path(image).read_bytes()).decode()
        mime = "image/jpeg" if str(image).lower().endswith((".jpg", ".jpeg")) else "image/png"
        iw, ih = _image_size(image)
        ix, iy = px(left, upper)
        out.append(f'<image x="{ix:.1f}" y="{iy:.1f}" width="{iw * units * scale:.1f}" height="{ih * units * scale:.1f}" '
                   f'preserveAspectRatio="none" opacity="0.8" xlink:href="data:{mime};base64,{data}"/>')
    if track and track.get("line"):
        points = " ".join("%.1f,%.1f" % px(p["pos"][0], p["pos"][1]) for p in track["line"])
        out.append(f'<polygon points="{points}" fill="none" stroke="#bbb" stroke-width="{max(300 * scale, 2):.1f}" '
                   'stroke-linejoin="round" opacity="0.5"/>')
        out.append(f'<polygon points="{points}" fill="none" stroke="#666" stroke-width="1" stroke-dasharray="6 5"/>')
        for checkpoint in track.get("checkpoints", []):
            (ax, ay), (bx, by) = px(*checkpoint["mins"][:2]), px(*checkpoint["maxs"][:2])
            out.append(f'<rect x="{min(ax, bx):.1f}" y="{min(ay, by):.1f}" width="{abs(bx - ax):.1f}" height="{abs(by - ay):.1f}" '
                       f'fill="{"#000" if checkpoint["index"] == 0 else "#39f"}" opacity="0.35"/>')
            cx, cy = px(*checkpoint["origin"][:2])
            out.append(f'<text x="{cx + 8:.1f}" y="{cy:.1f}" fill="#036">{checkpoint["index"] or "finish"}</text>')
    for n, (label, series) in enumerate(curves):
        color = COLORS[n % len(COLORS)]
        points = " ".join("%.1f,%.1f" % px(k["origin"][0], k["origin"][1]) for _, k in series)
        out.append(f'<polyline points="{points}" fill="none" stroke="{color}" stroke-width="2" stroke-linejoin="round"/>')
        # Thicker where it drifts, a ring where it boosts from.
        for (_, a), (_, b) in zip(series, series[1:]):
            if b["drift"]:
                out.append('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="%s" stroke-width="5" opacity="0.45"/>'
                           % (*px(a["origin"][0], a["origin"][1]), *px(b["origin"][0], b["origin"][1]), color))
            if b["boost"] > 0 and not a["boost"] > 0:
                out.append('<circle cx="%.1f" cy="%.1f" r="6" fill="none" stroke="%s" stroke-width="2"/>'
                           % (*px(b["origin"][0], b["origin"][1]), color))
    out.append(f'<text x="{pad}" y="{my0 + map_h + pad - 10}" fill="#555">thick: drifting; ring: a boost starts; '
               'dashed: the bots\' racing line; boxes: checkpoints</text>')
    out.append("</svg>")
    return "\n".join(out)


def _esc(text):
    return str(text).replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def _image_size(path):
    data = Path(path).read_bytes()
    if data[:8] == b"\x89PNG\r\n\x1a\n":
        return int.from_bytes(data[16:20], "big"), int.from_bytes(data[20:24], "big")
    # JPEG: the first start-of-frame segment.
    i = 2
    while i < len(data) - 9:
        if data[i] != 0xFF:
            break
        marker, size = data[i + 1], int.from_bytes(data[i + 2:i + 4], "big")
        if 0xC0 <= marker <= 0xCF and marker not in (0xC4, 0xC8, 0xCC):
            return int.from_bytes(data[i + 7:i + 9], "big"), int.from_bytes(data[i + 5:i + 7], "big")
        i += 2 + size
    raise KartError(f"{path}: not a PNG or JPEG image")


def write_plot(svg, target):
    """Writes the SVG, or a PNG of it when `target` ends in .png (needs ImageMagick or rsvg-convert)."""
    target = Path(target)
    if target.suffix.lower() != ".png":
        target.write_text(svg)
        return
    source = target.with_suffix(".svg.tmp")
    source.write_text(svg)
    try:
        for tool in (["rsvg-convert", "-o", str(target), str(source)], ["magick", f"svg:{source}", str(target)]):
            if shutil.which(tool[0]):
                subprocess.run(tool, check=True, capture_output=True)
                return
        raise KartError("a PNG plot needs rsvg-convert or ImageMagick (magick); write an .svg instead")
    except subprocess.CalledProcessError as e:
        raise KartError(f"{tool[0]} failed: {e.stderr.decode(errors='replace')[:300]}") from e
    finally:
        source.unlink(missing_ok=True)
