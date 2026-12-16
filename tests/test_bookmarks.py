"""Tests for the commands that make a bookmark.

Build with AddressSanitizer to catch overflows that might not show otherwise.
"""
import pytest

# The input line of an 80-column terminal holds 75 bytes
SHOWN = 75
LENGTHS = [1, 75, 76, 77, 255, 256, 257, 900]


def add_bookmark(client, key, name=b""):
    """Make a bookmark, replacing the default name if name isn't empty."""
    client.send(key)
    client.expect(b"Name for this bookmark")
    client.expect(b"[Next field: TAB]")
    if name:
        client.send(b"\x15" + name)
    client.send(b"\r")
    client.expect(b"Page: 1/1")


def bookmarks(client, home):
    """Quit the client, and return the names and selectors that it saved."""
    client.send(b"Q")
    assert client.wait() == 0
    lines = (home / ".gopherrc").read_bytes().split(b"bookmarks:\n")[1]
    fields = [line.split(b"=", 1) for line in lines.split(b"\n")
              if b"=" in line]
    return [value for key, value in fields if key in (b"Name", b"Path")]


@pytest.mark.parametrize("length", LENGTHS)
def test_item_title(server, start_client, tmp_path, length):
    """The default name is the start of the item title."""
    title = b"T" * length
    server.menu((b"0" + title, b"/f"))
    client = start_client()
    add_bookmark(client, b"a")
    assert bookmarks(client, tmp_path / "home") == [title[:SHOWN], b"/f"]


@pytest.mark.parametrize("length", LENGTHS)
def test_menu_title(server, start_client, tmp_path, length):
    """The default name is the start of the menu title."""
    title = b"M" * length
    server.menu((b"1" + title, b"/m"))
    server.items[b"/m"] = b"0item\t/f\t127.0.0.1\t1\r\n.\r\n"
    client = start_client()
    client.send(b"\r")
    client.expect(b"item")
    client.expect(b"Page: 1/1")
    add_bookmark(client, b"A")
    assert bookmarks(client, tmp_path / "home") == [title[:SHOWN], b"/m"]


@pytest.mark.parametrize("length", [1, 505, 506, 507, 508, 900])
def test_search(server, start_client, tmp_path, length):
    """The bookmark of a search has the selector and the words."""
    selector = b"/" + b"s" * length
    server.menu((b"7Find", selector))
    server.items[selector] = b"0hit\t/f\t127.0.0.1\t1\r\n.\r\n"
    client = start_client()
    client.send(b"\r")
    client.expect(b"[Next field: TAB]")
    client.send(b"words\r")
    client.expect(b"hit")
    client.expect(b"Page: 1/1")
    add_bookmark(client, b"A", b"name")
    assert bookmarks(client, tmp_path / "home") == [
        b"name", selector + b"\twords"]


@pytest.mark.parametrize("key", [b"a", b"A"])
def test_long_name(server, start_client, tmp_path, key):
    """The name can be more than 256 bytes on a wide terminal."""
    server.menu((b"0item", b"/f"))
    client = start_client(columns=400)
    add_bookmark(client, key, b"n" * 350)
    assert bookmarks(client, tmp_path / "home")[0] == b"n" * 350


@pytest.mark.parametrize("key", [b"a", b"A"])
def test_cancel(server, start_client, key):
    """Control-G doesn't make a bookmark."""
    server.menu((b"0item", b"/f"))
    client = start_client()
    client.send(key)
    client.expect(b"[Next field: TAB]")
    client.send(b"\x07")
    client.expect(b"Page: 1/1")
    client.send(b"v")
    client.expect(b"Bookmarks")


def test_line_end(server, start_client, tmp_path):
    """A newline in a menu doesn't add lines to gopherrc."""
    server.menu((b"0a\nName=b", b"/f\nHost=evil\nhome:"))
    client = start_client()
    client.send(b"a")
    client.expect(b"Name for this bookmark")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    assert bookmarks(client, tmp_path / "home")[1] == b"/f Host=evil home:"
    lines = (tmp_path / "home" / ".gopherrc").read_bytes().split(b"\n")
    assert b"Host=evil" not in lines
    assert b"home:" not in lines


@pytest.mark.parametrize("prefix", [b"~/", b"./"])
@pytest.mark.parametrize("length", [1, 253, 254, 255, 900, 1020])
def test_tilde(server, start_client, tmp_path, prefix, length):
    """The client reads a bookmark with a selector starting with ~/ or ./."""
    selector = prefix + b"s" * length
    server.menu((b"0item", selector))
    server.items[selector] = b"hello\r\n.\r\n"
    client = start_client()
    add_bookmark(client, b"a")
    assert bookmarks(client, tmp_path / "home") == [b"item", selector]
    rcfile = (tmp_path / "home" / ".gopherrc").read_bytes()
    client = start_client(gopherrc=rcfile)
    client.send(b"v")
    client.expect(b"Bookmarks")
    client.expect(b"Page: 1/1")
    client.send(b"\r")
    client.expect(b"hello")
