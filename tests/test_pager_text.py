"""Tests for how the built-in pager splits text into lines and pages.

Lines on the screen are counted in columns, and nothing in the file gets lost.
"""
import time

import pytest

from conftest import (GOPHER_UTF8, LATIN1, LATIN1_ENV, TIMEOUT, UTF8,
                      needs_latin1, needs_latin1_env, needs_marks, needs_utf8)

needs_support = pytest.mark.skipif(not GOPHER_UTF8,
                                   reason="built without UTF-8 support")
WIDE = "\u65e5"
PAGE = 20


def open_text(server, start_client, data, **env):
    """Show a file with the bytes data."""
    server.menu((b"0text", b"/f"))
    server.items[b"/f"] = data + b"\r\n.\r\n"
    client = start_client(**env)
    client.send(b"\r")
    client.expect(b"Exit: u]")
    return client


def page(client):
    """Wait until the client is done, and return the text on the screen."""
    size = -1
    while size != len(client.raw):
        size = len(client.raw)
        client.drain(0.1)
    return client.rows()[2:2 + PAGE]


def pages(client):
    """Return the lines of text on this page and all that follow."""
    found = page(client)
    for _ in range(50):
        if "PageDown" not in client.rows()[-1]:
            return found
        client.send(b" ")
        found += page(client)
    raise AssertionError("too many pages")


def filled(lines):
    """Add the empty lines at the end of the last page."""
    return lines + [""] * (-len(lines) % PAGE)


def numbered(count):
    """Return a text of count different characters without spaces."""
    return "".join(chr(0x4E00 + n) for n in range(count))


def test_tabs(server, start_client):
    """A line with a lot of tabs goes on in the next line."""
    words = ["w%02d" % n for n in range(25)]
    client = open_text(server, start_client,
                       "\t".join(words).encode() + b"\r\nnext")
    assert [line.split() for line in page(client)[:4]] == [
        words[:10], words[10:20], words[20:], ["next"]]


def test_control(server, start_client):
    """A control character shows as ^X, which takes two columns."""
    client = open_text(server, start_client,
                       b"\x01" * 39 + b"x\x02y" + b"z" * 79 + b"\r\nnext")
    assert page(client)[:4] == [
        "^A" * 39 + "x", "^By" + "z" * 77, "zz", "next"]


@pytest.mark.skipif(GOPHER_UTF8, reason="built with UTF-8 support")
def test_high_bytes(server, start_client):
    """Without UTF-8 support, a byte from 0x80 to 0x9F shows as ~X."""
    client = open_text(server, start_client,
                       b"\x80" * 39 + b"x\x9fy" + b"z" * 79 + b"\r\nnext")
    assert page(client)[:4] == [
        "~@" * 39 + "x", "~_y" + "z" * 77, "zz", "next"]


@pytest.mark.parametrize("size", [79, 80, 81, 160, 161])
def test_full_line(server, start_client, size):
    """A line that fills the screen doesn't add an empty one."""
    client = open_text(server, start_client, b"x" * size + b"\r\nnext")
    count = (size + 79) // 80
    assert [len(line) for line in page(client)[:count + 1]] == (
        [80] * (count - 1) + [size - 80 * (count - 1), 4])


def open_binary(server, start_client, data, **env):
    """Show an item that the client saves without looking at the lines."""
    server.menu((b"gtext", b"/f"))
    server.items[b"/f"] = data
    client = start_client(gopherrc=b"map: image/gif,builtin,\n", **env)
    client.send(b"\r")
    client.expect(b"Exit: u]")
    return client


def test_nul(server, start_client):
    """A NUL byte doesn't hide text, and $ gets to the end of the file."""
    client = open_binary(server, start_client,
                         (b"a\0b\n" * 3 + b"c\n" * 17) * 3 + b"end")
    first = page(client)
    assert first[:4] == ["a b"] * 3 + ["c"]
    client.send(b"$")
    client.expect(b"100%")
    client.expect(b"end")
    client.send(b"^")
    assert page(client) == first


