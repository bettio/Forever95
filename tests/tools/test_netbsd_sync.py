#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/netbsd_sync.py, held on a small repository of my own in NetBSD's place.

Its branch gets changes to files we have, to files we do not, and one we have
taken away; the tool says what is newer without touching a file, takes it, and
pins what it took. It takes and leaves out single files, finds our state again
when the branch is made anew with other commit numbers, and refuses to go on
over a file that somebody has changed. Last, NetBSD's own record in the tree
must pin every file beside it, and each as it is.

  test_netbsd_sync.py TOOLS_DIR NETBSD_DIR
"""
import contextlib
import hashlib
import importlib.util
import io
import os
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True

BRANCH = "stable"
LICENCE = """/*
 * Copyright (c) %s %s
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms are permitted.
 */
"""
FIRST = {
    "sys/a.c": LICENCE % (1999, "Ada") + "int a;\n",
    "sys/a.h": LICENCE % (2001, "Berta") + "extern int a;\n",
    "sys/old.c": "int old;\n",
    "sys/other.c": "int other;\n",
    "sys/more.c": "int more = 1;\n",
}
OURS = ("sys/a.c", "sys/a.h", "sys/old.c")

failures = []


def expect(condition, what):
    if not condition:
        failures.append(what)
        print("FAIL: %s" % what)


def load(directory, name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class Repository:
    """The branch, whose commits are made at days of the test's choosing."""

    def __init__(self, folder):
        self.folder = folder
        os.makedirs(folder)
        self.git("init", "-q", "-b", BRANCH)
        # What NetBSD's own server allows: files left out, and asked for by number.
        self.git("config", "uploadpack.allowFilter", "true")
        self.git("config", "uploadpack.allowAnySHA1InWant", "true")

    def git(self, *arguments, day="2026-01-01"):
        who = {"NAME": "Tester", "EMAIL": "tester@example.invalid", "DATE": day + "T12:00:00 +0000"}
        environment = {**os.environ, "GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_NOSYSTEM": "1",
                       **{f"GIT_{role}_{name}": value for role in ("AUTHOR", "COMMITTER")
                          for name, value in who.items()}}
        return subprocess.run(["git", "-C", self.folder, *arguments], check=True,
                              capture_output=True, text=True, env=environment).stdout.strip()

    def commit(self, day, message, files, gone=()):
        for name, text in files.items():
            path = os.path.join(self.folder, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(text)
        for name in gone:
            os.unlink(os.path.join(self.folder, name))
        self.git("add", "-A")
        self.git("commit", "-q", "-m", message, day=day)
        return self.git("rev-parse", "HEAD")


def digest(text):
    return hashlib.sha256(text.encode()).hexdigest()


class Tree:
    """Our copy: the files, and the record beside them."""

    def __init__(self, folder, upstream, commit, day):
        self.folder = folder
        self.record = os.path.join(folder, "SOURCE.txt")
        for name in OURS:
            path = os.path.join(folder, name)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8") as handle:
                handle.write(FIRST[name])
        with open(self.record, "w", encoding="utf-8") as handle:
            handle.write("Words of ours about it\n\n"
                         f"Upstream: file://{upstream}\nBranch:   {BRANCH}\nCommit:   {commit}\n"
                         f"Date:     {day}\nLicense:  theirs\n\n")
            handle.writelines(f"sha256 {digest(FIRST[name])} {name}\n" for name in OURS)

    def read(self, name):
        path = os.path.join(self.folder, name)
        if not os.path.exists(path):
            return None
        with open(path, encoding="utf-8") as handle:
            return handle.read()

    def field(self, name):
        return next(line.split(":", 1)[1].strip() for line in self.read("SOURCE.txt").splitlines()
                    if line.startswith(name + ":"))

    def whole(self):
        return not strays(self.folder)


def strays(folder):
    """The files a record does not pin, and the pins that are no file's as it is."""
    with open(os.path.join(folder, "SOURCE.txt"), encoding="utf-8") as handle:
        pins = {line.split()[2]: line.split()[1] for line in handle if line.startswith("sha256 ")}
    files = {}
    for inside, _, names in os.walk(folder):
        for name in names:
            path = os.path.join(inside, name)
            with open(path, "rb") as handle:
                files[os.path.relpath(path, folder)] = hashlib.sha256(handle.read()).hexdigest()
    del files["SOURCE.txt"]
    files.pop("NOTICES.txt", None)
    return sorted(name for name in set(pins) | set(files) if pins.get(name) != files.get(name))


def run(tool, tree, *arguments):
    """(status, what it said)."""
    out = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
        status = tool.main(["--record", tree.record, *arguments])
    return status, out.getvalue()


def test_check_and_update(tool, work, upstream, tree):
    stamp = os.path.join(work, "stamp.txt")
    status, said = run(tool, tree, "--stamp", stamp, "check")
    expect(status == 0 and "nothing newer in our 3 files" in said, f"nothing newer: {said}")
    with open(stamp, encoding="utf-8") as handle:
        expect(handle.read().endswith(" 0\n"), "the stamp of nothing newer")

    changed = FIRST["sys/a.c"].replace("int a;", "int a = 2;")
    fix = upstream.commit("2026-02-01", "Pull up following revision(s) (requested by ada):\n"
                          "\tsys/a.c: revision 1.2\n\nCheck the length.", {"sys/a.c": changed})
    upstream.commit("2026-02-02", "Something of no use to us", {"sys/other.c": "int o;\n"})
    before = {name: tree.read(name) for name in (*OURS, "SOURCE.txt")}
    status, said = run(tool, tree, "--stamp", stamp, "check")
    expect(status == 1 and "1 change(s)" in said, f"one change newer: {said}")
    expect("Check the length." in said and "revision 1.2" not in said, f"what the change says: {said}")
    expect("no use to us" not in said, "a change to files we do not have is not told")
    expect({name: tree.read(name) for name in before} == before, "check changes no file")
    with open(stamp, encoding="utf-8") as handle:
        expect(handle.read().endswith(" 1\n"), "the stamp of one change")

    last = upstream.commit("2026-03-01", "Take the old file away", {}, gone=["sys/old.c"])
    status, said = run(tool, tree, "update", fix)
    expect(status == 0 and tree.read("sys/a.c") == changed, f"an update to a commit: {said}")
    expect(tree.field("Commit") == fix and tree.field("Date") == "2026-02-01", "the commit noted")
    expect(tree.read("sys/old.c") == FIRST["sys/old.c"] and tree.whole(), "nothing past that commit")

    status, said = run(tool, tree, "update")
    expect(status == 0 and "gone: sys/old.c" in said, f"an update to the branch's end: {said}")
    expect(tree.field("Commit") == last and tree.read("sys/old.c") is None and tree.whole(),
           "a file taken away there is taken away here")
    expect(tree.read("SOURCE.txt").startswith("Words of ours about it\n") and
           tree.field("License") == "theirs", "our own words stay")
    expect(run(tool, tree, "check")[0] == 0, "nothing newer after an update")


def test_notices(tree):
    notices = tree.read("NOTICES.txt")
    expect(all(holder in notices for holder in ("1999 Ada", "2001 Berta")), "every holder is named")
    expect(notices.count("Redistribution and use") == 1, "terms two files share are there once")
    expect(tree.field("Commit") in notices, "the notices name the commit")


def test_add_and_drop(tool, upstream, tree):
    upstream.commit("2026-04-01", "A newer one of more.c", {"sys/more.c": "int more = 2;\n"})
    status, said = run(tool, tree, "add", "sys/more.c")
    expect(status == 0 and tree.read("sys/more.c") == FIRST["sys/more.c"] and tree.whole(),
           f"a file is added as it is at our commit: {said}")
    status, said = run(tool, tree, "add", "sys/none.c")
    expect(status == 2 and "has no sys/none.c" in said, f"a file that is not there: {said}")
    status, said = run(tool, tree, "drop", "sys/more.c")
    expect(status == 0 and tree.read("sys/more.c") is None and tree.whole(), f"a file left out: {said}")
    status, said = run(tool, tree, "drop", "sys/a.c", "sys/more.c")
    expect(status == 2 and tree.read("sys/a.c") is not None, "all of a drop or nothing")


def test_changed_file(tool, upstream, tree):
    upstream.commit("2026-05-01", "Another", {"sys/a.h": FIRST["sys/a.h"] + "extern int b;\n"})
    header = tree.read("sys/a.h")
    ours = tree.read("sys/a.c")
    with open(os.path.join(tree.folder, "sys/a.c"), "a", encoding="utf-8") as handle:
        handle.write("/* mine */\n")
    record = tree.read("SOURCE.txt")
    status, said = run(tool, tree, "update")
    expect(status == 2 and "sys/a.c is not the file SOURCE.txt pins" in said,
           f"a file somebody changed: {said}")
    expect(tree.read("sys/a.h") == header and tree.read("SOURCE.txt") == record,
           "and nothing is written")
    with open(os.path.join(tree.folder, "sys/a.c"), "w", encoding="utf-8") as handle:
        handle.write(ours)


def test_made_anew(tool, work, upstream, tree):
    """The branch with the same files and other numbers, as a new conversion from CVS would be."""
    tip = {name: open(os.path.join(upstream.folder, name), encoding="utf-8").read()
           for name in upstream.git("ls-files").splitlines()}
    anew = Repository(os.path.join(work, "anew"))
    anew.commit("2026-03-01", "All of it", {**tip, **{name: tree.read(name) for name in OURS if tree.read(name)}})
    anew.commit("2026-05-01", "Another", tip)
    text = tree.read("SOURCE.txt").replace(upstream.folder, anew.folder)
    with open(tree.record, "w", encoding="utf-8") as handle:
        handle.write(text)
    status, said = run(tool, tree, "check")
    expect(status == 1 and "1 change(s)" in said, f"our state found by its files: {said}")
    status, said = run(tool, tree, "update")
    expect(status == 0 and tree.field("Commit") == anew.git("rev-parse", BRANCH) and tree.whole(),
           f"and brought up to date: {said}")


def test_unread(tool, work, tree):
    build = os.path.join(work, "build")
    os.makedirs(build)
    # A folder by another name, as NetBSD's headers have for the machine's own.
    os.symlink(os.path.join(tree.folder, "sys"), os.path.join(build, "machine"))
    with open(os.path.join(build, "build.ninja"), "w", encoding="utf-8") as handle:
        handle.write("rule cc\n  command = printf 'a.o: machine/a.c\\n' > a.d && touch a.o\n"
                     "  depfile = a.d\n  deps = gcc\nbuild a.o: cc\n")
    status, said = run(tool, tree, "unread", build)
    expect(status == 2 and "compiled none of our files" in said, f"a tree not built: {said}")
    subprocess.run(["ninja", "-C", build], check=True, capture_output=True)
    status, said = run(tool, tree, "unread", build)
    expect(status == 0 and said.split() == ["sys/a.h"], f"what no compile reads: {said}")


def main():
    tool = load(sys.argv[1], "netbsd_sync")
    with tempfile.TemporaryDirectory(prefix="netbsd-sync-") as work:
        upstream = Repository(os.path.join(work, "upstream"))
        first = upstream.commit("2026-01-10", "The first", FIRST)
        tree = Tree(os.path.join(work, "ours"), upstream.folder, first, "2026-01-10")
        test_check_and_update(tool, work, upstream, tree)
        test_notices(tree)
        test_add_and_drop(tool, upstream, tree)
        test_changed_file(tool, upstream, tree)
        test_made_anew(tool, work, upstream, tree)
        if shutil.which("ninja"):
            test_unread(tool, work, tree)
    found = strays(sys.argv[2])
    expect(not found, "in the tree's own copy, not as pinned: " + ", ".join(found[:5]))
    print("netbsd_sync: %s" % ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
