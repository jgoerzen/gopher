"""Tests for the command that downloads an item.

The client saves the item in /tmp and runs a program such as sz there.  Build
with AddressSanitizer to catch overflows that might not show otherwise.
"""
import os
import uuid
from pathlib import Path

import pytest

from conftest import GOPHER_UTF8, UTF8, needs_utf8

TEXT = b"line one\r\nline two\r\n.\r\n"
SAVED = b"line one\nline two\n"

# Record the arguments and the file
SZ = """#!/bin/sh
printf '%s\\n' "$@" > "$OUT/args"
cat "$1" > "$OUT/data"
"""


@pytest.fixture
def download(server, start_client, tmp_path):
    """Return a function that downloads the only item with Zmodem.

    It returns the arguments of sz.
    """
    bindir = tmp_path / "bin"
    bindir.mkdir()
    program = bindir / "sz"
    program.write_text(SZ)
    program.chmod(0o755)

    def run(title, selector, **env):
        server.items[selector] = TEXT
        server.menu((b"0" + title, selector))
        client = start_client(
            PATH=f"{bindir}:{os.environ['PATH']}", OUT=str(tmp_path),
            **env)
        client.send(b"D")
        client.expect(b"Choose a download method")
        client.send(b"\r")
        client.expect(b"Download Complete")
        client.expect(b"Press <RETURN> to continue")
        client.send(b"\r")
        client.expect(b"Page: 1/1")
        assert (tmp_path / "data").read_bytes() == SAVED
        return (tmp_path / "args").read_text().split("\n")[:-1]

    return run


@pytest.fixture
def prefix():
    """Return a name that nothing in /tmp starts with.

    Files with that name in theirs are removed afterwards.
    """
    name = "g" + uuid.uuid4().hex[:12]
    yield name
    for path in Path("/tmp").glob("*" + name + "*"):
        path.unlink()


LENGTHS = [13, 49, 50, 51, 255, 256, 511, 512, 513, 900]


@pytest.mark.parametrize("length", LENGTHS)
def test_title_length(download, prefix, length):
    """The file name is the title when the selector has no slash."""
    name = prefix.ljust(length, "t")
    assert download(name.encode(), b"f") == [name[:50]]
    assert not Path("/tmp", name[:50]).exists()


@pytest.mark.parametrize("length", LENGTHS)
def test_selector_length(download, prefix, length):
    """The file name is the end of the selector."""
    name = prefix.ljust(length, "s")
    assert download(b"Title", b"/d/" + name.encode()) == [name[:50]]


def test_characters(download, prefix):
    """The file name is one argument with no special characters."""
    name = prefix + " (a) 'b' \"c\" |d;e"
    args = download(name.encode(), b"f")
    assert args == [prefix + "--a---b---c--_d;e"]


@pytest.mark.parametrize("title, selector, start", [
    (b"-", b"f", "_"),
    (b"--", b"f", "_-"),
    (b"-x", b"f", "_x"),
    (b"/", b"f", "_"),
    (b" ", b"f", "_"),
    (b"'", b"f", "_"),
    (b"(", b"f", "_"),
    (b"&", b"f", "_"),
    (b"Title", b"/d/-", "_"),
    (b"Title", b"/d/--rf", "_-rf"),
    (b".", b"f", "_"),
    (b"..", b"f", "_."),
    (b"Title", b"/d/.", "_"),
    (b"./", b"f", "_-"),
    (b"../", b"f", "_.-"),
    (b"/../", b"f", "_..-"),
    (b"/tmp/", b"f", "_tmp-"),
    (b"x-", b"f", "x-"),
    (b"x.", b"f", "x."),
    (b"_", b"f", "_"),
])
def test_first_character(download, prefix, title, selector, start):
    """The file name doesn't start with "-" or ".".

    The client changes the first one to "_", since a program would take a
    name that starts with "-" as an option.
    """
    if selector == b"f":
        title += prefix.encode()
    else:
        selector += prefix.encode()
    assert download(title, selector) == [start + prefix]


def test_first_character_existing(download, prefix):
    """A file in /tmp with the replaced name is kept."""
    Path("/tmp", "_" + prefix).write_text("keep")
    assert download(b"-" + prefix.encode(), b"f") == ["_" + prefix + "-1"]
    assert Path("/tmp", "_" + prefix).read_text() == "keep"


