#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Gather the licences of what others made and Forever95 carries, as one text.

  notices.py THIRD_PARTY OUTPUT [--crlf]

Whoever gets a kernel or a CD of Forever95's gets these parts too, and most of
their licences ask to come along. Each folder of third_party/ is one part: its
SOURCE.txt says in its first paragraph what it is and whose, and its licence is
beside it, as LICENSE or LICENSE.txt, or as NOTICES.txt where its files have
many. A folder with no licence there is an error, so none is forgotten. A part
that no release carries says so, with a line "Releases: none", and is left out.
--crlf ends the lines as DOS and Windows do, for the copy on a CD.
"""
import os
import sys

LICENCES = ("LICENSE", "LICENSE.txt", "NOTICES.txt")
HEAD = """\
Forever95 carries these parts that others made, each under a licence of its
own. The licences follow, in the same order. Forever95 itself is under the GNU
Lesser General Public License, which is in LICENSE.TXT beside this file; two of
the parts call its text COPYING.LIB. The sources of Forever95 and of GRUB are
published beside the images of its CDs. Those of FreeDOS's programs are on the
CD itself, in the package of each: FREECOM.ZIP is COMMAND.COM's.
"""
# Unlike the rules NetBSD's own has inside.
RULE = "#" * 79


class NoLicence(Exception):
    """A part that does not say under what licence it comes, or what it is."""


def read(path):
    with open(path, encoding="utf-8") as text:
        return text.read()


def parts(third_party):
    """Each part's (what it is, its licence), by its folder's name."""
    found = []
    for name in sorted(os.listdir(third_party)):
        folder = os.path.join(third_party, name)
        if not os.path.isdir(folder):
            continue
        licences = [file for file in LICENCES if os.path.isfile(os.path.join(folder, file))]
        source = os.path.join(folder, "SOURCE.txt")
        if len(licences) != 1 or not os.path.isfile(source):
            raise NoLicence(f"{folder}: a SOURCE.txt and one of {', '.join(LICENCES)} are to "
                            "be there")
        if any(line.split() == ["Releases:", "none"] for line in read(source).splitlines()):
            continue
        what = read(source).strip().split("\n\n")[0]
        found.append((what, read(os.path.join(folder, licences[0])).strip("\n")))
    if not found:
        raise NoLicence(f"{third_party}: nothing there")
    return found


def notices(third_party):
    found = parts(third_party)
    text = HEAD
    for what, _ in found:
        first, *rest = what.split("\n")
        text += "\n".join(["", f"  - {first}", *(f"    {line.strip()}" for line in rest)])
    text += "\n"
    for what, licence in found:
        text += f"\n{RULE}\n{what}\n{RULE}\n\n{licence}\n"
    return text


def main():
    arguments = [word for word in sys.argv[1:] if word != "--crlf"]
    if len(arguments) != 2:
        sys.exit(__doc__.strip())
    try:
        text = notices(arguments[0])
    except NoLicence as error:
        sys.exit(f"notices.py: {error}")
    with open(arguments[1], "w", encoding="utf-8",
              newline="\r\n" if "--crlf" in sys.argv else "\n") as output:
        output.write(text)


if __name__ == "__main__":
    main()
