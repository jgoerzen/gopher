"""Tests for the r command, which goes to the root menu of a server."""
import socket

import pytest

# Item types that might not point to a Gopher server
NOT_GOPHER = [b"8", b"T", b"2", b"3", b"i"]


def closed_port():
    """Return a port on 127.0.0.1 that nothing listens on."""
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


@pytest.mark.parametrize("itemtype", NOT_GOPHER)
def test_root_of_parent(server, start_client, itemtype):
    """For non-Gopher items, r goes to the current menu's root menu."""
    port = closed_port()
    server.menu((b"1sub", b"/sub"))
    server.items[b""] = server.items[b"/"]
    server.items[b"/sub"] = (
        b"%sitem\tuser\t127.0.0.1\t%d\r\n.\r\n" % (itemtype, port))
    client = start_client()
    client.send(b"\r")
    client.expect(b"item")
    client.expect(b"Page: 1/1")
    client.send(b"r")
    client.expect(b"Root menu: 127.0.0.1")
    client.expect(b"sub")
    client.expect(b"Page: 1/1")
    assert server.requests == [b"/", b"/sub", b""]


def test_root_of_item(server, start_client):
    """For a menu item, r goes to the root menu of the server of the item."""
    server.menu((b"1sub", b"/sub"))
    server.items[b""] = server.items[b"/"]
    server.items[b"/sub"] = (
        b"1other\t/o\t127.0.0.1\t%d\r\n.\r\n" % server.port)
    client = start_client()
    client.send(b"\r")
    client.expect(b"other")
    client.expect(b"Page: 1/1")
    client.send(b"r")
    client.expect(b"Root menu: 127.0.0.1")
    client.expect(b"Page: 1/1")
    assert server.requests == [b"/", b"/sub", b""]


@pytest.mark.parametrize("itemtype", [b"1", b"0"])
def test_root_at_top(server, start_client, itemtype):
    """r works in the first menu."""
    server.menu((itemtype + b"other", b"/o"))
    server.items[b""] = server.items[b"/"]
    client = start_client()
    client.send(b"r")
    client.expect(b"Root menu: 127.0.0.1")
    client.expect(b"Page: 1/1")
    assert server.requests == [b"/", b""]
