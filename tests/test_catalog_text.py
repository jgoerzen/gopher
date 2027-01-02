"""Tests for messages from a catalog in the character set of the locale."""
import shutil
import subprocess

import pytest

from conftest import (GOPHER_UTF8, LATIN1, UTF8, built_with, needs_latin1,
                      needs_utf8)
from test_hostset import settle

pytestmark = [
    pytest.mark.skipif(not GOPHER_UTF8,
                       reason="built without UTF-8 support"),
    pytest.mark.skipif(not built_with(b"gophernls"),
                       reason="built without --enable-locale"),
    pytest.mark.skipif(shutil.which("gencat") is None, reason="no gencat"),
]


@pytest.fixture
def catalog(tmp_path):
    """Return a function that makes a catalog and the NLSPATH for it."""
    def make(encoding):
        text = "caf\u00e9".encode(encoding)
        source = tmp_path / "gopher.msg"
        # These are the title of the first menu and a prompt outside of curses
        source.write_bytes(
            b'$ codeset=%s\n$set 1\n$quote "\n97 "%s %%.59s"\n'
            b'185 "\\n%s RETURN"\n' % (encoding.encode(), text, text))
        subprocess.run(["gencat", str(tmp_path / "gopher.cat"), str(source)],
                       check=True)
        return str(tmp_path / "%N.cat")
    return make


LINES = [
    pytest.param(UTF8, "iso-8859-1", "caf\u00e9".encode(), marks=needs_utf8),
    pytest.param(UTF8, "utf-8", "caf\u00e9".encode(), marks=needs_utf8),
    pytest.param(LATIN1, "iso-8859-1", b"caf\xe9", marks=needs_latin1),
    pytest.param(LATIN1, "utf-8", b"caf\xe9", marks=needs_latin1),
    ("C", "iso-8859-1", b"caf?"),
]


@pytest.mark.parametrize("locale, encoding, shown", LINES,
                         ids=range(len(LINES)))
def test_message(server, start_client, catalog, locale, encoding, shown):
    """A message is right on the screen, and with printf()."""
    server.menu((b"Iimage", b"/i"))
    server.items[b"/i"] = b"x"
    client = start_client(
        gopherrc=b"Charset: koi8-r\nmap: Image,cat %s,\n",
        NLSPATH=catalog(encoding), LC_ALL=locale)
    settle(client)
    assert shown + b" 127.0.0.1" in client.raw
    client.send(b"\r")
    client.expect(b"\n" + shown + b" RETURN")
