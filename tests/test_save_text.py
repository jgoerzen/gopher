"""Tests for file names that aren't ASCII."""
import os

import pytest

from conftest import GOPHER_UTF8, LATIN1, UTF8, needs_latin1, needs_utf8

pytestmark = pytest.mark.skipif(not GOPHER_UTF8,
                                reason="built without UTF-8 support")

EMOJI = "\U0001f600"
ACUTE = "\u0301"


def save(client, name=b""):
    """Save the first item under the name that the client offers, or name."""
    client.send(b"s")
    client.expect(b"Save in file:")
    client.expect(b"Next field")
    if name:
        client.send(b"\x15" + name)
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    client.drain(0.3)


def names(directory):
    """Return the names in a directory as bytes."""
    return os.listdir(os.fsencode(directory))


def serve(server, title):
    """Set a menu with one file."""
    server.menu((b"0" + title, b"/f"))
    server.items[b"/f"] = b"text\r\n.\r\n"


@needs_utf8
@pytest.mark.parametrize("title, name", [
    ("caf\u00e9".encode(), "caf\u00e9"),
    (b"caf\xe9", "caf\u00e9"),
    ("\u65e5\u672c (x)".encode(), "\u65e5\u672c--x-"),
    (("\u00e9" * 60).encode(), "\u00e9" * 50),
    ((EMOJI * 60).encode(), EMOJI * 50),
    (("e" + ACUTE) .encode() * 60, ("e" + ACUTE) * 50),
    (("x" + ACUTE * 4).encode() * 60, ("x" + ACUTE * 4) * 22),
    ("a\u202eb\u009bc".encode(), "a_b_c"),
    ("a\ufffdb".encode(), "a_b"),
    (b"a\x1bb", "a^_b"),
    (b"a\x07b", "a^Gb"),
    (b"\xc3\xa9/\xc3\xa9", "\u00e9-\u00e9"),
], ids=range(12))
def test_title_name(server, start_client, cwd, title, name):
    """The name comes from the title, in the character set of the locale."""
    serve(server, title)
    client = start_client(columns=200, LC_ALL=UTF8)
    save(client)
    assert names(cwd) == [name.encode()]


@needs_latin1
@pytest.mark.parametrize("title, name", [
    ("caf\u00e9".encode(), b"caf\xe9"),
    (b"caf\xe9", b"caf\xe9"),
    ("a\u65e5b".encode(), b"a__b"),
    (("\u00e9" * 60).encode(), b"\xe9" * 50),
], ids=range(4))
def test_title_latin1(server, start_client, cwd, title, name):
    """In an ISO-8859-1 locale, a name has one byte for each character."""
    serve(server, title)
    client = start_client(LC_ALL=LATIN1)
    save(client)
    assert [n.replace(b"__", b"_") for n in names(cwd)] == [
        name.replace(b"__", b"_")]


def test_title_ascii(server, start_client, cwd):
    """In the C locale, what we can't convert turns into an underscore."""
    serve(server, "caf\u00e9 \u201cx\u201d \u2014y".encode())
    client = start_client()
    save(client)
    assert names(cwd) == [b"caf_--x---y"]


@needs_utf8
@pytest.mark.parametrize("name", ["\u00e9t\u00e9", "\u65e5\u672c",
                                  EMOJI * 20], ids=range(3))
def test_typed_name(server, start_client, cwd, name):
    """A name that the user types goes to the system as it is."""
    serve(server, b"title")
    client = start_client(LC_ALL=UTF8)
    save(client, name.encode())
    assert names(cwd) == [name.encode()]


@needs_utf8
def test_home(server, start_client, cwd, tmp_path):
    """~/ works with such a name."""
    serve(server, b"title")
    client = start_client(LC_ALL=UTF8)
    save(client, "~/\u00e9".encode())
    assert "\u00e9".encode() in names(tmp_path / "home")
    assert names(cwd) == []


@needs_utf8
def test_command(server, start_client, cwd):
    """A command gets the bytes that the user types."""
    serve(server, b"title")
    client = start_client(LC_ALL=UTF8)
    client.send(b"s")
    client.expect(b"Save in file:")
    client.send("\x15|cat > \u00e9".encode() + b"\r")
    client.expect(b"Press <RETURN>")
    client.send(b"\r")
    assert names(cwd) == ["\u00e9".encode()]


@needs_utf8
@pytest.mark.parametrize("length", [1, 30, 60])
def test_cannot_create(server, start_client, length):
    """An error message shows the name."""
    serve(server, b"title")
    client = start_client(LC_ALL=UTF8)
    name = "no/" + "\u00e9" * length
    client.send(b"s")
    client.expect(b"Save in file:")
    client.send(b"\x15" + name.encode() + b"\r")
    client.expect(b"[OK: Enter]")
    client.drain(0.2)
    text = "".join(client.rows())
    assert "\u00e9" in text and "\ufffd" not in text and "\u00c3" not in text
