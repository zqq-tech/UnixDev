import socket
import time
from contextlib import ExitStack

HOST = "127.0.0.1"
PORT = 19090


def connect():
    return socket.create_connection(
        (HOST, PORT),
        timeout=5
    )


def check_pong(sock):
    with sock.makefile("rb") as reader:
        response = reader.readline()

    assert response == b"PONG\n", response


def main():
    print("===== Concurrent Client Test =====")

    with ExitStack() as stack:
        clients = []

        # 三个客户端占用三个工作线程
        for i in range(3):
            sock = stack.enter_context(connect())

            # 仅发送一半命令
            sock.sendall(b"PI")

            clients.append(sock)

            print(f"Client {i + 1}: connected")

        time.sleep(0.5)

        # 第四个客户端发送完整命令
        with connect() as fourth:
            fourth.sendall(b"PING\n")

            check_pong(fourth)

            print("Client 4: received PONG")

        # 前三个客户端完成命令
        for i, sock in enumerate(clients):
            sock.sendall(b"NG\n")

            check_pong(sock)

            print(f"Client {i + 1}: received PONG")

    print("Concurrent client test PASSED")


if __name__ == "__main__":
    main()