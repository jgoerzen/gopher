"""Tests for the message catalogs in gopher/locales.

With --enable-locale, Gtxt() returns the message from the catalog instead of
the default string in the source, and the client uses it as a format for
printf().  So each message needs the same conversions as its default string,
in the same order.
"""
import glob
import os
import re
import shutil
import subprocess

import pytest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# A printf() conversion.  Group 1 is the length modifier and the type.
CONVERSION = re.compile(
    rb"%[-+ #0']*(?:\*|\d+)?(?:\.(?:\*|\d*))?"
    rb"((?:hh|h|ll|l|L|j|z|t)?[diouxXeEfFgGaAcspn%])")

# A C string literal.  Group 1 is the text between the quotes.
LITERAL = rb'"((?:[^"\\\n]|\\.)*)"'

# A call to Gtxt() with one or more adjacent literals and a number
GTXT = re.compile(
    rb"Gtxt\s*\(\s*((?:" + LITERAL + rb"\s*)+),\s*(\d+)\s*\)")


def conversions(text):
    """Return the conversions in text, without %%.  %i counts as %d."""
    found = []
    for match in CONVERSION.finditer(text):
        spec = match.group(1)
        if spec != b"%":
            found.append(spec.replace(b"i", b"d"))
    return found


def defaults():
    """Return a dict from message numbers to sets of default strings."""
    found = {}
    sources = []
    for pattern in ("gopher/*.c", "object/*.c", "gophfilt/*.c"):
        sources += glob.glob(os.path.join(ROOT, pattern))
    for path in sources:
        with open(path, "rb") as f:
            source = f.read()
        for match in GTXT.finditer(source):
            text = b"".join(re.findall(LITERAL, match.group(1)))
            found.setdefault(int(match.group(3)), set()).add(text)
    return found


def messages(path):
    """Return a list of (number, text) for the messages in a catalog."""
    with open(path, "rb") as f:
        lines = f.read().replace(b"\r\n", b"\n").split(b"\n")
    found = []
    i = 0
    while i < len(lines):
        match = re.match(rb"(\d+)\s(.*)$", lines[i])
        i += 1
        if match is None:
            continue
        text = match.group(2)
        # A backslash at the end of a line continues the message
        while (text.endswith(b"\\") and not text.endswith(b"\\\\")
               and i < len(lines)):
            text = text[:-1] + lines[i]
            i += 1
        found.append((int(match.group(1)), text))
    return found


CATALOGS = sorted(glob.glob(os.path.join(ROOT, "gopher", "locales", "*.msg")))
DEFAULTS = defaults()


def test_sources_found():
    """Make sure that we can find the calls to Gtxt() in the source."""
    assert len(DEFAULTS) > 200
    assert DEFAULTS[184] == {b"\\nPress %sRETURN%s to continue"}


def test_one_default():
    """Each message number has one set of conversions in the source."""
    for number, texts in DEFAULTS.items():
        assert len({tuple(conversions(t)) for t in texts}) == 1, number


@pytest.mark.parametrize("path", CATALOGS, ids=os.path.basename)
def test_conversions(path):
    """Each message has the conversions of its default string."""
    bad = []
    for number, text in messages(path):
        for default in DEFAULTS.get(number, ()):
            if conversions(text) != conversions(default):
                bad.append(number)
    assert bad == []


# Messages in En_US.msg that differ from the string in the source on purpose or
# in ways that don't matter
DIFFERENT = {
    # doc/knownbugs.md has these two
    49, 50,
    # Small differences in wording
    5, 148, 164, 178, 227,
    # This one is only for translations
    232,
}


def test_english():
    """A number in the source belongs to the same message in En_US.msg.

    This finds a call to Gtxt() with a wrong number.
    """
    def plain(text):
        """Return text without the quotes and the space around it."""
        return text.strip(b'" ').replace(b"\\n", b" ").strip()

    english = dict(messages(os.path.join(ROOT, "gopher/locales/En_US.msg")))
    bad = {number for number, texts in DEFAULTS.items()
           if number in english
           and {plain(text) for text in texts} != {plain(english[number])}}
    assert bad == DIFFERENT


@pytest.mark.skipif(shutil.which("gencat") is None, reason="needs gencat")
@pytest.mark.parametrize("path", CATALOGS, ids=os.path.basename)
def test_gencat(path, tmp_path):
    """gencat converts each catalog without complaining.

    In the C locale it rejects characters that aren't ASCII, unless the
    catalog names its character set.
    """
    output = tmp_path / "gopher.cat"
    result = subprocess.run(["gencat", str(output), path],
                            env={**os.environ, "LC_ALL": "C"},
                            stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    assert (result.returncode, result.stdout) == (0, b"")
    catalog = output.read_bytes()
    for number, text in messages(path):
        # Compare the text before the first escape sequence
        text = text.strip().strip(b'"').split(b"\\")[0]
        assert text in catalog, number
