"""Tests for the character sets in ~/.gopherrc."""
import pytest

from conftest import GOPHER_UTF8, UTF8, needs_iconv, needs_utf8

needs_support = pytest.mark.skipif(not GOPHER_UTF8,
                                   reason="built without UTF-8 support")

WORD = "\u043f\u0440\u0438\u0432\u0435\u0442"


def lines(tmp_path):
    """Return the lines of the gopherrc file."""
    path = tmp_path / "home" / ".gopherrc"
    return path.read_bytes().splitlines()


def settle(client):
    """Wait until the client stops writing."""
    size = -1
    while size != len(client.raw):
        size = len(client.raw)
        client.drain(0.1)


def general_options(client):
    """Show the general options."""
    client.send(b"O")
    client.expect(b"Configure Display")
    client.send(b"1\r")
    client.expect(b"Print to")
    client.expect(b"List Values")


def save_options(client):
    """Change nothing in the general options, and quit."""
    general_options(client)
    client.send(b"\x18")
    settle(client)
    client.send(b"Q")
    assert client.wait() == 0


@needs_iconv
@needs_support
@needs_utf8
@pytest.mark.parametrize("line", [
    b"Charset: koi8-r", b"charset:KOI8-R", b"CHARSET:   Koi8-R"])
def test_charset(server, start_client, line):
    """Text that isn't UTF-8 is in the character set from gopherrc."""
    server.menu((b"0" + WORD.encode("koi8-r"), b"/f"),
                (b"0" + WORD.encode() + b"2", b"/g"))
    server.items[b"/f"] = WORD.encode("koi8-r") + b" x\r\n.\r\n"
    client = start_client(gopherrc=line + b"\n", LC_ALL=UTF8)
    settle(client)
    rows = client.rows()
    assert rows[2].endswith(WORD) and rows[3].endswith(WORD + "2")
    client.send(b"\r")
    client.expect(b"100%")
    settle(client)
    assert client.rows()[2] == WORD + " x"


@needs_support
@needs_utf8
@pytest.mark.parametrize("name", [
    b"no-such-set", b"Shift_JIS", b"utf-16", b"koi8-r//TRANSLIT"])
def test_unsupported(server, start_client, tmp_path, name):
    """An unsupported name gets a warning, and stays in the file."""
    server.menu((b"0caf\xe9", b"/f"))
    client = start_client(gopherrc=b"Charset: " + name + b"\n", LC_ALL=UTF8,
                          page=b"bad line in gopherrc: Charset: " + name)
    client.expect(b"Page: 1/1")
    settle(client)
    assert client.rows()[2].endswith("caf\u00e9")
    save_options(client)
    assert b"Charset: " + name in lines(tmp_path)


@pytest.mark.parametrize("before, after", [
    (b"", None), (b"Charset:\n", None), (b"Charset: koi8-r\n", b"koi8-r")])
def test_written(server, start_client, tmp_path, before, after):
    """Writing the file keeps the setting, also without UTF-8 support."""
    server.menu((b"0text", b"/f"))
    client = start_client(gopherrc=before)
    save_options(client)
    found = [line for line in lines(tmp_path) if line.startswith(b"Charset")]
    assert found == ([] if after is None else [b"Charset: " + after])


@needs_iconv
@needs_support
@needs_utf8
def test_option(server, start_client, tmp_path):
    """The setting is in the general options, and works right away."""
    server.menu((b"0" + WORD.encode("koi8-r"), b"/f"))
    client = start_client(gopherrc=b"", LC_ALL=UTF8)
    general_options(client)
    client.send(b"\t\tkoi8-r\x18")
    settle(client)
    client.send(b"\x0c")
    settle(client)
    assert client.rows()[2].endswith(WORD)

    # A bad name changes nothing
    general_options(client)
    client.send(b"\t\t\x15nonsense\x18")
    client.expect(b"support that character set")
    client.send(b"\r")
    settle(client)
    client.send(b"Q")
    client.wait()
    assert b"Charset: koi8-r" in lines(tmp_path)


