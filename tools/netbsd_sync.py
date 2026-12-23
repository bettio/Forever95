#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Keep third_party/netbsd in step with NetBSD's release branch (ADR-696).

The files there are NetBSD's own, byte for byte, at one commit of the branch
its SOURCE.txt names, each pinned by its SHA-256. This asks NetBSD's
repository what has changed since in the files we have, and takes it.

  netbsd_sync.py check          what is newer, listed; exits 1 when something is
  netbsd_sync.py update [REV]   take the branch as it is now, or at REV, and say what came with it
  netbsd_sync.py add PATH...    take more files, at the commit pinned
  netbsd_sync.py drop PATH...   leave files out
  netbsd_sync.py unread BUILD   the files that no compile of a built tree reads, to leave out
  netbsd_sync.py notices        write NOTICES.txt, every copyright and licence of the files, again

  --record FILE   another SOURCE.txt than the tree's
  --stamp FILE    where check notes the day it was made and what it found

Only the commits and the folders' lists are fetched, not the files, but for
those that are taken: some megabytes, into a folder that is deleted afterwards.
NetBSD's repository on GitHub is made from its CVS one. Should it ever be made
anew, with other commit numbers, ours is found by what is in the files.
"""

import argparse
import datetime
import hashlib
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RECORD = os.path.join(ROOT, "third_party", "netbsd", "SOURCE.txt")
FIELDS = ("Upstream", "Branch", "Commit", "Date")
NOTICES = "NOTICES.txt"
# A pull-up's message names each file with its revision, which the list of files says already.
REVISION_LINE = re.compile(r"^\s*\S+: revision [0-9.]+")
MESSAGE_NOISE = ("Pull up following revision(s)", "Pullup the following")


class SyncError(Exception):
    """Something that keeps the tree from being compared or changed."""


class Record:
    """SOURCE.txt: its fields, its pins, and the words around them, which stay as they are."""

    def __init__(self, path):
        self.path = path
        self.folder = os.path.dirname(os.path.abspath(path))
        with open(path, encoding="utf-8") as handle:
            lines = handle.read().splitlines()
        self.head = [line for line in lines if not line.startswith("sha256 ")]
        self.pins = {}
        for line in lines:
            if line.startswith("sha256 "):
                _, digest, name = line.split(" ", 2)
                self.pins[name] = digest
        self.fields = {}
        for name in FIELDS:
            found = [line for line in self.head if line.startswith(name + ":")]
            if len(found) != 1:
                raise SyncError(f"{path} has no line \"{name}: ...\", or several")
            self.fields[name] = found[0].split(":", 1)[1].strip()

    def set_field(self, name, value):
        width = max(len(field) for field in FIELDS) + 1
        self.fields[name] = value
        self.head = [f"{name + ':':<{width}} {value}" if line.startswith(name + ":") else line
                     for line in self.head]

    def write(self):
        while self.head and not self.head[-1]:
            self.head.pop()
        text = "\n".join(self.head) + "\n\n"
        text += "".join(f"sha256 {self.pins[name]} {name}\n" for name in sorted(self.pins))
        write_if_changed(self.path, text.encode())

    def file(self, name):
        return os.path.join(self.folder, name)

    def read(self, name):
        with open(self.file(name), "rb") as handle:
            data = handle.read()
        if hashlib.sha256(data).hexdigest() != self.pins[name]:
            raise SyncError(f"{name} is not the file SOURCE.txt pins")
        return data


class Upstream:
    """NetBSD's branch from the record's day on, in a repository of our own without its files."""

    def __init__(self, folder, record):
        self.git_dir = folder
        self.branch = record.fields["Branch"]
        self.git("init", "-q", "--bare")
        self.git("remote", "add", "origin", record.fields["Upstream"])
        self.git("config", "remote.origin.promisor", "true")
        self.git("config", "remote.origin.partialclonefilter", "blob:none")
        # The commit pinned has to be among them, and its day may have begun elsewhere.
        day = datetime.date.fromisoformat(record.fields["Date"]) - datetime.timedelta(days=2)
        ref = f"refs/heads/{self.branch}"
        self.git("fetch", "-q", "--filter=blob:none", f"--shallow-since={day.isoformat()}",
                 "origin", f"{ref}:{ref}")

    def git(self, *arguments, feed=None):
        environment = {**os.environ, "GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_NOSYSTEM": "1",
                       "GIT_DIR": self.git_dir, "GIT_TERMINAL_PROMPT": "0"}
        result = subprocess.run(["git", "-c", f"core.hooksPath={os.devnull}", *arguments],
                                input=feed, capture_output=True, env=environment)
        if result.returncode != 0:
            raise SyncError(f"git {arguments[0]}: {result.stderr.decode(errors='replace').strip()}")
        return result.stdout

    def tree(self, revision, names):
        """{name: blob} for those of the names that the revision has."""
        found = {}
        names = sorted(names)
        for start in range(0, len(names), 500):
            listing = self.git("ls-tree", "-r", "-z", revision, "--", *names[start:start + 500])
            for entry in listing.decode().split("\0"):
                if entry:
                    fields, name = entry.split("\t", 1)
                    found[name] = fields.split()[2]
        return found

    def contents(self, blobs):
        """{blob: bytes}, all asked for at once: one at a time takes minutes."""
        wanted = sorted(set(blobs))
        if not wanted:
            return {}
        self.git("-c", "fetch.negotiationAlgorithm=noop", "fetch", "-q", "--no-tags",
                 "--no-write-fetch-head", "--filter=blob:none", "--stdin", "origin",
                 feed="".join(blob + "\n" for blob in wanted).encode())
        stream = self.git("cat-file", "--batch",
                          feed="".join(blob + "\n" for blob in wanted).encode())
        found, at = {}, 0
        for blob in wanted:
            end = stream.index(b"\n", at)
            size = int(stream[at:end].split()[2])
            found[blob] = stream[end + 1:end + 1 + size]
            at = end + 1 + size + 1
        return found

    def commits(self, revisions):
        return self.git("rev-list", revisions).decode().split()

    def find(self, record):
        """The commit our files are of: the one pinned, or the newest whose files are ours."""
        known = self.commits(self.branch)
        if record.fields["Commit"] in known:
            return record.fields["Commit"]
        ours = {name: blob_name(record.read(name)) for name in record.pins}
        for commit in known:
            if self.tree(commit, ours) == ours:
                return commit
        raise SyncError(f"{record.fields['Commit']} is not in {self.branch} any more, and no "
                        "commit there has our files")

    def newer(self, old, new, names):
        """[(commit, day, message, names)] of the commits between that touch the names, oldest first."""
        listing = self.git("log", "--reverse", "--no-renames", "--format=%x01%H%x02%cs%x02%B%x02",
                           "--name-only", f"{old}..{new}", "--", *sorted(names)).decode(
                               errors="replace")
        found = []
        for entry in listing.split("\x01")[1:]:
            commit, day, message, touched = entry.split("\x02")
            found.append((commit, day, message, [name for name in touched.split("\n") if name]))
        return found


def blob_name(data):
    return hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest()


def write_if_changed(path, data):
    try:
        with open(path, "rb") as handle:
            if handle.read() == data:
                return
    except FileNotFoundError:
        os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + ".new", "wb") as handle:
        handle.write(data)
    os.replace(path + ".new", path)


def message_lines(message):
    """What a pull-up's message says of its changes, without the revisions and the headings."""
    lines = []
    for line in message.splitlines():
        line = line.strip()
        if line and not REVISION_LINE.match(line) and not line.startswith(MESSAGE_NOISE):
            lines.append(line)
    return lines


