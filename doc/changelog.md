# Gopher Changelog

This file lists changes starting with Gopher 4.0.0.  See `debian/changelog`
for the changes in earlier releases.

# Gopher 4.1.0

NOT YET RELEASED

Gopher 4.1.0 primarily adds support for UTF-8.

## Security fixes

- On NetBSD, text from a server could send escape sequences to your terminal,
  which can change its settings or what you see.  Other systems aren't affected,
  since their curses library renders control characters textually.  The UTF-8
  support on NetBSD fixes this itself, and a direct fix that is relevant for
  non-UTF-8 builds was also applied. (old)

## Behavior changes

- The client now uses the locale from `LC_ALL`, `LC_CTYPE`, or `LANG` to decide
  what your terminal can show.  If none of them is set, or you use the C locale,
  text that isn't ASCII shows up as similar ASCII characters or as `?`, where
  before the bytes went to the terminal as they were.  Most modern users should
  et `LANG` to a locale with UTF-8, such as `en_US.UTF-8`, or run `gopher -u`.

- What you type in a search or a form is sent in UTF-8, even if your locale has
  another character set.  For a server that wants something else, add a
  `HostCharset` line to `~/.gopherrc`.

- An older client drops the new `Charset` and `HostCharset` lines when it
  writes `~/.gopherrc`.

- Gopher needs a curses library with wide characters, such as `ncursesw`, for
  UTF-8 support.  Without one, or if you pass `--disable-utf8` to `configure`,
  you get a client that works as before.

## New features

- Menus, documents, forms, and everything else now show UTF-8 text correctly,
  including wide characters such as Japanese and emoji.  You can also type it,
  search for it, and use it in file names.

- Text in ISO-8859-1 from older servers now shows correctly in any locale.  The
  client can usually differentiate it from UTF-8 automatically.  Unlike HTTP,
  the Gopher protocol has no character set indication, so this is an imperfect
  guess.

- For situations where we can't guess correctly, the `Charset` and `HostCharset`
  lines in `~/.gopherrc` set another character set, such as KOI8-R, for all
  servers or for one.  `Charset` is also in the menu of the `O` command.

- The new option `-u` causes local UTF-8 interaction even if your locale says
  something else.

## Bugs Fixed

- Fixed lines with tabs in the pager, which were too long for the screen and
  pushed the rest of the page out of place.  (old)

- Fixed the pager showing an empty line after each line that's as wide as the
  screen, and losing the rest of a line that has a NUL byte.  (old)

- Fixed the columns of the `=` command, and the missing language code, for a
  language that the client doesn't have a name for.  (old)

# Gopher 4.0.0

December 28, 2026

Gopher 4.0.0 is the result of an extensive effort to modernize the Gopher
codebase, let it compile cleanly on more modern platforms, and address security
issues.

UTF-8 support will be added in a future release.  Since it implies certain
compatibility changes, I wanted to get this release out with its security and
portability fixes first.

In this changelog, fixes marked "(old)" are for bugs that were already in Gopher
2.3.1 in August 2000.  For a newer bug, the entry names the release, the year,
and the commit that it came from.

## Security fixes

At this time, CVE numbers are placeholders until proper CVEs are issued.

It is likely there is no safe version of Gopher prior to 4.0.0 relative to these
fixes.

### Injection into commands, mail, and files

- **CVE-XXXX-00001**: The gripe (`g`) command sends an email to a server
  administrator.  The destination email address was passed unchecked through the
  shell. (old)

- **CVE-XXXX-00002**: A host name with spaces in a telnet or tn3270 item could
  add options to the telnet command, even with `-s`.  It couldn't run other
  commands, since gopher doesn't use a shell for this.  (old)

- **CVE-XXXX-00003**: The URL of an HTML item could add options to the command
  line of the web browser that the client starts to show it, such as `lynx`.  A
  hostile server could use this when you opened the item.  This only affected
  you if `text/html` is mapped to a browser, which the `gopher.rc` that comes
  with the client does.  (old)

- **CVE-XXXX-00004**: A newline in text from a server could add lines to
  `gopherrc`.  A hostile server could use this when you made a bookmark.  (old)

