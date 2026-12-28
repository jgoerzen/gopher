"""Tests for bookmarks in ~/.gopherrc that lack fields.

The file is local, but the user can edit it.  Build with AddressSanitizer to
catch reads of NULL that might not show otherwise.
"""
import pytest

FIELDS = {
    b"Type": b"0",
    b"Name": b"mark",
    b"Path": b"/f",
    b"Host": b"127.0.0.1",
}


def rc(server, omit):
    """Return an rc file with one bookmark that lacks the field omit."""
    fields = {**FIELDS, b"Port": b"%d" % server.port}
    del fields[omit]
    link = b"".join(b"%s=%s\n" % item for item in fields.items())
    return b"bookmarks:\n#\n" + link


@pytest.mark.parametrize("omit", [b"Name", b"Host", b"Type", b"Port"])
@pytest.mark.parametrize("keys", [b"", b"=", b"\r", b"s"])
def test_bookmark_without_field(server, start_client, omit, keys):
    """The client shows and uses a bookmark that lacks a field."""
    server.menu((b"0item", b"/i"))
    server.items[b"/f"] = b"text\r\n.\r\n"
    client = start_client(gopherrc=rc(server, omit))
    client.send(b"v")
    client.expect(b"Page: 1/1")
    client.send(keys)
    client.send(b"\x07\x07u")
    client.send(b"Q")
    assert client.wait() == 0
