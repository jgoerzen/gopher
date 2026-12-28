"""Tests for the command that saves a menu to a file.

Build with AddressSanitizer to catch overflows that might not show otherwise.
"""
import pytest

PROMPT = b"Save list of items in file:"


def save_list(client, name):
    """Save the current menu to name."""
    client.send(b"S")
    client.expect(PROMPT)
    client.expect(b"[Next field: TAB]")
    client.send(name + b"\r")


def check_alive(client):
    """Check that the client still shows the menu."""
    client.expect(b"Page: 1/1")
    client.send(b"?")
    client.expect(b"Help")


def open_menu(server, client, title, *lines):
    """Open a menu named title that has lines as items."""
    server.items[b"/m"] = b"".join(
        b"0%s\t/f\t127.0.0.1\t%d\r\n" % (line, server.port)
        for line in lines) + b".\r\n"
    client.send(b"\r")
    if lines:
        client.expect(lines[0][:20])
        client.expect(b"Page: 1/1")


@pytest.mark.parametrize(
    "length", [1, 121, 122, 123, 124, 125, 126, 127, 128, 255, 256, 1000])
def test_title_lengths(server, start_client, cwd, length):
    """The file has the whole menu title and the whole item titles."""
    title = b"M" * length
    items = [b"first", b"T" * length, b"last"]
    server.menu((b"1" + title, b"/m"))
    client = start_client()
    open_menu(server, client, title, *items)
    save_list(client, b"out")
    check_alive(client)
    assert (cwd / "out").read_bytes() == (
        b"  " + title + b"\n\n" + b"\n".join(items) + b"\n")


def test_format_characters(server, start_client, cwd):
    """A percent sign in a title isn't special."""
    server.menu((b"1%s%n", b"/m"))
    client = start_client()
    open_menu(server, client, b"%s%n", b"100%s%n")
    save_list(client, b"out")
    check_alive(client)
    assert (cwd / "out").read_bytes() == b"  %s%n\n\n100%s%n\n"


@pytest.mark.parametrize("length", [1, 100, 200])
def test_search_string(server, start_client, cwd, length):
    """The search string is on the line after the title."""
    words = b"w" * length
    server.menu((b"7Find", b"/m"))
    server.items[b"/m"] = (
        b"0hit\t/f\t127.0.0.1\t%d\r\n.\r\n" % server.port)
    client = start_client(columns=300)
    client.send(b"\r")
    client.expect(b"[Next field: TAB]")
    client.send(words + b"\r")
    client.expect(b"hit")
    client.expect(b"Page: 1/1")
    save_list(client, b"out")
    check_alive(client)
    data = (cwd / "out").read_bytes()
    assert data.startswith(b"  Find")
    assert b"\n" + words in data
    assert data.endswith(b"\n\nhit\n")


def test_empty_name(server, start_client, cwd):
    """An empty name saves nothing."""
    server.menu((b"0item", b"/f"))
    client = start_client()
    save_list(client, b"")
    check_alive(client)
    assert list(cwd.iterdir()) == []


def test_long_name(server, start_client, cwd):
    """The name can be more than 128 bytes on a wide terminal."""
    server.menu((b"0item", b"/f"))
    client = start_client(columns=300)
    save_list(client, b"n" * 200)
    check_alive(client)
    assert (cwd / ("n" * 200)).read_bytes().endswith(b"\n\nitem\n")


@pytest.mark.parametrize("command, saved", [
    (b"|cat > out", b"\n\nitem\n"),
    (b"|grep -c . > out", b"2\n"),
])
def test_command(server, start_client, cwd, command, saved):
    """A name that starts with "|" is a shell command."""
    server.menu((b"0item", b"/f"))
    client = start_client()
    save_list(client, command)
    client.expect(b"Press <RETURN> to continue")
    client.send(b"\r")
    check_alive(client)
    assert (cwd / "out").read_bytes().endswith(saved)


@pytest.mark.parametrize("length", [40, 126, 127, 245])
def test_home(server, start_client, make_home, length):
    """The name ~/file is in the home directory."""
    server.menu((b"0item", b"/f"))
    home = make_home(length)
    home.mkdir(parents=True)
    client = start_client(HOME=str(home))
    save_list(client, b"~/out")
    check_alive(client)
    assert (home / "out").read_bytes().endswith(b"\n\nitem\n")


def test_tilde_without_slash(server, start_client, cwd):
    """The name ~name is a file in the current directory."""
    server.menu((b"0item", b"/f"))
    client = start_client()
    save_list(client, b"~nobody")
    check_alive(client)
    assert (cwd / "~nobody").read_bytes().endswith(b"\n\nitem\n")


def test_unknown_user(server, start_client, cwd):
    """The name ~user/file needs a user that exists."""
    server.menu((b"0item", b"/f"))
    client = start_client()
    save_list(client, b"~no-such-user/out")
    client.expect(b"No such user 'no-such-user'")
    assert list(cwd.iterdir()) == []


def test_cannot_create(server, start_client):
    """An error message with a long file name doesn't stop the client."""
    server.menu((b"0item", b"/f"))
    client = start_client(columns=300)
    save_list(client, b"missing/" + b"n" * 200)
    client.expect(b"Couldn't create 'missing/")
    client.expect(b"[OK: Enter]")
    client.send(b"\r")
    check_alive(client)


def test_secure_mode(server, start_client, cwd):
    """The -s option disables the command."""
    server.menu((b"0item", b"/f"))
    client = start_client("-s")
    client.send(b"S")
    client.expect(b"can't save files")
    assert list(cwd.iterdir()) == []


@pytest.mark.parametrize("count", [1, 10])
@pytest.mark.parametrize("name", [b"out", b"|cat > out"])
def test_disk_full(server, start_client, cwd, count, name):
    """The client shows one error for a file that it can't write."""
    server.menu((b"1menu", b"/m"))
    client = start_client(gopherrc=b"", filesize=3)
    open_menu(server, client, b"menu", *[b"T" * 1000] * count)
    save_list(client, name)
    client.expect(b"Problems Writing")
    client.send(b"\r")
    client.expect(b"Page: 1/")
    client.send(b"?")
    client.expect(b"Help")
    assert list(cwd.iterdir()) == []