- **CVE-XXXX-00005**: The title of an item could add header lines to the
  message when you mailed the item with `m`.  A hostile server could use this.
  (old)

### Memory corruption

- **CVE-XXXX-00006**: Buffer overflows in gopher existed in 17 situations.  A
  hostile server could use all of them.  (old)

- **CVE-XXXX-00007**: Malformed data from a Gopher+ server could crash the
  client, and in some cases, could also corrupt memory due to use-after-free.  A
  hostile server could use this when you opened an item or a menu from it.
  (old)

### Data from the wrong place

- **CVE-XXXX-00008**: If a server reset the connection, a binary file that you
  saved or downloaded could end up with data from an earlier connection or from
  uninitialized memory, and gophfilt wrote the same to stdout.  The client also
  lost up to 4 KB of data that arrived before the reset.  A hostile server
  could use this when you saved or opened an item from it.  (old)

- **CVE-XXXX-00009**: Data that a server sent after the end of a menu could
  become the start of the next menu, even if that one came from another server.
  (old)

### Reads past the end of data, and crashes

- **CVE-XXXX-00010**: The client read past the end of a short line from a CSO
  server, and could show text from an earlier line.  (old)

- **CVE-XXXX-00011**: Opening a CSO item crashed the client if a line in the
  list of fields had no name.  A hostile server could use this when you opened
  the item.  The Deus Rex research team reported this bug.  (old)

- **CVE-XXXX-00012**: Saving an item crashed the client if the file name
  started with `~` and had no `/`, which could happen even with the default
  name, since that comes from the title.  A hostile server could use this when
  you saved the item.  (old)

- **CVE-XXXX-00013**: Using `m` on an item of 2 GB or more could crash the
  client.  A hostile server could use this when you mailed the item.  (old)

## Behavior changes

- The environment variables `GOPHER_TELNET`, `GOPHER_TN3270`, `GOPHER_HTML`,
  and `GOPHER_PRINTER` now work as the man page says, where before only the
  VMS client used them.  They take precedence over `~/.gopherrc`, so unset them
  if you want to keep the commands in that file.  They're ignored with `-s` and
  `-S`.

- `make install` now puts the man pages in `PREFIX/share/man` instead of
  `PREFIX/man`.  Pass `--mandir` to `configure` if you want them somewhere
  else.  This doesn't affect the Debian package.

- `make install DESTDIR=/stage` now puts each file in `/stage` followed by the
  directory that was given to `configure`.  If you have a packaging script that
  also passes `prefix=/stage/usr`, take that out.

- If you give more than one server on the command line, such as
  `gopher host1 70 host2 70`, the client now starts with the first one.
  Before, it picked one of the first two at random.

- The settings `CLIENT2_HOST`, `CLIENT2_PATH`, and `CLIENT2_PORT` in `conf.h`
  are gone.  If you build gopher with your own `conf.h`, set `CLIENT1_HOST`.

## Build changes

- Gopher now builds with GCC 15, 16, and 17, with musl libc, on macOS, and on
  FreeBSD, NetBSD, and OpenBSD with the compiler and `make` in the base system.
  CI verifies these builds.
  
- Binaries for Linux (several flavors), MacOS, FreeBSD, NetBSD, and OpenBSD are
  built automatically for each release in Github CI.

- Added unit tests, which you run with `make check`, and tests of the client
  and the filter, which you run with `pytest`.
  
- gnulib is no longer needed to build on any platform.

## Bugs Fixed

- Fixed several buffer overflows with long local values, such as the `TERM`
  and `HOME` environment variables, commands in `gopherrc`, file names, and
  lines typed on a wide terminal.  A `TERM` of 20 bytes or more, such as
  `screen.xterm-256color`, was enough.  Resizing the terminal, and using
  `builtin-download` in a directory of 99 files or more, could also overwrite
  memory.  (old)

- Fixed several other crashes, such as after an upload that took less than a
  second, with a text bookmark that has no `Name=` line, on very small
  terminals, and when memory ran out.  (old)

- Fixed a crash when an external command had 245 bytes or more.  (3.0.11, 2005,
  68baef9)

