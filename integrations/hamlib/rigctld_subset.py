"""Portable default-protocol command handler for a small rigctld subset."""

from dataclasses import dataclass
from typing import Protocol


class RadioReadBackend(Protocol):
    def get_frequency_hz(self) -> int: ...

    def get_mode(self) -> str: ...

    def get_vfo(self) -> str: ...


@dataclass(frozen=True)
class RigctldCapabilities:
    model: str
    modes: tuple[str, ...]
    vfos: tuple[str, ...]


class RigctldSubset:
    """Handle read-only Hamlib default-protocol commands without a TCP socket."""

    def __init__(self, backend: RadioReadBackend, capabilities: RigctldCapabilities):
        self._backend = backend
        self._capabilities = capabilities

    def handle_line(self, line: str) -> str:
        command = line.strip()
        if command in ("f", "\\get_freq"):
            return f"{self._backend.get_frequency_hz()}\n{self._backend.get_vfo()}\n"
        if command in ("m", "\\get_mode"):
            return f"{self._backend.get_mode()}\n0\n"
        if command in ("v", "\\get_vfo"):
            return f"{self._backend.get_vfo()}\n"
        if command == "M ?":
            return f"{' '.join(self._capabilities.modes)}\n"
        return "RPRT -1\n"
