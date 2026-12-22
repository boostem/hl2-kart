"""A small MCP server over stdin/stdout for the agent SDK (docs/agent-sdk.md, "MCP server").

It lets an MCP client (Claude Code and others) play the game through six tools: start, cmd, state,
drive, screenshot and stop. One game server at a time; it is stopped when the client goes away.

    python3 -m kartsdk.mcp        (with tools/ on PYTHONPATH)

Register it with Claude Code from the repository root:

    claude mcp add kart -e PYTHONPATH=tools -- python3 -m kartsdk.mcp

The game is frozen between calls: `drive` sets an input, runs the game for that long and returns the
state, so a slow client loses no game time. Standard library only.
"""
import base64
import dataclasses
import json
import os
import sys
import tempfile

from .errors import KartError
from .server import KartServer

PROTOCOL = "2025-06-18"
KART_FIELDS = ("index", "name", "kind", "origin", "angles", "speed", "kart_speed", "on_ground", "lap", "checkpoint",
               "progress", "position", "racing", "finished", "finish_time", "best_lap", "wrong_way", "item", "roulette",
               "buffer", "drift", "drift_tier", "boost", "hit", "frozen", "line_distance", "line_offset")


def _tool(name, description, properties=None, required=()):
    return {"name": name, "description": description,
            "inputSchema": {"type": "object", "properties": properties or {}, "required": list(required)}}


TOOLS = [
    _tool("start", "Start a headless game server (stops the one running) and freeze it. Returns the race state. "
          "With agents, the first agent kart is the one `drive` drives by default.", {
              "map": {"type": "string", "description": "map name, default kart_arena"},
              "bots": {"type": "integer", "description": "kart bots, default 0"},
              "bot_difficulty": {"type": "integer", "description": "0 easy, 1 normal, 2 hard"},
              "agents": {"type": "integer", "description": "agent karts to add, default 1"},
              "laps": {"type": "integer", "description": "laps per race, default the map's"},
              "race": {"type": "boolean", "description": "start the race and wait for GO (default true)"},
              "convars": {"type": "object", "description": "console variables to set, e.g. {\"kart_max_speed\": 700}"},
          }),
    _tool("cmd", "Run a console command on the server and return what it printed.",
          {"command": {"type": "string"}}, ["command"]),
    _tool("state", "The race now: state, time and every kart (position, speed, lap, item, ...).", {
        "full": {"type": "boolean", "description": "also item boxes and loose items"},
        "track": {"type": "boolean", "description": "also the track: checkpoints, grid and racing line"},
    }),
    _tool("drive", "Set an agent kart's input, run the game for `seconds` and return the state after it. "
          "With autopilot, the SDK's racing-line driver steers instead of throttle and steer.", {
              "kart": {"type": "string", "description": "agent kart name or entity index, default the first"},
              "throttle": {"type": "number", "description": "-1 (brake, reverse) to 1"},
              "steer": {"type": "number", "description": "-1 (left) to 1 (right)"},
              "drift": {"type": "boolean"},
              "item": {"type": "boolean", "description": "use the held item (one press)"},
              "lookback": {"type": "boolean", "description": "look back: an item is then used backward"},
              "respawn": {"type": "boolean", "description": "back to the last checkpoint (one press)"},
              "autopilot": {"type": "boolean"},
              "seconds": {"type": "number", "description": "game seconds to run, default 0.5, at most 60"},
          }),
    _tool("screenshot", "A screenshot from the real game client, as a PNG. It starts its own listen-server game on "
          "`map` (not the server of `start`), runs `commands`, and needs Steam running. Takes about 20 seconds.", {
              "map": {"type": "string", "description": "map name, default kart_arena"},
              "bots": {"type": "integer"},
              "commands": {"type": "array", "items": {"type": "string"},
                           "description": "console commands before the shot (kart_agent_* work here too); "
                                          "\"wait:1.5\" waits that many seconds"},
          }),
    _tool("stop", "Stop the game server."),
]