- Fixed the client hanging at 100% CPU after an external command if the program
  that started it ignored SIGCHLD.  (old)

- Fixed Control-C on Linux, which only interrupted a connection or a transfer
  once, and then did nothing until you quit the client.  (old)

- Fixed the client exiting if it couldn't create a file in `/tmp`, such as when
  `/tmp` was full.  (old)

- Fixed the client exiting if you gave two servers on the command line and the
  one that it picked didn't answer.  It now tries the next one.  (old)

- Fixed lines of 1023 bytes or more in a text file being split when you
  displayed, saved, or printed them, or fetched them with `gophfilt`.  (old)

- Fixed long selectors in bookmarks being cut.  (old)

- Fixed long selectors in `http` and `ftp` URLs being cut.  (2.3.1-11, 2001,
  5f07cc9)

- Fixed the client dropping bookmarks in `~/.gopherrc` that had a `Domain=` or
  `Domain_pat=` line.  (old)

- Fixed `gophfilt -T` losing some of the data that arrived before a timeout.
  (old)

- Fixed `gophfilt` losing data when the program that reads its output paused
  for longer than the `-T` timeout, which is 10 seconds by default.  (old)

- Fixed `gophfilt` exiting with 0 when it couldn't write all of its output,
  such as on a full disk.  It now exits with -6, which a shell shows as 250.
  (old)

- Fixed the client not telling you when it couldn't write all of an item or a
  menu, such as on a full disk.  You now get one error message, and the partial
  file is removed.  (old)

- Fixed the client showing "Problems Writing" if you quit a display command
  that begins with `|`, such as `|xv -`, before it had read the whole item.
  (old)

- Fixed the client not telling you when it couldn't run the mail program for a
  gripe or for the `m` command.  (old)

- Fixed the list of choices running over the border of its box if the default
  choice was long, or if a translation of "(default)" was.  (old)

- Fixed wrong messages in a client built with `--enable-locale`, such as
  "Cannot send mail to null address..." for a gripe without a subject.  (old)

- Fixed some failures of upload, download, and print commands being reported as
  a success.  (old)

- Fixed a bug that kept you from uploading a file with spaces or quotes in its
  name.  The name can't start with `-` any more.  (old)

- Fixed the client saving later files in `/tmp` after a failed download.  (old)

- Fixed `r` on an item such as telnet or CSO, which connected to the host of
  that item instead of going to the root menu of the current server.  (old)

- Fixed saving to a command, such as `|sort > file`, which failed on Linux with
  "Couldn't create".  (old)

- Fixed display commands that end with `&`, and the player for sound items,
  taking your keystrokes, mixing their output with the screen, and leaving
  zombie processes.  They can't use the terminal any more, so if you have one
  that needs it, take out the `&`.  (old)

- Fixed several problems with display commands that begin with `|`, and with
  quotes in external commands.  (old)

- Fixed `http` and `ftp` URLs asking for `//path` instead of `/path`, wrong
  URLs for items with non-ASCII selectors, and ports above 65535 connecting to
  another port.  (old)

- Fixed `gopher` and `gophfilt` sometimes hanging on OpenBSD when they
  connected to a server on the same machine.  (old)

- Fixed the client showing "Unknown error" for every failed connection instead
  of the reason.  (3.0.2, 2002, 5253445)

- Fixed the menu and the pager not being redrawn when you resized the terminal.
  (old)

- Fixed several leaks of memory, connections, and file descriptors that
  affected long sessions.  (old)

- Fixed an extra delay of 200 ms when fetching an item from some servers, such
  as those on NetBSD.  (old)

- Fixed keys that you typed while a telnet session or an external viewer was
  running answering the "Press <RETURN> to continue" prompt.  (old)

- Fixed several display problems with Latin-1 characters, long error messages,
  Gopher+ forms, and large files in the pager.  (old)

- Fixed the message catalogs not building on glibc and the BSDs.  (old)

- Fixed `make install` stopping if the prefix didn't exist, and installing the
  configuration files with mode 0755 instead of 0644.  (old)

- Fixed the `gopherrc` man page dropping the line with the example display and
  print commands, `'more -d %s' or 'lpr %s'`.  (old)
