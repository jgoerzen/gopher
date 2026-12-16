"""Tests for titles at the top of a menu or a dialog box.

Build with AddressSanitizer to catch overflows that might not show otherwise.
"""
import pytest


def shown(title, width):
    """Return the text that the client shows for title."""
    if len(title) <= width:
        return title
    return title[:width - 3] + b"..."


@pytest.mark.parametrize("columns, length", [
    (80, 1), (80, 79), (80, 80), (80, 81), (80, 255), (80, 256), (80, 1000),
    (255, 254), (255, 255), (255, 256),
    (256, 255), (256, 256), (256, 257),
    (300, 255), (300, 256), (300, 299), (300, 300), (300, 301), (300, 1000),
])
def test_menu_title(server, start_client, columns, length):
    """The client shortens a menu title that's wider than the screen."""
    title = b"M" * (length - 1) + b"e"
    server.menu((b"1" + title, b"/m"), (b"0other", b"/f"))
    server.items[b"/m"] = b"0item\t/f\t127.0.0.1\t1\r\n.\r\n"
    client = start_client(columns=columns)
    client.send(b"\r")
    client.expect(shown(title, columns))
    client.expect(b"item")
    client.expect(b"Page: 1/1")


@pytest.mark.parametrize("columns", [80, 300])
@pytest.mark.parametrize("length", [1, 70, 78, 79, 255, 256, 298, 299, 1000])
def test_dialog_title(server, start_client, columns, length):
    """The client shortens a dialog title that's wider than the dialog."""
    title = b"M" * (length - 1) + b"e"
    server.menu((b"0" + title, b"/f"))
    client = start_client(columns=columns)
    client.send(b"D")
    client.expect(shown(title, columns - 2))
    client.expect(b"Zmodem")
    client.expect(b"Choose a download method")
    client.send(b"\x07")
    client.expect(b"Page: 1/1")
