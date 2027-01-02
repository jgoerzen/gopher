"""Tests for sending what the user types in the character set of a server."""
import pytest

from conftest import (GOPHER_UTF8, LATIN1, UTF8, needs_iconv, needs_latin1,
                      needs_utf8)
from test_cso import cso, field
from test_forms import ask
from test_hostset import lines, settle

pytestmark = pytest.mark.skipif(not GOPHER_UTF8,
                                reason="built without UTF-8 support")

WORD = "\u043f\u0440\u0438\u0432\u0435\u0442"
KOI8 = WORD.encode("koi8-r")
HOST = b"HostCharset: 127.0.0.1 koi8-r\n"
ERROR = b"character set doesn't have"

# The locale, gopherrc, what we type, and what the server gets
CASES = [
    pytest.param(UTF8, b"", WORD.encode(), WORD.encode(), marks=needs_utf8),
    pytest.param(UTF8, HOST, WORD.encode(), KOI8,
                 marks=[needs_utf8, needs_iconv]),
    pytest.param(UTF8, HOST, b"plain", b"plain", marks=needs_utf8),
    pytest.param(UTF8, b"HostCharset: 127.0.0.1 utf-8\n", WORD.encode(),
                 WORD.encode(), marks=needs_utf8),
    pytest.param(UTF8, b"HostCharset: 127.0.0.1 iso-8859-1\n",
                 "\u00e9".encode(), b"\xe9", marks=needs_utf8),
    # Only a line for the server counts
    pytest.param(UTF8, b"Charset: koi8-r\n", WORD.encode(), WORD.encode(),
                 marks=needs_utf8),
    pytest.param(LATIN1, b"", b"\xe9", "\u00e9".encode(),
                 marks=needs_latin1),
    pytest.param(LATIN1, b"HostCharset: 127.0.0.1 iso-8859-1\n", b"\xe9",
                 b"\xe9", marks=needs_latin1),
]
IDS = range(len(CASES))

# What a server with KOI8-R can't get
BAD = [pytest.param("\u00e9".encode(), marks=needs_utf8),
       pytest.param(WORD.encode() + "\u65e5".encode(), marks=needs_utf8)]


@pytest.mark.parametrize("locale, gopherrc, typed, sent", CASES, ids=IDS)
def test_search(server, start_client, locale, gopherrc, typed, sent):
    """Search words."""
    server.menu((b"7find", b"/s"))
    server.items[b"/s"] = b"ifound\t\t\t0\r\n.\r\n"
    client = start_client(gopherrc=gopherrc, LC_ALL=locale)
    client.send(b"\r")
    client.expect(b"Words to search for")
    client.send(typed + b"\r")
    client.expect(b"found")
    assert server.lines[-1].split(b"\t")[1] == sent


@needs_iconv
@needs_utf8
def test_search_bookmark(server, start_client, tmp_path):
    """A bookmark of a search has the words for the server."""
    server.menu((b"7find", b"/s"))
    server.items[b"/s"] = b"ifound\t\t\t0\r\n.\r\n"
    client = start_client(gopherrc=HOST, LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"Words to search for")
    client.send(WORD.encode() + b"\r")
    client.expect(b"found")
    client.send(b"A")
    client.expect(b"Name for this bookmark")
    client.send(b"\r")
    settle(client)
    client.send(b"Q")
    client.wait()
    found = lines(tmp_path)
    assert b"Name=find: " + WORD.encode() in found
    assert b"Path=/s\t" + KOI8 in found


@needs_iconv
@pytest.mark.parametrize("typed", BAD, ids=range(len(BAD)))
def test_bad_search(server, start_client, typed):
    """Nothing goes out if we can't convert all of it."""
    server.menu((b"7find", b"/s"))
    client = start_client(gopherrc=HOST, LC_ALL=UTF8)
    count = len(server.lines)
    client.send(b"\r")
    client.expect(b"Words to search for")
    client.send(typed + b"\r")
    client.expect(ERROR)
    client.send(b"\r")
    settle(client)
    assert client.rows()[2].endswith("find <?>")
    assert len(server.lines) == count


@pytest.mark.parametrize("locale, gopherrc, typed, sent", CASES, ids=IDS)
def test_form(server, start_client, locale, gopherrc, typed, sent):
    """Answers of a form, in all fields that take text."""
    ask(server, b"Ask: a", b"AskP: b", b"AskL: c")
    client = start_client(gopherrc=gopherrc, LC_ALL=locale)
    client.send(b"\r")
    client.expect(b"[Cancel")
    client.send(b"\t".join([typed] * 4) + b"\x18")
    client.expect(b"done")
    assert server.answers[-1] == [sent, sent, b"2", sent, sent]


