"""Tests for memory leaks in the client.

LeakSanitizer writes a report when the client exits, so these are skipped
unless the build has AddressSanitizer.
"""
import pytest

from conftest import built_with
from test_input import ACCEPT, MODIFIABLE, READY, serve_admin

pytestmark = pytest.mark.skipif(not built_with(b"__asan_init"),
                                reason="needs AddressSanitizer")


@pytest.fixture
def leaks(tmp_path):
    """Return the client environment and a function to read leak reports."""
    log = tmp_path / "lsan"
    env = {"ASAN_OPTIONS": f"detect_leaks=1:log_path={log}"}

    def reports():
        return [p.read_text() for p in tmp_path.glob("lsan*")]

    return env, reports


@pytest.mark.parametrize("key", [b"o", b"w", b"f"])
def test_secure_commands(server, start_client, leaks, key):
    """A command that -s refuses frees what it allocated."""
    env, reports = leaks
    server.menu((b"0x", b"/x"))
    client = start_client("-s", **env)
    client.send(key)
    client.expect(b"not allowed")
    client.send(b"\r")
    client.send(b"Q")
    status = client.wait()
    assert reports() == []
    assert status == 0


def test_cancel_ftp(server, start_client, leaks):
    """Cancelling the dialog of the f command frees the answers."""
    env, reports = leaks
    server.menu((b"0x", b"/x"))
    client = start_client(**env)
    client.send(b"f")
    client.expect(b"anonymous FTP Server")
    client.send(b"\x07")
    client.expect(b"Page: 1/1")
    client.send(b"Q")
    status = client.wait()
    assert reports() == []
    assert status == 0


@pytest.mark.parametrize("keys, shown", [
    (b"\x07", b"Page: 1/1"),
    # The protocol is Ymodem and the file has no name
    (b" " + ACCEPT, b"You must supply a filename"),
    # The protocol is WRQ, which runs the command unxlink2
    (b" " * 5 + b"\t\tname" + ACCEPT, b"Upload failed, sorry"),
])
def test_upload(server, start_client, leaks, keys, shown):
    """The upload command frees its form."""
    env, reports = leaks
    server.menu((b"0item", b"/f"))
    server.items[b"/f"] = b"text\r\n.\r\n"
    client = start_client(gopherrc=b"map: text/plain,builtin-upload,\n",
                          **env)
    client.send(b"\r")
    client.expect(b"Save file as")
    client.expect(b"List Values")
    client.send(keys)
    client.expect(shown)
    if shown != b"Page: 1/1":
        client.send(b"\r")
        client.expect(b"Page: 1/1")
    client.send(b"Q")
    status = client.wait()
    assert reports() == []
    assert status == 0


@pytest.mark.parametrize("keys, shown", [
    (b"\x07", b"Page: 1/1"),
    (ACCEPT, b"Cannot send, no subject"),
    (b"\tsubject" + ACCEPT, b"Cannot send, message too small"),
])
def test_gripe(server, start_client, leaks, keys, shown):
    """The gripe command frees its form when it doesn't send anything."""
    env, reports = leaks
    if not built_with(MODIFIABLE):
        # There's no field for the address
        keys = keys.replace(b"\t", b"")
    serve_admin(server, b"a@host.example.com")
    client = start_client(**env)
    client.send(b"g")
    client.expect(b"Problem")
    client.expect(READY)
    client.send(keys)
    client.expect(shown)
    if shown != b"Page: 1/1":
        client.send(b"\r")
        client.expect(b"Page: 1/1")
    client.send(b"Q")
    status = client.wait()
    assert reports() == []
    assert status == 0
