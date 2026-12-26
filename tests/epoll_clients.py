import socket
import time
from contextlib import ExitStack

HOST = "127.0.0.1"
PORT = 19090

CLIENT_COUNT = 12


def connect(timeout=5):
    return socket.create_connection(
        (HOST, PORT),
        timeout=timeout
    )


def read_response(sock):
    with sock.makefile("rb") as reader:
        return reader.readline()


def test_many_clients():
    print("===== epoll Concurrent Test =====")

    with ExitStack() as stack:
        clients = []

        # 创建超过线程池大小的客户端连接
        for i in range(CLIENT_COUNT):
            sock = stack.enter_context(connect())

            # 发送不完整命令
            sock.sendall(b"PI")

            clients.append(sock)

            print(f"Client {i + 1}: registered")

        time.sleep(0.5)

        # 测试新的客户端是否仍可正常响应
        with connect() as extra:
            extra.sendall(b"PING\n")

            response = read_response(extra)

            assert response == b"PONG\n", response

            print("Extra client: PONG")

        # 完成所有未发送完整的命令
        for i, sock in enumerate(clients):
            sock.sendall(b"NG\n")

            response = read_response(sock)

            assert response == b"PONG\n", response

            print(f"Client {i + 1}: PONG")

    print("epoll concurrent test PASSED")


def test_timeout():
    print("\n===== Command Timeout Test =====")

    with connect(timeout=20) as sock:
        start = time.monotonic()

        sock.sendall(b"PI")

        response = read_response(sock)

        elapsed = time.monotonic() - start

        assert response == b"ERR command timeout\n", response

        print("Server response:", response.decode().strip())

        print(f"Elapsed time: {elapsed:.2f}s")

    print("Command timeout test PASSED")


def main():
    test_many_clients()

    test_timeout()

    print("\nAll epoll tests PASSED")


if __name__ == "__main__":
    main()