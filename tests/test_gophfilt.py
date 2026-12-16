"""Tests for gophfilt requests and text output."""
import os
import subprocess
import sys
import tempfile
import time

import pytest

from conftest import BUILD, TIMEOUT

TEXT = b"line one\r\nline two\r\n.\r\n"


def gophfilt(*args, stdin=b""):
    """Run gophfilt with args, and return the exit status and the output."""
    proc = subprocess.run(
        [os.path.join(BUILD, "gophfilt", "gophfilt"), "-T", "10", *args],
        input=stdin, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        timeout=TIMEOUT)
    return proc.returncode, proc.stdout


def manual(server, *args):
    """Run gophfilt with a host, a port, and args."""
    return gophfilt("-h", "127.0.0.1", "-s", str(server.port), *args)


def test_url(server):
    """A URL sends the selector of the URL."""
    server.items[b"/hello"] = TEXT
    status, out = gophfilt(f"gopher://127.0.0.1:{server.port}/0/hello")
    assert status == 0
    assert out == b"line one\nline two\n"
    assert server.lines == [b"/hello"]


@pytest.mark.parametrize("args", [
    ["gopher://127.0.0.1:%d/1/menu"],
    ["gopher://127.0.0.1:%d/1/menu", "-T", "10"],
    ["-h", "127.0.0.1", "-s", "%d", "-t", "1", "-p", "/menu"],
])
def test_menu(server, args):
    """gophfilt writes the lines of a menu as they are."""
    menu = (b"0A file\t/f\t127.0.0.1\t70\t+\r\n"
            b"iJust text\t\t(NULL)\t0\r\n"
            b"1No port\t/m\r\n"
            b"\r\n")
    server.items[b"/menu"] = menu + b".\r\nnot this\r\n"
    status, out = gophfilt(*[arg.replace("%d", str(server.port))
                             for arg in args])
    assert status == 0
    assert out == menu.replace(b"\r\n", b"\n")
    assert server.lines == [b"/menu"]


@pytest.mark.parametrize("search,line", [
    ("", b"/s"),
    ("a b", b"/s\ta b"),
    ("x" * 3000, b"/s\t" + b"x" * 3000),
])
def test_search(server, search, line):
    """-i adds the search words after a tab, unless they're empty."""
    server.items[b"/s"] = TEXT
    status, out = manual(server, "-t", "7", "-p", "/s", "-i", search)
    assert status == 0
    assert out == b"line one\nline two\n"
    assert server.lines == [line]


@pytest.mark.parametrize("length", [0, 1, 255, 256, 1023, 1024, 5000])
def test_selector_length(server, length):
    """The selector isn't cut."""
    selector = b"/" + b"p" * length
    server.items[selector] = TEXT
    status, out = manual(server, "-t", "0", "-p", selector.decode())
    assert status == 0
    assert out == b"line one\nline two\n"
    assert server.lines == [selector]


@pytest.mark.parametrize("plus", [b"", b"\t+", b"\t?"])
def test_stdin(server, plus):
    """A menu line on stdin sends a plain Gopher request.

    There's no Gopher+ command, even for a Gopher+ item.
    """
    server.items[b"/hello"] = TEXT
    line = b"0Hello\t/hello\t127.0.0.1\t%d%s\n" % (server.port, plus)
    status, out = gophfilt(stdin=line)
    assert status == 0
    assert out == b"line one\nline two\n"
    assert server.lines == [b"/hello"]


@pytest.mark.parametrize("length", [
    1, 1021, 1022, 1023, 1024, 1025, 2043, 2044, 2045, 2046, 2047, 5000])
@pytest.mark.parametrize("end", [b"\r\n", b"\n"])
def test_line_length(server, length, end):
    """A long line stays one line."""
    lines = [b"first", b"x" * length, b".", b"not this"]
    server.items[b"/f"] = end.join(lines) + end
    status, out = manual(server, "-t", "0", "-p", "/f")
    assert status == 0
    assert out == b"first\n" + b"x" * length + b"\n"


@pytest.mark.parametrize("data,wanted", [
    (b"", b""),
    (b".", b""),
    (b".\r\n", b""),
    (b"\r\n.\r\n", b"\n"),
    (b"no end", b"no end\n"),
    (b"cr\r", b"cr\n"),
    (b"a\rb\r\n", b"a\rb\n"),
    (b"..\r\n.x\r\nx.\r\n.\r\n", b"..\n.x\nx.\n"),
    # The "." is in the second part of a long line
    (b"x" * 1022 + b".\r\n" + b"y\r\n.\r\n", b"x" * 1022 + b".\ny\n"),
    (b"x" * 1023 + b".\r\n" + b"y\r\n.\r\n", b"x" * 1023 + b".\ny\n"),
    (b"x" * 1021 + b"\r" + b"y\r\n.\r\n", b"x" * 1021 + b"\ry\n"),
])
def test_text_end(server, data, wanted):
    """A line with just "." ends the text."""
    server.items[b"/f"] = data
    status, out = manual(server, "-t", "0", "-p", "/f")
    assert status == 0
    assert out == wanted


