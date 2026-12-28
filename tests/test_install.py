"""Tests for make install, using a copy of the build in a scratch directory."""
import os
import re
import shutil
import subprocess

import pytest

from conftest import BUILD


def have_compiler():
    """Return True if we have the compiler from the Makefile.config of BUILD.

    The build may have used one in a container, as the i386 build in CI does.
    """
    try:
        with open(os.path.join(BUILD, "Makefile.config"),
                  errors="replace") as config:
            for line in config:
                if re.match(r"CC\s*=\s*\S", line):
                    compiler = line.split("=", 1)[1].split()[0]
                    return shutil.which(compiler) is not None
    except FileNotFoundError:
        pass
    return True


pytestmark = [
    pytest.mark.skipif(
        not (os.path.exists(os.path.join(BUILD, "configure"))
             and os.path.exists(os.path.join(BUILD, "config.status"))),
        reason="the build directory has no configured source tree"),
    pytest.mark.skipif(
        not have_compiler(), reason="needs the compiler of the build")]


def run(tree, command):
    """Run a shell command in tree and return its output."""
    env = {k: v for k, v in os.environ.items()
           if k not in ("DESTDIR", "MAKEFLAGS", "MFLAGS", "MAKELEVEL")}
    result = subprocess.run(command, shell=True, cwd=tree, env=env,
                            stdin=subprocess.DEVNULL, capture_output=True,
                            errors="replace")
    assert result.returncode == 0, result.stdout + result.stderr
    return result.stdout


@pytest.fixture
def tree(tmp_path):
    """Return a copy of the build in tmp_path."""
    copy = tmp_path / "tree"
    shutil.copytree(BUILD, copy, symlinks=True, ignore=shutil.ignore_patterns(
        ".git", "debian", "tests", "__pycache__", "v-*"))
    return copy


def configure(tree, *args):
    """Add arguments to the configure command of the build."""
    run(tree, 'eval "set -- $(./config.status --config)" && '
              './configure "$@" ' + " ".join(args))


def installed(root):
    """Return a dict from the path of each file under root to its mode."""
    found = {}
    for directory, _, names in os.walk(root):
        for name in names:
            path = os.path.join(directory, name)
            found[os.path.relpath(path, root)] = os.stat(path).st_mode & 0o777
    return found


def files(prefix, man, etc):
    """Return the files that make install creates, with their modes."""
    return {
        prefix + "/bin/gopher": 0o755,
        prefix + "/bin/gophfilt": 0o755,
        etc + "/gopher.rc": 0o644,
        etc + "/gopherremote.rc": 0o644,
        etc + "/gopher.hlp": 0o644,
        man + "/man1/gopher.1": 0o644,
        man + "/man1/gophfilt.1": 0o644,
        man + "/man5/gopherrc.5": 0o644,
    }


def test_destdir(tree, tmp_path):
    """DESTDIR goes before each path once, and isn't in the programs."""
    configure(tree, "--prefix=/opt/gopher")
    for name in ("gopher/gopher", "gopher/gopherrc.o", "gopher/gopher.o"):
        os.unlink(tree / name)
    stage = tmp_path / "stage"
    run(tree, "make install DESTDIR=%s" % stage)
    assert installed(stage) == files(
        "opt/gopher", "opt/gopher/share/man", "opt/gopher/etc")
    program = (stage / "opt/gopher/bin/gopher").read_bytes()
    assert b"/opt/gopher/etc/gopher.rc" in program
    assert str(stage).encode() not in program


def test_destdir_directories(tree, tmp_path):
    """DESTDIR goes before the directories given to configure."""
    # A build that ignores DESTDIR would install in tmp_path
    configure(tree, "--prefix=%s/usr" % tmp_path,
              "--sysconfdir=%s/etc" % tmp_path,
              "--mandir=%s/man" % tmp_path)
    stage = tmp_path / "stage"
    run(tree, "make install DESTDIR=%s" % stage)
    root = str(tmp_path).lstrip("/")
    assert installed(stage) == files(root + "/usr", root + "/man",
                                     root + "/etc")
    assert not (tmp_path / "usr").exists()
    assert not (tmp_path / "man").exists()
    assert not (tmp_path / "etc").exists()


def test_no_destdir(tree, tmp_path):
    """Without DESTDIR, the files go to the prefix.

    Installing again replaces the files and keeps the old programs.
    """
    prefix = tmp_path / "a" / "b" / "prefix"
    configure(tree, "--prefix=%s" % prefix)
    run(tree, "make install")
    expected = files("", "/share/man", "/etc")
    expected = {k.lstrip("/"): v for k, v in expected.items()}
    assert installed(prefix) == expected
    run(tree, "make install")
    expected.update({"bin/gopher.old": 0o755, "bin/gophfilt.old": 0o755})
    assert installed(prefix) == expected


@pytest.mark.parametrize("directory, program", [
    ("gopher", "gopher"), ("gophfilt", "gophfilt")])
def test_one_directory(tree, tmp_path, directory, program):
    """Each program installs without the other one."""
    stage = tmp_path / "stage"
    configure(tree, "--prefix=/opt/gopher")
    run(tree / directory, "make install DESTDIR=%s" % stage)
    assert installed(stage)["opt/gopher/bin/" + program] == 0o755
