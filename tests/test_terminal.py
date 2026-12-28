"""Tests for terminals of unusual sizes."""
import os
import sys
import time

import pytest

from conftest import Client


@pytest.mark.parametrize("items", [1, 10])
@pytest.mark.parametrize("lines", [1, 2, 3, 4, 5, 6, 7])
def test_few_lines(server, tmp_path, lines, items):
    """The client runs on a terminal with few lines and quits normally."""
    server.menu(*[(b"0item %d" % n, b"/i") for n in range(items)])
    home = tmp_path / "home"
    home.mkdir()
    (home / ".gopherrc").write_bytes(b"")
    env = {**{k: v for k, v in os.environ.items()
              if k not in ("TERM", "LINES", "COLUMNS")},
           "HOME": str(home), "LINES": str(lines)}
    client = Client(["-p", "/", "127.0.0.1", str(server.port)],
                    str(tmp_path), env)
    try:
        client.expect(b"Page: 1/")
        client.send(b"jjjjjjjjjjj")
        client.send(b"Q")
        assert client.wait() == 0
    finally:
        client.close()


@pytest.mark.parametrize("columns", [1, 2, 5, 10, 20, 30])
def test_few_columns(server, tmp_path, columns):
    """The client draws the pager and dialogs on a narrow terminal.

    UBSAN_OPTIONS makes a build with UBSan stop at the first report.
    """
    if columns < 3 and sys.platform.startswith("netbsd"):
        pytest.skip("initscr() on NetBSD exits on a terminal this narrow")
    server.menu((b"0" + b"T" * 100, b"/f"))
    server.items[b"/f"] = b"text " * 100 + b"\r\n.\r\n"
    home = tmp_path / "home"
    home.mkdir()
    (home / ".gopherrc").write_bytes(b"")
    env = {**{k: v for k, v in os.environ.items()
              if k not in ("TERM", "LINES", "COLUMNS")},
           "HOME": str(home),
           "UBSAN_OPTIONS": "halt_on_error=1:abort_on_error=1"}
    client = Client(["-p", "/", "127.0.0.1", str(server.port)],
                    str(tmp_path), env, columns)
    try:
        # The pager, the download dialog, and the item description
        for keys in (b"\r", b"u", b"D", b"\x07", b"=", b"u", b"Q"):
            time.sleep(0.2)
            client.send(keys)
        assert client.wait() == 0
    finally:
        client.close()
