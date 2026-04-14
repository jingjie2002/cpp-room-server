import socket
import sys
import time


def recv_line(sock: socket.socket) -> str:
    return sock.recv(1024).decode("utf-8").strip()


def send_and_print(sock: socket.socket, payload: str, tag: str) -> None:
    sock.sendall((payload + "\n").encode("utf-8"))
    print(f"[{tag}] > {payload}")
    print(f"[{tag}] < {recv_line(sock)}")


def main() -> int:
    host = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1"
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 9000

    print("step 1: login and create room")
    first = socket.create_connection((host, port))
    send_and_print(first, "LOGIN|player_001|Alice", "first")
    send_and_print(first, "CREATE_ROOM|room_1001", "first")
    print("[first] keep idle for 6 seconds to trigger heartbeat timeout")
    time.sleep(6)
    try:
        first.sendall(b"WHOAMI\n")
        print(f"[first] < {recv_line(first)}")
    except OSError:
        print("[first] connection already closed by server after heartbeat timeout")
    first.close()

    print("step 2: reconnect within reconnect window")
    second = socket.create_connection((host, port))
    send_and_print(second, "RECONNECT|player_001", "second")
    send_and_print(second, "WHOAMI", "second")
    second.close()

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