def tell(changes):
    for commit, day, message, names in changes:
        print(f"{commit[:12]} {day}")
        for line in message_lines(message)[:12]:
            print(f"    {line}")
        for name in names:
            print(f"  {name}")


def stamp(path, count):
    if path:
        write_if_changed(path, f"{datetime.date.today().isoformat()} {count}\n".encode())


def check(record, upstream, path):
    changes = upstream.newer(upstream.find(record), upstream.branch, record.pins)
    tell(changes)
    stamp(path, len(changes))
    branch = upstream.branch
    if changes:
        print(f"{len(changes)} change(s) of {branch} in our files are newer than "
              f"{record.fields['Date']}: netbsd_sync.py update")
        return 1
    print(f"{branch} has nothing newer in our {len(record.pins)} files than "
          f"{record.fields['Date']}")
    return 0


def update(record, upstream, revision, path):
    old = upstream.find(record)
    new = upstream.git("rev-parse", (revision or upstream.branch) + "^{commit}").decode().strip()
    changes = upstream.newer(old, new, record.pins)
    before, after = upstream.tree(old, record.pins), upstream.tree(new, record.pins)
    gone = sorted(set(record.pins) - set(after))
    changed = sorted(name for name in after if after[name] != before.get(name))
    contents = upstream.contents(after[name] for name in changed)

    # Read, so checked against their pins, before anything is written.
    for name in record.pins:
        record.read(name)
    for name in changed:
        write_if_changed(record.file(name), contents[after[name]])
        record.pins[name] = hashlib.sha256(contents[after[name]]).hexdigest()
    for name in gone:
        os.unlink(record.file(name))
        del record.pins[name]
    day = upstream.git("log", "-1", "--format=%cs", new).decode().strip()
    record.set_field("Commit", new)
    record.set_field("Date", day)
    record.write()
    write_notices(record)
    if not revision:
        stamp(path, 0)

    tell(changes)
    print(f"{len(changed)} file(s) changed, {len(gone)} gone, from {len(changes)} change(s); "
          f"now {upstream.branch} of {day}")
    for name in gone:
        print(f"gone: {name}")
    return 0