@pytest.mark.parametrize("ending", ["", "-", "-1"])
def test_existing_file(download, prefix, ending):
    """The client doesn't replace a file in /tmp."""
    names = [prefix + ending, prefix + ending + "-1"]
    for name in names:
        Path("/tmp", name).write_text("keep")
    args = download((prefix + ending).encode(), b"f")
    assert args == [prefix + ending + "-1-1"]
    for name in names:
        assert Path("/tmp", name).read_text() == "keep"


@pytest.mark.parametrize("selector, message", [
    (b"/d/", b"File didn't transfer"),
    (b"/item", b"Press <RETURN> to continue"),
])
def test_directory(server, start_client, tmp_path, cwd, selector, message):
    """A download doesn't change the working directory."""
    server.menu((b"0item", selector))
    server.items[selector] = TEXT
    (tmp_path / "sz").symlink_to("/bin/echo")
    client = start_client(PATH=f"{tmp_path}:{os.environ['PATH']}")
    client.send(b"D")
    client.expect(b"Choose a download method")
    client.send(b"\r")
    client.expect(message)
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    client.send(b"s")
    client.expect(b"[Next field: TAB]")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    client.send(b"?")
    client.expect(b"Help")
    assert (cwd / "item").read_bytes() == SAVED


@pytest.mark.parametrize("count", [0, 1, 98, 99, 100, 150])
def test_home_directory(server, start_client, tmp_path, count):
    """The client can choose a file in a home directory with many files."""
    home = tmp_path / "home"
    home.mkdir()
    for i in range(count):
        (home / f"file{i}").write_bytes(b"x")
    (home / "directory").mkdir()
    (home / "dangling").symlink_to("missing")
    server.menu((b"0item", b"/f"))
    server.items[b"/f"] = TEXT
    client = start_client(gopherrc=b"map: Text/plain,builtin-download,\n")
    client.send(b"\r")
    if count > 99:
        client.expect(b"More than 99 choices")
        client.send(b"\r")
    elif count > 0:
        client.expect(b"Choose a File to Download")
        client.send(b"\r")
        client.expect(b"Choose a download method")
        client.send(b"\x07")
    client.expect(b"item")
    client.send(b"Q")
    assert client.wait() == 0


def test_removed_home(server, start_client, tmp_path):
    """The home directory can go away while the client shows its files."""
    home = tmp_path / "home"
    home.mkdir()
    (home / "file").write_bytes(b"x")
    server.menu((b"0item", b"/f"))
    server.items[b"/f"] = TEXT
    client = start_client(gopherrc=b"map: Text/plain,builtin-download,\n")
    client.send(b"\r")
    client.expect(b"Choose a File to Download")
    client.expect(b"[Cancel")
    (home / "file").unlink()
    (home / ".gopherrc").unlink()
    home.rmdir()
    client.send(b"\r")
    client.expect(b"Can't find the current directory")


def test_removed_directory(server, start_client, tmp_path):
    """A download needs the working directory.

    If getcwd() fails, the client shows an error and doesn't save the item
    in /tmp.
    """
    server.menu((b"0item", b"/item"))
    server.items[b"/item"] = TEXT
    (tmp_path / "sz").symlink_to("/bin/echo")
    client = start_client(PATH=f"{tmp_path}:{os.environ['PATH']}")
    (tmp_path / "cwd").rmdir()
    client.send(b"D")
    client.expect(b"Choose a download method")
    client.send(b"\r")
    client.expect(b"Can't find the current directory")
    client.send(b"\r")
    client.send(b"Q")
    assert client.wait() == 0
    assert b"/item" not in server.requests


@needs_utf8
@pytest.mark.skipif(not GOPHER_UTF8, reason="built without UTF-8 support")
@pytest.mark.parametrize("encoding", ["utf-8", "latin-1"])
def test_charset(download, prefix, encoding):
    """The name is in the character set of the locale."""
    name = prefix + "\u00e9"
    args = download(b"title", b"/" + name.encode(encoding), LC_ALL=UTF8)
    assert args == [name]
