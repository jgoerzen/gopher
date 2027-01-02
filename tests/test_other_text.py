"""Tests for other places with text from a server that isn't ASCII."""
import pytest

from conftest import (GOPHER_UTF8, LATIN1, UTF8, needs_iconv, needs_latin1,
                      needs_utf8)
from test_hostset import settle
from test_save_list import open_menu, save_list

needs_support = pytest.mark.skipif(not GOPHER_UTF8,
                                   reason="built without UTF-8 support")

WORD = "\u043f\u0440\u0438\u0432\u0435\u0442"
KOI8 = WORD.encode("koi8-r")
HOST = b"HostCharset: 127.0.0.1 koi8-r\n"


@needs_support
@pytest.mark.parametrize("locale, gopherrc, title, saved", [
    pytest.param(UTF8, b"", b"caf\xe9", "caf\u00e9".encode(),
                 marks=needs_utf8),
    pytest.param(UTF8, b"", WORD.encode(), WORD.encode(), marks=needs_utf8),
    pytest.param(UTF8, HOST, KOI8, WORD.encode(),
                 marks=[needs_utf8, needs_iconv]),
    pytest.param(LATIN1, b"", "caf\u00e9 \u2014".encode(), b"caf\xe9 -",
                 marks=needs_latin1),
    ("C", b"", "\u201ccaf\u00e9\u201d".encode(), b'"caf?"'),
], ids=range(5))
def test_save_list(server, start_client, cwd, locale, gopherrc, title, saved):
    """A list of items is in the character set of the locale."""
    server.menu((b"1" + title, b"/m"))
    client = start_client(gopherrc=gopherrc, LC_ALL=locale)
    open_menu(server, client, title, b"x", title)
    save_list(client, b"out")
    settle(client)
    assert (cwd / "out").read_bytes() == (
        b"  " + saved + b"\n\nx\n" + saved + b"\n")


@needs_iconv
@needs_support
@needs_utf8
def test_save_search(server, start_client, cwd):
    """The search words are on the next line."""
    server.menu((b"7" + KOI8, b"/m"))
    server.items[b"/m"] = b"ihit\t\t\t0\r\n.\r\n"
    client = start_client(gopherrc=HOST, LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"[Next field: TAB]")
    client.send("\u0434\u0430\r".encode())
    client.expect(b"hit")
    save_list(client, b"out")
    settle(client)
    assert (cwd / "out").read_text("utf-8") == (
        f"  {WORD}:\n\u0434\u0430\n\nhit\n")


def describe(server, client, views, title=b"item", abstract=b"text"):
    """Show the information about an item, and return the screen."""
    server.items[b"/"] = b"0%s\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % (
        title, server.port)
    server.items[b"/f"] = (
        b"+-2\r\n+INFO: 0%s\t/f\t127.0.0.1\t%d\t+\r\n"
        b"+ADMIN:\r\n Admin: %s\r\n Note: %s\r\n+ABSTRACT:\r\n %s\r\n"
        b"+VIEWS:\r\n%s" % (
            title, server.port, abstract, abstract, abstract,
            b"".join(b" %s\r\n" % view for view in views)))
    client = client()
    client.send(b"=")
    client.expect(b"Link Info")
    settle(client)
    return client.rows()


VIEWS = [b"Text/plain En_US: <1k>", b"Text/a Fr_FR: <22k>",
         b"Text/b Es_ES: <3k>", b"Text/c Xx_XX: <4k>", b"Text/d: <5k>"]


def check_columns(rows):
    """Check that the types line up under the heading."""
    top = next(i for i, row in enumerate(rows) if row.startswith("Size"))
    column = rows[top].index("Document")
    found = [row[column:] for row in rows[top + 2:top + 2 + len(VIEWS)]]
    assert found == ["Text/plain", "Text/a", "Text/b", "Text/c", "Text/d"]


def test_columns(server, start_client):
    """The columns line up, also for a language that we don't know."""
    rows = describe(server, lambda: start_client(LINES="50"), VIEWS[:1]
                    + [b"Text/a De_DE: <2k>", b"Text/b It_IT: <3k>"]
                    + VIEWS[3:])
    check_columns(rows)
    assert any("Xx_XX" in row for row in rows)


@needs_support
@needs_utf8
@pytest.mark.parametrize("charset", [
    pytest.param(b"koi8-r", marks=needs_iconv), b"utf-8", None])
def test_describe(server, start_client, charset):
    """All of it shows correctly, whatever it's from."""
    gopherrc = b"" if charset is None else (
        b"Charset: koi8-r\nHostCharset: 127.0.0.1 %s\n" % charset)
    text = WORD.encode((charset or b"utf-8").decode())
    rows = describe(server, lambda: start_client(
        gopherrc=gopherrc, LINES="50", LC_ALL=UTF8), VIEWS,
                    title=text + b"1", abstract=text + b"2")
    check_columns(rows)
    screen = "\n".join(rows)
    for wanted in (f"Name={WORD}1", f"Admin={WORD}2", f"\n{WORD}2",
                   f"Note: {WORD}2", "Fran\u00e7ais", "Espa\u00f1ol"):
        assert wanted in screen


@needs_support
@needs_utf8
def test_views(server, start_client):
    """The menu of views has the names of the languages too."""
    server.items[b"/"] = b"0item\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port
    server.items[b"/f"] = (
        b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t%d\t+\r\n+VIEWS:\r\n" %
        server.port + b"".join(b" %s\r\n" % view for view in VIEWS))
    client = start_client(gopherrc=b"Charset: koi8-r\n", LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"Choose a document type")
    settle(client)
    screen = "".join(client.rows())
    assert "Fran\u00e7ais" in screen and "Espa\u00f1ol" in screen
