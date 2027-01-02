"""Tests for titles at the top of a menu or a dialog box.

Build with AddressSanitizer to catch overflows that might not show otherwise.
"""
import pytest

from conftest import GOPHER_UTF8


def shown(title, width):
    """Return the text that the client shows for title."""
    if len(title) <= width:
        return title
    return title[:width - 3] + b"..."


@pytest.mark.parametrize("columns, length", [
    (80, 1), (80, 79), (80, 80), (80, 81), (80, 255), (80, 256), (80, 1000),
    (255, 254), (255, 255), (255, 256),
    (256, 255), (256, 256), (256, 257),
    (300, 255), (300, 256), (300, 299), (300, 300), (300, 301), (300, 1000),
])
def test_menu_title(server, start_client, columns, length):
    """The client shortens a menu title that's wider than the screen."""
    title = b"M" * (length - 1) + b"e"
    server.menu((b"1" + title, b"/m"), (b"0other", b"/f"))
    server.items[b"/m"] = b"0item\t/f\t127.0.0.1\t1\r\n.\r\n"
    client = start_client(columns=columns)
    client.send(b"\r")
    client.expect(shown(title, columns))
    client.expect(b"item")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("columns", [80, 300])
@pytest.mark.parametrize("length", [1, 70, 78, 79, 255, 256, 298, 299, 1000])
def test_dialog_title(server, start_client, columns, length):
    """The client shortens a dialog title that's wider than the dialog."""
    title = b"M" * (length - 1) + b"e"
    server.menu((b"0" + title, b"/f"))
    client = start_client(columns=columns)
    client.send(b"D")
    client.expect(shown(title, columns - 2))
    client.expect(b"Zmodem")
    client.expect(b"Choose a download method")
    client.send(b"\x07")
    client.expect(b"Page: 1/1")


def test_escape(server, start_client):
    """A server can't send escape sequences to the terminal."""
    text = b"a\x1b[7;5mb\x01c\x7fd\x0ee"
    server.menu((b"1" + text, b"/m"))
    server.items[b"/m"] = b"0x" + text + b"\t/f\t127.0.0.1\t%d\r\n.\r\n" % (
        server.port)
    server.items[b"/f"] = text + b"\r\n.\r\n"
    client = start_client()
    for done in (b"x", b"100%"):
        client.send(b"\r")
        client.expect(done)
    client.drain(0.3)
    for bad in (b"\x1b[7;5m", b"b\x01c", b"c\x7fd", b"d\x0ee"):
        assert bad not in client.raw
    assert client.raw.count(b"a^[[7;5mb^Ac^?d^Ne") >= 3


@pytest.mark.parametrize("text", [
    b"a\x9b7;5mb\x80\x9fc", b"a\xc2\x9b7;5mb\xc2\x80\xc2\x9fc"],
    ids=["bytes", "utf-8"])
def test_escape_byte(server, start_client, text):
    """The byte 0x9B can start an escape sequence, too."""
    server.menu((b"1" + text, b"/m"))
    server.items[b"/m"] = b"0x" + text + b"\t/f\t127.0.0.1\t%d\r\n.\r\n" % (
        server.port)
    server.items[b"/f"] = text + b"\r\n.\r\n"
    client = start_client()
    for done in (b"x", b"100%"):
        client.send(b"\r")
        client.expect(done)
    client.drain(0.3)
    assert client.raw.count(b"7;5mb") >= 3
    for bad in (b"\x80", b"\x9b", b"\x9f"):
        assert bad not in client.raw
    if not GOPHER_UTF8:
        shown = text.replace(b"\x9b", b"~[").replace(b"\x80", b"~@")
        assert client.raw.count(shown.replace(b"\x9f", b"~_")) >= 3


@pytest.mark.skipif(GOPHER_UTF8, reason="built with UTF-8 support")
def test_wide_bytes(server, start_client):
    """Without UTF-8 support, these bytes take two columns."""
    server.menu((b"0a/" + b"\x80" * 60 + b"end", b"/f"),
                (b"0" + b"\x80" * 60, b"/f"), (b"0next", b"/f"))
    client = start_client()
    client.drain(0.3)
    first, second, third = [line.rstrip() for line in client.rows()
                            if "]  " in line][:3]
    assert "]  a..~@" in first or "]  a..@" in first
    assert first.endswith("~@end") and len(first) <= 80
    assert second.endswith("~@..") and len(second) <= 80
    assert third.endswith("next")