@needs_support
@needs_utf8
def test_option_default(server, start_client, tmp_path):
    """An empty name is for the default."""
    server.menu((b"0caf\xe9", b"/f"))
    client = start_client(gopherrc=b"Charset: koi8-r\n", LC_ALL=UTF8)
    general_options(client)
    client.send(b"\t\t\x15\x18")
    settle(client)
    assert client.rows()[2].endswith("caf\u00e9")
    client.send(b"Q")
    client.wait()
    assert not any(line.startswith(b"Charset") for line in lines(tmp_path))


@pytest.mark.parametrize("option", [b"-s", b"-S"])
def test_secure(server, start_client, option):
    """The options stay off limits in secure mode."""
    server.menu((b"0text", b"/f"))
    client = start_client(option.decode(), gopherrc=b"")
    client.send(b"O")
    client.expect(b"not allowed to set options")


KOI8 = WORD.encode("koi8-r")


def host_line(server, name=b"koi8-r"):
    """Return the line for the test server."""
    return b"HostCharset: 127.0.0.1:%d %s\n" % (server.port, name)


@needs_iconv
@needs_support
@needs_utf8
@pytest.mark.parametrize("before, after", [
    (b"", b""),
    (b"HostCharset: 127.0.0.1 iso-8859-5\n", b""),
    (b"", b"HostCharset: 127.0.0.1 iso-8859-5\n"),
    (b"HostCharset: 127.0.0.1:%d iso-8859-5\n", b""),
    (b"Charset: iso-8859-5\n", b""),
])
def test_host(server, start_client, before, after):
    """The line with the port wins, and then the last one."""
    if b"%d" in before:
        before %= server.port
    # These bytes are valid UTF-8 too, but the setting wins
    text = "\u0431\u2500".encode("koi8-r")
    server.menu((b"0" + KOI8 + b" " + text, b"/f"))
    server.items[b"/f"] = KOI8 + b" x\r\n.\r\n"
    client = start_client(gopherrc=before + host_line(server) + after,
                          LC_ALL=UTF8)
    settle(client)
    assert client.rows()[2].endswith(WORD + " \u0431\u2500")
    client.send(b"\r")
    client.expect(b"100%")
    settle(client)
    assert client.rows()[2] == WORD + " x"


@needs_iconv
@needs_support
@needs_utf8
def test_other_port(server, start_client):
    """A line for another port doesn't count, and one without a port does."""
    server.menu((b"0" + KOI8, b"/f"))
    port = server.port % 65535 + 1
    client = start_client(
        gopherrc=b"HostCharset: 127.0.0.1 koi8-r\n"
                 b"HostCharset: 127.0.0.1:%d iso-8859-5\n" % port,
        LC_ALL=UTF8)
    settle(client)
    assert client.rows()[2].endswith(WORD)


@needs_support
@needs_utf8
def test_utf8_host(server, start_client):
    """With UTF-8, a bad byte doesn't change what the rest is."""
    server.menu((b"0caf\xe9 \xc3\xa9", b"/f"))
    client = start_client(gopherrc=host_line(server, b"utf-8"), LC_ALL=UTF8)
    settle(client)
    assert client.rows()[2].endswith("caf\ufffd \u00e9")


@needs_iconv
@needs_support
@needs_utf8
def test_title_of_menu(server, start_client):
    """A title is in the character set of the menu that it's from."""
    server.items[b"/"] = (
        b"1" + KOI8 + b"\t/m\tLOCALHOST\t%d\r\n.\r\n" % server.port)
    server.items[b"/m"] = (b"0" + "\u0434\u0430".encode("iso-8859-5")
                           + b"\t/f\t127.0.0.1\t%d\r\n.\r\n" % server.port)
    server.items[b"/f"] = KOI8 + b" x\r\n.\r\n"
    client = start_client(
        gopherrc=host_line(server) + b"HostCharset: localhost iso-8859-5\n",
        LC_ALL=UTF8)
    settle(client)
    assert client.rows()[2].endswith(WORD + "/")
    client.send(b"\r")
    settle(client)
    rows = client.rows()
    assert WORD in rows[0] + rows[1]
    assert "\u0434\u0430" in "".join(rows)
    client.send(b"\r")
    client.expect(b"100%")
    settle(client)
    rows = client.rows()
    assert rows[0].startswith("\u0434\u0430") and rows[2] == WORD + " x"


