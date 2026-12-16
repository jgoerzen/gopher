"""Tests for the command that saves an item to a file.

Build with AddressSanitizer to catch overflows that might not show otherwise.
"""
import os
import sys
import time

import pytest

from conftest import TIMEOUT

TEXT = b"line one\r\nline two\r\n"
SAVED = b"line one\nline two\n"
PROMPT = b"Save in file:"


def serve(server, title):
    """Serve a menu with one text file."""
    server.items[b"/f"] = TEXT + b".\r\n"
    server.menu((b"0" + title, b"/f"))


def save(client, name=None):
    """Save the current item, replacing the default name with name."""
    client.send(b"s")
    client.expect(PROMPT)
    client.expect(b"[Next field: TAB]")
    if name is not None:
        client.send(b"\x15" + name)
    client.send(b"\r")


def check_alive(client):
    """Check that the client still shows the menu."""
    client.expect(b"Page: 1/1")
    client.send(b"?")
    client.expect(b"Help")


@pytest.mark.parametrize(
    "length", [1, 49, 50, 51, 126, 127, 128, 129, 255, 256, 600, 1000])
def test_title_length(server, start_client, cwd, length):
    """The default name is the first 50 bytes of the title."""
    serve(server, b"T" * length)
    client = start_client()
    save(client)
    check_alive(client)
    assert (cwd / ("T" * min(length, 50))).read_bytes() == SAVED


@pytest.mark.parametrize("title, name", [
    (b"a b/c", "a-b-c"),
    (b".hidden", "_hidden"),
    (b"~nobody", "~nobody"),
    (b"~", "~"),
    (b"|id", "_id"),
])
def test_title_characters(server, start_client, cwd, title, name):
    """The title can't pick a directory, a user, or a command."""
    serve(server, title)
    client = start_client()
    save(client)
    check_alive(client)
    assert (cwd / name).read_bytes() == SAVED


def test_typed_name(server, start_client, cwd):
    """The user can replace the default name."""
    serve(server, b"Title")
    client = start_client()
    save(client, b"other")
    check_alive(client)
    assert (cwd / "other").read_bytes() == SAVED


def test_empty_name(server, start_client, cwd):
    """An empty name saves nothing."""
    serve(server, b"Title")
    client = start_client()
    save(client, b"")
    check_alive(client)
    assert list(cwd.iterdir()) == []


def test_long_typed_name(server, start_client, cwd):
    """The name can be more than 128 bytes on a wide terminal."""
    serve(server, b"Title")
    client = start_client(columns=300)
    save(client, b"n" * 200)
    check_alive(client)
    assert (cwd / ("n" * 200)).read_bytes() == SAVED


@pytest.mark.parametrize("length", [40, 126, 127, 245])
def test_home(server, start_client, make_home, length):
    """The name ~/file is in the home directory."""
    serve(server, b"Title")
    home = make_home(length)
    home.mkdir(parents=True)
    client = start_client(HOME=str(home))
    save(client, b"~/out")
    check_alive(client)
    assert (home / "out").read_bytes() == SAVED


def test_unknown_user(server, start_client, cwd):
    """The name ~user/file needs a user that exists."""
    serve(server, b"Title")
    client = start_client()
    save(client, b"~no-such-user/out")
    client.expect(b"No such user 'no-such-user'")
    client.send(b"\r")
    assert list(cwd.iterdir()) == []


def test_cannot_create(server, start_client):
    """The client shows an error for a file that it can't create."""
    serve(server, b"Title")
    client = start_client()
    save(client, b"missing/out")
    client.expect(b"Couldn't create 'missing/out'")


def test_cannot_create_long(server, start_client, make_home):
    """An error message with a long file name doesn't stop the client."""
    serve(server, b"Title")
    client = start_client(HOME=str(make_home(245)))
    save(client, b"~/out")
    client.expect(b"Gopher Error")
    client.expect(b"[OK: Enter]")
    client.send(b"\r")
    check_alive(client)


