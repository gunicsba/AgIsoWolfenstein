"""Plays the game from a terminal on Linux or macOS: python3 terminal_test.py <program>

There is no VT here. It checks that the program starts from any folder, gets the keys, and leaves the terminal as it was."""
import os
import pty
import socket
import subprocess
import sys
import termios
import threading
import time

program = os.path.abspath(sys.argv[1])
hub = socket.create_server(("127.0.0.1", 0))
connections = []
output = []
HUB_ANSWER = b"\x43\x02\x56\x04\x13\x0d"  # To the question the driver asks at the start


def accept():
    while True:
        connection = hub.accept()[0]
        connections.append(connection)
        threading.Thread(target=read, args=(connection,), daemon=True).start()


def read(connection):
    try:
        while True:
            request = connection.recv(4096)
            if not request:
                break
            if b"\x56" in request[:4]:
                connection.sendall(HUB_ANSWER)
    except OSError:
        pass


def drain():
    try:
        while True:
            text = os.read(master, 4096)
            if not text:
                break
            output.append(text)
    except OSError:
        pass


threading.Thread(target=accept, daemon=True).start()
master, slave = pty.openpty()
# macOS takes the terminal away when its first process ends, so a shell compares the settings
SHELL = """trap : INT
settings() { stty -g | sed s/lflag=20000/lflag=/; }  # Without PENDIN, which macOS sets by itself
before=$(settings)
"$0" "$@"
code=$?
after=$(settings)
[ "$before" = "$after" ] || { echo "before $before after $after"; exit 100; }
exit $code"""


def take_terminal():
    import fcntl
    os.setsid()
    fcntl.ioctl(0, termios.TIOCSCTTY, 0)


game = subprocess.Popen(["/bin/sh", "-c", SHELL, program, "--interface", "127.0.0.1:%d" % hub.getsockname()[1]],
                        stdin=slave, stdout=slave, stderr=slave, cwd="/", preexec_fn=take_terminal)
threading.Thread(target=drain, daemon=True).start()
time.sleep(5)
assert game.poll() is None, "the game stopped with %s: %s" % (game.returncode, output)
for keys in (b"w", b"\x1b[B", b"\x1bOD", b"\x1b[1;5C", b" "):
    os.write(master, keys)
    time.sleep(0.4)
for _ in range(10):  # Held, so it is one press
    os.write(master, b"w")
    time.sleep(0.04)
time.sleep(0.4)
os.write(master, b"\x03")
assert game.wait(10) == 0, "exit code %s, 100 is for changed terminal settings: %s" % (game.returncode, b"".join(output)[-400:])
assert connections, "the game didn't connect"

with open(os.path.join(os.path.dirname(program), "log.txt")) as log:
    text = log.read()
print(text)
keys = [line.split("Key ")[1].strip() for line in text.splitlines() if "Key " in line]
assert keys == ["W", "S", "A", "D", "F", "W"], keys
print("Keys and exit are fine")