def add(record, upstream, names):
    commit = upstream.find(record)
    blobs = upstream.tree(commit, names)
    missing = sorted(set(names) - set(blobs))
    if missing:
        raise SyncError(f"{upstream.branch} of {record.fields['Date']} has no " + ", ".join(missing))
    contents = upstream.contents(blobs.values())
    for name, blob in blobs.items():
        write_if_changed(record.file(name), contents[blob])
        record.pins[name] = hashlib.sha256(contents[blob]).hexdigest()
    record.write()
    write_notices(record)
    print(f"{len(blobs)} file(s) added, {len(record.pins)} in all")
    return 0


def drop(record, names):
    unknown = sorted(set(names) - set(record.pins))
    if unknown:
        raise SyncError("not among our files: " + ", ".join(unknown))
    for name in names:
        os.unlink(record.file(name))
        del record.pins[name]
        folder = os.path.dirname(record.file(name))
        while folder != record.folder and not os.listdir(folder):
            os.rmdir(folder)
            folder = os.path.dirname(folder)
    record.write()
    write_notices(record)
    print(f"{len(names)} file(s) left out, {len(record.pins)} in all")
    return 0


def unread(record, build):
    """A sync may leave a header behind that nothing includes any more."""
    result = subprocess.run(["ninja", "-C", build, "-t", "deps"], capture_output=True, text=True)
    if result.returncode != 0:
        raise SyncError(f"ninja -t deps: {result.stderr.strip() or result.stdout.strip()}")
    # A header is read by the names its includer has for it, through links among them.
    read = {os.path.realpath(os.path.join(build, line.strip()))
            for line in result.stdout.splitlines() if line.startswith("    ")}
    folder = os.path.realpath(record.folder)
    names = [name for name in sorted(record.pins) if os.path.join(folder, name) not in read]
    if len(names) == len(record.pins):
        raise SyncError(f"{build} has compiled none of our files")
    for name in names:
        print(name)
    return 0


