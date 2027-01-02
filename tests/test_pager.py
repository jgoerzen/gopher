"""Tests for the built-in pager.

Build with AddressSanitizer to catch overflows that might not show otherwise.
"""
import pytest

from conftest import LATIN1_ENV, latin1_shown, needs_latin1_env

LINE = b"x" * 70 + b"\r\n"


def text(size):
    """Return a text item of size bytes on the client, before the "."."""
    count, rest = divmod(size, len(LINE) - 1)
    return LINE * count + b"y" * rest + (b"\r\n" if rest else b"") + b".\r\n"


def open_item(server, start_client, title, size):
    """Show a text item of size bytes in the pager."""
    server.menu((b"0" + title, b"/f"))
    server.items[b"/f"] = text(size)
    client = start_client()
    client.send(b"\r")
    return client


@pytest.mark.parametrize("size", [0, 9 * 1024, 10 * 1024, 999 * 1024,
                                  1000 * 1024, 25 * 1024 * 1024])
def test_title(server, start_client, size):
    """The title leaves room for the size and the percentage."""
    title = b"T" * 200
    client = open_item(server, start_client, title, size)
    kbytes = b"%d" % (size // 1024)
    # 10 = len(" (k) 100% ") without the digits
    room = 80 - 10 - len(kbytes)
    # Curses on the BSDs pads with NUL bytes after the title, or moves the
    # cursor over the space
    client.expect(b"T" * (room - 3) + b"...")
    client.expect(b"(" + kbytes + b"k)")
    client.send(b"u")
    client.expect(b"Page: 1/1")


def test_percent_large(server, start_client):
    """The percentage is 100% at the end of a file over 21 MB."""
    client = open_item(server, start_client, b"big", 25 * 1024 * 1024)
    client.expect(b"PageDown: Space")
    client.send(b"$")
    client.expect(b"100%")
    client.send(b"u")
    client.expect(b"Page: 1/1")


@needs_latin1_env
def test_latin1_search(server, start_client):
    """A byte above 127 before a search match shows without attributes.

    The match is on the second page, so that the search is the first thing
    to draw the line.
    """
    server.menu((b"0text", b"/f"))
    server.items[b"/f"] = LINE * 30 + b"caf\xe9 end\r\n.\r\n"
    client = start_client(**LATIN1_ENV)
    client.send(b"\r")
    client.expect(b"%")
    client.send(b"/")
    client.expect(b"Search")
    client.raw = b""
    client.send(b"end\r")
    client.expect(b"end")
    client.drain(0.5)
    assert latin1_shown(client.raw, b"caf", 1)
    client.send(b"u")
    client.expect(b"Page: 1/1")


@needs_latin1_env
def test_latin1_title(server, start_client):
    """A byte above 127 in a long title shows without attributes."""
    server.menu((b"0ab" + b"\xe9" * 200, b"/f"))
    server.items[b"/f"] = text(10)
    client = start_client(**LATIN1_ENV)
    client.raw = b""
    client.send(b"\r")
    client.expect(b"100%")
    assert latin1_shown(client.raw, b"ab", 20)
    client.send(b"u")
    client.expect(b"Page: 1/1")


def test_print_dialog(server, start_client):
    """The p command shows the name of the file and runs nothing on ^G."""
    client = open_item(server, start_client, b"text", 10)
    client.expect(b"100%")
    client.send(b"p")
    client.expect(b"The filename is:")
    client.expect(b"/gopher-")
    client.send(b"\x07")
    client.expect(b"100%")
    client.send(b"u")
    client.expect(b"Page: 1/1")