@needs_utf8
@pytest.mark.parametrize("gopherrc, default", [
    (HOST, KOI8), (b"", KOI8), (b"", WORD.encode()),
    # We can't show the last byte
    (b"", b"caf\xe9\x81"), (HOST, b"a\x1bb"),
    # More bytes than columns
    (b"", ("\u65e5" * 30).encode())], ids=range(6))
@pytest.mark.parametrize("locale", ["C", UTF8])
def test_default(server, start_client, gopherrc, default, locale):
    """A default answer goes back as it came."""
    ask(server, b"Ask: a\t" + default)
    client = start_client(gopherrc=gopherrc, LC_ALL=locale)
    client.send(b"\r")
    client.expect(b"[Cancel")
    client.send(b"\x18")
    client.expect(b"done")
    assert server.answers[-1] == [default]


@needs_utf8
@pytest.mark.parametrize("default", ["\u65e5" * 60, "x" * 79 + "\u202ey"],
                         ids=range(2))
def test_cut_default(server, start_client, default):
    """We don't send what didn't fit on the screen."""
    ask(server, b"Ask: a\t" + default.encode())
    client = start_client(LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"[Cancel")
    client.send(b"\x18")
    client.expect(b"done")
    answer, = server.answers[-1]
    assert len(answer.decode()) < 80 and default.startswith(answer.decode())


@needs_iconv
@pytest.mark.parametrize("line", [b"Ask: a", b"AskP: a", b"AskL: a"])
@pytest.mark.parametrize("typed", BAD, ids=range(len(BAD)))
def test_bad_form(server, start_client, line, typed):
    """A form doesn't go out either."""
    ask(server, b"Ask: first\tok", line, b"Ask: last\tok")
    client = start_client(gopherrc=HOST, LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"[Cancel")
    client.send(b"\t" + typed + b"\x18")
    client.expect(ERROR)
    client.send(b"\r")
    settle(client)
    assert "item" in client.rows()[2]
    assert server.answers == []


@pytest.mark.parametrize("locale, gopherrc, typed, sent", CASES, ids=IDS)
def test_cso(server, start_client, locale, gopherrc, typed, sent):
    """A CSO query."""
    cso(server, field(b"name"))
    query = b"query name=" + sent + b" name=x "
    server.items[query] = b"-200:1: found\r\n200:Ok.\r\n"
    client = start_client(gopherrc=gopherrc, LC_ALL=locale)
    client.send(b"\r")
    client.expect(b"[Next field: TAB]")
    client.send(typed + b" x\x18")
    client.expect(b"found")
    assert query in server.requests


@needs_iconv
@needs_utf8
def test_bad_cso(server, start_client):
    """After an error, the form of a CSO item comes back with the answers."""
    cso(server, field(b"name"))
    server.items[b"query name=x "] = b"-200:1: found\r\n200:Ok.\r\n"
    client = start_client(gopherrc=HOST, LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"[Next field: TAB]")
    client.send("x\u00e9\x18".encode())
    client.expect(ERROR)
    client.send(b"\r")
    client.expect(b"[Next field: TAB]")
    client.send(b"\x08\x18")
    client.expect(b"found")
    assert not any(line.startswith(b"query") and b"\xc3" in line
                   for line in server.lines)


@pytest.mark.parametrize("locale, gopherrc, typed, sent", [
    pytest.param(UTF8, HOST, WORD.encode(), KOI8,
                 marks=[needs_utf8, needs_iconv]),
    pytest.param(UTF8, b"", WORD.encode(), WORD.encode(), marks=needs_utf8),
    pytest.param(LATIN1, b"", b"\xe9", b"\xe9", marks=needs_latin1),
], ids=range(3))
def test_selector(server, start_client, locale, gopherrc, typed, sent):
    """A selector for the command o only changes for a server that we know."""
    server.menu((b"0item", b"/f"))
    server.items[b"/" + sent] = b"ifound\t\t\t0\r\n.\r\n"
    client = start_client(gopherrc=gopherrc, LC_ALL=locale)
    client.send(b"o")
    client.expect(b"[Next field: TAB]")
    client.send(b"127.0.0.1\t\x15%d\t/%s\x18" % (server.port, typed))
    client.expect(b"found")
    assert server.requests[-1] == b"/" + sent


@needs_iconv
@needs_utf8
def test_bad_selector(server, start_client):
    """The command o sends nothing either."""
    server.menu((b"0item", b"/f"))
    client = start_client(gopherrc=HOST, LC_ALL=UTF8)
    count = len(server.lines)
    client.send(b"o")
    client.expect(b"[Next field: TAB]")
    client.send(b"127.0.0.1\t\x15%d\t/\xc3\xa9\x18" % server.port)
    client.expect(ERROR)
    assert len(server.lines) == count
