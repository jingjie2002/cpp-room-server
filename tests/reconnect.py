"""Run with python tests/reconnect.py <server-executable> [test_name]."""
import json
import select
import socket
import subprocess
import sys
import time
import unittest


class Reconnect(unittest.TestCase):
    def setUp(self):
        with socket.socket() as reservation:
            reservation.bind(("127.0.0.1", 0))
            self.address = reservation.getsockname()
        self.server = subprocess.Popen([sys.argv[1], str(self.address[1])],
                                       stdout=subprocess.DEVNULL)
        self.addCleanup(self.stop_server)

    def stop_server(self):
        self.server.kill()
        self.server.wait(timeout=3)

    def connect(self):
        deadline = time.monotonic() + 4
        while True:
            self.assertIsNone(self.server.poll(), "test server exited")
            try:
                client = socket.create_connection(self.address, timeout=2)
                self.addCleanup(client.close)
                self.assertIsNone(self.server.poll())
                return client
            except (ConnectionRefusedError, TimeoutError):
                if time.monotonic() >= deadline:
                    raise
                time.sleep(0.03)

    def expect(self, client, expected):
        # Leave subsequent lines on the socket so select also catches duplicates.
        data = bytearray()
        while not data.endswith(b"\n"):
            byte = client.recv(1)
            self.assertTrue(byte, f"disconnected while waiting for {expected}")
            data.extend(byte)
            self.assertLess(len(data), 1024)
        self.assertEqual(data.decode().strip("\r\n"), expected)

    def request(self, client, command, expected):
        client.sendall((command + "\n").encode())
        self.expect(client, expected)

    def login(self, player, room=None):
        client = self.connect()
        self.request(client, f"LOGIN|{player}|P{player}", f"OK|LOGIN|{player}|P{player}")
        if room:
            self.request(client, room, "OK|" + room)
        return client

    def disconnect(self, client):
        client.shutdown(socket.SHUT_WR)
        self.assertEqual(client.recv(1), b"", "server has not closed the old session")
        client.close()

    def quiet(self, *clients):
        readable, _, _ = select.select(clients, [], [], 0.25)
        if readable:
            self.fail(f"unexpected traffic or EOF on client {clients.index(readable[0])}: "
                      f"{readable[0].recv(128)!r}")
        for client in clients:
            self.request(client, "PING", "PONG")

    def test_room_recovery(self):
        original = self.login("a", "CREATE_ROOM|red")
        one = self.login("b", "JOIN_ROOM|red")
        two = self.login("c", "JOIN_ROOM|red")
        other = self.login("d", "CREATE_ROOM|blue")
        self.disconnect(self.login("e", "JOIN_ROOM|red"))
        self.disconnect(original)
        back = self.connect()
        self.request(back, "LOGIN|a|other", "ERROR|USE_RECONNECT")
        self.request(back, "RECONNECT|a", "OK|RECONNECT|a|red")
        for peer in (one, two):
            self.expect(peer, "ROOM_BACK|red|a")
        self.quiet(back, one, two, other)
        self.request(back, "WHOAMI", "OK|WHOAMI|a|Pa|red")
        self.request(back, "CHAT|hello", "ROOM_MSG|red|a|Pa|hello")
        for peer in (one, two):
            self.expect(peer, "ROOM_MSG|red|a|Pa|hello")
        # A previously offline player must receive no queued notice or chat.
        late = self.connect()
        self.request(late, "RECONNECT|e", "OK|RECONNECT|e|red")
        for peer in (one, two, back):
            self.expect(peer, "ROOM_BACK|red|e")
        self.quiet(late, back, one, two, other)

    def test_no_room(self):
        peer = self.login("b", "CREATE_ROOM|red")
        self.disconnect(self.login("a"))
        back = self.connect()
        self.request(back, "RECONNECT|a", "OK|RECONNECT|a|NONE")
        self.request(back, "WHOAMI", "OK|WHOAMI|a|Pa|NONE")
        self.request(back, "CHAT|hello", "ERROR|NOT_IN_ROOM")
        self.quiet(back, peer)

    def test_rejected(self):
        peer = self.login("b", "CREATE_ROOM|red")
        self.disconnect(self.login("a", "JOIN_ROOM|red"))
        client = self.connect()
        self.request(client, "RECONNECT|a|extra", "ERROR|RECONNECT_USAGE")
        self.request(client, "RECONNECT|unknown", "ERROR|RECONNECT_EXPIRED")
        self.request(client, "WHOAMI", "ERROR|NOT_LOGGED_IN")
        self.quiet(client, peer)
        self.request(client, "RECONNECT|a", "OK|RECONNECT|a|red")
        self.expect(peer, "ROOM_BACK|red|a")
        self.request(client, "RECONNECT|a", "ERROR|RECONNECT_EXPIRED")
        self.quiet(client, peer)

    def test_expired(self):
        peer = self.login("b", "CREATE_ROOM|red")
        self.disconnect(self.login("a", "JOIN_ROOM|red"))
        deadline = time.monotonic() + 21
        while (remaining := deadline - time.monotonic()) > 0:
            time.sleep(min(2, remaining))
            self.request(peer, "HEARTBEAT", "OK|HEARTBEAT")
        client = self.connect()
        self.request(client, "RECONNECT|a", "ERROR|RECONNECT_EXPIRED")
        self.request(peer, "WHOAMI", "OK|WHOAMI|b|Pb|red")
        self.quiet(client, peer)


if __name__ == "__main__":
    cases = unittest.defaultTestLoader.loadTestsFromTestCase(Reconnect)
    if sys.argv[1:] == ["--list"]:
        print(json.dumps({case.id().split(".")[-1]: str(case) for case in cases}))
    elif len(sys.argv) in (2, 3):
        if len(sys.argv) == 3:
            cases = unittest.TestSuite([Reconnect(sys.argv[2])])
        result = unittest.TextTestRunner(verbosity=2).run(cases)
        sys.exit(0 if result.wasSuccessful() else 1)
    else:
        sys.exit(__doc__)
