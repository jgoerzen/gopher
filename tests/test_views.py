"""Tests for the views of a Gopher+ item.

Build with AddressSanitizer to catch overflows that might not show otherwise.
"""
import os
import shutil
import subprocess

import pytest

from conftest import ESCAPES, ROOT, built_with

# The client ignores a view line of 200 bytes or more
LENGTHS = [1, 40, 51, 52, 53, 54, 100, 180]


def serve(server, *views):
    """Serve a Gopher+ item with views."""
    server.items[b"/"] = b"0item\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port
    server.items[b"/f"] = (
        b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t%d\t+\r\n+VIEWS:\r\n" %
        server.port + b"".join(b" %s\r\n" % view for view in views))


@pytest.fixture
def start(start_client):
    """Return a function that starts a client with a command for views."""
    return lambda: start_client(gopherrc=b"map: text/plain,cat %s,\n")


@pytest.mark.parametrize("length", LENGTHS)
def test_one_language(server, start, length):
    """The client finds the command for a view with a long language."""
    serve(server, b"text/plain " + b"L" * length + b": <1k>")
    client = start()
    client.send(b"\r")
    client.expect(b"Press <RETURN> to continue")
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("length", LENGTHS)
def test_two_languages(server, start, length):
    """The client shows a list of views with long names."""
    lang = b"L" * length
    size = b"9" * (180 - length)
    serve(server, b"text/plain " + lang + b": <1k>",
          b"text/html " + lang + b": <" + size + b">")
    client = start()
    client.send(b"\r")
    client.expect(b"Choose a document type")
    client.send(b"1\r")
    client.expect(b"Press <RETURN> to continue")
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("length", LENGTHS)
def test_long_type(server, start, length):
    """A long type without a command gives an error."""
    serve(server, b"x/" + b"t" * length + b" En_US: <1k>")
    client = start()
    client.send(b"\r")
    client.expect(b"No display command is mapped")
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("command", [b"", b"- none -"])
@pytest.mark.parametrize("itemtype,view,message", [
    (b"I", b"Image", b"this machine doesn't support images"),
    (b"g", b"Image", b"this machine doesn't support images"),
    (b";", b"video", b"this machine doesn't support movies"),
])
def test_no_command(server, start_client, command, itemtype, view, message):
    """An image or movie item without a display command gives an error."""
    server.items[b"/"] = b"%sitem\t/f\t127.0.0.1\t%d\r\n.\r\n" % (
        itemtype, server.port)
    server.items[b"/f"] = b"data"
    client = start_client(gopherrc=b"map: %s,%s,\n" % (view, command))
    client.send(b"\r")
    client.expect(message)
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("blocks", [
    b"+ABSTRACT: 0ref\t/r\t127.0.0.1\t70\r\n",
    b"+ABSTRACT: 0ref\t/r\t127.0.0.1\t70\r\n+X: 1two\t/t\t127.0.0.1\t70\r\n",
    b"+X: 0ref\t/r\t127.0.0.1\t70\r\n text\r\n",
])
def test_block_reference(server, start, blocks):
    """A block with an item reference in it doesn't corrupt memory."""
    serve(server, b"text/plain: <1k>")
    server.items[b"/f"] += blocks
    client = start()
    client.send(b"\r")
    client.expect(b"Press <RETURN> to continue")
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("view", [b"text/plain: <1k>", b": <1k>"])
def test_save_empty_view(server, start_client, cwd, view):
    """The client can save an item whose only view has an odd type.

    The view ": <1k>" has an empty type.
    """
    serve(server, view)
    server.items[b"/f"] += b"+ADMIN:\r\n Admin: a\r\n"
    server.items[b"/f\t+"] = b"+-1\r\ndata\r\n.\r\n"
    client = start_client(gopherrc=b"")
    client.send(b"s")
    client.expect(b"Save in file:")
    client.expect(b"[Next field: TAB]")
    client.send(b"\r")
    client.expect(b"Page: 1/1")
    client.send(b"?")
    client.expect(b"Help")
    assert (cwd / "item").exists()


def views(count):
    """Return count views of text/plain in different languages."""
    return [b"text/plain L%d: <1k>" % n for n in range(count)]


def test_cancel_choice(server, start):
    """Cancelling the list of views returns to the menu."""
    serve(server, *views(2))
    client = start()
    for _ in range(3):
        client.send(b"\r")
        client.expect(b"Choose a document type")
        client.send(b"\x07")
        client.expect(b"Page: 1/1")


@pytest.mark.parametrize("count", [99, 100, 150])
def test_many_views(server, start, count):
    """The list has room for 99 views, and more than that is an error."""
    serve(server, *views(count))
    client = start()
    client.send(b"\r")
    if count > 99:
        for _ in range(3):
            client.expect(b"More than 99 choices!")
            client.send(b"\r")
            client.expect(b"Page: 1/1")
            client.send(b"\r")
    else:
        client.expect(b"Choose a document type")
        client.send(b"%d\r" % count)
        client.expect(b"Press <RETURN> to continue")
        client.send(b"\r")
        client.expect(b"Page: 1/1")


def choice(client, name, marker):
    """Return True if the list has name and then the marker."""
    client.send(b"\r")
    client.expect(b"1.")
    client.expect(b"2.")
    # expect() has thrown away the line, so look at all of the output
    shown = ESCAPES.sub(b"", client.raw)
    return b" 1. " + name + marker in shown


NAME = b"text/plain English (USA) [123456789012k]"


# The name is cut with less than 66 columns
@pytest.mark.parametrize("columns", [80, 66, 65, 44, 36])
def test_default_marker(server, start_client, columns):
    """The marker of the default choice stays on the line of the choice."""
    serve(server, b"text/plain En_US: <123456789012k>",
          b"text/html En_US: <2k>")
    client = start_client(gopherrc=b"", columns=columns)
    assert choice(client, NAME[:columns - 26], b" (default)")


@pytest.mark.parametrize("columns", [35, 28, 27, 26, 25, 24])
def test_no_room_for_marker(server, start_client, columns):
    """The name of the default choice is more important than the marker."""
    serve(server, b"text/plain En_US: <123456789012k>",
          b"text/html En_US: <2k>")
    client = start_client(gopherrc=b"", columns=columns)
    assert choice(client, NAME[:columns - 16], b"")
    assert b"default" not in client.raw


@pytest.mark.skipif(not built_with(b"catgets") or
                    shutil.which("gencat") is None,
                    reason="needs --enable-locale and gencat")
@pytest.mark.parametrize("catalog, marker", [
    ("De_DE", b" (Standardwert)"), ("It", b" (per default)"),
    ("klingon", b" (motlh)")])
def test_translated_marker(server, start_client, tmp_path, catalog, marker):
    """The box has room for the name and the marker of any language."""
    output = tmp_path / "gopher.cat"
    subprocess.run(["gencat", str(output), os.path.join(
        ROOT, "gopher", "locales", catalog + ".msg")],
        env={**os.environ, "LC_ALL": "C"}, check=True)
    serve(server, b"text/plain En_US: <123456789012k>",
          b"text/html En_US: <2k>")
    client = start_client(gopherrc=b"", NLSPATH=str(output), LC_ALL="C.UTF-8",
                          page=b"1/1")
    assert choice(client, NAME, marker)
