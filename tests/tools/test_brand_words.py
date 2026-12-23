#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""What Forever95 says it is, the same words wherever it says it.

README.md's first sentence is held to be in each FILE: in a text wherever its
lines break, in a C header as the strings a compiler would join.

  test_brand_words.py README FILE...
"""
import re
import sys


def words(path):
    with open(path, encoding="utf-8") as file:
        text = file.read()
    if path.endswith(".h"):
        text = "".join(re.findall(r'"((?:[^"\\]|\\.)*)"', text))
    return " ".join(text.split())


def main():
    readme = words(sys.argv[1])
    found = re.search(r"(?<= )Forever95 is .*?\.(?= |$)", readme)
    failures = [] if found else [f"{sys.argv[1]} does not say what Forever95 is"]
    for path in sys.argv[2:]:
        if found and found[0] not in words(path):
            failures.append(f"{path} does not say it in README.md's words: {found[0]}")
    for failure in failures:
        print("FAIL:", failure)
    print("brand_words:", "FAIL" if failures else "PASS")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
