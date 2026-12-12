import subprocess
import sys
import uuid

executable = sys.argv[1]
token = uuid.uuid4().hex

missing = subprocess.run([executable, "guest", token], capture_output=True, timeout=5)
assert missing.returncode == 1, missing
for _ in range(2):
    with subprocess.Popen([executable, "host", token], stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, text=True) as host:
        try:
            assert host.stdout.readline().strip() == "ready"
            duplicate = subprocess.run([executable, "host", token], capture_output=True, timeout=5)
            assert duplicate.returncode == 1, duplicate
            guest = subprocess.run([executable, "guest", token], capture_output=True, timeout=8)
            assert guest.returncode == 0, guest
            _, error = host.communicate(timeout=6)
            assert host.returncode == 0, error
        finally:
            if host.poll() is None:
                host.kill()
print("IPC cross-process duplex FIFO, capacity, wrap, exclusive ownership and reopening passed")