def test_secure_mode(server, start_client, cwd):
    """The -s option disables the command."""
    serve(server, b"Title")
    client = start_client("-s")
    client.send(b"s")
    client.expect(b"can't save files")
    assert list(cwd.iterdir()) == []


def text_save(server, start_client, cwd, data):
    """Return the file that the client saves for the text data."""
    server.menu((b"0Title", b"/f"))
    server.items[b"/f"] = data
    client = start_client()
    save(client)
    check_alive(client)
    return (cwd / "Title").read_bytes()


@pytest.mark.parametrize("length", [
    1, 1021, 1022, 1023, 1024, 1025, 2045, 2046, 2047, 5000])
def test_line_length(server, start_client, cwd, length):
    """A long line stays one line."""
    line = b"x" * length
    assert text_save(server, start_client, cwd,
                     b"a\r\n" + line + b"\r\nb\r\n.\r\n") == (
                         b"a\n" + line + b"\nb\n")


@pytest.mark.parametrize("data,wanted", [
    (b"", b""),
    (b".", b""),
    (b".\r\n", b""),
    (b"\r\n.\r\n", b"\n"),
    (b"no end", b"no end\n"),
    (b"a\r\n.\r\nb\r\n", b"a\n.\nb\n"),
    (b".\r\n.\r\n.\r\n", b".\n.\n"),
    (b"x" * 1022 + b".\r\n", b"x" * 1022 + b".\n"),
    (b"x" * 1022 + b".", b"x" * 1022 + b".\n"),
    (b"x" * 1021 + b"\r" + b"y\r\n.\r\n", b"x" * 1021 + b"\ry\n"),
])
def test_text_end(server, start_client, cwd, data, wanted):
    """The client removes a last line with just "." in it."""
    assert text_save(server, start_client, cwd, data) == wanted


def finish_command(client):
    """Answer the prompt after the command, and check the client."""
    client.expect(b"Press <RETURN> to continue")
    client.send(b"\r")
    check_alive(client)


@pytest.mark.parametrize("command, saved", [
    (b"|cat > out", SAVED),
    (b"| sed s/line/LINE/ | sort -r > out", b"LINE two\nLINE one\n"),
    (b"|true > out", b""),
])
def test_command(server, start_client, cwd, command, saved):
    """A name that starts with "|" is a shell command."""
    serve(server, b"Title")
    client = start_client()
    save(client, command)
    finish_command(client)
    assert (cwd / "out").read_bytes() == saved
    assert [p.name for p in cwd.iterdir()] == ["out"]


def test_command_output(server, start_client):
    """The terminal shows the output of the command."""
    serve(server, b"Title")
    client = start_client()
    save(client, b"|tr a-z A-Z")
    client.expect(b"LINE ONE\r\nLINE TWO\r\n")
    finish_command(client)


def test_command_fails(server, start_client):
    """The client keeps running if the command doesn't read the data."""
    serve(server, b"Title")
    server.items[b"/f"] = b"x" * 70 + b"\r\n"
    server.items[b"/f"] *= 5000
    client = start_client()
    save(client, b"|no-such-program-for-gopher")
    finish_command(client)


def test_command_viewed(server, start_client, cwd):
    """The pager sends the item that it shows to the command."""
    serve(server, b"Title")
    client = start_client()
    client.send(b"\r")
    client.expect(b"100%")
    save(client, b"|cat > out")
    client.expect(b"Press <RETURN> to continue")
    client.send(b"\r")
    client.expect(b"100%")
    client.send(b"u")
    check_alive(client)
    assert (cwd / "out").read_bytes() == SAVED


def test_command_fetch_fails(server, start_client, cwd):
    """The client doesn't run the command when the fetch fails.

    It doesn't remove a file with the name of the command either.
    """
    server.items[b"/"] = b"0Title\t/f\t127.0.0.1\t1\r\n.\r\n"
    (cwd / "touch").write_bytes(b"keep")
    client = start_client()
    save(client, b"|touch ran")
    client.expect(b"Connection failed: ")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    client.send(b"Q")
    assert client.wait() == 0
    assert [p.name for p in cwd.iterdir()] == ["touch"]


