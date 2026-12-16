"""Tests for more than one server on the command line."""
import socket

import pytest

from conftest import Client

NOTHING = b"Nothing received for main menu"


@pytest.fixture
def closed_ports():
    """Return three ports that refuse connections.

    Close the sockets first, since NetBSD and OpenBSD don't answer at all on a
    port that's bound but not listening.
    """
    socks = [socket.socket() for _ in range(3)]
    for sock in socks:
        sock.bind(("127.0.0.1", 0))
    ports = [str(sock.getsockname()[1]) for sock in socks]
    for sock in socks:
        sock.close()
    return ports


@pytest.fixture
def closed_port(closed_ports):
    """Return a port that refuses connections."""
    return closed_ports[0]


@pytest.fixture
def run(tmp_path):
    """Return a function that runs the client with only these arguments."""
    clients = []
    home = tmp_path / "home"
    home.mkdir()
    (home / ".gopherrc").write_bytes(b"")

    def start(*args):
        client = Client(args, str(tmp_path), {"HOME": str(home)})
        clients.append(client)
        return client

    yield start
    for client in clients:
        client.close()


def dismiss(client, port):
    """Close the dialog that says that we can't connect to this port.

    The client beeps before it draws the dialog.  curses only writes what's
    different from the last dialog, so ask for the whole screen with ^L.
    """
    client.expect(b"\x07")
    client.send(b"\x0c")
    client.expect(b"Cannot connect to host 127.0.0.1, port %s."
                  % port.encode())
    client.expect(b"[OK: Enter]")
    client.send(b"\r")


@pytest.mark.parametrize("attempt", range(6))
def test_first_host(server, closed_port, run, attempt):
    """The client always starts with the first server."""
    server.menu((b"0first", b"/f"))
    client = run("-p", "/", "127.0.0.1", str(server.port),
                 "127.0.0.1", closed_port)
    client.expect(b"first")
    client.expect(b"Page: 1/1")
    assert b"Cannot connect" not in client.raw


@pytest.mark.parametrize("failures", [1, 2, 3])
def test_next_host(server, closed_ports, run, failures):
    """If a server doesn't answer, the client tries the next one."""
    server.menu((b"0found", b"/f"))
    args = []
    for port in closed_ports[:failures]:
        args += ["127.0.0.1", port]
    client = run("-p", "/", *args, "127.0.0.1", str(server.port))
    for port in closed_ports[:failures]:
        dismiss(client, port)
    client.expect(b"found")
    client.expect(b"Page: 1/1")
    assert server.requests == [b"/"]


def test_default_title(server, closed_port, run):
    """The default title names the server that answered."""
    server.menu((b"0found", b"/f"))
    client = run("-p", "/", "127.0.0.1", closed_port,
                 "localhost", str(server.port))
    dismiss(client, closed_port)
    client.expect(b"Home Gopher server: localhost")


def test_title_option(server, closed_port, run):
    """The title from -t applies to each server."""
    server.menu((b"0found", b"/f"))
    client = run("-p", "/", "-t", "My title", "127.0.0.1", closed_port,
                 "localhost", str(server.port))
    dismiss(client, closed_port)
    client.expect(b"My title")
    client.expect(b"found")
    assert b"Home Gopher server" not in client.raw


def test_empty_menu(server, closed_port, run):
    """The client also goes on if a server has nothing in its menu."""
    server.items[b"/"] = b".\r\n"
    client = run("-p", "/", "127.0.0.1", str(server.port),
                 "127.0.0.1", closed_port)
    client.expect(b"Nothing available.")
    client.expect(b"[OK: Enter]")
    client.send(b"\r")
    dismiss(client, closed_port)
    client.expect(NOTHING)


def test_all_fail(closed_ports, run):
    """If no server answers, the client says so and exits."""
    client = run("-p", "/", "127.0.0.1", closed_ports[0],
                 "127.0.0.1", closed_ports[1])
    dismiss(client, closed_ports[0])
    dismiss(client, closed_ports[1])
    client.expect(NOTHING)
    assert client.wait() == 1


def test_one_host_fails(closed_port, run):
    """The same goes for a single server."""
    client = run("-p", "/", "127.0.0.1", closed_port)
    dismiss(client, closed_port)
    client.expect(NOTHING)
    assert client.wait() == 1


def test_no_second_port(closed_port, run):
    """The port of a later server is 70 if it isn't given."""
    client = run("-p", "/", "127.0.0.1", closed_port, "127.0.0.1")
    dismiss(client, closed_port)
    client.expect(b"127.0.0.1, port 70.")


def test_search(server, closed_port, run):
    """The search words from -i go to the next server too."""
    server.items[b"/s"] = (b"0result\t/r\t127.0.0.1\t%d\r\n.\r\n"
                           % server.port)
    client = run("-p", "/s", "-T", "7", "-i", "words",
                 "127.0.0.1", closed_port, "127.0.0.1", str(server.port))
    dismiss(client, closed_port)
    client.expect(b"result")
    assert server.lines == [b"/s\twords"]


def test_document(server, closed_port, run):
    """A document comes from the first server, and then the client exits."""
    server.items[b"/d"] = b"some text\r\n.\r\n"
    client = run("-p", "/d", "-T", "0", "127.0.0.1", str(server.port),
                 "127.0.0.1", closed_port)
    client.expect(b"some text")
    client.send(b"q")
    assert client.wait() == 0


def test_url(server, closed_port, run):
    """A later server gets the selector of a URL."""
    server.items[b"/u"] = (b"0found\t/f\t127.0.0.1\t%d\r\n.\r\n"
                           % server.port)
    client = run("gopher://127.0.0.1:%s/1/u" % closed_port, closed_port,
                 "127.0.0.1", str(server.port))
    dismiss(client, closed_port)
    client.expect(b"found")
    assert server.requests == [b"/u"]
