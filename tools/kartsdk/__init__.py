"""kartsdk: play HL2 Kart headless from Python. See docs/agent-sdk.md.

    from kartsdk import KartServer
    with KartServer(map="kart_arena", bots=3, laps=1, timescale=4) as s:
        me = s.add_agent("agent")
        s.start_race()
        while not me.state.finished:
            me.drive(*s.autopilot(me))
            s.step(ticks=4)
"""
from .errors import (BuildMissing, CommandError, KartError, KartTimeout, PortInUse, ServerCrashed,
                     ServerNotInstalled, SteamNotRunning)
from .server import AgentKart, KartServer, find_srcds, server_installed
from .state import Checkpoint, GridSlot, Item, Kart, LinePoint, Race, Track

__all__ = [
    "KartServer", "KartClient", "AgentKart", "Race", "Kart", "Item", "Track", "LinePoint", "Checkpoint", "GridSlot",
    "KartError", "BuildMissing", "ServerNotInstalled", "SteamNotRunning", "PortInUse", "ServerCrashed",
    "KartTimeout", "CommandError", "find_srcds", "server_installed",
]


def __getattr__(name):
    # The client pulls in more (gamescope, the user's configs): only load it when it is used.
    if name == "KartClient":
        from .client import KartClient
        return KartClient
    raise AttributeError(name)
