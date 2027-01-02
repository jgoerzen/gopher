"""Tests for external commands and general client commands and dialogs.

Build with AddressSanitizer to catch overflows that might not show otherwise.
"""
import os
import signal
import urllib.parse

import pytest

from conftest import LATIN1_ENV, latin1_shown, needs_latin1_env

# Record the arguments
PROGRAM = """#!/bin/sh
printf '%s\\n' "$@" > "$OUT"
"""


@pytest.fixture
def tools(tmp_path):
    """Install programs that record their arguments.

    Returns the environment for the client.
    """
    bindir = tmp_path / "bin"
    bindir.mkdir()
    for name in ("telnet", "tn3270", "viewer"):
        (bindir / name).write_text(PROGRAM)
        (bindir / name).chmod(0o755)
    return {"PATH": f"{bindir}:{os.environ['PATH']}",
            "OUT": str(tmp_path / "args")}


def arguments(env):
    """Return the arguments of the program that ran."""
    with open(env["OUT"], encoding="ascii") as args:
        return args.read().split("\n")[:-1]


def serve_session(server, kind, host, port, user=b""):
    """Serve a menu with one telnet or tn3270 item."""
    server.items[b"/"] = b"%sSession\t%s\t%s\t%d\r\n.\r\n" % (
        kind, user, host, port)


def open_session(client):
    """Open the telnet or tn3270 item."""
    client.send(b"\r")
    client.expect(b"[OK: Enter]")
    client.send(b"\r")
    client.expect(b"Press <RETURN> to continue")
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("kind", [b"8", b"T"])
@pytest.mark.parametrize(
    "length", [1, 40, 41, 115, 116, 120, 121, 127, 128, 255, 256, 512, 950])
def test_host_length(server, start_client, tools, kind, length):
    """The program gets the whole host name and the port."""
    host = b"h" * length
    serve_session(server, kind, host, 65535)
    client = start_client(**tools)
    open_session(client)
    assert arguments(tools) == [host.decode(), "65535"]


@pytest.mark.parametrize("port, args", [
    (0, ["host"]), (23, ["host"]), (24, ["host", "24"]),
    (2147483647, ["host", "2147483647"])])
def test_port(server, start_client, tools, port, args):
    """The command has the port when it isn't the default port."""
    serve_session(server, b"8", b"host", port)
    client = start_client(**tools)
    open_session(client)
    assert arguments(tools) == args


def test_long_user(server, start_client, tools):
    """The client shows the start of a long account name."""
    serve_session(server, b"8", b"host", 23, b"u" * 900)
    client = start_client(**tools)
    client.send(b"\r")
    client.expect(b'account name "' + b"u" * 40 + b'"')


@pytest.mark.parametrize("command, args", [
    (b"telnet %s", ["host", "70"]),
    (b"telnet", ["70"]),
    (b"telnet %s %s", ["host", "host", "70"]),
    (b"telnet 100% %d %%s %", ["100%", "%d", "%host", "%", "70"]),
])
def test_substitution(server, start_client, tools, command, args):
    """The host name replaces each %s, and the rest isn't changed."""
    serve_session(server, b"8", b"host", 70)
    client = start_client(
        gopherrc=b"map: Terminal/telnet," + command + b",\n", **tools)
    open_session(client)
    assert arguments(tools) == args


def test_long_command(server, start_client, tools):
    """The command can have a long host name more than once."""
    serve_session(server, b"8", b"h" * 900, 70)
    client = start_client(
        gopherrc=b"map: Terminal/telnet,telnet %s %s %s %s,\n", **tools)
    open_session(client)
    assert arguments(tools) == ["h" * 900] * 4 + ["70"]


@pytest.mark.parametrize("length", [1, 100, 120, 150, 200, 450])
def test_image_command(server, start_client, tools, length):
    """A command in ~/.gopherrc can fill the line."""
    option = b"o" * length
    server.menu((b"IImage", b"/i"))
    server.items[b"/i"] = b"image"
    client = start_client(
        gopherrc=b"map: Image,viewer " + option + b" %s,\n", **tools)
    client.send(b"\r")
    client.expect(b"Press <RETURN> to continue")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    args = arguments(tools)
    assert len(args) == 2
    assert args[0] == option.decode()


