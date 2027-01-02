"""Tests for typing text that isn't ASCII.

Build with AddressSanitizer to catch overflows that might not show otherwise.
"""
import sys

import pytest

from conftest import (GOPHER_UTF8, LATIN1, UTF8, needs_latin1, needs_marks,
                      needs_utf8)
from test_forms import ask, submit

pytestmark = pytest.mark.skipif(not GOPHER_UTF8,
                                reason="built without UTF-8 support")

WIDE = "\u65e5"
EMOJI = "\U0001f600"
ACUTE = "\u0301"
LEFT = "\x1b[D"
RIGHT = "\x1b[C"
START = "\x01"
END = "\x05"
ERASE = "\b"
KILL = "\x0b"
CLEAR = "\x15"
# The columns for one line, which are COLS - 5
LIMIT = 75


def type_words(server, start_client, keys, locale=UTF8, encoding="utf-8"):
    """Type keys at the prompt of an index search.

    Returns the client, which still shows the prompt.
    """
    server.menu((b"7search", b"/s"))
    client = start_client(LC_ALL=locale)
    client.send(b"\r")
    client.expect(b"Words to search for")
    client.expect(b"Next field")
    client.send(keys if isinstance(keys, bytes) else keys.encode(encoding))
    return client


def settle(client):
    """Wait until the client stops writing."""
    size = -1
    while size != len(client.raw):
        size = len(client.raw)
        client.drain(0.1)


def typed(server, client, encoding="utf-8"):
    """Accept the line, and return what the server gets."""
    server.items[b"/s"] = b"0hit\t/h\t127.0.0.1\t70\r\n.\r\n"
    client.send(b"\r")
    client.expect(b"hit")
    return server.lines[-1].split(b"\t")[1].decode(encoding)


def shown(client):
    """Return the text of the input line, and the column of the cursor."""
    settle(client)
    screen = client.screen()
    row = screen.cursor.y
    return ("".join(screen.buffer[row][x].data
                    for x in range(2, screen.columns - 3)).rstrip(),
            screen.cursor.x - 2)


@needs_utf8
@pytest.mark.parametrize("keys, text, cursor", [
    ("caf\u00e9", "caf\u00e9", 4),
    (WIDE * 3, WIDE * 3, 6),
    (EMOJI + "x", EMOJI + "x", 3),
    # Move
    (WIDE + "ab" + LEFT * 3, WIDE + "ab", 0),
    (WIDE + "ab" + LEFT * 9 + RIGHT, WIDE + "ab", 2),
    (WIDE + "\u00e9" + START + RIGHT * 9, WIDE + "\u00e9", 3),
    (WIDE + "\u00e9" + START + END, WIDE + "\u00e9", 3),
    # Delete
    ("caf\u00e9" + ERASE, "caf", 3),
    (WIDE + ERASE * 2 + "x", "x", 1),
    ("a" + WIDE + "b" + LEFT + ERASE, "ab", 1),
    ("a" + WIDE + "b" + START + ERASE, "a" + WIDE + "b", 0),
    ("a" + WIDE + "b" + START + RIGHT + KILL, "a", 1),
    (WIDE * 5 + CLEAR + "\u00e9", "\u00e9", 1),
    # Typing replaces a character
    ("a" + WIDE + "b" + START + RIGHT + "x", "axb", 2),
    ("abc" + START + RIGHT + WIDE, "a" + WIDE + "c", 3),
    ("abc" + START + "\u00e9", "\u00e9bc", 1),
], ids=range(16))
def test_edit(server, start_client, keys, text, cursor):
    """We move and delete by character, whatever its width and size."""
    client = type_words(server, start_client, keys)
    line = shown(client)
    if sys.platform.startswith("netbsd"):
        # doc/knownbugs.md has this
        cursor = line[1]
    assert line == (text, cursor)
    assert typed(server, client) == text