@needs_latin1_env
def test_back(server, start_client):
    """Going back shows the same pages, also in the middle of a line."""
    client = open_text(server, start_client, b"".join(
        b"%05d" % n for n in range(1600)), **LATIN1_ENV)
    seen = [page(client)]
    for _ in range(4):
        client.send(b" ")
        seen.append(page(client))
    for number in (3, 2, 1, 0):
        client.send(b"b")
        assert page(client) == seen[number]
    client.send(b"$")
    client.expect(b"100%")
    assert page(client) == seen[4]
    client.send(b"^")
    assert page(client) == seen[0]


@needs_support
@needs_utf8
@pytest.mark.parametrize("before", ["", "x"])
def test_wide(server, start_client, before):
    """Each wide character shows once, and none of them is cut."""
    text = before + numbered(2500)
    client = open_text(server, start_client, text.encode(), LC_ALL=UTF8)
    found = pages(client)
    assert "".join(found) == text
    assert len(found[0]) == 40
    # Go back, and then to the end in one step
    client.send(b"^")
    assert page(client) == found[:PAGE]
    client.send(b"$")
    client.expect(b"100%")
    assert page(client) == found[-PAGE:]
    client.send(b"b")
    assert page(client) == found[-2 * PAGE:-PAGE]


@needs_support
@needs_utf8
@needs_marks
def test_marks(server, start_client):
    """Marks take no room, and stay on their characters."""
    client = open_text(server, start_client,
                       ("e\u0301" * 80 + "x").encode(), LC_ALL=UTF8)
    assert page(client)[:2] == ["\u00e9" * 80, "x"]


@needs_support
@needs_utf8
def test_both_sets(server, start_client):
    """Each line can have its own character set."""
    lines = ["caf\u00e9 \u20ac", "caf\u00e9", "\u201cna\u00efve\u201d", "end"]
    data = b"\r\n".join(line.encode(name) for line, name in zip(
        lines, ["utf-8", "latin-1", "windows-1252", "ascii"]))
    client = open_text(server, start_client, data, LC_ALL=UTF8)
    assert page(client)[:4] == lines


@needs_support
@needs_utf8
def test_bad_byte(server, start_client):
    """A line with a bad byte isn't UTF-8, but the lines around it are."""
    good = "\u00e9" * 3
    client = open_text(
        server, start_client,
        b"\r\n".join([good.encode(), good.encode() + b"\xff", good.encode()]),
        LC_ALL=UTF8)
    assert page(client)[:3] == [good, "\u00c3\u00a9" * 3 + "\u00ff", good]


@needs_support
@needs_utf8
@pytest.mark.parametrize("data, wanted", [
    ("caf\u00e9 \u20ac".encode()[:-1], "caf\u00e9 \ufffd\ufffd"),
    (b"caf\xe9", "caf\u00e9"),
    (b"\xe9", "\u00e9"),
])
def test_cut_file(server, start_client, data, wanted):
    """A file can end in the middle of a character."""
    client = open_binary(server, start_client, b"first\n" + data,
                         LC_ALL=UTF8)
    assert page(client)[:2] == ["first", wanted]


@needs_support
@needs_utf8
def test_long_line(server, start_client):
    """The character set doesn't change in the middle of a long line."""
    text = numbered(6000)
    # This is far behind what we look at
    client = open_text(server, start_client, text.encode() + b"\xff",
                       LC_ALL=UTF8)
    assert "".join(pages(client)) == text + "\ufffd"


