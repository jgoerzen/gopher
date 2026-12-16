"""Tests for the form of a CSO item.

Build with AddressSanitizer to catch overflows that might not show otherwise.
"""
import pytest

ACCEPT = b"\x18"
CANCEL = b"\x07"


def cso(server, *lines):
    """Set a menu with a CSO item whose server sends the given fields."""
    server.menu((b"2CSO", b""))
    server.items[b"fields"] = b"".join(
        line + b"\r\n" for line in lines) + b"200:Ok.\r\n"


def field(name):
    """Return the line for a field."""
    return b"-200:1:" + name + b":max 64 Indexed Lookup"


@pytest.mark.parametrize("count", [1, 2, 48, 49, 50, 51, 300])
def test_cso_fields(server, start_client, count):
    """A CSO server can have many fields."""
    cso(server, *[field(b"f%d" % i) for i in range(count)], field(b"name"))
    query = b"query name=one name=two f0=three "
    server.items[query] = b"-200:1: found\r\n200:Ok.\r\n"
    client = start_client()
    client.send(b"\r")
    client.expect(b"[Next field: TAB]")
    client.send(b"one  two" + b"\t" * count + b"three" + ACCEPT)
    client.expect(b"found")
    client.send(b"u")
    client.expect(b"[Next field: TAB]")
    client.send(CANCEL)
    client.expect(b"Page: 1/1")
    assert query in server.requests


@pytest.mark.parametrize("line", [
    b"Lookup", b"Lookup:", b":Lookup", b"a:Lookup", b"::Lookup",
    b"-200:1::Lookup"])
def test_cso_bad_field(server, start_client, line):
    """The client ignores a line with no field name."""
    cso(server, line, field(b"name"), line)
    client = start_client()
    client.send(b"\r")
    client.expect(b"name")
    client.expect(b"[Next field: TAB]")
    client.send(CANCEL)
    client.expect(b"Page: 1/1")


def test_cso_no_fields(server, start_client):
    """A server without fields doesn't stop the client."""
    cso(server)
    client = start_client()
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("length", [100, 490, 500, 512, 900])
def test_cso_long_query(server, start_client, length):
    """A query can be long."""
    name = b"n" * length
    cso(server, field(name))
    query = b"query " + (name + b"=w ") * 20
    server.items[query] = b"-200:1: found\r\n200:Ok.\r\n"
    client = start_client(columns=80)
    client.send(b"\r")
    client.expect(b"CSO")
    client.send(b" ".join([b"w"] * 20) + ACCEPT)
    client.expect(b"found")
    assert query in server.requests