@needs_utf8
@pytest.mark.parametrize("keys, text", [
    ("e" + ACUTE + "x", "e" + ACUTE + "x"),
    ("e" + ACUTE + "x" + ERASE * 2 + "y", "y"),
    ("e" + ACUTE * 2 + "x" + LEFT * 2 + "y", "yx"),
    ("ex" + LEFT + ACUTE, "e" + ACUTE + "x"),
    (ACUTE + "x", ACUTE + "x"),
], ids=range(5))
def test_marks(server, start_client, keys, text):
    """A mark belongs to the character before it."""
    client = type_words(server, start_client, keys)
    assert typed(server, client) == text


@needs_utf8
@needs_marks
def test_mark_cursor(server, start_client):
    """The cursor doesn't move for a mark."""
    client = type_words(server, start_client, "e" + ACUTE + "x")
    assert shown(client) == ("\u00e9x", 2)


@needs_utf8
@pytest.mark.parametrize("keys, text", [
    (b"a\xe6\x97b", "ab"),
    (b"a\xe6\x97\x1b[Db", "b"),
    (b"a\xe6\x97\xe6\x97\xa5", "a" + WIDE),
    (b"a\xff\xfe\x80b", "ab"),
    (b"a\xc0\xafb\xed\xa0\x80c", "abc"),
    (b"a\xc2\x9bb", "ab"),
], ids=range(6))
def test_bad_bytes(server, start_client, keys, text):
    """Bytes that aren't a whole character disappear."""
    client = type_words(server, start_client, keys)
    assert typed(server, client) == text


@needs_utf8
def test_slow(server, start_client):
    """The bytes of a character can come one at a time."""
    client = type_words(server, start_client, b"")
    for byte in (WIDE + EMOJI + "\u00e9").encode():
        client.send(bytes([byte]))
        client.drain(0.03)
    assert shown(client) == (WIDE + EMOJI + "\u00e9", 5)
    assert typed(server, client) == WIDE + EMOJI + "\u00e9"


@needs_utf8
@pytest.mark.parametrize("char, count", [
    ("x", 75), ("\u00e9", 75), (WIDE, 37), (EMOJI, 37)], ids=range(4))
def test_limit(server, start_client, char, count):
    """A line takes as many characters as the field has columns for."""
    client = type_words(server, start_client, char * 100)
    settle(client)
    assert typed(server, client) == char * count


@needs_utf8
def test_replace_at_limit(server, start_client):
    """A wider character can't make a full line too long."""
    client = type_words(server, start_client,
                        "x" * LIMIT + START + WIDE + "\u00e9")
    assert typed(server, client) == "\u00e9" + "x" * (LIMIT - 1)


@needs_utf8
def test_many_marks(server, start_client):
    """Marks take no columns, but there's an end to them."""
    client = type_words(server, start_client, b"x")
    for _ in range(20):
        client.send((ACUTE * 100).encode())
        client.drain(0.05)
    client.send(b"yz")
    settle(client)
    text = typed(server, client)
    assert text[0] == "x" and 100 < text.count(ACUTE) < 1000
    assert text.strip("xyz" + ACUTE) == ""


@needs_latin1
def test_latin1(server, start_client):
    """In an ISO-8859-1 locale, each byte is a character."""
    client = type_words(server, start_client,
                        "\u00c3\u00a9t\u00e9" + LEFT * 3 + ERASE, LATIN1,
                        "latin-1")
    settle(client)
    # pyte reads UTF-8
    client.raw = client.raw.decode("latin-1").encode()
    assert shown(client) == ("\u00a9t\u00e9", 0)


@needs_utf8
def test_password(server, start_client):
    """A password shows one star for each character."""
    ask(server, b"AskP: password", b"Ask: name")
    client = start_client(LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"[Cancel")
    client.send((WIDE + "\u00e9" + EMOJI).encode())
    settle(client)
    assert sum(row.count("*") for row in client.rows()) == 3
    client.send((ERASE + LEFT + "x").encode())
    client.send(b"\x18")
    client.expect(b"done")
    assert server.answers[-1] == [(WIDE + "x").encode(), b""]


