"""Errors the SDK raises. Each one says what to do about it."""


class KartError(Exception):
    """Base of every SDK error."""


class BuildMissing(KartError):
    """The mod isn't built (no server.so or client.so)."""


class ServerNotInstalled(KartError):
    """No Source SDK Base 2013 Dedicated Server install was found."""


class SteamNotRunning(KartError):
    """The game client needs a running Steam."""


class PortInUse(KartError):
    """The requested port is taken."""


class ServerCrashed(KartError):
    """The server (or client) process ended by itself. `tail` has the end of its log."""

    def __init__(self, message, tail=""):
        super().__init__(message + ("\n--- end of the log ---\n" + tail if tail else ""))
        self.tail = tail


class KartTimeout(KartError):
    """A wait ran out of time."""


class CommandError(KartError):
    """A kart_agent_* command answered with an error, or didn't answer."""
