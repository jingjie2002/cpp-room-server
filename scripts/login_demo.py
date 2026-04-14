import socket
import sys


def request(client: socket.socket, payload: str) -> None:
    client.sendall((payload + "\n").encode("utf-8"))
    print(f"> {payload}")
    response = client.recv(1024).decode("utf-8").strip()
    print(f"< {response}")


def main() -> int:
    host = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1"
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 9000

    with socket.create_connection((host, port)) as client:
        request(client, "PING")
        request(client, "WHOAMI")
        request(client, "LOGIN|player_001|Alice")
        request(client, "WHOAMI")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
