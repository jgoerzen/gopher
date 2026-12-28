#!/bin/sh
#
# Compare the ncurses and check versions pinned in
# tools/build-musl-libs.sh against upstream, and update the
# *_VERSION and *_SHA256 lines in place for anything newer.  Run
# from the repository root.  Requires curl, gh, GNU sed, sort -V,
# and sha256sum.
#
# ncurses and check each have a single active release line, so their
# absolute latest version is used.
#
# Usage: tools/update-musl-libs-check.sh <summary-output-file>
# The summary file gets a one-line-per-library report, meant for
# both a CI job summary and a pull request body.

set -e

SCRIPT=tools/build-musl-libs.sh
SUMMARY=${1:?"usage: $0 <summary-output-file>"}
: > "$SUMMARY"

current_version() {
    sed -n "s/^$1=//p" "$SCRIPT"
}

# Downloads the given URL and prints its sha256.  Used both to pin a
# new version's checksum and, incidentally, to prove the tarball is
# actually fetchable before it's committed.
sha256_of() {
    curl -sSfL "$1" | sha256sum | cut -d' ' -f1
}

update_pin() {
    lib=$1 old=$2 new=$3 url=$4
    if [ "$old" = "$new" ]; then
        echo "* $lib: up to date ($old)" >> "$SUMMARY"
        return
    fi
    sha256=$(sha256_of "$url")
    sed -i "s/^${lib}_VERSION=.*/${lib}_VERSION=$new/" "$SCRIPT"
    sed -i "s/^${lib}_SHA256=.*/${lib}_SHA256=$sha256/" "$SCRIPT"
    echo "* $lib: $old -> $new" >> "$SUMMARY"
}

echo "## musl library pin check" >> "$SUMMARY"

# ncurses (GNU FTP directory listing)
NCURSES_OLD=$(current_version NCURSES_VERSION)
NCURSES_NEW=$(curl -sSfL https://ftp.gnu.org/gnu/ncurses/ \
    | grep -oE 'ncurses-[0-9]+\.[0-9]+\.tar\.gz' \
    | sed 's/ncurses-//; s/\.tar\.gz//' \
    | sort -Vu | tail -1)
update_pin NCURSES "$NCURSES_OLD" "$NCURSES_NEW" \
    "https://ftp.gnu.org/gnu/ncurses/ncurses-$NCURSES_NEW.tar.gz"

# check (GitHub Releases)
CHECK_OLD=$(current_version CHECK_VERSION)
CHECK_NEW=$(gh api repos/libcheck/check/releases/latest --jq .tag_name)
CHECK_URL="https://github.com/libcheck/check/releases/download"
update_pin CHECK "$CHECK_OLD" "$CHECK_NEW" \
    "$CHECK_URL/$CHECK_NEW/check-$CHECK_NEW.tar.gz"
