"""Tests for text that isn't ASCII.

The client can convert text to show it, but a selector always goes back to
the server as it was, and a saved file has the bytes from the server.
"""
import os
import subprocess
import sys
import unicodedata

import pytest

from conftest import (BUILD, GOPHER_UTF8, LATIN1, TIMEOUT, TURKISH, UTF8,
                      latin1_shown, needs_latin1, needs_marks, needs_utf8)

# Every byte that isn't ASCII, in an order that isn't UTF-8
BYTES = bytes(range(0x80, 0x100))
LOCALES = [
    "C",
    pytest.param(UTF8, marks=needs_utf8, id="UTF-8"),
    pytest.param(LATIN1, marks=needs_latin1, id="ISO-8859-1"),
]
# Commands that don't show anything
QUIET = b"".join(b"map: %s,true %%s,\n" % view for view in (
    b"text/plain", b"image/gif", b"image", b"message/rfc822",
    b"application/pdf"))


@pytest.mark.parametrize("name", LOCALES)
@pytest.mark.parametrize("itemtype", [b"0", b"1", b"I", b"g", b"M"])
def test_selector(server, start_client, itemtype, name):
    """Opening an item sends the selector from the menu."""
    selector = b"/" + BYTES + "é日本語".encode()
    server.menu((itemtype + b"item", selector))
    server.items[selector] = b"0second\t/f\t127.0.0.1\t1\r\n.\r\n"
    client = start_client(gopherrc=QUIET, LC_ALL=name)
    client.send(b"\r")
    client.expect(b"second" if itemtype == b"1" else b"Press <RETURN>")
    assert server.requests == [b"/", selector]


@pytest.mark.parametrize("name", LOCALES)
def test_search_selector(server, start_client, name):
    """A search sends the selector from the menu, and the words."""
    selector = b"/" + BYTES
    server.menu((b"7item", selector))
    server.items[selector] = b"0hit\t/f\t127.0.0.1\t1\r\n.\r\n"
    client = start_client(LC_ALL=name)
    client.send(b"\r")
    client.expect(b"[Next field: TAB]")
    client.send(b"words\r")
    client.expect(b"hit")
    assert server.lines[-1] == selector + b"\twords"


@pytest.mark.parametrize("name", LOCALES)
@pytest.mark.parametrize("itemtype", [b"0", b"4", b"5", b"9"])
def test_saved_bytes(server, start_client, cwd, itemtype, name):
    """A saved file has the bytes from the server."""
    selector = b"/" + BYTES
    data = BYTES + "é日本語".encode() + b"\xe9"
    server.menu((itemtype + b"item", selector))
    server.items[selector] = data + (
        b"\r\n.\r\n" if itemtype in b"04" else b"")
    client = start_client(LC_ALL=name)
    client.send(b"s")
    client.expect(b"Save in file:")
    client.expect(b"[Next field: TAB]")
    client.send(b"\x15out\r")
    client.expect(b"Page: 1/1")
    assert server.requests[-1] == selector
    assert (cwd / "out").read_bytes().split(b"\r\n.")[0].rstrip(
        b"\n") == data


@pytest.mark.parametrize("name", LOCALES)
def test_bookmark_selector(server, start_client, tmp_path, name):
    """A bookmark keeps the selector, and sends it when we open it."""
    selector = b"/" + BYTES
    server.menu((b"1item", selector))
    server.items[selector] = b"0second\t/f\t127.0.0.1\t1\r\n.\r\n"
    client = start_client(LC_ALL=name)
    client.send(b"a")
    client.expect(b"[Next field: TAB]")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    client.send(b"Q")
    assert client.wait() == 0
    saved = (tmp_path / "home" / ".gopherrc").read_bytes()
    assert b"\nPath=" + selector + b"\n" in saved
    client = start_client(gopherrc=saved, LC_ALL=name)
    client.send(b"v")
    client.expect(b"Bookmarks")
    client.expect(b"Page: 1/1")
    client.send(b"\r")
    client.expect(b"second")
    assert server.requests[-1] == selector


@pytest.mark.parametrize("name", LOCALES)
def test_gophfilt(server, name):
    """gophfilt writes the bytes that it gets in any locale."""
    data = BYTES + "é日本語".encode()
    server.items[b"/\xe9"] = data + b"\r\n.\r\n"
    proc = subprocess.run(
        [os.path.join(BUILD, "gophfilt", "gophfilt"),
         f"gopher://127.0.0.1:{server.port}/0/%e9"],
        stdout=subprocess.PIPE, timeout=TIMEOUT,
        env={**os.environ, "LC_ALL": name})
    assert proc.returncode == 0
    assert proc.stdout == data + b"\n"
    assert server.requests == [b"/\xe9"]


