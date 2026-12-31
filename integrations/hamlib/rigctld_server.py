"""Bounded, single-client TCP wrapper for the read-only rigctld subset."""

import socket
import threading
from typing import Optional

from .rigctld_subset import RigctldSubset


class RigctldTcpServer:
    def __init__(self, handler: RigctldSubset, host: str = "127.0.0.1", port: int = 4532,
                 client_timeout: float = 2.0, max_line_bytes: int = 128):
        if not 0 <= port <= 65535:
            raise ValueError("port must be a valid TCP port")
        if client_timeout <= 0 or max_line_bytes < 8:
            raise ValueError("timeout must be positive and line limit at least 8")
        self.handler = handler
        self.host = host
        self.port = port
        self.client_timeout = client_timeout
        self.max_line_bytes = max_line_bytes
        self._listener: Optional[socket.socket] = None
        self._thread: Optional[threading.Thread] = None
        self._stop = threading.Event()
        self._owner_lock = threading.Lock()
        self._active_client: Optional[socket.socket] = None

    def start(self) -> int:
        if self._listener is not None:
            raise RuntimeError("server is already started")
        listener = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        listener.bind((self.host, self.port))
        listener.listen(1)
        listener.settimeout(0.2)
        self.port = listener.getsockname()[1]
        self._listener = listener
        self._stop.clear()
        self._thread = threading.Thread(target=self._serve, name="opencat-rigctld", daemon=True)
        self._thread.start()
        return self.port

    def stop(self) -> None:
        self._stop.set()
        if self._listener is not None:
            self._listener.close()
            self._listener = None
        if self._active_client is not None:
            try:
                self._active_client.shutdown(socket.SHUT_RDWR)
            except OSError:
                pass
        if self._thread is not None:
            self._thread.join(timeout=1.0)
            self._thread = None

    def _serve(self) -> None:
        while not self._stop.is_set() and self._listener is not None:
            try:
                client, _ = self._listener.accept()
            except (socket.timeout, OSError):
                continue
            if not self._owner_lock.acquire(blocking=False):
                client.close()
                continue
            self._active_client = client
            try:
                self._serve_client(client)
            finally:
                self._active_client = None
                self._owner_lock.release()

    def _serve_client(self, client: socket.socket) -> None:
        client.settimeout(self.client_timeout)
        pending = bytearray()
        with client:
            while not self._stop.is_set():
                try:
                    chunk = client.recv(256)
                except (socket.timeout, OSError):
                    return
                if not chunk:
                    return
                pending.extend(chunk)
                if len(pending) > self.max_line_bytes and b"\n" not in pending:
                    client.sendall(b"RPRT -1\n")
                    return
                while b"\n" in pending:
                    line, _, remainder = pending.partition(b"\n")
                    pending[:] = remainder
                    if len(line) > self.max_line_bytes:
                        client.sendall(b"RPRT -1\n")
                        return
                    try:
                        command = line.decode("ascii", errors="strict")
                    except UnicodeDecodeError:
                        client.sendall(b"RPRT -1\n")
                        return
                    try:
                        response = self.handler.handle_line(command).encode("ascii")
                    except Exception:
                        # A radio/backend failure is a command failure, not a
                        # reason to terminate the TCP listener task.
                        response = b"RPRT -1\n"
                    client.sendall(response)
