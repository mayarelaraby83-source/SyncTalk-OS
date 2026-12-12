"""Exercise the original 288-byte wire format against the threaded server."""
import socket
import subprocess
import sys
import time

FRAME = 288


def frame(sender, text):
    return sender.encode().ljust(32, b"\0") + text.encode().ljust(256, b"\0")


def read_frame(sock):
    data = bytearray()
    while len(data) < FRAME:
        part = sock.recv(FRAME - len(data))
        assert part, "connection closed mid-frame"
        data.extend(part)
    return bytes(data)


def connect(port):
    conn = socket.create_connection(("127.0.0.1", port), timeout=3)
    conn.settimeout(3)
    return conn


def roster(sock, *names):
    assert read_frame(sock) == frame("$roster", "")
    assert [read_frame(sock) for _ in names] == [frame("$member", n) for n in names]


with socket.socket() as probe:
    probe.bind(("127.0.0.1", 0))
    port = probe.getsockname()[1]

with subprocess.Popen([sys.argv[1], str(port)], stdin=subprocess.PIPE,
                      stdout=subprocess.PIPE, text=True) as server:
    try:
        assert "Listening" in server.stdout.readline()
        collision = subprocess.run([sys.argv[1], str(port)], input="", text=True,
                                   capture_output=True, timeout=4)
        assert collision.returncode == 1, collision
        with connect(port) as alice, connect(port) as bob, connect(port) as legacy:
            alice.sendall(frame("$hello", "Alice"))
            roster(alice, "Alice")
            bob.sendall(frame("$hello", "Bob"))
            roster(alice, "Alice", "Bob")
            roster(bob, "Alice", "Bob")
            legacy.sendall(frame("Legacy", "ready"))
            assert read_frame(alice) == frame("Legacy", "ready")
            assert read_frame(bob) == frame("Legacy", "ready")

            first = frame("Alice", "أهلا 🌍")
            for start, end in [(0, 1), (1, 31), (31, 138), (138, FRAME)]:
                alice.sendall(first[start:end])
                time.sleep(0.06)
            assert read_frame(bob) == first
            assert read_frame(legacy) == first

            stream = [frame("Bob", f"burst {i}") for i in range(40)]
            bob.sendall(b"".join(stream))
            assert [read_frame(alice) for _ in stream] == stream
            assert [read_frame(legacy) for _ in stream] == stream
            bob.close()
            roster(alice, "Alice")
            alice.sendall(frame("Alice", "still connected"))
            assert read_frame(legacy) == frame("Alice", "still connected")
    finally:
        server.communicate("\n", timeout=4)
    assert server.returncode == 0

with subprocess.Popen([sys.argv[1], str(port)], stdin=subprocess.PIPE,
                      stdout=subprocess.PIPE, text=True) as restarted:
    assert "Listening" in restarted.stdout.readline()
    restarted.communicate("\n", timeout=4)
    assert restarted.returncode == 0
print("TCP fragmentation, burst, UTF-8, legacy clients, roster, bind conflict and restart passed")