def test_screen(server, start_client):
    """Client.screen() shows the lines of the menu in their places."""
    server.menu((b"0first", b"/1"), (b"1second", b"/2"))
    client = start_client()
    client.drain()
    rows = client.rows()
    assert rows[2:4] == [" -->  [1]  first", "      [2]  second/"]
    assert len(rows) == 24


needs_support = pytest.mark.skipif(not GOPHER_UTF8,
                                   reason="built without UTF-8 support")

TEXT = "caf\u00e9 \u20ac \u65e5\u672c \u201cq\u201d \u2014 end"


def open_text(server, start_client, *args, **env):
    """Start a client and open a file that has TEXT in it."""
    server.menu((b"0text", b"/f"))
    server.items[b"/f"] = TEXT.encode() + b"\r\n.\r\n"
    client = start_client(*args, **env)
    client.raw = b""
    client.send(b"\r")
    client.expect(b"end")
    client.expect(b"100%")
    return client


@needs_support
@needs_utf8
@pytest.mark.parametrize("args, env", [
    ((), {"LC_ALL": UTF8}),
    (("-u",), {"LC_ALL": UTF8}),
    (("-u",), {"LC_ALL": "C"}),
    (("-u",), {"LC_ALL": None, "LC_CTYPE": None, "LANG": None}),
], ids=["locale", "both", "option", "no locale"])
def test_utf8_text(server, start_client, args, env):
    """UTF-8 gets to the terminal as it is, also with just -u."""
    client = open_text(server, start_client, *args, **env)
    assert TEXT in client.raw.decode()


@needs_support
def test_ascii_text(server, start_client):
    """In the C locale, other characters turn into something in ASCII."""
    client = open_text(server, start_client, LC_ALL="C")
    assert b'caf? ? ?? "q" - end' in client.raw


@needs_support
@needs_latin1
def test_latin1_text(server, start_client):
    """In an ISO-8859-1 locale we convert what we can."""
    client = open_text(server, start_client, LC_ALL=LATIN1)
    assert latin1_shown(client.raw, b"caf", 1)
    assert b' ? ?? "q" - end' in client.raw


def run_option(**env):
    """Run the client with -u and return its exit status and output."""
    result = subprocess.run(
        [os.path.join(BUILD, "gopher", "gopher"), "-u", "-?"],
        env={**os.environ, **env}, stdin=subprocess.DEVNULL,
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=TIMEOUT)
    return result.returncode, result.stdout


@pytest.mark.skipif(GOPHER_UTF8, reason="built with UTF-8 support")
def test_option_unsupported(tmp_path):
    """-u is an error in a client without UTF-8 support."""
    status, output = run_option(HOME=str(tmp_path))
    assert status != 0
    assert b"built without UTF-8 support" in output


@needs_support
def test_option_without_locale(tmp_path):
    """-u is an error if the system has no UTF-8 locale."""
    env = {"LC_ALL": "C", "LOCPATH": str(tmp_path)}
    code = ("import locale, sys\n"
            "for name in 'C.UTF-8', 'C.utf8', 'en_US.UTF-8':\n"
            "    try:\n"
            "        locale.setlocale(locale.LC_CTYPE, name)\n"
            "        sys.exit(1)\n"
            "    except locale.Error:\n"
            "        pass\n")
    if subprocess.run([sys.executable, "-c", code],
                      env={**os.environ, **env}).returncode != 0:
        pytest.skip("LOCPATH doesn't hide the UTF-8 locales")
    status, output = run_option(HOME=str(tmp_path), **env)
    assert status != 0
    assert b"no UTF-8 locale" in output


