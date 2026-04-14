import socket
import sys
import threading
import time


def send_and_recv(client: socket.socket, payload: str, name: str) -> None:
    client.sendall((payload + "\n").encode("utf-8"))
    response = client.recv(1024).decode("utf-8").strip()
    print(f"[{name}] > {payload}")
    print(f"[{name}] < {response}")


def recv_once(client: socket.socket, name: str) -> None:
    response = client.recv(1024).decode("utf-8").strip()
    print(f"[{name}] < {response}")


def main() -> int:
    host = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1"
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 9000

    alice = socket.create_connection((host, port))
    bob = socket.create_connection((host, port))

    try:
        send_and_recv(alice, "LOGIN|player_001|Alice", "alice")
        send_and_recv(bob, "LOGIN|player_002|Bob", "bob")
        send_and_recv(alice, "CREATE_ROOM|room_1001", "alice")
        send_and_recv(bob, "JOIN_ROOM|room_1001", "bob")

        alice.sendall(b"CHAT|hello room\n")
        print("[alice] > CHAT|hello room")

        threads = [
            threading.Thread(target=recv_once, args=(alice, "alice")),
            threading.Thread(target=recv_once, args=(bob, "bob")),
        ]
        for thread in threads:
            thread.start()
        for thread in threads:
            thread.join()

        time.sleep(0.2)
    finally:
        alice.close()
        bob.close()

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