def held(server, itemtype, data, seconds):
    """Fetch data from a server that keeps the connection open.

    Returns the exit status, the output, and how long it took.
    """
    server.items[b"/h"] = data
    server.holds.add(b"/h")
    start = time.monotonic()
    status, out = manual(server, "-t", itemtype, "-p", "/h",
                         "-T", str(seconds))
    return status, out, time.monotonic() - start


@pytest.mark.parametrize("itemtype, data, wanted", [
    ("9", b"abc", b"abc"),
    ("9", b"x" * 3000, b"x" * 3000),
    ("0", b"line\r\nabc", b"line\nabc\n"),
    # The CR is the last byte that fits in the buffer
    ("0", b"x" * 1021 + b"\r", b"x" * 1021 + b"\n"),
])
def test_one_timeout(server, itemtype, data, wanted):
    """gophfilt waits for only one timeout after some data."""
    status, out, elapsed = held(server, itemtype, data, 3)
    assert status == 256 - 7
    assert out == wanted
    assert 2.5 < elapsed < 5.5


@pytest.mark.parametrize("data, wanted", [
    (b"", b""),
    (b"abc", b"abc\n"),
    (b"abc\r", b"abc\n"),
    (b"\r", b"\n"),
    (b"abc\r\n", b"abc\n"),
    (b".", b""),
    (b"x" * 1020 + b"\r", b"x" * 1020 + b"\n"),
    (b"x" * 1021, b"x" * 1021 + b"\n"),
    (b"x" * 1022, b"x" * 1022 + b"\n"),
    (b"x" * 1023, b"x" * 1023 + b"\n"),
    (b"x" * 3000, b"x" * 3000 + b"\n"),
])
def test_unfinished_line(server, data, wanted):
    """gophfilt writes a line that isn't complete at the timeout."""
    status, out, _ = held(server, "0", data, 1)
    assert status == 256 - 7
    assert out == wanted


@pytest.mark.parametrize("itemtype", ["0", "9"])
def test_slow_reader(server, itemtype):
    """The timeout is for the server, and not for the reader of the output."""
    data = b"line\r\n" * 100000
    server.items[b"/f"] = data
    with subprocess.Popen(
            [os.path.join(BUILD, "gophfilt", "gophfilt"), "-T", "1",
             "-h", "127.0.0.1", "-s", str(server.port), "-t", itemtype,
             "-p", "/f"], stdout=subprocess.PIPE) as proc:
        time.sleep(2.5)
        out = proc.communicate(timeout=TIMEOUT)[0]
    if itemtype == "0":
        data = data.replace(b"\r", b"")
    assert len(out) == len(data)
    assert out == data
    assert proc.returncode == 0


@pytest.mark.skipif(not os.path.exists("/dev/full"), reason="no /dev/full")
@pytest.mark.parametrize("hold", [False, True])
@pytest.mark.parametrize("itemtype", ["0", "1", "7", "9", "g"])
@pytest.mark.parametrize("length", [1, 1023, 4096, 4097, 300000])
def test_write_error(server, itemtype, length, hold):
    """A write error gives -6, even if there's a timeout too."""
    server.items[b"/f"] = b"x" * length
    if hold:
        server.holds.add(b"/f")
    with open("/dev/full", "wb") as full:
        status = subprocess.run(
            [os.path.join(BUILD, "gophfilt", "gophfilt"), "-T", "1",
             "-h", "127.0.0.1", "-s", str(server.port), "-t", itemtype,
             "-p", "/f"], stdout=full, timeout=TIMEOUT).returncode
    assert status == 256 - 6


@pytest.mark.parametrize("itemtype", ["0", "9"])
def test_write_error_stops(server, itemtype):
    """gophfilt doesn't wait for more data after a write error."""
    server.items[b"/f"] = b"line\r\n" * 50000
    server.holds.add(b"/f")
    limit = "import os, resource, signal, sys\n" \
            "signal.signal(signal.SIGXFSZ, signal.SIG_IGN)\n" \
            "resource.setrlimit(resource.RLIMIT_FSIZE, (5000, 5000))\n" \
            "os.execv(sys.argv[1], sys.argv[1:])\n"
    start = time.monotonic()
    with tempfile.TemporaryFile() as out:
        status = subprocess.run(
            [sys.executable, "-I", "-S", "-c", limit,
             os.path.join(BUILD, "gophfilt", "gophfilt"), "-T", "10",
             "-h", "127.0.0.1", "-s", str(server.port), "-t", itemtype,
             "-p", "/f"], stdout=out, timeout=TIMEOUT).returncode
        # The BSDs refuse all of a write past the limit, instead of a part
        assert os.fstat(out.fileno()).st_size <= 5000
    assert status == 256 - 6
    assert time.monotonic() - start < 5


@pytest.mark.skipif(not os.path.exists("/dev/full"), reason="no /dev/full")
@pytest.mark.parametrize("itemtype, data", [("0", b".\r\n"), ("9", b"")])
def test_nothing_to_write(server, itemtype, data):
    """An empty item isn't an error if we can't write."""
    server.items[b"/f"] = data
    with open("/dev/full", "wb") as full:
        status = subprocess.run(
            [os.path.join(BUILD, "gophfilt", "gophfilt"),
             "-h", "127.0.0.1", "-s", str(server.port), "-t", itemtype,
             "-p", "/f"], stdout=full, timeout=TIMEOUT).returncode
    assert status == 0