HTML = b"map: text/html,viewer,\n"


def open_html(client):
    """Open the HTML item."""
    client.send(b"\r")
    client.expect(b"[OK: Enter]")
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("length", [1, 190, 220, 255, 256, 600, 950])
@pytest.mark.parametrize("char", [b"p", b" ", b'"', b"\xc3"])
def test_html_selector(server, start_client, tools, length, char):
    """The browser gets one argument with the whole URL."""
    selector = b"/" + char * length
    server.menu((b"hPage", selector))
    client = start_client(gopherrc=HTML, **tools)
    open_html(client)
    args = arguments(tools)
    assert len(args) == 1
    assert args[0].startswith(f"gopher://127.0.0.1:{server.port}/h")
    assert urllib.parse.unquote_to_bytes(
        args[0].split("/h", 1)[1]) == selector


def serve_url(server, url):
    """Serve an HTML item with a URL from the server."""
    server.items[b"/"] = b"hPage\t/h\t127.0.0.1\t%d\t+\r\n.\r\n" % (
        server.port)
    server.items[b"/h"] = (
        b"+-2\r\n+INFO: hPage\t/h\t127.0.0.1\t%d\t+\r\n"
        b"+URL:\r\n %s\r\n" % (server.port, url))


def load_attributes(client):
    """Make the client get the attributes of the item."""
    client.send(b"=")
    client.expect(b"Link Info")
    client.send(b"q")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("url, arg", [
    (b"http://h/a", "http://h/a"),
    (b'http://h/" -x "', "http://h/%22 -x %22"),
    (b"http://h/a\\", "http://h/a\\"),
    (b"http://h/%s", "http://h/%s"),
])
def test_server_url(server, start_client, tools, url, arg):
    """A URL from the server is one argument."""
    serve_url(server, url)
    client = start_client(gopherrc=HTML, **tools)
    load_attributes(client)
    open_html(client)
    assert arguments(tools) == [arg]


def test_server_url_option(server, start_client, tools):
    """A URL from the server isn't taken as an option."""
    serve_url(server, b"-x")
    client = start_client(gopherrc=HTML, **tools)
    load_attributes(client)
    client.send(b"\r")
    client.expect(b"The URL is not valid")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    assert not os.path.exists(tools["OUT"])


@pytest.mark.parametrize("host", [
    b"-l", b"-n/tmp/x", b"-n /tmp/x host", b"host -x", b"", b" ", b" host",
    b'"host"', b"'-x'", b"\\-x", b"host\\", b"a/b", b"\xc3\xa9",
])
@pytest.mark.parametrize("kind", [b"8", b"T"])
def test_bad_host(server, start_client, tools, kind, host):
    """The client refuses a host name that could change the command."""
    serve_session(server, kind, host, 24)
    client = start_client("-s", **tools)
    client.send(b"\r")
    client.expect(b"The host name is not valid")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    assert not os.path.exists(tools["OUT"])


@pytest.mark.parametrize("host", [
    b"host.example.com", b"a-b_c", b"192.0.2.1", b"2001:db8::1",
    b"fe80::1%eth0", b"HOST9.", b"%s",
])
def test_good_host(server, start_client, tools, host):
    """The client accepts names and addresses."""
    serve_session(server, b"8", host, 24)
    client = start_client(**tools)
    open_session(client)
    assert arguments(tools) == [host.decode(), "24"]


def test_extra_data(server, start_client):
    """Data after the end of a menu doesn't end up in the next one."""
    server.menu((b"1menu", b"/1"))
    server.items[b"/"] += b"0wrong\t/w\t127.0.0.1\t1\r\n.\r\n"
    server.items[b"/1"] = b"0right\t/r\t127.0.0.1\t1\r\n.\r\n"
    client = start_client()
    client.send(b"\r")
    client.expect(b"-->")
    client.expect(b"right")


@pytest.mark.parametrize("reply", [
    b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t1\t+\r\n+VIEWS:\r\n Text/plain:\r\n",
    b"--1\r\n1 sorry\r\n.\r\n", b""])
