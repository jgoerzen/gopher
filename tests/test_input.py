"""Tests for the input lines of the client.

An input line takes about as many characters as the terminal is wide.  Build
with AddressSanitizer to catch overflows that might not show otherwise.
"""
import os

import pytest

from conftest import built_with

LENGTHS = [98, 99, 100, 126, 127, 128, 254, 255, 256, 490]
READY = b"[Next field: TAB]"
# Accept a form with more than one field
ACCEPT = b"\x18"
# ncurses limits the width to 512
WIDE = 500
# Only a client with MODIFIABLE_GRIPE_TO has this message
MODIFIABLE = b"Cannot send mail to null address"


def test_search_words(server, start_client):
    """The server gets all words of a search."""
    server.menu((b"7Find", b"/s"))
    server.items[b"/s"] = b"0hit\t/f\t127.0.0.1\t1\r\n.\r\n"
    client = start_client(columns=WIDE)
    for count, length in enumerate([3, *LENGTHS], 1):
        client.send(b"\r")
        client.expect(READY)
        client.send(b"\x15" + b"w" * length + b"\r")
        client.expect(b"hit")
        client.expect(b"Page: 1/1")
        assert server.lines.count(b"/s\t" + b"w" * length) == 1, count
        client.send(b"u")
        client.expect(b"Find")
        client.expect(b"Page: 1/1")


@pytest.mark.parametrize("length", [1, 255, 256, 506, 507, 508, 900])
def test_search_title(server, start_client, length):
    """The title of a search can be long."""
    server.menu((b"7" + b"T" * length, b"/s"))
    server.items[b"/s"] = b"0hit\t/f\t127.0.0.1\t1\r\n.\r\n"
    client = start_client()
    client.send(b"\r")
    client.expect(READY)
    client.send(b"words\r")
    client.expect(b"hit")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("length", LENGTHS)
def test_menu_search(server, start_client, length):
    """A search in a menu finds a long title."""
    title = b"t" * length
    server.menu((b"0first", b"/1"), (b"0second", b"/2"), (b"0" + title, b"/3"))
    server.items[b"/3"] = b"text\r\n.\r\n"
    client = start_client(columns=WIDE)
    client.send(b"/")
    client.expect(b"Search directory titles for:")
    client.expect(READY)
    client.send(title + b"\r")
    client.expect(b"-->")
    client.send(b"\r")
    client.expect(b"100%")
    assert server.requests[-1] == b"/3"


@pytest.mark.parametrize("length", LENGTHS)
def test_pager_search(server, start_client, length):
    """A search in the pager accepts a long text."""
    server.menu((b"0item", b"/f"))
    server.items[b"/f"] = (
        b"text\r\n" * 200 + b"t" * length + b"END\r\n.\r\n")
    client = start_client(columns=WIDE, gopherrc=b"map: text/plain,builtin,\n")
    client.send(b"\r")
    client.expect(b"text")
    client.send(b"/")
    client.expect(b"Search text for:")
    client.expect(READY)
    client.send(b"t" * length + b"\r")
    client.expect(b"END")
    client.send(b"/")
    client.expect(READY)
    client.send(b"\x15" + b"z" * length + b"\r")
    client.expect(b"Couldn't find text")


@pytest.mark.parametrize("length", LENGTHS)
def test_mail_address(server, start_client, length):
    """The mail command accepts a long address."""
    server.menu((b"0item", b"/f"))
    server.items[b"/f"] = b"text\r\n.\r\n"
    client = start_client(columns=WIDE, gopherrc=b"map: text/plain,builtin,\n")
    client.send(b"\r")
    client.expect(b"text")
    client.send(b"m")
    client.expect(b"Mail current document to:")
    client.expect(READY)
    client.send(b"m" * length + b"\x07")
    client.send(b"u")
    client.expect(b"Page: 1/1")