@pytest.mark.skipif(TURKISH is None, reason="needs a Turkish locale")
def test_turkish_view(server, start_client):
    """Case doesn't matter in the name of a view, also in Turkish."""
    server.items[b"/"] = (
        b"Iitem\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port)
    server.items[b"/f\t!"] = (
        b"+-2\r\n+INFO: Iitem\t/f\t127.0.0.1\t%d\t+\r\n"
        b"+VIEWS:\r\n IMAGE/GIF: <1k>\r\n" % server.port)
    server.items[b"/f\t+IMAGE/GIF"] = b"+-2\r\nGIF89a\r\n.\r\n"
    client = start_client(gopherrc=b"map: image/gif,echo SHOWN; true %s,\n",
                          LC_ALL=TURKISH)
    client.send(b"\r")
    client.expect(b"SHOWN")


WIDE = "\u65e5"


def columns(text):
    """Return the columns that text takes, if it has no marks."""
    return sum(1 + (unicodedata.east_asian_width(c) in "WF") for c in text)


def cells(client):
    """Return the lines on the screen, with one item for each column.

    The second column of a wide character is an empty string.
    """
    screen = client.screen()
    return [[screen.buffer[y][x].data for x in range(screen.columns)]
            for y in range(screen.lines)]


def menu_line(client, number=1):
    """Return an item of the menu from its title to the end."""
    client.drain()
    return "".join(cells(client)[1 + number][11:]).rstrip()


@needs_support
@needs_utf8
@pytest.mark.parametrize("title", [
    "x" * 65 + "\u00e9",
    "x" * 66 + "\u00e9",
    "x" * 67 + "\u00e9",
    WIDE * 33,
    WIDE * 33 + "x",
    "x" + WIDE * 33,
    "x" + WIDE * 33 + "x",
    WIDE * 60,
    pytest.param("e\u0301" * 67, marks=needs_marks),
    pytest.param("e\u0301" * 68, marks=needs_marks),
    "\u00e9/" + "x" * 64 + "\u00e9",
    "\u00e9/" + "x" * 65 + "\u00e9",
    WIDE + "/" + "x" * 40 + WIDE * 20,
    WIDE + "/" + "x" * 41 + WIDE * 20,
    pytest.param(WIDE + "/" + "e\u0301" * 90, marks=needs_marks),
    WIDE * 33 + "/" + WIDE * 9,
    WIDE * 40 + "/" + WIDE * 9,
], ids=range(17))
def test_menu_title(server, start_client, title):
    """A title takes up to 67 columns, or 69 if it's cut.

    The limit is COLS - 13, and A_FILE doesn't need room for its type.
    """
    server.menu((b"0" + title.encode(), b"/f"), (b"0next", b"/n"))
    client = start_client(LC_ALL=UTF8)
    shown = unicodedata.normalize("NFD", menu_line(client))
    title = unicodedata.normalize("NFD", title)
    plain = [c for c in title if not unicodedata.combining(c)]
    if columns(plain) <= 67:
        assert shown == title
    else:
        start, end = shown.split("..")
        assert title.startswith(start) and title.endswith(end)
        taken = columns([c for c in shown if not unicodedata.combining(c)])
        assert 68 <= taken <= 69
        # A mark stays with its character
        assert not end or not unicodedata.combining(end[0])
        if end:
            assert start == title.split("/")[0]
    assert menu_line(client, 2) == "next"


@needs_support
@needs_utf8
@pytest.mark.parametrize("title, wanted", [
    (b"caf\xe9 \x80 \x93q\x94", "caf\u00e9 \u20ac \u201cq\u201d"),
    (b"a\x1b[31mb", "a^[[31mb"),
    ("a\u009b31mb".encode(), "a\ufffd31mb"),
    ("a\u202etxt.exe".encode(), "a\ufffdtxt.exe"),
    ("a\u2067b".encode(), "a\ufffdb"),
    (b"caf\xc3\xa9 \xe9x", "caf\u00c3\u00a9 \u00e9x"),
], ids=["windows-1252", "escape", "C1", "RLO", "isolate", "mixed"])
def test_odd_title(server, start_client, title, wanted):
    """A title with bytes that aren't text can't change the terminal."""
    server.menu((b"0" + title, b"/f"), (b"0next", b"/n"))
    client = start_client(LC_ALL=UTF8)
    assert menu_line(client) == wanted
    assert menu_line(client, 2) == "next"
    for item in b"\x1b[31m", b"\xc2\x9b", b"\xe2\x80\xae":
        assert b"a" + item not in client.raw


@needs_support
@needs_utf8
def test_windows1252(server, start_client):
    """Each byte of a title that isn't UTF-8 shows what Python has for it."""
    lines = []
    # pyte stops at the soft hyphen
    for byte in BYTES.replace(b"\xad", b""):
        try:
            lines.append((byte, bytes([byte]).decode("windows-1252")))
        except UnicodeDecodeError:
            lines.append((byte, "\ufffd"))
    for start in range(0, len(lines), 32):
        part = lines[start:start + 32]
        server.menu((b"0" + bytes(byte for byte, _ in part) + b".", b"/f"))
        client = start_client(gopherrc=b"\n", LC_ALL=UTF8)
        wanted = "".join(char for _, char in part) + "."
        assert menu_line(client) == wanted


@needs_support
@needs_utf8
@pytest.mark.parametrize("size", [25, 37, 38, 39, 40, 60])
def test_dialog_box(server, start_client, size):
    """The right side of a box is straight with wide characters in it."""
    text = WIDE * size + "\u00e9"
    server.items[b"/"] = (
        b"0item\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port)
    server.items[b"/f\t!"] = (
        b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t%d\t+\r\n"
        b"+VIEWS:\r\n Text/plain: <1k>\r\n" % server.port)
    server.items[b"/f"] = b"--1\r\n" + text.encode() + b"\r\n.\r\n"
    client = start_client(LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"[OK: Enter]")
    client.drain()
    lines = cells(client)
    row = next(i for i, line in enumerate(lines) if WIDE in line)
    left = lines[row].index(WIDE) - 3
    line = lines[row]
    taken = columns("".join(line[left + 3:-5]).split(" ")[0])
    assert taken == min(2 * size + 1, 72)
    right = max(left + 30, left + 3 + taken + 2)
    for y in range(row - 1, row + 3):
        assert lines[y][left] not in (" ", "")
        assert lines[y][right] not in (" ", "")
        assert "".join(lines[y][right + 1:]).strip() == ""


@needs_support
@needs_utf8
@pytest.mark.parametrize("title", [
    WIDE * 20, WIDE * 39, WIDE * 40, WIDE * 41, "x" + WIDE * 40,
    "\u00e9" * 80, "\u00e9" * 81], ids=range(7))
def test_menu_heading(server, start_client, title):
    """The title over a menu is in the middle, and dots show that it's cut."""
    server.menu((b"1" + title.encode(), b"/m"))
    server.items[b"/m"] = b"0second\t/f\t127.0.0.1\t70\r\n.\r\n"
    client = start_client(LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"second")
    client.drain()
    text = "".join(cells(client)[0])
    if columns(title) <= 80:
        assert text.strip() == title
        assert len(text) - len(text.lstrip()) == (80 - columns(title)) // 2
    else:
        assert text.rstrip().endswith("...")
        assert title.startswith(text.rstrip()[:-3])
        assert 79 <= columns(text.rstrip()) <= 80


@needs_support
@needs_utf8
@pytest.mark.parametrize("title", [
    WIDE * 34 + "x", WIDE * 34 + "xy", WIDE * 35, "x" + WIDE * 35, WIDE * 60],
    ids=range(5))
def test_pager_title(server, start_client, title):
    """The title over a file leaves room for the size and the percentage."""
    server.menu((b"0" + title.encode(), b"/f"))
    server.items[b"/f"] = b"end\r\n.\r\n"
    client = start_client(LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"100%")
    client.drain()
    text = "".join(cells(client)[0])
    shown = text.split(" (0k)")[0]
    if columns(title) <= 69:
        assert shown == title
    else:
        assert shown.endswith("...") and title.startswith(shown[:-3])
        assert 68 <= columns(shown) <= 69
    assert "100%" in text


@needs_support
@pytest.mark.parametrize("name, typed", [
    pytest.param(UTF8, "N CAF", marks=needs_utf8, id="UTF-8"),
    pytest.param(LATIN1, "CAF\u00c9", marks=needs_latin1, id="ISO-8859-1"),
])
@pytest.mark.parametrize("encoding", ["utf-8", "latin-1"])
def test_menu_search(server, start_client, name, typed, encoding):
    """/ finds a title whatever its case and character set."""
    server.menu((b"0first", b"/1"), (b"0cafe", b"/2"),
                ("0un caf\u00e9".encode(encoding), b"/3"))
    client = start_client(LC_ALL=name)
    client.send(b"/")
    client.expect(b"Search directory titles")
    client.send(typed.encode("latin-1" if name == LATIN1 else "utf-8"))
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    client.drain(0.3)
    assert any(row.startswith(" -->  [3]") for row in client.rows())