def test_descriptors(server, start_client, reply):
    """The client closes each connection."""
    server.items[b"/"] = (
        b"0item\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port)
    server.items[b"/f"] = reply
    client = start_client()
    path = f"/proc/{client.proc.pid}/fd"
    if not os.path.isdir(path):
        pytest.skip("this system has no list of descriptors in /proc")
    before = len(os.listdir(path))
    for _ in range(3):
        client.send(b"=")
        client.expect(b"Link Info")
        client.expect(b"100%")
        client.send(b"u")
        client.expect(b"Page: 1/1")
    assert len(os.listdir(path)) == before


def test_fetch_error(server, start_client):
    """The client closes the connection when a Gopher+ fetch fails.

    The request for the attributes works, and the fetch after it doesn't.
    """
    server.items[b"/"] = (
        b"0item\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port)
    server.items[b"/f\t!"] = (
        b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t%d\t+\r\n"
        b"+VIEWS:\r\n Text/plain: <1k>\r\n" % server.port)
    server.items[b"/f"] = b"--1\r\n1 sorry\r\n.\r\n"
    client = start_client()
    path = f"/proc/{client.proc.pid}/fd"
    if not os.path.isdir(path):
        pytest.skip("this system has no list of descriptors in /proc")
    before = len(os.listdir(path))
    for _ in range(3):
        client.send(b"\r")
        client.expect(b"sorry")
        client.send(b"\r")
        client.expect(b"Page: 1/1")
    assert len(os.listdir(path)) == before


def test_deep_menus(server, start_client):
    """The client can go through any number of menus and back."""
    depth = 70
    server.menu((b"1to1", b"/1"))
    for i in range(1, depth):
        server.items[b"/%d" % i] = (
            b"1to%d\t/%d\t127.0.0.1\t%d\r\n.\r\n" % (i + 1, i + 1,
                                                     server.port))
    client = start_client()
    for i in range(1, depth):
        client.send(b"\r")
        client.expect(b"to%d" % (i + 1))
        client.expect(b"Page: 1/1")
    for i in range(depth - 1, 0, -1):
        client.send(b"u")
        client.expect(b"to%d" % i)
        client.expect(b"Page: 1/1")


@pytest.mark.parametrize("columns", [20, 21, 25, 80])
@pytest.mark.parametrize("item_type", [b"0", b"1", b"7", b"8", b"9", b"g"])
def test_title_width(server, start_client, columns, item_type):
    """Long titles work on a narrow terminal."""
    server.menu((item_type + b"T" * 300, b"/1"), (item_type, b"/2"),
                (item_type + b"a/" + b"U" * 1000, b"/3"),
                (item_type + b"/" * 1000, b"/4"), (b"0last", b"/5"))
    client = start_client(columns=columns)
    client.send(b"j" * 4)
    client.send(b"Q")
    assert client.wait() == 0


def test_connection_refused(server, start_client):
    """The client shows why a connection failed."""
    server.items[b"/"] = b"1menu\t/m\t127.0.0.1\t1\r\n.\r\n"
    client = start_client()
    client.send(b"\r")
    client.expect(b"Cannot connect to host 127.0.0.1, port 1")
    client.expect(b"Connection failed: ")


@pytest.mark.parametrize("lines", [
    b"-200", b"-200:", b"-200:1", b"-300", b"-3", b"-", b"3", b"300", b"500:",
    b"", b"-200:1:a:b", b"2"])
def test_cso_short_lines(server, start_client, lines):
    """A short line from a CSO server ends at its end."""
    server.menu((b"2CSO", b""))
    server.items[b"fields"] = b"-200:1:name:max Lookup\r\n200:Ok\r\n"
    server.items[b"query name=x "] = (
        b"-200:1:STALE: STALE text\r\n" + lines + b"\r\n200:Ok.\r\n")
    client = start_client()
    client.send(b"\r")
    client.expect(b"[Next field: TAB]")
    client.send(b"x\r")
    client.expect(b"STALE")
    client.expect(b"100%")


@pytest.mark.parametrize("views", [
    [b"Text/plain: <1k>", b"image/gif: <2k>"],
    [b"image/gif: <2k>", b"Text/plain En_US: <1k>"],
    [b"Text/plain:: <1k>", b"image/gif:: <2k>"], [b":: <1k>", b":: <1k>"]])
def test_views_without_language(server, start_client, views):
    """A view doesn't need a language."""
    server.items[b"/"] = (
        b"0item\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port)
    server.items[b"/f"] = (
        b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t%d\t+\r\n+VIEWS:\r\n" %
        server.port + b"".join(b" " + view + b"\r\n" for view in views))
    client = start_client()
    client.send(b"=")
    client.expect(b"100%")
    client.send(b"u")
    client.expect(b"Page: 1/1")
    client.send(b"\r")
    client.expect(b"Choose a document type")
    client.send(b"\x07")
    client.expect(b"Page: 1/1")


def test_typeahead(server, start_client, tmp_path):
    """A key typed while telnet runs doesn't answer the prompt after it."""
    started = tmp_path / "started"
    bindir = tmp_path / "bin"
    bindir.mkdir()
    (bindir / "telnet").write_text(f"#!/bin/sh\ntouch {started}\nsleep 1\n")
    (bindir / "telnet").chmod(0o755)
    serve_session(server, b"8", b"host.example.com", 23)
    client = start_client(PATH=f"{bindir}:{os.environ['PATH']}")
    client.send(b"\r")
    client.expect(b"[OK: Enter]")
    client.send(b"\r")
    while not started.exists():
        client.drain()
    client.send(b"\r")
    client.expect(b"Press <RETURN> to continue")
    client.drain(0.5)
    assert b"Page: 1/1" not in client.seen
    client.send(b"\r")
    client.expect(b"Page: 1/1")


def test_typeahead_viewer(server, start_client, tmp_path):
    """A key typed while a viewer runs doesn't answer the prompt after it."""
    started = tmp_path / "started"
    viewer = tmp_path / "viewer"
    viewer.write_text(f"#!/bin/sh\ntouch {started}\nsleep 1\n")
    viewer.chmod(0o755)
    server.menu((b"0text", b"/f"))
    server.items[b"/f"] = b"line\r\n.\r\n"
    client = start_client(gopherrc=b"map: text/plain,%s %%s,\n"
                          % bytes(viewer))
    client.send(b"\r")
    while not started.exists():
        client.drain()
    client.send(b"\r")
    client.expect(b"Press <RETURN> to continue")
    client.drain(0.5)
    assert b"Page: 1/1" not in client.seen
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@needs_latin1_env
def test_latin1_dialog(server, start_client):
    """A byte above 127 in a long dialog line shows without attributes."""
    server.items[b"/"] = (
        b"0item\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port)
    server.items[b"/f\t!"] = (
        b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t%d\t+\r\n"
        b"+VIEWS:\r\n Text/plain: <1k>\r\n" % server.port)
    server.items[b"/f"] = b"--1\r\nab" + b"\xe9" * 100 + b"\r\n.\r\n"
    client = start_client(**LATIN1_ENV)
    client.raw = b""
    client.send(b"\r")
    client.expect(b"[OK: Enter]")
    assert latin1_shown(client.raw, b"ab", 20)
    client.send(b"\r")
    client.expect(b"Page: 1/1")


def test_long_dialog(server, start_client):
    """A message line that's wider than the screen is cut to fit."""
    server.items[b"/"] = (
        b"0item\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port)
    server.items[b"/f\t!"] = (
        b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t%d\t+\r\n"
        b"+VIEWS:\r\n Text/plain: <1k>\r\n" % server.port)
    server.items[b"/f"] = b"--1\r\nstart" + b"x" * 100 + b"\r\n.\r\n"
    client = start_client()
    client.send(b"\r")
    client.expect(b"start" + b"x" * 67)
    client.send(b"\r")
    client.expect(b"Page: 1/1")


def test_sigchld_ignored(server, start_client, tools):
    """The client can run a command even if its parent ignores SIGCHLD."""
    server.menu((b"IImage", b"/i"))
    server.items[b"/i"] = b"image"
    old = signal.signal(signal.SIGCHLD, signal.SIG_IGN)
    try:
        client = start_client(gopherrc=b"map: Image,viewer %s,\n", **tools)
    finally:
        signal.signal(signal.SIGCHLD, old)
    client.send(b"\r")
    client.expect(b"Press <RETURN> to continue")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    assert len(arguments(tools)) == 1
