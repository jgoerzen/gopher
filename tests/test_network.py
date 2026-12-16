"""Tests for connections that a server ends early or holds open.

Build with AddressSanitizer to catch reads outside the buffer of a connection
that might not show otherwise.
"""
import os
import socket
import subprocess

import pytest

from conftest import BUILD, TIMEOUT

LINES = b"".join(b"line %d\r\n" % n for n in range(50))


def gophfilt(server, *args):
    """Run gophfilt for the server, and return the exit status and output."""
    proc = subprocess.run(
        [os.path.join(BUILD, "gophfilt", "gophfilt"),
         "-h", "127.0.0.1", "-s", str(server.port), *args],
        stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=TIMEOUT)
    return proc.returncode, proc.stdout


@pytest.mark.parametrize("itemtype", ["0", "9"])
def test_gophfilt_reset(server, itemtype):
    """gophfilt writes the data that arrived before a reset."""
    server.items[b"/r"] = LINES
    server.resets.add(b"/r")
    status, out = gophfilt(server, "-t", itemtype, "-p", "/r")
    assert status == 0
    expected = LINES if itemtype == "9" else LINES.replace(b"\r\n", b"\n")
    assert out == expected


@pytest.mark.parametrize("itemtype", ["0", "9"])
def test_gophfilt_timeout(server, itemtype):
    """After -T seconds without data, gophfilt exits with status -7.

    It still writes the data that arrived first.
    """
    server.items[b"/h"] = LINES
    server.holds.add(b"/h")
    status, out = gophfilt(server, "-T", "1", "-t", itemtype, "-p", "/h")
    assert status == 256 - 7
    expected = LINES if itemtype == "9" else LINES.replace(b"\r\n", b"\n")
    assert out == expected


@pytest.mark.parametrize("item", [
    b"0text\t/t\t127.0.0.1\t%d\r\n",
    b"1menu\t/m\t127.0.0.1\t%d\r\n",
])
def test_client_reset(server, start_client, item):
    """The client shows the data that arrived before a reset."""
    server.items[b"/"] = item % server.port + b".\r\n"
    server.items[b"/t"] = LINES
    server.items[b"/m"] = b"".join(
        b"0item %d\t/x\t127.0.0.1\t%d\r\n" % (n, server.port)
        for n in range(50))
    server.resets.update([b"/t", b"/m"])
    client = start_client(gopherrc=b"")
    client.send(b"\r")
    client.expect(b"line 0" if b"/t" in item else b"item 0")
    client.send(b"q")


@pytest.mark.parametrize("data", [b"", b"x" * 5000], ids=["empty", "5000"])
def test_save_reset(server, start_client, cwd, data):
    """A saved binary item has only the bytes that the server sent."""
    server.menu((b"9binary", b"/b"))
    server.items[b"/b"] = data
    server.resets.add(b"/b")
    client = start_client()
    client.send(b"s")
    client.expect(b"Save in file:")
    client.expect(b"[Next field: TAB]")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    client.send(b"?")
    client.expect(b"Help")
    assert (cwd / "binary").read_bytes() == data


def test_pipe_connect_fails(server, start_client):
    """A display command that reads a pipe gets no data from a closed port.

    UBSAN_OPTIONS makes a build with UBSan stop at the first report.
    """
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        port = sock.getsockname()[1]
    server.items[b"/"] = b"0text\t/f\t127.0.0.1\t%d\r\n.\r\n" % port
    client = start_client(gopherrc=b"map: text/plain,|cat >/dev/null,\n",
                          UBSAN_OPTIONS="halt_on_error=1:abort_on_error=1")
    client.send(b"\r")
    client.expect(b"Connection refused")
    client.expect(b"[OK: Enter]")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    client.send(b"Q")
    assert client.wait() == 0


@pytest.mark.parametrize("offset", [65536, -65536])
def test_port_range(server, start_client, offset):
    """A port outside 0 to 65535 doesn't wrap to another port."""
    port = server.port + offset
    server.items[b"/"] = b"0text\t/f\t127.0.0.1\t%d\r\n.\r\n" % port
    server.items[b"/f"] = b"wrapped\r\n.\r\n"
    client = start_client(gopherrc=b"")
    client.send(b"\r")
    client.expect(b"Invalid argument")
    client.expect(b"[OK: Enter]")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    assert b"/f" not in server.requests
