import socket
import unittest

from integrations.hamlib.rigctld_server import RigctldTcpServer
from integrations.hamlib.rigctld_subset import RigctldCapabilities, RigctldSubset


class FakeBackend:
    def get_frequency_hz(self):
        return 7_074_000

    def get_mode(self):
        return "RTTY"

    def get_vfo(self):
        return "VFOA"


class FailingBackend(FakeBackend):
    def get_frequency_hz(self):
        raise OSError("radio disconnected")


class RigctldTcpServerTests(unittest.TestCase):
    def setUp(self):
        handler = RigctldSubset(FakeBackend(), RigctldCapabilities("fixture", ("RTTY",), ("VFOA",)))
        self.server = RigctldTcpServer(handler, port=0, client_timeout=1.0)
        self.port = self.server.start()

    def tearDown(self):
        self.server.stop()

    def test_fragmented_commands_and_multiple_requests(self):
        with socket.create_connection(("127.0.0.1", self.port), timeout=1.0) as client:
            client.settimeout(1.0)
            client.sendall(b"f\nM ")
            client.sendall(b"?\nm\n")
            expected = b"7074000\nVFOA\nRTTY\nRTTY\n0\n"
            received = bytearray()
            while len(received) < len(expected):
                received.extend(client.recv(128))
            self.assertEqual(received, expected)

    def test_unknown_commands_return_hamlib_error(self):
        with socket.create_connection(("127.0.0.1", self.port), timeout=1.0) as client:
            client.settimeout(1.0)
            client.sendall(b"T 1\n")
            self.assertEqual(client.recv(128), b"RPRT -1\n")

    def test_crlf_and_invalid_ascii_are_handled(self):
        with socket.create_connection(("127.0.0.1", self.port), timeout=1.0) as client:
            client.settimeout(1.0)
            client.sendall(b"f\r\nm\n")
            with client.makefile("rb") as stream:
                self.assertEqual([stream.readline() for _ in range(4)], [b"7074000\n", b"VFOA\n", b"RTTY\n", b"0\n"])

        with socket.create_connection(("127.0.0.1", self.port), timeout=1.0) as client:
            client.settimeout(1.0)
            client.sendall(b"f\xff\n")
            with client.makefile("rb") as stream:
                self.assertEqual(stream.readline(), b"RPRT -1\n")

    def test_overlong_command_is_rejected(self):
        handler = RigctldSubset(FakeBackend(), RigctldCapabilities("fixture", ("RTTY",), ("VFOA",)))
        server = RigctldTcpServer(handler, port=0, client_timeout=1.0, max_line_bytes=8)
        port = server.start()
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=1.0) as client:
                client.settimeout(1.0)
                client.sendall(b"123456789\n")
                with client.makefile("rb") as stream:
                    self.assertEqual(stream.readline(), b"RPRT -1\n")
        finally:
            server.stop()

    def test_backend_failure_returns_error_without_stopping_listener(self):
        handler = RigctldSubset(FailingBackend(), RigctldCapabilities("fixture", ("RTTY",), ("VFOA",)))
        server = RigctldTcpServer(handler, port=0, client_timeout=1.0)
        port = server.start()
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=1.0) as client:
                client.settimeout(1.0)
                client.sendall(b"f\n")
                with client.makefile("rb") as stream:
                    self.assertEqual(stream.readline(), b"RPRT -1\n")
            with socket.create_connection(("127.0.0.1", port), timeout=1.0) as client:
                client.settimeout(1.0)
                client.sendall(b"m\n")
                with client.makefile("rb") as stream:
                    self.assertEqual([stream.readline() for _ in range(2)], [b"RTTY\n", b"0\n"])
        finally:
            server.stop()


if __name__ == "__main__":
    unittest.main()
