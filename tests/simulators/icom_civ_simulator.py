"""Read-only Icom CI-V byte-stream simulator for host protocol tests."""

from dataclasses import dataclass


@dataclass
class IcomCivSimulator:
    radio_address: int = 0x94
    controller_address: int = 0xE0
    frequency_hz: int = 14_074_000
    mode_code: int = 0x04
    filter_code: int = 1
    max_frame_bytes: int = 32

    def __post_init__(self):
        if not 0 <= self.radio_address <= 0xFF or not 0 <= self.controller_address <= 0xFF:
            raise ValueError("CI-V addresses must be bytes")
        if not 0 <= self.frequency_hz <= 9_999_999_999:
            raise ValueError("frequency_hz must fit the five-byte packed BCD field")
        if not 0 <= self.mode_code <= 0xFF or not 1 <= self.filter_code <= 3:
            raise ValueError("CI-V mode and filter codes must fit their defined fields")
        self._buffer = bytearray()

    def feed(self, data: bytes) -> bytes:
        if not isinstance(data, bytes):
            raise TypeError("data must be bytes")
        self._buffer.extend(data)
        responses = bytearray()

        while True:
            start = self._buffer.find(b"\xfe\xfe")
            if start < 0:
                self._buffer[:] = self._buffer[-1:] if self._buffer.endswith(b"\xfe") else b""
                break
            if start:
                del self._buffer[:start]
            if len(self._buffer) > self.max_frame_bytes and 0xFD not in self._buffer:
                del self._buffer[0]
                continue
            end = self._buffer.find(b"\xfd", 2)
            if end < 0:
                if len(self._buffer) > self.max_frame_bytes:
                    del self._buffer[0]
                    continue
                break
            frame = bytes(self._buffer[2:end])
            del self._buffer[: end + 1]
            response = self._respond(frame)
            if response is not None:
                responses.extend(response)
        return bytes(responses)

    def _respond(self, frame: bytes):
        if len(frame) < 3:
            return None
        destination, source, command, *payload = frame
        if destination != self.radio_address or source != self.controller_address or payload:
            return None

        if command == 0x03:
            return self._response(command, self._encode_frequency(self.frequency_hz))
        if command == 0x04:
            return self._response(command, bytes((self.mode_code, self.filter_code)))
        return None

    def _response(self, command: int, payload: bytes) -> bytes:
        return bytes((0xFE, 0xFE, self.controller_address, self.radio_address, command)) + payload + b"\xfd"

    @staticmethod
    def _encode_frequency(frequency_hz: int) -> bytes:
        digits = f"{frequency_hz:010d}"
        return bytes(int(digits[index : index + 2], 16) for index in range(8, -1, -2))
