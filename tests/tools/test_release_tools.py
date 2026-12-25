#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Hold release_guard.py and release_files.py (ADR-418).

  test_release_tools.py TOOLS_DIR WORK_DIR

release_guard.py, in a scratch git repository:
  - lets main's tip through and writes the commit's words, then leaves
    them, date and all, while the commit stays;
  - refuses a commit other than main's tip, a tree without that branch, and
    a change to a tracked file, but lets untracked files through;
  - lets anything through with FOREVER95_RELEASE_UNCHECKED=1, saying so.
release_files.py:
  - copies each file, a --program executable, a --text with @COMMIT@ filled;
  - leaves a file whose bytes are the same as it was (its inode and date),
    but for a program's lost executable bit, put back;
  - replaces a changed file by a new one, so a reader holding the old one
    keeps its bytes;
  - leaves a blank stretch of a file a hole in its copy;
  - refuses a name outside the release's folder.
"""
import os
import shutil
import stat
import subprocess
import sys
import time


def git(repository, *arguments):
    subprocess.run(["git", "-C", repository, "-c", "user.name=Release Test",
                    "-c", "user.email=release-test@example.invalid", *arguments],
                   check=True, capture_output=True)


def guard(tools, repository, commit_file, unchecked=False):
    env = {"PATH": os.environ.get("PATH", "/usr/bin:/bin")}
    if unchecked:
        env["FOREVER95_RELEASE_UNCHECKED"] = "1"
    result = subprocess.run([sys.executable, "-I", os.path.join(tools, "release_guard.py"),
                             repository, commit_file], capture_output=True, text=True, env=env)
    return result.returncode, result.stderr


def check_guard(tools, work, failures):
    def expect(condition, message):
        if not condition:
            failures.append(f"release_guard: {message}")

    repository = os.path.join(work, "repository")
    os.makedirs(repository)
    git(repository, "init", "-q", "-b", "main")
    with open(os.path.join(repository, "kept.txt"), "w") as kept:
        kept.write("one\n")
    git(repository, "add", "kept.txt")
    git(repository, "commit", "-q", "-m", "First")
    commit_file = os.path.join(work, "release_commit.txt")

    status, words = guard(tools, repository, commit_file)
    expect(status == 0, f"main's tip refused: {words.strip()}")
    expect(os.path.exists(commit_file), "no commit file written")
    first = os.stat(commit_file)
    time.sleep(0.05)
    status, _ = guard(tools, repository, commit_file)
    expect(status == 0 and os.stat(commit_file).st_mtime_ns == first.st_mtime_ns,
           "the commit file is written again for the same commit")

    with open(os.path.join(repository, "untracked.txt"), "w") as untracked:
        untracked.write("anything\n")
    status, words = guard(tools, repository, commit_file)
    expect(status == 0, f"an untracked file refused: {words.strip()}")

    with open(os.path.join(repository, "kept.txt"), "w") as kept:
        kept.write("two\n")
    status, words = guard(tools, repository, commit_file)
    expect(status != 0 and "changed since main's tip" in words,
           "a change to a tracked file let through")
    status, words = guard(tools, repository, commit_file, unchecked=True)
    expect(status == 0, "FOREVER95_RELEASE_UNCHECKED=1 refused")
    with open(commit_file) as written:
        expect("FOREVER95_RELEASE_UNCHECKED" in written.read(),
               "an unchecked release does not say so")
    git(repository, "checkout", "-q", "kept.txt")

    git(repository, "switch", "-q", "-c", "work")
    with open(os.path.join(repository, "kept.txt"), "w") as kept:
        kept.write("three\n")
    git(repository, "commit", "-q", "-a", "-m", "Second")
    status, words = guard(tools, repository, commit_file)
    expect(status != 0 and "not main's tip" in words, "a branch's commit let through")

    git(repository, "switch", "-q", "main")
    git(repository, "branch", "-m", "trunk")
    status, words = guard(tools, repository, commit_file)
    expect(status != 0 and "no main branch" in words, "a tree without main let through")


def files(tools, directory, commit_file, *arguments):
    result = subprocess.run([sys.executable, "-I", os.path.join(tools, "release_files.py"),
                             "--dir", directory, "--commit-file", commit_file, *arguments],
                            capture_output=True, text=True)
    return result.returncode


def check_files(tools, work, failures):
    def expect(condition, message):
        if not condition:
            failures.append(f"release_files: {message}")

    sources = os.path.join(work, "sources")
    release = os.path.join(work, "release")
    os.makedirs(sources)
    commit_file = os.path.join(work, "commit.txt")
    with open(commit_file, "w") as commit:
        commit.write("abc1234, 2026-12-20\n")
    for name, text in (("run.sh", "#!/bin/sh\necho run\n"), ("data.bin", "data\n"),
                       ("README.txt", "From @COMMIT@.\n")):
        with open(os.path.join(sources, name), "w") as source:
            source.write(text)
    arguments = ("--program", f"run.sh={sources}/run.sh",
                 "--file", f"boot/data.bin={sources}/data.bin",
                 "--text", f"README.txt={sources}/README.txt")

    expect(files(tools, release, commit_file, *arguments) == 0, "the first copy failed")
    program = os.path.join(release, "run.sh")
    data = os.path.join(release, "boot", "data.bin")
    readme = os.path.join(release, "README.txt")
    expect(os.path.isfile(program) and os.stat(program).st_mode & stat.S_IXUSR,
           "the program is not executable")
    expect(os.path.isfile(data) and not os.stat(data).st_mode & stat.S_IXUSR,
           "the file is not a plain file below its folder")
    with open(readme) as text:
        expect(text.read() == "From abc1234, 2026-12-20.\n", "@COMMIT@ is not filled")

    before = os.stat(data)
    held = open(data, "rb")
    os.chmod(program, 0o644)
    time.sleep(0.05)
    expect(files(tools, release, commit_file, *arguments) == 0, "the second copy failed")
    expect(os.stat(program).st_mode & stat.S_IXUSR, "an unchanged program is left not executable")
    after = os.stat(data)
    expect((after.st_ino, after.st_mtime_ns) == (before.st_ino, before.st_mtime_ns),
           "a file with the same bytes is written again")
    with open(os.path.join(sources, "data.bin"), "w") as source:
        source.write("new data\n")
    expect(files(tools, release, commit_file, *arguments) == 0, "the third copy failed")
    expect(os.stat(data).st_ino != before.st_ino, "a changed file is written in place")
    expect(held.read() == b"data\n", "a reader of the old file lost its bytes")
    held.close()
    with open(data) as text:
        expect(text.read() == "new data\n", "the changed file holds old bytes")
    leftovers = [name for name in os.listdir(os.path.join(release, "boot"))
                 if name.startswith(".release-")]
    expect(not leftovers, f"scratch files left: {leftovers}")

    disk = os.path.join(sources, "blank.img")
    with open(disk, "wb") as blank:
        blank.truncate(4 << 20)
        blank.seek((4 << 20) - 512)
        blank.write(b"\x55" * 512)
    expect(files(tools, release, commit_file, "--file", f"c.img={disk}") == 0,
           "the disk's copy failed")
    copy = os.stat(os.path.join(release, "c.img"))
    expect(copy.st_size == 4 << 20 and copy.st_blocks * 512 < 1 << 20,
           f"a blank disk's copy takes {copy.st_blocks * 512} bytes of room")

    expect(files(tools, release, commit_file, "--file", f"../outside={sources}/data.bin") != 0,
           "a name outside the folder is taken")
    expect(not os.path.exists(os.path.join(work, "outside")), "a file was put outside the folder")


def main():
    tools, work = sys.argv[1], sys.argv[2]
    shutil.rmtree(work, ignore_errors=True)
    os.makedirs(work)
    failures = []
    check_guard(tools, work, failures)
    check_files(tools, work, failures)
    shutil.rmtree(work, ignore_errors=True)
    for failure in failures:
        print(f"FAIL {failure}")
    print("release_tools: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