@pytest.mark.parametrize("option", ["-s", "-S"])
def test_command_secure(server, start_client, cwd, option):
    """The -s and -S options disable commands."""
    serve(server, b"Title")
    client = start_client(option, gopherrc=b"")
    client.send(b"s|touch ran\r")
    client.expect(b"save")
    client.drain(0.3)
    assert list(cwd.iterdir()) == []


def test_save_after_background(server, start_client, cwd):
    """Save an item while a background display command fetches it.

    The server sends part of the item and leaves the connection open, so the
    background process is stuck waiting and stays off the terminal.  The help
    file is text/plain too, so we can't use check_alive().
    """
    server.menu((b"0text", b"/f"))
    server.items[b"/f"] = b"line one\r\n"
    server.holds.add(b"/f")
    client = start_client(gopherrc=b"map: text/plain,true %s &,\n")
    client.send(b"\r")
    deadline = time.monotonic() + 10
    while b"/f" not in server.requests:
        assert time.monotonic() < deadline
        time.sleep(0.05)
    server.items[b"/f"] = TEXT + b".\r\n"
    server.holds.clear()
    save(client, b"out")
    client.expect(b"Page: 1/1")
    assert (cwd / "out").read_bytes() == SAVED
    client.send(b"Q")
    assert client.wait() == 0


LONG = b"line\r\n" * 5000


@pytest.mark.parametrize("kind", [b"0", b"9"])
@pytest.mark.parametrize("data", [b"line\r\n", LONG], ids=["short", "long"])
@pytest.mark.parametrize("name", [b"out", b"|cat > out"])
def test_disk_full(server, start_client, cwd, kind, data, name):
    """The client shows one error for a file that it can't write.

    It removes the file and doesn't run the command.
    """
    server.menu((kind + b"Title", b"/f"))
    server.items[b"/f"] = data + (b".\r\n" if kind == b"0" else b"")
    client = start_client(gopherrc=b"", filesize=3)
    save(client, name)
    client.expect(b"Problems Writing")
    client.send(b"\r")
    check_alive(client)
    assert list(cwd.iterdir()) == []


@pytest.mark.skipif(not os.path.exists("/dev/full"), reason="needs /dev/full")
@pytest.mark.parametrize("size", [1, 5000], ids=["short", "long"])
def test_disk_full_viewed(server, start_client, cwd, size):
    """Saving an item that the client already has checks for errors too.

    The client only removes regular files.
    """
    server.menu((b"0Title", b"/f"))
    server.items[b"/f"] = b"line\r\n" * size + b".\r\n"
    client = start_client(gopherrc=b"map: text/plain,builtin,\n")
    client.send(b"\r")
    client.expect(b"line")
    (cwd / "link").symlink_to("/dev/full")
    save(client, b"link")
    client.expect(b"Problems Writing")
    client.send(b"\r")
    # A second message would take this key
    client.send(b"u")
    client.expect(b"Page: 1/1")
    assert client.raw.count(b"Problems Writing") == 1
    assert (cwd / "link").is_symlink()


@pytest.mark.skipif(sys.platform != "linux",
                    reason="needs to know the size of the stdio buffer")
def test_write_error_stalled(server, start_client, cwd):
    """The client doesn't wait for more data after a write error."""
    size = os.stat("/dev/full").st_blksize
    (cwd / "link").symlink_to("/dev/full")
    server.menu((b"0Title", b"/f"))
    # The buffer of the file fills up in the last line, or earlier
    server.items[b"/f"] = b"line\r\n" * (size // 5 + 1)
    server.holds.add(b"/f")
    client = start_client()
    save(client, b"link")
    start = time.monotonic()
    client.expect(b"Problems Writing")
    # The server closes the connection after TIMEOUT
    assert time.monotonic() - start < TIMEOUT / 2
    client.send(b"\r")
    client.expect(b"Page: 1/1")
