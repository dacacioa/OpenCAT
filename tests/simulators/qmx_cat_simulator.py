"""Host-side simulator for the QMX read-only CAT query subset."""

from dataclasses import dataclass
from typing import Optional


@dataclass
class QmxCatSimulator:
    """Answer documented FA;, MD;, and IF; queries using a byte-stream API.

    The simulator intentionally does not implement CAT writes or transmission
    commands. Unknown, malformed, and write commands receive no response.
    """

    frequency_hz: int = 7_074_000
    mode: int = 6
    max_command_bytes: int = 32

    def __post_init__(self):
        if not 0 <= self.frequency_hz <= 99_999_999_999:
            raise ValueError("frequency_hz must fit the 11-digit CAT field")
        if self.mode not in (3, 6, 7, 9):
            raise ValueError("mode must be one of the documented QMX modes: 3, 6, 7, 9")
        if self.max_command_bytes < 2:
            raise ValueError("max_command_bytes must be at least 2")
        self._command = bytearray()
        self._discard_until_terminator = False

    def feed(self, data: bytes) -> bytes:
        """Consume an arbitrary byte chunk and return completed query replies."""
        if not isinstance(data, bytes):
            raise TypeError("data must be bytes")

        responses = bytearray()
        for value in data:
            if self._discard_until_terminator:
                if value == ord(";"):
                    self._discard_until_terminator = False
                continue

            if value == ord(";"):
                response = self._respond(bytes(self._command))
                if response is not None:
                    responses.extend(response)
                self._command.clear()
                continue

            self._command.append(value)
            if len(self._command) > self.max_command_bytes:
                self._command.clear()
                self._discard_until_terminator = True

        return bytes(responses)

    def _respond(self, command: bytes) -> Optional[bytes]:
        if command == b"FA":
            return f"FA{self.frequency_hz:011d};".encode("ascii")
        if command == b"MD":
            return f"MD{self.mode};".encode("ascii")
        if command == b"IF":
            # TS-480-compatible fields documented by QRP Labs: frequency,
            # five spaces, RIT offset, status flags, mode, and trailing space.
            fields = (
                f"{self.frequency_hz:011d}"
                "     +0000"
                "0"  # RIT disabled
                "0"  # XIT unavailable/disabled
                "0"  # memory bank
                "00"  # memory channel
                "0"  # receive status
                f"{self.mode}"
                "0"  # receive VFO A
                "0"  # scan disabled
                "0"  # split disabled
                "0"  # tone disabled
                "00"  # tone number
                " "
            )
            return f"IF{fields};".encode("ascii")
        return None
