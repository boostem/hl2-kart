"""Source RCON: one TCP connection, a request and its answer per command."""
import socket
import struct

from .errors import KartError

AUTH, AUTH_RESPONSE, EXEC, RESPONSE = 3, 2, 2, 0


class RconError(KartError):
    pass


class Rcon:
    def __init__(self, host, port, password, timeout=5.0):
        self._id = 10
        try:
            self._sock = socket.create_connection((host, port), timeout=timeout)
        except OSError as e:
            raise RconError(f"can't connect to rcon on {host}:{port}: {e}") from e
        self._sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        self._send(1, AUTH, password)
        # An empty RESPONSE comes first, then the AUTH_RESPONSE: id -1 when refused.
        while True:
            ident, kind, _ = self._read()
            if kind == AUTH_RESPONSE:
                break
        if ident == -1:
            self.close()
            raise RconError("the server refused the rcon password")

    def close(self):
        try:
            self._sock.close()
        except OSError:
            pass

    @staticmethod
    def _packet(ident, kind, body):
        data = struct.pack("<ii", ident, kind) + body.encode() + b"\0\0"
        return struct.pack("<i", len(data)) + data

    def _send(self, ident, kind, body):
        self._sock.sendall(self._packet(ident, kind, body))

    def _recv(self, size):
        data = b""
        while len(data) < size:
            chunk = self._sock.recv(size - len(data))
            if not chunk:
                raise RconError("the server closed the rcon connection")
            data += chunk
        return data

    def _read(self):
        (size,) = struct.unpack("<i", self._recv(4))
        if not 10 <= size <= 1 << 20:
            raise RconError(f"bad rcon packet size {size}")
        data = self._recv(size)
        ident, kind = struct.unpack("<ii", data[:8])
        return ident, kind, data[8:-2]

    def command(self, text, timeout=5.0):
        """Runs one console command and returns what it printed.

        Long output comes in several packets. An empty RESPONSE request sent right after the command
        is answered once the command's output is complete, which marks the end.
        """
        self._id += 2
        ident, marker = self._id, self._id + 1
        self._sock.settimeout(timeout)
        try:
            self._sock.sendall(self._packet(ident, EXEC, text) + self._packet(marker, RESPONSE, ""))
            out = b""
            while True:
                got, _, body = self._read()
                if got == ident:
                    out += body
                elif got == marker:
                    # The marker is answered twice: empty, then four bytes.
                    if body:
                        break
        except socket.timeout as e:
            raise RconError(f"no rcon answer to '{text}' in {timeout:g}s") from e
        except OSError as e:
            raise RconError(f"rcon connection lost during '{text}': {e}") from e
        return out.decode(errors="replace")