class Session:
    def __init__(self):
        self.server = None

    def need(self):
        if self.server is None:
            raise KartError("no server is running: call start first")
        return self.server

    def stop(self):
        if self.server is not None:
            server, self.server = self.server, None
            server.stop()

    def describe(self, race, extra=None):
        data = {k: getattr(race, k) for k in ("tick", "time", "map", "state", "state_left", "laps", "checkpoints")}
        data["karts"] = [{k: getattr(kart, k) for k in KART_FIELDS} for kart in race.karts]
        if race.items:
            data["items"] = [dataclasses.asdict(item) for item in race.items]
        data.update(extra or {})
        return json.dumps(data, separators=(",", ":"))

    # -- tools ----------------------------------------------------------------------------------------

    def tool_start(self, args):
        self.stop()
        self.server = KartServer(map=args.get("map", "kart_arena"), bots=int(args.get("bots", 0)),
                                 bot_difficulty=int(args.get("bot_difficulty", 1)), agents=int(args.get("agents", 1)),
                                 laps=args.get("laps"), convars=args.get("convars") or {})
        try:
            self.server.start()
            self.server.pause()
            if args.get("race", True) and (self.server.agents or args.get("bots")):
                self.server.start_race()
        except BaseException:
            self.stop()
            raise
        return self.describe(self.server.state())

    def tool_cmd(self, args):
        return self.need().cmd(args["command"]) or "(no output)"

    def tool_state(self, args):
        server = self.need()
        extra = {"track": dataclasses.asdict(server.track)} if args.get("track") else None
        return self.describe(server.state(full=bool(args.get("full"))), extra)

    def tool_drive(self, args):
        server = self.need()
        who = args.get("kart")
        if who is None:
            if not server.agents:
                raise KartError("no agent kart: start with agents, or run the kart_agent_add command")
            kart = server.agents[0]
        else:
            kart = server.kart(int(who) if str(who).isdigit() else who)
        seconds = min(max(float(args.get("seconds", 0.5)), 0.0), 60.0)
        ticks = max(int(round(seconds / server.tick_interval)), 1)
        if args.get("autopilot"):
            while ticks > 0:
                n = min(4, ticks)
                kart.drive(*server.autopilot(kart), ticks=n * 4)
                server.step(ticks=n)
                ticks -= n
            kart.stop()
        else:
            kart.drive(float(args.get("throttle", 0.0)), float(args.get("steer", 0.0)), drift=bool(args.get("drift")),
                       item=bool(args.get("item")), lookback=bool(args.get("lookback")),
                       respawn=bool(args.get("respawn")), ticks=ticks)
            server.step(ticks=ticks)
        return self.describe(server.state())

    def tool_screenshot(self, args):
        from .client import KartClient
        with tempfile.TemporaryDirectory(prefix="kartsdk-shot-") as work:
            png = os.path.join(work, "shot.png")
            with KartClient(map=args.get("map", "kart_arena"), bots=int(args.get("bots", 0))) as game:
                game.wait_for_map()
                game.hide_panel()
                game.sleep(1.0)
                for command in args.get("commands") or []:
                    if command.startswith("wait:"):
                        game.sleep(float(command[5:]))
                    else:
                        game.cmd(command)
                game.sleep(0.5)
                game.screenshot(png)
                game.quit()
            with open(png, "rb") as f:
                return {"type": "image", "data": base64.b64encode(f.read()).decode(), "mimeType": "image/png"}

    def tool_stop(self, args):
        running = self.server is not None
        self.stop()
        return "stopped" if running else "no server was running"

    # -- protocol -------------------------------------------------------------------------------------

    def call(self, name, args):
        method = getattr(self, "tool_" + name, None)
        if method is None or name not in {t["name"] for t in TOOLS}:
            return {"content": [{"type": "text", "text": f"unknown tool {name!r}"}], "isError": True}
        try:
            result = method(args or {})
        except (KartError, KeyError, ValueError, TypeError, OSError) as error:
            what = f"missing argument {error}" if isinstance(error, KeyError) else str(error)
            return {"content": [{"type": "text", "text": f"{type(error).__name__}: {what}"}], "isError": True}
        return {"content": [result if isinstance(result, dict) else {"type": "text", "text": result}]}

    def handle(self, message):
        """The answer to one JSON-RPC message, or None for a notification."""
        method, ident = message.get("method"), message.get("id")
        if ident is None:
            return None
        if method == "initialize":
            wanted = (message.get("params") or {}).get("protocolVersion") or PROTOCOL
            result = {"protocolVersion": wanted, "capabilities": {"tools": {}},
                      "serverInfo": {"name": "kartsdk", "version": "1"}}
        elif method == "ping":
            result = {}
        elif method == "tools/list":
            result = {"tools": TOOLS}
        elif method == "tools/call":
            params = message.get("params") or {}
            result = self.call(params.get("name"), params.get("arguments"))
        else:
            return {"jsonrpc": "2.0", "id": ident, "error": {"code": -32601, "message": f"method not found: {method}"}}
        return {"jsonrpc": "2.0", "id": ident, "result": result}


def main():
    session = Session()
    # The protocol owns stdout: anything else printed there would break it.
    out = sys.stdout
    sys.stdout = sys.stderr
    try:
        for line in sys.stdin:
            line = line.strip()
            if not line:
                continue
            try:
                message = json.loads(line)
            except ValueError:
                answer = {"jsonrpc": "2.0", "id": None, "error": {"code": -32700, "message": "parse error"}}
            else:
                answer = session.handle(message) if isinstance(message, dict) else None
            if answer is not None:
                out.write(json.dumps(answer, separators=(",", ":")) + "\n")
                out.flush()
    except KeyboardInterrupt:
        pass
    finally:
        session.stop()


if __name__ == "__main__":
    main()
