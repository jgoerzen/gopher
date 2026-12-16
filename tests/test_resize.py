"""Tests for a terminal that changes its size while the client runs.

Build with AddressSanitizer to catch overflows that might not show otherwise.
"""
import fcntl
import os
import struct
import termios

import pytest

from conftest import Client


def set_size(client, lines, columns):
    """Set the size of the terminal, which sends the client SIGWINCH."""
    client.drain()
    client.seen = b""
    fcntl.ioctl(client.fd, termios.TIOCSWINSZ,
                struct.pack("HHHH", lines, columns, 0, 0))


@pytest.fixture
def start(server, tmp_path):
    """Return a function that starts a client.

    We don't set LINES and COLUMNS, since they'd take precedence over the
    size of the terminal.
    """
    clients = []

    def start_client(lines, columns, gopherrc=b"", **extra):
        home = tmp_path / "home"
        home.mkdir()
        (home / ".gopherrc").write_bytes(gopherrc)
        env = {**{k: v for k, v in os.environ.items()
                  if k not in ("TERM", "LINES", "COLUMNS")},
               "HOME": str(home), **extra}
        client = Client(["-p", "/", "127.0.0.1", str(server.port)],
                        str(tmp_path), env,
                        size=(lines, columns))
        clients.append(client)
        client.expect(b"Page: 1/")
        return client

    yield start_client
    for client in clients:
        client.close()


def quit_client(client):
    """Check that the client quits normally."""
    client.send(b"Q")
    assert client.wait() == 0


def serve_menu(server, count):
    """Serve a menu with count text items."""
    server.menu(*[(b"0item-%d-" % n + b"t" * 100, b"/f")
                  for n in range(1, count + 1)])


def test_menu(server, start):
    """The menu uses the new size and keeps the current item."""
    serve_menu(server, 30)
    client = start(24, 80)
    client.send(b"j" * 20)
    client.expect(b"Page: 2/2")
    set_size(client, 50, 100)
    client.expect(b"item-1-")
    client.expect(b"item-30-" + b"t" * 60)
    client.expect(b"Page: 1/1")
    set_size(client, 12, 40)
    client.expect(b"-->")
    client.drain(0.2)
    assert b"item-21-" in client.raw
    quit_client(client)


def test_pager(server, start):
    """The pager shows the same position at the new size."""
    serve_menu(server, 1)
    server.items[b"/f"] = b"".join(
        b"line-%d-" % n + b"x" * 150 + b"\r\n" for n in range(200)) + b".\r\n"
    client = start(14, 200)
    client.send(b"\r")
    client.expect(b"line-9-")
    client.send(b" ")
    # curses only writes the characters that differ from the first page
    client.drain(0.3)
    set_size(client, 24, 250)
    client.expect(b"line-10-" + b"x" * 150)
    client.expect(b"line-29-" + b"x" * 150)
    set_size(client, 8, 60)
    client.expect(b"line-10-" + b"x" * 52)
    client.drain(0.2)
    assert b"line-12-" not in client.seen
    client.send(b"$")
    client.expect(b"100%")
    client.send(b"u")
    client.expect(b"Page: 1/1")
    quit_client(client)


@pytest.mark.parametrize("first, second", [
    ((24, 80), (60, 300)), ((60, 300), (24, 80)), ((24, 80), (5, 20)),
    ((24, 80), (2, 10)), ((6, 20), (24, 80))])
@pytest.mark.parametrize("keys, text", [
    (b"w", b"typed"),           # One field
    (b"/", b"typed"),
    (b"o", b"typed"),           # A form
    (b"f", b"a\tb"),
    (b"D", b"1"),               # A list of choices
    (b"=", b""),                # The pager
    (b"5", b"1"),               # The number of an item
    (b"O", b"\x07"),            # The options
])
def test_dialogs(server, start, first, second, keys, text):
    """A dialog still works after a change of the size."""
    serve_menu(server, 30)
    client = start(*first)
    client.send(keys)
    client.drain(0.1)
    set_size(client, *second)
    client.send(text)
    client.drain(0.1)
    set_size(client, *first)
    client.send(b"\x07\x07\x07")
    client.drain(0.1)
    set_size(client, *second)
    client.drain(0.1)
    client.send(b"\x07\x07uQQ")
    assert client.wait() == 0


def test_dialog_then_menu(server, start):
    """The menu uses the size that it got while a dialog was open."""
    serve_menu(server, 30)
    client = start(24, 80)
    client.send(b"/")
    client.expect(b"Search directory titles")
    set_size(client, 50, 100)
    client.send(b"item-25-\r")
    client.expect(b"item-30-" + b"t" * 60)
    client.expect(b"Page: 1/1")
    quit_client(client)


def test_external_command(server, start, tmp_path):
    """The client uses the size that it got while a command ran."""
    serve_menu(server, 30)
    server.items[b"/f"] = b"text\r\n.\r\n"
    client = start(24, 80, b"map: text/plain,true %s,\n")
    client.send(b"\r")
    client.expect(b"Press <RETURN> to continue")
    set_size(client, 50, 100)
    client.drain(0.2)
    client.send(b"\r")
    client.expect(b"item-30-" + b"t" * 60)
    client.expect(b"Page: 1/1")
    quit_client(client)


def test_transfer(server, start):
    """A change of the size doesn't end a transfer."""
    serve_menu(server, 1)
    server.items[b"/f"] = b"first\r\n"
    server.holds.add(b"/f")
    client = start(24, 80)
    client.send(b"\r")
    while b"/f" not in server.requests:
        client.drain()
    for lines in range(25, 35):
        set_size(client, lines, 80)
    client.send(b"\x03")
    client.expect(b"Interrupted by User")
    client.send(b"\r")
    client.expect(b"first")
    client.send(b"u")
    client.expect(b"Page: 1/1")
    quit_client(client)


@pytest.mark.parametrize("lines", [1, 2, 3, 4, 5])
def test_pager_few_lines(server, start, lines):
    """The pager reaches the end on a terminal with few lines."""
    serve_menu(server, 1)
    server.items[b"/f"] = b"text\r\n" * 10 + b".\r\n"
    client = start(24, 80)
    client.send(b"\r")
    client.expect(b"100%")
    set_size(client, lines, 80)
    client.send(b"^$")
    client.drain(0.2)
    client.send(b"u")
    quit_client(client)
