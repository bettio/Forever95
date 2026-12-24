#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Make the texts that tell Forever95's license, out of LICENSE and LICENSES/.

  license_text.py page TEXT OUTPUT
  license_text.py file NOTICE TEXT OUTPUT [--crlf]

"page" is for the box of Setup's license page. It wraps its text by itself, in
a font of its own, so a paragraph is one line there, whatever width TEXT was
wrapped to, and nothing is indented. No word changes. The lines end as
Windows' do, and a byte of 0 ends the text, for the program takes it from its
resources as it is.

"file" is for a release and its CD: what NOTICE says of Forever95 as a whole,
up to its first heading, then TEXT. --crlf ends the lines as DOS does.
"""
import re
import sys

# A line shorter than this, with the word that follows it, was ended on purpose.
WRAPPED_AT = 60
HEADING = re.compile(r"^.+\n-+$", re.MULTILINE)


def read(path):
    with open(path, encoding="ascii") as file:
        return file.read()


def paragraphs(text):
    """The text's lines, with those that only the file's width parted together again."""
    found = []
    last = ""
    for line in text.rstrip("\n").split("\n"):
        words = line.split()
        wrapped = words and last.strip() and len(last) + 1 + len(words[0]) > WRAPPED_AT
        if wrapped:
            found[-1] += " " + line.strip()
        else:
            found.append(line.strip())
        last = line
    return found


def whole(notice, text):
    heading = HEADING.search(notice)
    if heading is None:
        sys.exit("license_text.py: the notice has no heading to stop at")
    return notice[:heading.start()].rstrip("\n") + "\n\n\n" + text.rstrip("\n") + "\n"


def main():
    crlf = "--crlf" in sys.argv
    words = [word for word in sys.argv[1:] if word != "--crlf"]
    if len(words) == 3 and words[0] == "page":
        made = "\r\n".join(paragraphs(read(words[1]))) + "\0"
    elif len(words) == 4 and words[0] == "file":
        made = whole(read(words[1]), read(words[2]))
        made = made.replace("\n", "\r\n") if crlf else made
    else:
        sys.exit(__doc__.strip())
    with open(words[-1], "wb") as output:
        output.write(made.encode("ascii"))


if __name__ == "__main__":
    main()
