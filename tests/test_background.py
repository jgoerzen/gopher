"""Tests for display commands that run in the background.

That's what happens with a display command that ends with "&", and with the
player for a sound item.  They have to stay off the terminal.
"""
import os
import subprocess
import time

import pytest

# Copy the arguments and input (stdin or $1), and record whether fds 0-2 or
# /dev/tty are terminals
PROGRAM = """#!/bin/sh
printf '%s\\n' "$@" > "$OUT.args"
for fd in 0 1 2; do test -t $fd && echo $fd; done > "$OUT.tty"
if test "$1" = stdin; then cat; else cat "$1"; fi > "$OUT.data"
(: < /dev/tty) 2>/dev/null && echo tty >> "$OUT.tty"
echo noise
mv "$OUT.args" "$OUT.done"
"""


@pytest.fixture
def viewer(tmp_path):
    """Install the program "viewer", and return the environment for it."""
    bindir = tmp_path / "bin"
    bindir.mkdir()
    (bindir / "viewer").write_text(PROGRAM)
    (bindir / "viewer").chmod(0o755)
    return {"PATH": f"{bindir}:{os.environ['PATH']}",
            "OUT": str(tmp_path / "out")}


def wait_for(client, condition, what):
    """Wait until condition() is true, reading the terminal meanwhile."""
    deadline = time.monotonic() + 10
    while not condition():
        assert time.monotonic() < deadline, what
        client.drain()


def finish(client, env):
    """Wait for the viewer to end, and return its arguments and input."""
    wait_for(client, lambda: os.path.exists(env["OUT"] + ".done"),
             "the command did not end")
    with open(env["OUT"] + ".done", encoding="ascii") as args:
        arguments = args.read().split("\n")[:-1]
    with open(env["OUT"] + ".data", "rb") as data:
        return arguments, data.read()


def children(client):
    """Return the states of the child processes of the client."""
    table = subprocess.run(["ps", "-A", "-o", "ppid=", "-o", "stat="],
                           stdout=subprocess.PIPE, check=True)
    rows = [row.split() for row in table.stdout.decode().splitlines()]
    return [row[1] for row in rows if row[0] == str(client.proc.pid)]


def quit_client(client):
    """Check that the client reads the terminal and quits."""
    client.send(b"Q")
    assert client.wait() == 0


@pytest.mark.parametrize("command", [b"viewer %s&", b"viewer %s &"])
def test_file(server, start_client, viewer, command):
    """The command gets the name of a file with the item in it."""
    server.menu((b"0text", b"/f"))
    server.items[b"/f"] = b"line\r\n.\r\n"
    client = start_client(gopherrc=b"map: text/plain," + command + b",\n",
                          **viewer)
    client.send(b"\r")
    args, data = finish(client, viewer)
    assert data == b"line\n"
    assert len(args) == 1
    # The client removes the file when the command ends
    wait_for(client, lambda: not os.path.exists(args[0]),
             "the temporary file remains")
    client.drain(0.3)
    assert b"Press <RETURN>" not in client.seen
    assert b"noise" not in client.seen
    assert os.path.getsize(viewer["OUT"] + ".tty") == 0
    quit_client(client)


def test_pipe(server, start_client, viewer):
    """The command reads the item from standard input."""
    server.menu((b"0text", b"/f"))
    server.items[b"/f"] = b"line\r\n.\r\n"
    client = start_client(gopherrc=b"map: text/plain,|viewer stdin &,\n",
                          **viewer)
    client.send(b"\r")
    assert finish(client, viewer) == (["stdin"], b"line\n")
    client.drain(0.3)
    assert b"noise" not in client.seen
    assert os.path.getsize(viewer["OUT"] + ".tty") == 0
    quit_client(client)


@pytest.mark.parametrize("command", [
    b"|viewer stdin", b"|viewer stdin &", b"|viewer stdin&"])
def test_sound(server, start_client, viewer, command):
    """The player reads a sound item from standard input."""
    server.menu((b"ssound", b"/s"))
    server.items[b"/s"] = bytes(range(256)) * 100
    client = start_client(gopherrc=b"map: audio/basic," + command + b",\n",
                          **viewer)
    client.send(b"\r")
    assert finish(client, viewer) == (["stdin"], server.items[b"/s"])
    client.drain(0.3)
    assert b"noise" not in client.seen
    assert os.path.getsize(viewer["OUT"] + ".tty") == 0
    quit_client(client)


@pytest.mark.parametrize("command", [b"", b"- none -", b"|", b"&", b"| &"])
def test_no_player(server, start_client, command):
    """The client says so if it has no command for a sound."""
    server.menu((b"ssound", b"/s"))
    server.items[b"/s"] = b"sound"
    client = start_client(gopherrc=b"map: audio/basic," + command + b",\n")
    client.send(b"\r")
    client.expect(b"this machine doesn't support sounds")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    assert b"/s" not in server.requests
    quit_client(client)


