"""Fixtures that run the gopher programs against a local server.

The programs come from the build in the source tree, unless GOPHER_BUILD
names another directory.
"""
import fcntl
import os
import re
import select
import socket
import socketserver
import struct
import subprocess
import sys
import tempfile
import termios
import threading
import time
from pathlib import Path

import pytest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.abspath(os.environ.get("GOPHER_BUILD", ROOT))

# Seconds to wait for output.  Emulated CPUs and sanitizers are slow.
TIMEOUT = 30

# Seconds to wait for a client to exit after the terminal closes.
CLOSE_TIMEOUT = 5

# Escape sequences, and the shift characters SO and SI that switch to and from
# the line drawing characters.  Client.expect() takes these out, which leaves
# the text in the order that curses wrote it.  It won't match text that curses
# wrote in pieces with cursor moves between them.  A test that cares what the
# screen looks like needs a terminal emulator such as pyte instead.
ESCAPES = re.compile(
    rb"\x1b\[[0-9;?]*[A-Za-z]|\x1b[()][A-Z0-9]|\x1b.|[\x0e\x0f]")


# Make the terminal on stdin the controlling terminal and run the arguments
# after the first.  The first one is the size limit for files, or "".  Without
# SIGXFSZ, a write past the limit fails like one to a full disk.
EXEC_ON_TTY = """
import fcntl, os, resource, signal, sys, termios
fcntl.ioctl(0, termios.TIOCSCTTY, 0)
if sys.argv[1]:
    signal.signal(signal.SIGXFSZ, signal.SIG_IGN)
    resource.setrlimit(resource.RLIMIT_FSIZE, (int(sys.argv[1]),) * 2)
os.execv(sys.argv[2], sys.argv[2:])
"""


def built_with(text):
    """Return True if the client has the bytes text in it.

    This tells us which options it was built with.
    """
    with open(os.path.join(BUILD, "gopher", "gopher"), "rb") as prog:
        return text in prog.read()


def latin1_shown(raw, prefix, count):
    r"""Return True if raw has prefix and then count copies of \xe9.

    Some curses libraries convert the byte to UTF-8 in a UTF-8 locale, and
    ncurses shows it as "M-i" after setlocale() in the C locale.
    """
    return any(prefix + e * count in raw
               for e in (b"\xe9", b"\xc3\xa9", b"M-i"))


class Handler(socketserver.StreamRequestHandler):
    """Send whatever the server has for a selector."""

    def handle(self):
        line = self.rfile.readline().rstrip(b"\r\n")
        self.server.lines.append(line)
        selector = line.split(b"\t")[0]
        self.server.requests.append(selector)
        if line.endswith(b"\t1"):
            # The answers of a Gopher+ form come next
            answers = []
            while (line := self.rfile.readline().rstrip(b"\r\n")) != b".":
                answers.append(line)
            self.server.answers.append(answers[1:])
            self.wfile.write(b"+-2\r\ndone\r\n")
            return
        elif line == b"fields":
            self.wfile.write(self.server.items[line])
            assert self.rfile.readline() == b"quit\r\n"
            self.wfile.write(b"200:Bye!\r\n")
            return
        data = self.server.items.get(line)
        if data is None:
            data = self.server.items.get(selector, b".\r\n")
        self.wfile.write(data)
        self.wfile.flush()
        if selector in self.server.holds:
            # Wait until the client closes the connection
            self.connection.settimeout(TIMEOUT)
            try:
                self.connection.recv(1)
            except OSError:
                pass
        elif selector in self.server.resets:
            # Let the client read the data, then send a TCP reset
            time.sleep(0.5)
            # Close the socket here, since socketserver would send a FIN first
            self.connection.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER,
                                       struct.pack("ii", 1, 0))
            self.connection.close()


class GopherServer(socketserver.ThreadingTCPServer):
    """A server for the responses in items, a dict with selectors as keys.

    A key with a tab in it is a whole request line, and takes precedence
    over the one for just the selector.  "fields" gets the fields of a CSO
    server.

    What the clients sent goes in requests (selectors), lines (whole
    request lines), and answers (a list of lines for each Gopher+ form).

    After sending the data, the server leaves the connection open until the
    client closes it if the selector is in holds, and resets it if the
    selector is in resets.
    """

    daemon_threads = True

    def __init__(self):
        self.items = {}
        self.requests = []
        self.lines = []
        self.answers = []
        self.holds = set()
        self.resets = set()
        super().__init__(("127.0.0.1", 0), Handler)
        self.port = self.server_address[1]

    def menu(self, *lines):
        """Set the root menu.  Each line is (type and title, selector)."""
        self.items[b"/"] = b"".join(
            b"%s\t%s\t127.0.0.1\t%d\r\n" % (title, selector, self.port)
            for title, selector in lines) + b".\r\n"


