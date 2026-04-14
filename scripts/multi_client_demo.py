import socket
import threading
import time


def client_worker(name: str, host: str, port: int) -> None:
    with socket.create_connection((host, port)) as client:
        for index in range(2):
            payload = f"{name}-message-{index}"
            client.sendall((payload + "\n").encode("utf-8"))
            response = client.recv(1024).decode("utf-8").rstrip()
            print(f"[{name}] {response}")
            time.sleep(0.3)


def main() -> int:
    host = "127.0.0.1"
    port = 9000

    threads = [
        threading.Thread(target=client_worker, args=("alice", host, port)),
        threading.Thread(target=client_worker, args=("bob", host, port)),
    ]
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join()

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