@needs_support
@needs_utf8
def test_narrow(server, start_client):
    """A wide character that can't fit doesn't stop the pager."""
    server.menu((b"0text", b"/f"))
    server.items[b"/f"] = (WIDE * 30).encode() + b"\r\n.\r\n"
    client = start_client(columns=9, page=b"-->", LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(WIDE.encode())
    assert page(client)[:9] == [WIDE * 4] * 7 + [WIDE * 2, ""]


@needs_support
@needs_latin1
def test_latin1_lines(server, start_client):
    """In an ISO-8859-1 locale, UTF-8 takes one column for each character."""
    client = open_text(server, start_client,
                       ("\u00e9" * 100).encode() + b"\r\nnext", LC_ALL=LATIN1)
    client.drain(0.1)
    assert b"\xe9" * 80 in client.raw
    client.raw = client.raw.replace(b"\xe9", b"E")
    assert client.rows()[2:5] == ["E" * 80, "E" * 20, "next"]


@pytest.mark.parametrize("data", [
    b"x" * 69 + b"\r\n", b"x" * 71], ids=["lines", "one line"])
def test_large(server, start_client, data):
    """$ and a search go through 10 MB in a reasonable time."""
    data = data * (10 * 1024 * 1024 // len(data))
    client = open_text(server, start_client, data)
    start = time.monotonic()
    client.send(b"$")
    client.expect(b"100%")
    client.send(b"^/")
    client.expect(b"Search text for")
    client.send(b"needle\r")
    client.expect(b"find text")
    assert time.monotonic() - start < TIMEOUT / 2


def find(client, typed):
    """Search for what we type, and return the text on the screen."""
    client.send(b"/")
    client.expect(b"Search text for")
    client.send(typed + b"\r")
    return page(client)


def bold(client):
    """Return the text on the screen that's in reverse video."""
    screen = client.screen()
    return "".join(
        screen.buffer[y][x].data for y in range(2, 2 + PAGE)
        for x in range(screen.columns) if screen.buffer[y][x].reverse)


FILLER = b"filler\r\n" * 30


@pytest.mark.parametrize("before", [74, 75, 79, 80])
def test_search_edge(server, start_client, before):
    """A search finds text that goes on in the next line of the screen."""
    client = open_text(server, start_client, FILLER + b"x" * before
                       + b"needle" + b"y" * 100 + b"\r\n" + FILLER)
    lines = find(client, b"needle")
    assert lines[10] == ("x" * before + "needle" + "y" * 100)[:80]
    assert "needle".startswith(bold(client)[:6])


def test_search_next(server, start_client):
    """n finds each page with the text, and then none."""
    client = open_text(server, start_client,
                       (b"needle\r\n" + FILLER) * 3 + b"end")
    found = [find(client, b"NEEDLE")]
    for _ in range(2):
        client.send(b"n")
        found.append(page(client))
    assert ["needle" in lines for lines in found] == [True] * 3
    assert found[0] != found[1] != found[2]
    client.send(b"n")
    client.expect(b"find text")
    client.send(b"\r")
    assert page(client) == found[2]


@needs_support
@needs_utf8
@pytest.mark.parametrize("text", ["un caf\u00e9", "un CAF\u00c9"])
@pytest.mark.parametrize("encoding", ["utf-8", "latin-1"])
def test_search_case(server, start_client, text, encoding):
    """We find a word with ASCII, and highlight the whole match."""
    client = open_text(server, start_client,
                       FILLER + text.encode(encoding) + b" x", LC_ALL=UTF8)
    lines = find(client, b"un caf")
    assert text + " x" in lines
    assert bold(client) == text[:6]


@needs_support
@needs_latin1
@pytest.mark.parametrize("encoding", ["utf-8", "latin-1"])
def test_search_latin1(server, start_client, encoding):
    """In an ISO-8859-1 locale, what we type finds text in both sets."""
    client = open_text(
        server, start_client,
        FILLER + "un caf\u00e9 x".encode(encoding) + b"\r\n" + FILLER,
        LC_ALL=LATIN1)
    client.drain(0.1)
    client.raw = b""
    client.send(b"/")
    client.expect(b"Search text for")
    client.send(b"CAF\xc9\r")
    client.expect(b"caf\xe9")


@needs_support
@needs_utf8
@pytest.mark.parametrize("words, wanted", [
    ("\u00e0 caf\u00e9", "\u00e0caf\u00e9\u00c0"),
    ("a" * 38 + "\u00e9\u00e9", "a" * 38 + "\u00e9\u00e9"),
    ("and \u00e0", "\u00e0\u00c0"),
])
def test_search_words(server, start_client, words, wanted):
    """The words of an index search are highlighted in its results."""
    server.items[b"/\t" + words.encode()] = (
        b"0text\t/f\t127.0.0.1\t%d\r\n.\r\n" % server.port)
    text = "x \u00e0 y caf\u00e9 z \u00c0 " + "a" * 38 + "\u00e9\u00e9 end"
    server.items[b"/f"] = text.encode() + b"\r\n.\r\n"
    client = start_client("-i", words, "-T", "7", LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"100%")
    page(client)
    assert bold(client) == wanted
