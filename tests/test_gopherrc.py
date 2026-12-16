"""Tests for the file ~/.gopherrc."""
import os

import pytest

from test_input import define_type


@pytest.mark.parametrize("length", [
    20, 244, 245, 246, 255, 256, 500, 501, 502, 503, 512, 900])
def test_long_home(server, start_client, make_home, length):
    """HOME can have any length."""
    home = make_home(length)
    server.menu((b"0item", b"/f"))
    home.mkdir(parents=True)
    rcfile = home / ".gopherrc"
    rcfile.write_bytes(b"map: a/b,first,p\n")
    client = start_client(gopherrc=b"", HOME=str(home))
    # Change an option to save the file
    define_type(client, b"c/d", b"second", b"p")
    client.expect(b"Page: 1/1")
    client.send(b"Q")
    client.wait()
    lines = rcfile.read_bytes().splitlines()
    assert b"map: a/b,first,p" in lines
    assert b"map: c/d,second,p" in lines
    assert (home / ".gopherrc~").read_bytes() == b"map: a/b,first,p\n"


@pytest.fixture
def programs(tmp_path):
    """Install programs that record their name and arguments.

    Returns the PATH for the client, and a function that returns the lines
    that the programs wrote.
    """
    bindir = tmp_path / "bin"
    bindir.mkdir()
    out = tmp_path / "out"
    for name in ("one", "two"):
        (bindir / name).write_text(
            f"#!/bin/sh\nprintf '%s\\n' {name} \"$@\" > {out}\n")
        (bindir / name).chmod(0o755)
    return (f"{bindir}:{os.environ['PATH']}",
            lambda: out.read_text(encoding="ascii").splitlines())


def open_item(client):
    """Open an item and answer the warning."""
    client.send(b"\r")
    client.expect(b"[OK: Enter]")
    client.send(b"\r")


@pytest.mark.parametrize("gopherrc", [
    None, b"", b"map: Terminal/telnet,two %s,\nmap: Terminal/tn3270,two,\n"])
@pytest.mark.parametrize("kind, name", [
    (b"8", "GOPHER_TELNET"), (b"T", "GOPHER_TN3270")])
@pytest.mark.parametrize("value, args", [
    ("one", ["one", "host", "24"]),
    ("one -x", ["one", "-x", "host", "24"]),
    ("one %s -y", ["one", "host", "-y", "24"]),
])
def test_session_variable(server, start_client, programs, gopherrc, kind,
                          name, value, args):
    """The variable takes precedence over ~/.gopherrc."""
    path, ran = programs
    server.items[b"/"] = kind + b"Session\t\thost\t24\r\n.\r\n"
    client = start_client(gopherrc=gopherrc, PATH=path, **{name: value})
    open_item(client)
    client.expect(b"Press <RETURN> to continue")
    assert ran() == args


def test_html_variable(server, start_client, programs):
    """GOPHER_HTML is the command for HTML items."""
    path, ran = programs
    server.menu((b"hPage", b"/h"))
    client = start_client(gopherrc=b"map: text/html,two,\n", PATH=path,
                          GOPHER_HTML="one -x")
    open_item(client)
    client.expect(b"Page: 1/1")
    assert ran() == ["one", "-x",
                     f"gopher://127.0.0.1:{server.port}/h/h"]


@pytest.mark.parametrize("gopherrc, maps", [
    (b"map: text/plain,two %s -y &,two\n",
     [b"map: Text/plain,two %s -y &,one %s"]),
    (b"map: Text,|two,\n", [b"map: Text,|two,one %s"]),
    (b"", [b"map: Text/plain,builtin,one %s"]),
])
def test_printer_variable(server, start_client, tmp_path, gopherrc, maps):
    """GOPHER_PRINTER changes the print command but no display command."""
    server.menu((b"0item", b"/f"))
    client = start_client(gopherrc=gopherrc, GOPHER_PRINTER="one")
    # Change an option to save the file
    define_type(client, b"c/d", b"second", b"p")
    client.expect(b"Page: 1/1")
    client.send(b"Q")
    client.wait()
    lines = (tmp_path / "home/.gopherrc").read_bytes().splitlines()
    for line in maps:
        assert line in lines


NAMES = ("GOPHER_TELNET", "GOPHER_TN3270", "GOPHER_HTML", "GOPHER_PRINTER")


@pytest.mark.parametrize("names, value", [
    (NAMES, ""), (NAMES, "x" * 600), (NAMES, "one\ntwo"),
    # The print command is the last field, so it can have a comma
    (NAMES[:3], "one,two")])
def test_bad_variable(server, start_client, tmp_path, names, value):
    """The client ignores a value that won't go in a map: line."""
    server.menu((b"0item", b"/f"))
    saved = []
    for env in ({}, {name: value for name in names}):
        client = start_client(gopherrc=b"", **env)
        define_type(client, b"c/d", b"second", b"p")
        client.expect(b"Page: 1/1")
        client.send(b"Q")
        client.wait()
        saved.append((tmp_path / "home/.gopherrc").read_bytes())
    assert saved[0] == saved[1]
    # There's one warning for each variable
    for name in names:
        assert client.raw.count(b"the value of %s is" % name.encode()) == (
            1 if value else 0)


@pytest.mark.parametrize("option", ["-s", "-S"])
def test_secure_variable(server, start_client, programs, option):
    """The -s and -S options ignore the variables."""
    path, ran = programs
    server.items[b"/"] = b"8Session\t\thost\t24\r\n.\r\n"
    client = start_client(option,
                          gopherrc=b"map: Terminal/telnet,two %s,\n",
                          PATH=path, GOPHER_TELNET="one")
    open_item(client)
    client.expect(b"Press <RETURN> to continue")
    assert ran() == ["two", "host", "24"]


def test_pager_variable(server, start_client, programs):
    """PAGER doesn't replace the built-in pager."""
    path, _ = programs
    server.menu((b"0item", b"/f"))
    server.items[b"/f"] = b"text\r\n.\r\n"
    client = start_client(gopherrc=b"", PATH=path, PAGER="one")
    client.send(b"\r")
    client.expect(b"100%")
