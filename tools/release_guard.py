#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Make releases only from master's tip with nothing uncommitted (ADR-418).

  release_guard.py SOURCE_DIR COMMIT_FILE

A release is what a person runs while the tree goes on changing under other
work, so it is made only from the commit master names, and only when the
work tree holds no change to a tracked file: a release from a branch, or
from edits a mutation pass left in place, would show the person something
master does not have. Untracked files do not count; the tree always has some.

When the tree passes, COMMIT_FILE gets the commit's short name and date,
written only when they change, so the release's texts are made again only
when master moves. FOREVER95_RELEASE_UNCHECKED=1 lets any commit through,
for work on the release targets themselves; such a release is not one.
"""
import os
import subprocess
import sys


def git(source, *arguments):
    """The output of a git command in @p source, or None when it fails."""
    result = subprocess.run(["git", "-C", source, *arguments], capture_output=True, text=True)
    if result.returncode != 0:
        return None
    return result.stdout.strip()


def refusal(source):
    """Why @p source cannot make a release, or None when it can."""
    head = git(source, "rev-parse", "--verify", "HEAD")
    master = git(source, "rev-parse", "--verify", "refs/heads/master")
    if head is None or master is None:
        return "the source tree has no master branch or no commit checked out"
    if head != master:
        return f"the tree is at {head[:8]}, not master's tip {master[:8]}"
    changes = git(source, "status", "--porcelain", "--untracked-files=no")
    if changes is None:
        return "git cannot tell whether the tree has changes"
    if changes:
        count = len(changes.splitlines())
        return f"{count} tracked file{'s' if count != 1 else ''} changed since master's tip"
    return None


def write_if_changed(path, text):
    """Write @p text to @p path unless it holds it already."""
    try:
        with open(path, encoding="utf-8") as existing:
            if existing.read() == text:
                return
    except OSError:
        pass
    with open(path + ".new", "w", encoding="utf-8") as made:
        made.write(text)
    os.replace(path + ".new", path)


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip(), file=sys.stderr)
        return 2
    source, commit_file = sys.argv[1], sys.argv[2]
    unchecked = os.environ.get("FOREVER95_RELEASE_UNCHECKED") == "1"
    reason = refusal(source)
    if reason and not unchecked:
        print(f"release_guard: no release: {reason}. Releases are made from master's tip with "
              "nothing uncommitted.", file=sys.stderr)
        return 1
    words = git(source, "log", "-1", "--format=%h, %cd", "--date=short") or "an unknown commit"
    if reason:
        words += " (not master's tip: FOREVER95_RELEASE_UNCHECKED)"
    write_if_changed(commit_file, words + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
