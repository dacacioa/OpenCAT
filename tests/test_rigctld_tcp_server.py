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


if __name__ == "__main__":
    unittest.main()
