import hashlib
import os
import signal
import socket
import subprocess
import sys
import tempfile
import time

from concurrent.futures import ThreadPoolExecutor
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]

SERVER = ROOT / "build/unixshare/server"
CLIENT = ROOT / "build/unixshare/client"

HOST = "127.0.0.1"
PORT = 19090


def check(condition, message):
    if not condition:
        raise AssertionError(message)

    print(f"[PASS] {message}", flush=True)


def sha256(path):
    return hashlib.sha256(
        path.read_bytes()
    ).hexdigest()


def run_client(workdir, *args, expected=0):
    result = subprocess.run(
        [str(CLIENT), *args],
        cwd=workdir,
        capture_output=True,
        text=True,
        timeout=20
    )

    output = result.stdout + result.stderr

    if result.returncode != expected:
        raise AssertionError(
            f"Unexpected client exit code: "
            f"{result.returncode}\n{output}"
        )

    return output


def raw_request(command):
    with socket.create_connection(
        (HOST, PORT),
        timeout=5
    ) as sock:

        sock.sendall(command.encode() + b"\n")

        with sock.makefile("rb") as reader:
            return reader.readline()


def wait_for_server(process):
    deadline = time.monotonic() + 5

    while time.monotonic() < deadline:

        if process.poll() is not None:
            raise RuntimeError(
                "Server exited unexpectedly"
            )

        try:
            if raw_request("PING") == b"PONG\n":
                return
        except OSError:
            pass

        time.sleep(0.1)

    raise RuntimeError(
        "Server startup timed out"
    )


def test_concurrent_download(expected_hash):

    with socket.create_connection(
        (HOST, PORT),
        timeout=10
    ) as sock:

        sock.sendall(b"GET binary.bin\n")

        with sock.makefile("rb") as reader:

            header = reader.readline()

            if not header.startswith(b"OK "):
                raise AssertionError(header)

            size = int(header[3:].strip())

            data = reader.read(size)

            actual_hash = hashlib.sha256(
                data
            ).hexdigest()

            return (
                len(data) == size and
                actual_hash == expected_hash
            )


def main():

    if not SERVER.is_file() or not CLIENT.is_file():
        print("Please run make first.")
        return 1

    # 检查端口是否已被占用
    with socket.socket(
        socket.AF_INET,
        socket.SOCK_STREAM
    ) as probe:

        probe.setsockopt(
            socket.SOL_SOCKET,
            socket.SO_REUSEADDR,
            1
        )

        try:
            probe.bind((HOST, PORT))
        except OSError:
            print(
                "Port 19090 is occupied. "
                "Please stop the existing server."
            )
            return 1

    # 创建独立的临时测试环境
    with tempfile.TemporaryDirectory(
        prefix="unixshare-test-"
    ) as directory:

        workdir = Path(directory)

        shared = workdir / "shared_files"
        downloads = workdir / "downloads"

        shared.mkdir()
        downloads.mkdir()

        # 创建测试数据
        (shared / "hello.txt").write_text(
            "Hello, UnixShare!\n",
            encoding="utf-8"
        )

        (shared / "binary.bin").write_bytes(
            os.urandom(2 * 1024 * 1024)
        )

        (shared / "empty.txt").touch()

        # 用于路径安全测试
        outside = workdir / "outside.txt"

        outside.write_text(
            "Private test file",
            encoding="utf-8"
        )

        (shared / "link.txt").symlink_to(outside)

        log_path = workdir / "server.log"

        with log_path.open("w") as log:

            process = subprocess.Popen(
                [str(SERVER)],
                cwd=workdir,
                stdout=log,
                stderr=subprocess.STDOUT
            )

            failed = True

            try:
                wait_for_server(process)

                check(
                    True,
                    "Server startup"
                )

                # 连接测试
                output = run_client(
                    workdir,
                    "ping"
                )

                check(
                    "PONG" in output,
                    "TCP connection"
                )

                # 文件列表测试
                output = run_client(
                    workdir,
                    "list"
                )

                check(
                    "hello.txt" in output and
                    "binary.bin" in output and
                    "empty.txt" in output,
                    "File listing"
                )

                check(
                    "link.txt" not in output,
                    "Symbolic link excluded from list"
                )

                # 下载和完整性测试
                for filename in [
                    "hello.txt",
                    "binary.bin",
                    "empty.txt"
                ]:

                    run_client(
                        workdir,
                        "get",
                        filename
                    )

                    check(
                        sha256(shared / filename) ==
                        sha256(downloads / filename),
                        f"File integrity: {filename}"
                    )

                # 重复下载测试
                run_client(
                    workdir,
                    "get",
                    "hello.txt",
                    expected=1
                )

                check(
                    sha256(shared / "hello.txt") ==
                    sha256(downloads / "hello.txt"),
                    "Existing file not overwritten"
                )

                # 文件不存在测试
                run_client(
                    workdir,
                    "get",
                    "missing.txt",
                    expected=1
                )

                check(
                    not (downloads / "missing.txt").exists(),
                    "Missing file handled correctly"
                )

                # 路径安全测试
                check(
                    raw_request(
                        "GET ../outside.txt"
                    ).startswith(b"ERR"),
                    "Path traversal rejected"
                )

                check(
                    raw_request(
                        "GET link.txt"
                    ).startswith(b"ERR"),
                    "Symbolic link download rejected"
                )

                # 未知命令测试
                check(
                    raw_request(
                        "UNKNOWN"
                    ).startswith(b"ERR"),
                    "Unknown command rejected"
                )

                # 超长命令测试
                check(
                    raw_request(
                        "X" * 1025
                    ).startswith(b"ERR"),
                    "Oversized command rejected"
                )

                # 多客户端同时下载同一文件
                expected_hash = sha256(
                    shared / "binary.bin"
                )

                with ThreadPoolExecutor(
                    max_workers=8
                ) as executor:

                    results = list(
                        executor.map(
                            test_concurrent_download,
                            [expected_hash] * 8
                        )
                    )

                check(
                    all(results),
                    "8 concurrent file downloads"
                )

                # 执行已有的并发测试
                subprocess.run(
                    [
                        sys.executable,
                        str(
                            ROOT /
                            "tests/concurrent_clients.py"
                        )
                    ],
                    cwd=workdir,
                    check=True,
                    timeout=30
                )

                check(
                    True,
                    "Thread pool test"
                )

                # 执行 epoll 和超时测试
                subprocess.run(
                    [
                        sys.executable,
                        str(
                            ROOT /
                            "tests/epoll_clients.py"
                        )
                    ],
                    cwd=workdir,
                    check=True,
                    timeout=40
                )

                check(
                    True,
                    "epoll and timeout test"
                )

                # 验证优雅退出
                process.send_signal(signal.SIGTERM)

                exit_code = process.wait(timeout=10)

                check(
                    exit_code == 0,
                    "Graceful shutdown"
                )

                failed = False

                print(
                    "\nAll integration tests PASSED.",
                    flush=True
                )

            finally:

                # 只负责清理本脚本创建的服务器
                if process.poll() is None:

                    process.terminate()

                    try:
                        process.wait(timeout=20)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait()

                if failed:
                    print("\n===== Server log =====")

                    print(
                        log_path.read_text(
                            encoding="utf-8",
                            errors="replace"
                        )[-8000:]
                    )

    return 0


if __name__ == "__main__":
    sys.exit(main())