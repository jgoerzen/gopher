"""Tests for Gopher+ ASK forms and Gopher+ errors.

Build with AddressSanitizer to catch overflows that might not show otherwise.
"""
import pytest

ACCEPT = b"\x18"
CANCEL = b"\x07"


def ask(server, *lines):
    """Set a menu with an item that has an ASK block with the given lines."""
    server.items[b"/"] = (
        b"0item\t/f\t127.0.0.1\t%d\t?\r\n.\r\n" % server.port)
    server.items[b"/f"] = (
        b"+-2\r\n+INFO: 0item\t/f\t127.0.0.1\t%d\t?\r\n"
        b"+ASK:\r\n%s+VIEWS:\r\n Text/plain: <1k>\r\n" % (
            server.port, b"".join(b" " + line + b"\r\n" for line in lines)))


def test_small_terminal(server, start_client):
    """A form works on a terminal with few lines."""
    ask(server, b"Choose: pick\ta\tb", b"Ask: name")
    client = start_client(LINES="5")
    assert submit(server, client, b"l\r\tme", b"item") == [b"a", b"me"]


def submit(server, client, keys, wanted=b"[Cancel"):
    """Open the form, type keys, accept, and return the answers."""
    client.send(b"\r")
    client.expect(wanted)
    client.send(keys + ACCEPT)
    client.expect(b"done")
    return server.answers[-1]


@pytest.mark.parametrize("count", [1, 2, 98, 99, 100, 101, 140])
def test_choices(server, start_client, count):
    """A form can have any number of choices."""
    ask(server, b"Choose: pick\t" + b"\t".join(
        b"%d" % i for i in range(count)))
    client = start_client()
    # Go through all choices and stop at the last one
    answers = submit(server, client, b" " * (count - 1))
    assert answers == [b"%d" % (count - 1)]


@pytest.mark.parametrize("line", [
    b"Choose:", b"Choose: ", b"Choose: pick", b"Choose:\t", b"Choose: p\t"])
def test_no_choices(server, start_client, line):
    """A list without choices gives an empty answer."""
    ask(server, line)
    client = start_client()
    assert submit(server, client, b" ") == [b""]


@pytest.mark.parametrize("line", [
    b"Ask:", b"Ask: ", b"Ask: name", b"AskP:", b"AskP: name"])
def test_empty_prompt(server, start_client, line):
    """A prompt can be missing."""
    ask(server, line, b"Ask: second")
    client = start_client()
    assert submit(server, client, b"one\ttwo") == [b"one", b"two"]


def test_default(server, start_client):
    """The default answer follows a tab."""
    ask(server, b"Ask: first\tone", b"Ask:\ttwo", b"Select: third:1")
    client = start_client()
    assert submit(server, client, b"") == [b"one", b"two", b"1"]


@pytest.mark.parametrize("length", [75, 79, 80, 81, 255, 256, 450])
def test_long_default(server, start_client, length):
    """A long default answer doesn't stop the client."""
    ask(server, b"Ask: first\t" + b"d" * length)
    client = start_client()
    answer, = submit(server, client, b"")
    assert answer == b"d" * len(answer)


@pytest.mark.parametrize("count", [1, 5, 19, 20, 60])
def test_only_notes(server, start_client, count):
    """A form with notes and no fields can be accepted and canceled."""
    ask(server, *[b"Note: n%d" % i for i in range(count)])
    client = start_client()
    client.send(b"\r")
    client.expect(b"n0")
    client.send(b"\tx \x06\x06\x02" + CANCEL)
    client.expect(b"Page: 1/1")
    assert submit(server, client, b"", b"n0") == []


@pytest.mark.parametrize("keys", [
    b"\x06", b"\x06\x06\x06", b"\x02", b"\x06\x02", b"\x10", b"\t\x10"])
@pytest.mark.parametrize("before,after", [(0, 60), (60, 0), (30, 30)])
def test_long_form(server, start_client, keys, before, after):
    """The page keys work when a page has only notes."""
    ask(server, *[b"Note: n"] * before, b"Ask: name", *[b"Note: n"] * after)
    client = start_client()
    assert submit(server, client, keys) == [b""]


@pytest.mark.parametrize("keys,answer", [
    (b"", [b"0"]),
    (b"one", [b"1", b"one"]),
    (b"one\ttwo", [b"2", b"one", b"two"]),
    (b"\ttwo", [b"2", b"", b"two"]),
    (b"\t" * 9 + b"ten", [b"10"] + [b""] * 9 + [b"ten"]),
    (b"a" * 70 + b" " + b"b" * 10, [b"2", b"a" * 70, b"b" * 10]),
    (b"a" * 80, [b"2", b"a" * 74, b"a" * 6]),
    (b"a" * 60 + b"\x04", [b"1", b"a" * 60]),
])
def test_lines(server, start_client, keys, answer):
    """An AskL field sends the number of lines, then the lines."""
    ask(server, b"AskL: text", b"Ask: name")
    client = start_client()
    answers = submit(server, client, keys)
    assert answers == answer + [b""]


@pytest.mark.parametrize("count", [1, 23, 24, 25, 26, 60])
def test_error_lines(server, start_client, count):
    """An error from a server can have many lines."""
    server.items[b"/"] = (
        b"1item\t/f\t127.0.0.1\t%d\t+\r\n.\r\n" % server.port)
    server.items[b"/f"] = b"--1\r\n" + b"".join(
        b"e%d\r\n" % i for i in range(count)) + b".\r\n"
    client = start_client()
    client.send(b"\r")
    if count < 17:
        client.expect(b"e0")
    client.send(b"\r")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("keys, answer", [
    (b"", b"a"), (b" ", b"b"), (b"  ", b"c"), (b"   ", b"a")])
def test_cycle_choice(server, start_client, keys, answer):
    """SPACE selects the next value of a choice and wraps at the end."""
    ask(server, b"Choose: pick\ta\tb\tc", b"Ask: name")
    client = start_client()
    assert submit(server, client, keys + b"\tme") == [answer, b"me"]
