import socket
import sys


def main() -> int:
    host = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1"
    port = int(sys.argv[2]) if len(sys.argv) > 2 else 9000

    print(f"connect to {host}:{port}")
    with socket.create_connection((host, port)) as client:
        print("connected. type text and press enter. type 'quit' to exit.")
        while True:
            line = input("> ").strip()
            if line.lower() in {"quit", "exit"}:
                break

            client.sendall((line + "\n").encode("utf-8"))
            data = client.recv(1024)
            if not data:
                print("server closed connection")
                break
            print(data.decode("utf-8").rstrip())

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