class Client:
    """The curses client on a pty.

    The size comes from LINES and COLUMNS, or from the pty itself if size is
    a tuple of lines and columns.  The client can't write files of more than
    filesize bytes, unless it's None.
    """

    def __init__(self, args, cwd, env, columns=80, size=None, filesize=None):
        prog = os.path.join(BUILD, "gopher", "gopher")
        env = {"TERM": "vt100", **env}
        if size is None:
            env = {"LINES": "24", "COLUMNS": str(columns), **env}
        self.seen = b""
        # All output, with the escape sequences
        self.raw = b""
        self.fd, tty = os.openpty()
        if size is not None:
            fcntl.ioctl(tty, termios.TIOCSWINSZ,
                        struct.pack("HHHH", *size, 0, 0))
        self.proc = subprocess.Popen(
            [sys.executable, "-I", "-S", "-c", EXEC_ON_TTY,
             "" if filesize is None else str(filesize), prog, *args],
            stdin=tty, stdout=tty, stderr=tty, cwd=cwd, env=env,
            start_new_session=True)
        os.close(tty)

    def expect(self, wanted):
        """Wait for wanted, and throw away the output up to the end of it."""
        deadline = time.monotonic() + TIMEOUT
        while wanted not in self.seen:
            assert time.monotonic() < deadline, (
                f"no {wanted!r} in {self.seen[-2000:]!r}")
            if not select.select([self.fd], [], [], 0.1)[0]:
                continue
            try:
                data = os.read(self.fd, 4096)
            except OSError:
                data = b""
            if not data:
                status = self.proc.wait(TIMEOUT)
                raise AssertionError(
                    f"the client ended with {status} before "
                    f"{wanted!r}: {self.seen[-2000:]!r}")
            self.raw += data
            self.seen = ESCAPES.sub(b"", self.seen + data)
        self.seen = self.seen.split(wanted, 1)[1]

    def drain(self, seconds=0.05):
        """Read the output for the given number of seconds.

        On the BSDs, tcsetattr() in the client waits until we read the
        terminal output.
        """
        deadline = time.monotonic() + seconds
        while time.monotonic() < deadline:
            if select.select([self.fd], [], [], seconds)[0]:
                try:
                    data = os.read(self.fd, 4096)
                except OSError:
                    data = b""
                if not data:
                    break
                self.raw += data
                self.seen = ESCAPES.sub(b"", self.seen + data)

    def send(self, data):
        """Type data."""
        os.write(self.fd, data)

    def wait(self):
        """Wait for the client to exit, and return the exit status.

        We have to keep reading, since on the BSDs a process can't exit until
        someone reads its terminal output.
        """
        deadline = time.monotonic() + TIMEOUT
        while self.proc.poll() is None:
            assert time.monotonic() < deadline, "the client did not exit"
            if select.select([self.fd], [], [], 0.1)[0]:
                try:
                    os.read(self.fd, 4096)
                except OSError:
                    # The terminal is closed, so there's no output left
                    break
        return self.proc.wait(max(0, deadline - time.monotonic()))

    def close(self):
        """Stop the client.

        Closing the terminal sends it SIGHUP, so it removes its temporary
        files and exits.  If it hasn't done that within CLOSE_TIMEOUT seconds,
        kill it.

        We close the terminal first because on the BSDs, a process that exits
        with unread terminal output waits seconds for it to drain.
        """
        os.close(self.fd)
        try:
            self.proc.wait(CLOSE_TIMEOUT)
        except subprocess.TimeoutExpired:
            self.proc.kill()
            self.proc.wait()


@pytest.fixture(scope="session", autouse=True)
def programs():
    """Make sure that the programs are there."""
    for prog in ("gopher/gopher", "gophfilt/gophfilt"):
        if not os.access(os.path.join(BUILD, prog), os.X_OK):
            pytest.exit(f"{prog} is not built in {BUILD}", returncode=1)


@pytest.fixture
def server():
    """Run a gopher server on a loopback port."""
    with GopherServer() as srv:
        # shutdown() waits for the poll interval of serve_forever()
        threading.Thread(target=srv.serve_forever, args=(0.002,),
                         daemon=True).start()
        yield srv
        srv.shutdown()


@pytest.fixture
def start_client(server, tmp_path):
    """Return a function that starts a client at the root menu.

    The client runs in tmp_path / "cwd".  You can give it arguments to go
    before the host name, a terminal width (columns), environment variables
    (None unsets one), the bytes for ~/.gopherrc, a size limit for files
    (filesize), and the text to wait for if it isn't "Page: 1/1" (page).
    """
    clients = []
    cwd = tmp_path / "cwd"
    cwd.mkdir()

    def start(*args, columns=80, gopherrc=None, filesize=None,
              page=b"Page: 1/1", **env):
        home = tmp_path / "home"
        home.mkdir(exist_ok=True)
        if gopherrc is not None:
            (home / ".gopherrc").write_bytes(gopherrc)
        env = {**{k: v for k, v in os.environ.items()
                  if k not in ("TERM", "LINES", "COLUMNS")},
               # Without SHELL, the client refuses to set options
               "HOME": str(home), "SHELL": "/bin/sh", **env}
        env = {k: v for k, v in env.items() if v is not None}
        client = Client([*args, "-p", "/", "127.0.0.1", str(server.port)],
                        str(cwd), env, columns, filesize=filesize)
        clients.append(client)
        if gopherrc is None:
            client.expect(b"Press RETURN to continue")
            client.send(b"\r")
        client.expect(page)
        return client

    yield start
    for client in clients:
        client.close()


@pytest.fixture
def cwd(tmp_path):
    """Return the working directory of the client."""
    return tmp_path / "cwd"


@pytest.fixture
def make_home():
    """Return a function that makes a HOME with a path of a given length."""
    with tempfile.TemporaryDirectory(dir="/tmp") as top:
        def home(length):
            size = length - len(top) - 1
            # A file name can't be longer than 255 bytes
            return Path(top, "".join(
                "/" if i % 200 == 199 and i != size - 1 else "h"
                for i in range(size)))

        yield home