COMMENT = re.compile(r"/\*.*?\*/", re.S)
HOLDER = re.compile(r"copyright|all rights reserved|derived from|written by|contributed", re.I)
TERMS = re.compile(r"copyright|public domain|licen[cs]e|permission", re.I)
# What a paragraph of a licence says and one about the code does not.
WORDS = re.compile(r"redistribut|permission|warrant|liab|damage|disclaim|licen[cs]e|public domain|"
                   r"endorse|acknowledg|above copyright", re.I)

GRANT = re.compile(r"redistribut|permission to|public domain", re.I)


def paragraphs(text):
    """The paragraphs of the comments at a file's head that say whose it is and what may be done with it."""
    found = []
    end = 0
    for comment in COMMENT.finditer(text):
        # Past the first code, a comment is about the code.
        between = re.sub(r"^\s*#.*$", "", text[end:comment.start()], flags=re.M)
        if between.strip():
            break
        end = comment.end()
        if not TERMS.search(comment.group()):
            continue
        lines = [re.sub(r"^\s*(/\*+-?|\*+/|\*)", "", line).removesuffix("*/").strip()
                 for line in comment.group().splitlines()]
        found += [part.split("\n") for part in re.split(r"\n{2,}", "\n".join(lines).strip("\n"))]
    return found


def write_notices(record):
    """NOTICES.txt, which whoever is given a program made of the files has to be given too."""
    terms = {}
    for name in sorted(record.pins):
        holders, words = [], []
        for paragraph in paragraphs(record.read(name).decode("utf-8", errors="replace")):
            whole = " ".join(paragraph)
            if HOLDER.search(whole) and not re.search(r"redistribution|permission to|provided by",
                                                      whole, re.I):
                holders.append("\n".join(paragraph))
            elif WORDS.search(whole):
                words.append("\n".join(paragraph))
        if holders or any(GRANT.search(text) for text in words):
            # Two files' words that differ in their line ends alone are the same.
            key = re.sub(r"\W+", " ", " ".join(words)).lower()
            entry = terms.setdefault(key, ("\n\n".join(words), {}))
            entry[1].update(dict.fromkeys(holders))
    parts = [f"Forever95's network process contains code of NetBSD's kernel and C library\n"
             f"(https://www.NetBSD.org/), at commit {record.fields['Commit']}\n"
             f"of its branch {record.fields['Branch']}. These are the notices in its files: whose they\n"
             "are, and under them what they allow.\n"]
    for words, holders in terms.values():
        parts.append("=" * 79 + "\n\n" + "".join(holder + "\n\n" for holder in holders) + words)
    text = "\n".join(parts).rstrip() + "\n"
    write_if_changed(record.file(NOTICES), text.encode())


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--record", default=RECORD)
    parser.add_argument("--stamp", default="")
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("check")
    commands.add_parser("update").add_argument("revision", nargs="?", default="")
    commands.add_parser("add").add_argument("names", nargs="+")
    commands.add_parser("drop").add_argument("names", nargs="+")
    commands.add_parser("unread").add_argument("build")
    commands.add_parser("notices")
    args = parser.parse_args(argv)
    try:
        record = Record(args.record)
        if args.command == "drop":
            return drop(record, args.names)
        if args.command == "unread":
            return unread(record, args.build)
        if args.command == "notices":
            write_notices(record)
            return 0
        with tempfile.TemporaryDirectory(prefix="netbsd-") as folder:
            upstream = Upstream(folder, record)
            if args.command == "check":
                return check(record, upstream, args.stamp)
            if args.command == "update":
                return update(record, upstream, args.revision, args.stamp)
            return add(record, upstream, args.names)
    except (SyncError, OSError) as error:
        print(f"netbsd_sync: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