@pytest.mark.parametrize("kind, command", [
    (b"0", b"map: text/plain,viewer %s &,\n"),
    (b"0", b"map: text/plain,|viewer stdin &,\n"),
    (b"0", b"map: text/plain,|exit 1 &,\n"),
    (b"s", b"map: audio/basic,|viewer stdin,\n"),
    (b"s", b"map: audio/basic,|no-such-player-for-gopher,\n"),
])
def test_no_children(server, start_client, viewer, kind, command):
    """A background command doesn't leave a child process behind."""
    server.menu((kind + b"item", b"/f"))
    server.items[b"/f"] = b"line\r\n.\r\n"
    client = start_client(gopherrc=command, **viewer)
    for count in range(1, 4):
        client.send(b"\r")
        wait_for(client, lambda: server.requests.count(b"/f") == count,
                 "the client did not send the request")
    wait_for(client, lambda: children(client) == [],
             "the client has child processes")
    quit_client(client)


def test_descriptors(server, start_client, viewer):
    """The client doesn't keep a descriptor for a background command."""
    server.menu((b"0text", b"/f"))
    server.items[b"/f"] = b"line\r\n.\r\n"
    client = start_client(gopherrc=b"map: text/plain,|viewer stdin &,\n",
                          **viewer)
    path = f"/proc/{client.proc.pid}/fd"
    if not os.path.isdir(path):
        pytest.skip("this system has no list of descriptors in /proc")
    before = len(os.listdir(path))
    for count in range(1, 4):
        client.send(b"\r")
        wait_for(client, lambda: server.requests.count(b"/f") == count,
                 "the client did not send the request")
    wait_for(client, lambda: len(os.listdir(path)) == before,
             "the client keeps descriptors")


@pytest.mark.parametrize("command", [b"viewer %s &", b"|viewer stdin &"])
def test_connection_error(server, start_client, viewer, command):
    """The client shows a connection error and doesn't run the command."""
    server.items[b"/"] = b"0text\t/f\t127.0.0.1\t1\r\n.\r\n"
    client = start_client(gopherrc=b"map: text/plain," + command + b",\n",
                          **viewer)
    client.send(b"\r")
    client.expect(b"Connection failed: ")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    client.drain(0.3)
    assert not os.path.exists(viewer["OUT"] + ".done")
    quit_client(client)


def test_leave_menu(server, start_client, viewer, tmp_path):
    """The file is still there after the user leaves the menu."""
    server.menu((b"1menu", b"/m"))
    server.items[b"/m"] = (
        b"0text\t/f\t127.0.0.1\t%d\r\n.\r\n" % server.port)
    server.items[b"/f"] = b"line\r\n.\r\n"
    go = tmp_path / "go"
    (tmp_path / "bin" / "slow").write_text(
        f"#!/bin/sh\nwhile test ! -f {go}; do sleep 0.1; done\n"
        "exec viewer \"$@\"\n")
    (tmp_path / "bin" / "slow").chmod(0o755)
    client = start_client(gopherrc=b"map: text/plain,slow %s &,\n",
                          **viewer)
    client.send(b"\r")
    client.expect(b"text")
    client.expect(b"Page: 1/1")
    client.send(b"\r")
    wait_for(client, lambda: b"/f" in server.requests,
             "the client did not send the request")
    client.send(b"u")
    client.expect(b"menu")
    quit_client(client)
    go.write_bytes(b"")
    assert finish(client, viewer)[1] == b"line\n"


def test_foreground_file(server, start_client, viewer):
    """The "&" isn't an argument when the client already has the file.

    This uses the = command, which writes the description to a file.
    """
    server.menu((b"0text", b"/f"))
    client = start_client(gopherrc=b"map: text/plain,viewer %s &,\n",
                          **viewer)
    client.send(b"=")
    args, data = finish(client, viewer)
    assert len(args) == 1
    assert b"Path=/f" in data


@pytest.mark.parametrize("command", [b"|viewer stdin", b"|viewer stdin &"])
def test_foreground_pipe(server, start_client, viewer, command):
    """A pipe command gets the contents of a file that the client has."""
    server.menu((b"0text", b"/f"))
    client = start_client(gopherrc=b"map: text/plain," + command + b",\n",
                          **viewer)
    client.send(b"=")
    args, data = finish(client, viewer)
    assert args == ["stdin"]
    assert b"Path=/f" in data


@pytest.mark.parametrize("kind, view", [
    (b"0", b"text/plain"), (b"g", b"image/gif")])
def test_pipe_quits(server, start_client, kind, view):
    """A command that quits before the end of the item isn't an error."""
    server.menu((kind + b"item", b"/f"))
    server.items[b"/f"] = b"line\r\n" * 100000
    client = start_client(
        gopherrc=b"map: %s,|head -c 4 >/dev/null,\n" % view)
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    client.send(b"Q")
    # An error message would take the Q
    assert client.wait() == 0
    assert b"Problems Writing" not in client.raw


@pytest.mark.parametrize("kind, view", [
    (b"0", b"text/plain"), (b"g", b"image/gif")])
@pytest.mark.parametrize("count", [1, 5000])
def test_disk_full(server, start_client, tmp_path, kind, view, count):
    """The client doesn't show an item that it can't write to /tmp."""
    server.menu((kind + b"item", b"/f"))
    server.items[b"/f"] = b"line\r\n" * count
    client = start_client(
        gopherrc=b"map: %s,touch %s; cat %%s,\n" % (
            view, str(tmp_path / "ran").encode()), filesize=3)
    client.send(b"\r")
    client.expect(b"Problems Writing")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    assert not (tmp_path / "ran").exists()