def serve_admin(server, address):
    """Serve an item with address as the address of its administrator."""
    server.items[b"/"] = (
        b"0item\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port)
    server.items[b"/f"] = (
        b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t%d\t+\r\n"
        b"+ADMIN:\r\n Admin: Me <%s>\r\n" % (server.port, address))


@pytest.mark.parametrize("address,valid", [
    (b"a@h", True), (b"A.b-c_d+e=f%g@h.example", True), (b"user", True),
    (b"_a@h", True), (b"0@h", True), (b"a", True),
    (b"", False), (b"-x", False), (b"-", False), (b"|touch x", False),
    (b"|id", False), (b"/tmp/x", False), (b"a/b", False), (b"+folder", False),
    (b"a b", False), (b" -x", False), (b"a;b", False), (b"a\x01", False),
    (b"a,b", False), (b"&x", False), (b"a\xe9@h", False), (b"~a", False)])
def test_gripe_bad_address(server, start_client, address, valid):
    """The client refuses an address that isn't a plain mail address.

    The mail command takes some others as options, commands, or file names.
    With MODIFIABLE_GRIPE_TO, the user can fill in an empty address.
    """
    serve_admin(server, address)
    valid = valid or (address == b"" and built_with(MODIFIABLE))
    client = start_client()
    client.send(b"g")
    client.expect(b"Problem" if valid else b"find an administrator")


@pytest.mark.parametrize("admin", [b"<a@h", b"<", b"<" + b"a" * 900 + b">"])
def test_gripe_incomplete_address(server, start_client, admin):
    """The client refuses an address without a ">".

    That means it was cut off, as the client does with long Gopher+ lines.
    """
    server.items[b"/"] = (
        b"0item\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port)
    server.items[b"/f"] = (
        b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t%d\t+\r\n"
        b"+ADMIN:\r\n Admin: Me %s\r\n" % (server.port, admin))
    client = start_client()
    client.send(b"g")
    client.expect(b"find an administrator")


GRIPE = b"A text that is long enough for a gripe"


@pytest.mark.skipif(not built_with(MODIFIABLE),
                    reason="needs MODIFIABLE_GRIPE_TO")
@pytest.mark.parametrize("address, message", [
    (b"", MODIFIABLE),
    (b"-x", b"The address is not valid"),
    (b"|id", b"The address is not valid"),
])
def test_gripe_typed_address(server, start_client, address, message):
    """The user fills in the address of an item without an administrator."""
    server.menu((b"0item", b"/f"))
    client = start_client()
    client.send(b"g")
    client.expect(b"Problem")
    client.expect(READY)
    client.send(b"\t".join([address, b"subject", GRIPE]) + ACCEPT)
    client.expect(message)
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@pytest.mark.skipif(
    not built_with(b"/bin/mail\0") or os.path.lexists("/bin/mail"),
    reason="would run a mail program")
def test_gripe_no_mail_program(server, start_client):
    """The client shows an error if it can't run the mail program."""
    serve_admin(server, b"a@host.example.com")
    client = start_client()
    client.send(b"g")
    client.expect(b"Problem")
    client.expect(READY)
    fields = [b"subject", GRIPE]
    if built_with(MODIFIABLE):
        fields.insert(0, b"")
    client.send(b"\t".join(fields) + ACCEPT)
    client.expect(b"Cannot send mail...")
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@pytest.mark.skipif(
    not built_with(b"/bin/mail") or os.path.lexists("/bin/mail"),
    reason="would run a mail program")
def test_mail_no_mail_program(server, start_client):
    """The mail command shows an error if it can't run the mail program."""
    server.menu((b"0item", b"/f"))
    server.items[b"/f"] = b"text\r\n.\r\n"
    client = start_client(gopherrc=b"map: text/plain,builtin,\n")
    client.send(b"\r")
    client.expect(b"text")
    client.send(b"m")
    client.expect(b"Mail current document to:")
    client.expect(READY)
    client.send(b"a@host.example.com\r")
    client.expect(b"Cannot send mail...")


@pytest.mark.parametrize("length", [1, 126, 127, 128, 480])
def test_gripe_address(server, start_client, length):
    """The server can supply a long address for a gripe."""
    server.items[b"/"] = b"0item\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port
    server.items[b"/f"] = (
        b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t%d\t+\r\n"
        b"+ADMIN:\r\n Admin: Me <%s>\r\n" % (server.port, b"a" * length))
    client = start_client()
    client.send(b"g")
    client.expect(b"Problem")
    client.expect(READY)
    client.send(b"\x07")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("length", [10, 75, 80, 81, 200])
def test_time_host(server, start_client, length):
    """The default host for Control-T can be longer than a line."""
    host = b"0x" + b"7f000001".rjust(length - 2, b"0")
    server.items[b"/"] = b"1menu\t/m\t%s\t%d\r\n.\r\n" % (host, server.port)
    server.items[b"/m"] = b"0item\t/f\t127.0.0.1\t1\r\n.\r\n"
    client = start_client()
    client.send(b"\r")
    client.expect(b"item")
    client.expect(b"Page: 1/1")
    client.send(b"\x14")
    client.expect(b"Host to query:")
    client.expect(READY)
    client.send(b"\x07")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("length", [1, 78, 79, 80, 81, 250, 470])
def test_upload_name(server, start_client, tmp_path, length):
    """The upload command gets the whole file name."""
    program = tmp_path / "rb"
    program.write_text("#!/bin/sh\necho \"args:$*:\"\n")
    program.chmod(0o755)
    server.menu((b"0item", b"/f"))
    server.items[b"/f"] = b"text\r\n.\r\n"
    client = start_client(
        columns=WIDE, gopherrc=b"map: text/plain,builtin-upload,\n",
        PATH=f"{tmp_path}:{os.environ['PATH']}")
    client.send(b"\r")
    client.expect(b"Save file as")
    client.expect(b"List Values")
    client.send(b" \t\t" + b"n" * length + ACCEPT)
    client.expect(b"args:" + b"n" * length + b":")


@pytest.mark.parametrize("name, shown", [
    (b"a b", b"args:1:a b:"),
    (b"a -x", b"args:1:a -x:"),
    (b"a'b", b"args:1:a'b:"),
    (b"a;b", b"args:1:a;b:"),
    (b"-x", b"can't start with"),
])
def test_upload_characters(server, start_client, tmp_path, name, shown):
    """The file name is one argument, and not an option."""
    program = tmp_path / "rb"
    program.write_text("#!/bin/sh\necho \"args:$#:$1:\"\n")
    program.chmod(0o755)
    server.menu((b"0item", b"/f"))
    server.items[b"/f"] = b"text\r\n.\r\n"
    client = start_client(
        gopherrc=b"map: text/plain,builtin-upload,\n",
        PATH=f"{tmp_path}:{os.environ['PATH']}")
    client.send(b"\r")
    client.expect(b"Save file as")
    client.expect(b"List Values")
    client.send(b" \t\t" + name + ACCEPT)
    client.expect(shown)


def saved_maps(client, tmp_path):
    """Quit the client, and return the map lines that it saved."""
    client.send(b"Q")
    assert client.wait() == 0
    lines = (tmp_path / "home" / ".gopherrc").read_bytes().split(b"\n")
    return [line for line in lines if line.startswith(b"map: ")]


def define_type(client, *fields):
    """Define a content type."""
    client.send(b"O")
    client.expect(b"Define New Content-Type")
    client.send(b"4\r")
    client.expect(b"Content-Type Name")
    client.expect(READY)
    client.send(b"\t".join(fields) + ACCEPT)


@pytest.mark.parametrize("shell, allowed", [
    (None, False), ("rsh", False), ("/bin/rsh", False),
    ("", True), ("h", True), ("sh", True), ("ksh", True), ("/bin/sh", True)])
def test_restricted_shell(server, start_client, shell, allowed):
    """A user with a restricted shell can't set options."""
    server.menu((b"0item", b"/f"))
    client = start_client(SHELL=shell)
    client.send(b"O")
    client.expect(b"Define New Content-Type" if allowed
                  else b"not allowed to set options")


@pytest.mark.parametrize("length", [1, 198, 199, 200, 201, 470])
def test_new_type(server, start_client, tmp_path, length):
    """The client saves a long command."""
    server.menu((b"0item", b"/f"))
    client = start_client(columns=WIDE)
    define_type(client, b"a/b", b"d" * length, b"p")
    client.expect(b"Page: 1/1")
    maps = saved_maps(client, tmp_path)
    assert b"map: a/b," + b"d" * length + b",p" in maps


def test_change_field(server, start_client, tmp_path):
    """A field doesn't have leftover characters from an earlier value."""
    server.menu((b"0item", b"/f"))
    client = start_client()
    define_type(client, b"a/b", b"12345\x15d\tp")
    client.expect(b"Page: 1/1")
    assert b"map: a/b,d,p" in saved_maps(client, tmp_path)


@pytest.mark.parametrize("length", [300, 470])
def test_new_type_too_long(server, start_client, length):
    """The client refuses commands that don't fit in a line of gopherrc."""
    server.menu((b"0item", b"/f"))
    client = start_client(columns=WIDE)
    define_type(client, b"a/b", b"d" * length, b"p" * length)
    client.expect(b"The command is too long")
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("option", [b"2", b"3"])
@pytest.mark.parametrize("length", [1, 199, 200, 480])
def test_change_types(server, start_client, tmp_path, option, length):
    """The options form accepts the commands from gopherrc."""
    entry = b"map: a/b," + b"d" * length + b",p"
    if option == b"3":
        entry = b"map: a/b,d," + b"p" * length
    server.menu((b"0item", b"/f"))
    client = start_client(columns=WIDE, gopherrc=entry + b"\n")
    client.send(b"O")
    client.expect(b"Define New Content-Type")
    client.send(option + b"\r")
    client.expect(READY)
    client.send(ACCEPT)
    client.expect(b"Page: 1/1")
    assert entry in saved_maps(client, tmp_path)


@pytest.mark.parametrize("keys", [
    b"\x1b[28~",
    b"\x1b[2~?",
    b"\x1b[2[~?",
])
def test_escape_help(server, start_client, keys):
    """The vt200 Help key shows help.

    An escape sequence after ESC [ 2 shouldn't swallow the next key.
    """
    server.menu((b"0item", b"/i"))
    client = start_client()
    client.send(keys)
    client.expect(b"Help")


@pytest.mark.parametrize("words", [b"caf\xe9", b"\xa0caf\xe9 \xe9t\xe9"])
def test_search_latin1(server, start_client, words):
    """The pager shows a search result for words with Latin-1 bytes."""
    server.menu((b"7search", b"/s"))
    server.items[b"/s"] = b"0hit\t/h\t127.0.0.1\t%d\r\n.\r\n" % server.port
    server.items[b"/h"] = b"caf\xe9 au lait\r\nend of text\r\n.\r\n"
    client = start_client(gopherrc=b"")
    client.send(b"\r")
    client.expect(b"Words to search for")
    client.send(words + b"\r")
    client.expect(b"hit")
    client.expect(b"Page: 1/1")
    client.send(b"\r")
    client.expect(b"100%")
    client.send(b"q")
    client.expect(b"Page: 1/1")
