# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""The license as Setup's page and the CDs have it (tools/license_text.py).

  test_license_text.py TOOLS_DIR TEXT LICENSE
"""

import os
import subprocess
import sys
import tempfile

TOOL = os.path.join(sys.argv[1], "license_text.py")
TEXT = sys.argv[2]
LICENSE = sys.argv[3]
# Longer than the least width a wrapped line has.
LONG = "It is a line that goes on for as long as a file of this width allows it"

failures = []


def expect(what, passed):
    if not passed:
        failures.append(what)


def make(*arguments):
    return subprocess.run([sys.executable, "-I", "-B", TOOL, *arguments],
                          capture_output=True, text=True)


def write(folder, name, text):
    path = os.path.join(folder, name)
    with open(path, "w", encoding="ascii") as output:
        output.write(text)
    return path


def read(path):
    with open(path, "rb") as made:
        return made.read()


def check_page(folder):
    output = os.path.join(folder, "page")
    small = write(folder, "small.txt", f"   TITLE\n\n  {LONG}\nto the next.\n\n  a) short\nb) too\n")
    expect("a page is made", make("page", small, output).returncode == 0)
    expect("a paragraph is a line, and a line that was short stays one",
           read(output) == f"TITLE\r\n\r\n{LONG} to the next.\r\n\r\na) short\r\nb) too\0".encode())

    expect("the license's page", make("page", TEXT, output).returncode == 0)
    page = read(output)
    expect("every word of it, in order", page[:-1].split() == read(TEXT).split())
    expect("a byte of 0 at its end alone", page.count(b"\0") == 1 and page.endswith(b"\0"))
    expect("every line ends as Windows' do",
           page.count(b"\r\n") == page.count(b"\n") == page.count(b"\r"))


def check_file(folder):
    output = os.path.join(folder, "file")
    notice = write(folder, "notice.txt", "Ours\n\nUse it.\n\nSingle files\n------------\n\nMore.\n")
    small = write(folder, "terms.txt", "TERMS\n\nBe kind.\n")
    expect("a file is made", make("file", notice, small, output).returncode == 0)
    expect("what is said of the whole, then the terms",
           read(output) == b"Ours\n\nUse it.\n\n\nTERMS\n\nBe kind.\n")
    make("file", notice, small, f"{output}.cd", "--crlf")
    expect("DOS's line ends for a CD",
           read(f"{output}.cd") == read(output).replace(b"\n", b"\r\n"))
    endless = write(folder, "endless.txt", "Ours\n\nUse it.\n")
    refused = make("file", endless, small, f"{output}.none")
    expect("a notice with no heading is refused",
           refused.returncode == 1 and "no heading" in refused.stderr
           and not os.path.exists(f"{output}.none"))


def check_ours(folder):
    output = os.path.join(folder, "ours")
    expect("the CD's file", make("file", LICENSE, TEXT, output).returncode == 0)
    made = read(output)
    expect("the whole license is in it", made.endswith(read(TEXT).rstrip(b"\n") + b"\n"))
    # A program under other terms than the whole has to be named where the whole's are.
    before = made[:made.index(read(TEXT).split(b"\n")[0].strip())]
    expect("and the program that is an exception is named before it",
           b"F95SETUP.EXE" in before and b"version 2.1" in before)


def main():
    with tempfile.TemporaryDirectory() as folder:
        check_page(folder)
        check_file(folder)
        check_ours(folder)
    for failure in failures:
        print(f"license_text: FAIL: {failure}")
    print("license_text: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