@needs_iconv
@needs_support
@needs_utf8
def test_bookmark(server, start_client, tmp_path):
    """A bookmark has its title in the character set of the locale."""
    server.menu((b"0" + KOI8, b"/" + KOI8))
    client = start_client(gopherrc=host_line(server), LC_ALL=UTF8)
    settle(client)
    client.send(b"a")
    settle(client)
    assert WORD in "".join(client.rows())
    client.send(b"\r")
    settle(client)
    client.send(b"v")
    settle(client)
    assert client.rows()[2].endswith(WORD)
    client.send(b"Q")
    client.wait()
    assert b"Name=" + WORD.encode() in lines(tmp_path)
    assert b"Path=/" + KOI8 in lines(tmp_path)


@needs_iconv
@needs_support
def test_bookmark_ascii(server, start_client, tmp_path):
    """A title that the locale can't show stays complete."""
    server.menu((b"0" + KOI8, b"/f"))
    client = start_client(gopherrc=host_line(server))
    settle(client)
    client.send(b"a")
    client.expect(b"Name for this bookmark")
    client.send(b"\r")
    settle(client)
    client.send(b"Q")
    client.wait()
    assert b"Name=" + WORD.encode() in lines(tmp_path)


@needs_iconv
@needs_support
@needs_utf8
def test_form(server, start_client):
    """A form is in the character set of the server."""
    server.items[b"/"] = (
        b"0item\t/f\t127.0.0.1\t%d\t?\r\n.\r\n" % server.port)
    server.items[b"/f"] = (
        b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t%d\t?\r\n"
        b"+ASK:\r\n Note: %s1\r\n Ask: %s2\t%s3\r\n"
        b" Choose: %s4\t%s5\t%s6\r\n"
        b"+VIEWS:\r\n Text/plain: <1k>\r\n" % ((server.port,) + (KOI8,) * 6))
    client = start_client(gopherrc=host_line(server), LC_ALL=UTF8)
    client.send(b"\r")
    client.expect(b"Next field")
    settle(client)
    text = "".join(client.rows())
    for i in range(1, 6):
        assert WORD + str(i) in text
    client.send(b"\t \x18")
    client.expect(b"done")
    assert server.answers[-1][1] == KOI8 + b"6"


@pytest.mark.parametrize("line, kept", [
    (b"HostCharset: a.example.com koi8-r", True),
    (b"HostCharset: a.example.com:7070 utf-8", True),
    (b"HostCharset: [2001:db8::1] koi8-r", True),
    (b"HostCharset: [2001:db8::1]:70 koi8-r", True),
    (b"HostCharset: a.example.com nonsense", True),
    (b"HostCharset:", False),
    (b"HostCharset: a.example.com", False),
    (b"HostCharset: :70 koi8-r", False),
    (b"HostCharset: a.example.com: koi8-r", False),
    (b"HostCharset: a.example.com:0 koi8-r", False),
    (b"HostCharset: a.example.com:65536 koi8-r", False),
    (b"HostCharset: a.example.com:7x koi8-r", False),
    (b"HostCharset: [] koi8-r", True),
    (b"HostCharset: [ koi8-r", True),
])
def test_hosts_written(server, start_client, tmp_path, line, kept):
    """Writing the file keeps the lines, and there's a warning for bad ones."""
    server.menu((b"0text", b"/f"))
    good = kept and (not GOPHER_UTF8 or b"nonsense" not in line)
    # The same server twice gives one line
    client = start_client(
        gopherrc=(line + b"\n") * 2 + b"hostcharset:  B.example.com\tkoi8-r\n",
        page=b"Page: 1/1" if good else b"bad line in gopherrc")
    if not good:
        client.expect(b"Page: 1/1")
    settle(client)
    save_options(client)
    found = [text for text in lines(tmp_path) if text.startswith(b"Host")]
    last = [b"HostCharset: B.example.com koi8-r"]
    line = line.replace(b"[]", b"")
    assert found == ([line] if kept else []) + last