@needs_utf8
@pytest.mark.parametrize("keys, lines", [
    ("\u00e9" * 80, ["\u00e9" * 74, "\u00e9" * 6]),
    (WIDE * 40, [WIDE * 37, WIDE * 3]),
    ("\u00e9" * 70 + " " + WIDE * 5, ["\u00e9" * 70, WIDE * 5]),
    ("x" * 73 + WIDE, ["x" * 73, WIDE]),
], ids=range(4))
def test_wrap(server, start_client, keys, lines):
    """Word wrap takes the whole character to the next line."""
    ask(server, b"AskL: text", b"Ask: name")
    client = start_client(LC_ALL=UTF8)
    answers = submit(server, client, keys.encode())
    assert [a.decode() for a in answers] == [str(len(lines)), *lines, ""]


@needs_utf8
@pytest.mark.parametrize("name", [WIDE * 3, "\u00e9" * 6],
                         ids=["wide", "accents"])
def test_form_layout(server, start_client, name):
    """Fields start in the same column, whatever the prompts look like."""
    ask(server, b"Ask: " + name.encode() + b"\tone", b"Ask: abcdef\ttwo",
        ("Choose: " + WIDE + "\t" + WIDE + "\tx").encode())
    client = start_client(LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"[Cancel")
    settle(client)
    screen = client.screen()
    cells = [[screen.buffer[y][x].data for x in range(80)] for y in range(24)]
    row = next(i for i, line in enumerate(cells) if "".join(line[2:]).
               startswith(name))
    assert "".join(cells[row][10:13]) == "one"
    assert "".join(cells[row + 1][10:13]) == "two"
    assert cells[row + 2][10] == WIDE
    for y in range(row, row + 3):
        assert cells[y][78] not in (" ", "")
        assert "".join(cells[y][79:]).strip() == ""


@needs_utf8
@pytest.mark.parametrize("encoding", ["utf-8", "latin-1"])
def test_choice(server, start_client, encoding):
    """The answer is the choice as the server sent it."""
    choice = "caf\u00e9".encode(encoding)
    ask(server, b"Choose: pick\tx\t" + choice, b"Ask: name")
    client = start_client(LC_ALL=UTF8)
    assert submit(server, client, b" ") == [choice, b""]


@needs_utf8
@pytest.mark.parametrize("encoding", ["utf-8", "latin-1"])
def test_default(server, start_client, encoding):
    """The default of a field shows in the character set of the locale."""
    ask(server, b"Ask: first\t" + "caf\u00e9".encode(encoding), b"Ask: name")
    client = start_client(LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"[Cancel")
    settle(client)
    assert any("caf\u00e9" in row for row in client.rows())
    client.send((ERASE + WIDE).encode())
    client.send(b"\x18")
    client.expect(b"done")
    assert server.answers[-1] == [("caf" + WIDE).encode(), b""]


@needs_utf8
@pytest.mark.parametrize("char", ["\u00e9", WIDE, EMOJI, "e" + ACUTE],
                         ids=["accent", "wide", "emoji", "mark"])
def test_long_default(server, start_client, char):
    """A default that's too long ends with a whole character."""
    ask(server, b"Ask: first\t" + (char * 1000).encode(), b"Ask: name")
    client = start_client(LC_ALL=UTF8)
    first, _ = submit(server, client, b"")
    first = first.decode()
    assert first == char * (len(first) // len(char)) and len(first) > 35


@needs_utf8
@pytest.mark.parametrize("keys, answer", [("", "xy"), (" ", WIDE * 2)])
def test_cycle(server, start_client, keys, answer):
    """The text of the choice before doesn't stay on the screen."""
    ask(server, ("Choose: " + WIDE * 2 + "\txy\t" + WIDE * 2).encode(),
        b"Ask: name")
    client = start_client(LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"[Cancel")
    client.send(b"  " + keys.encode())
    settle(client)
    row = next(row for row in client.rows() if WIDE * 2 in row[:8])
    assert row[1:].split()[1:-1] == [answer]
