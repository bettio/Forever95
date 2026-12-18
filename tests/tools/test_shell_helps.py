#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""The folder windows' menu help, made into a STRINGTABLE without Windows 95.

From the shell's own helps.txt, every row of the bar's menus has its words,
and nothing else that a menu sends has any. From a helps file of my own and
a SHELL32 and an EXPLORER of my own (PE32s whose string tables hold texts of
my own), the lines that name a string take those texts, the others keep
their own, and a quote survives the resource script. A string either image
lacks, and lines that are not 'id source words', must be refused. A
COMDLG32 of my own, named as NAME=FILE, gives its sentences their line ends,
which the words of my own write \n. A DESKCP16 of my own, a 16-bit NE whose
string table counts each string in a byte, gives its sentences by number,
the sixteenth of a block and a later block's alike. A table made again from
the same words leaves its file as it was.

  test_shell_helps.py TOOLS_DIR HELPS
"""
import os
import re
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from test_ne_resources import ne_of  # noqa: E402
from test_shell32_about import pe_of, strings  # noqa: E402


def ne_strings(texts):
    """An NE string block: sixteen strings, each after a byte holding its length."""
    out = bytearray()
    for index in range(16):
        text = texts.get(index, "").encode("cp1252")
        out += bytes([len(text)]) + text
    return bytes(out)

# The bar's menus' rows (SW11, SW12, SW18) and New's.
BAR_ROWS = [28688, 28689, 28690, 28691, 28696, 28697, 28698, 28699, 28700, 28705, 28706, 28713,
            28714, 28715, 28716, 28721, 28722, 28737, 29232, 29233, 29234, 29235, 30793, 30794,
            30795, 40993, 41058, 41059, 41060, 41061, 41218]


def run(tool, *arguments):
    return subprocess.run([sys.executable, "-I", tool] + list(arguments),
                          capture_output=True).returncode


def table(path):
    """The STRINGTABLE's entries, by id."""
    with open(path, encoding="ascii") as handle:
        text = handle.read()
    if "STRINGTABLE\nBEGIN\n" not in text or not text.endswith("END\n"):
        return None
    return {int(number): words.replace('""', '"')
            for number, words in re.findall(r'^    (\d+), "((?:[^"]|"")*)"$', text, re.M)}


def main():
    tool = os.path.join(sys.argv[1], "shell_helps.py")
    failures = []
    with tempfile.TemporaryDirectory() as scratch:
        out = os.path.join(scratch, "helps.rc")
        ours = table(out) if run(tool, "rc", sys.argv[2], out) == 0 else None
        if ours is None:
            failures.append("the shell's own helps made no table")
        else:
            missing = [row for row in BAR_ROWS if not ours.get(row)]
            if missing:
                failures.append("rows without words: %s" % missing)
            if any(number in ours for number in (0, 30787, 65535)):
                failures.append("words for no command, a verb's id or a separator")
            if ours.get(40993) != "Closes the window.":
                failures.append("Close's words: %r" % ours.get(40993))
            os.utime(out, (1e9, 1e9))
            if run(tool, "rc", sys.argv[2], out) != 0 or os.stat(out).st_mtime != 1e9:
                failures.append("the same table was written again")

        helps = os.path.join(scratch, "helps.txt")
        with open(helps, "w", encoding="ascii") as handle:
            handle.write("# mine\n1 EXPLORER:800 First of mine.\n"
                         "28689 SHELL32:4369 Second of mine.\n"
                         "30794 - Third, \"quoted\", of mine.\n")
        shell32 = os.path.join(scratch, "SHELL32.DLL")
        explorer = os.path.join(scratch, "EXPLORER.EXE")
        with open(shell32, "wb") as handle:
            handle.write(pe_of({6: {274: strings({1: "Deletes them."})}}))
        with open(explorer, "wb") as handle:
            handle.write(pe_of({6: {51: strings({0: "Holds \"them\"."})}}))
        made = run(tool, "rc", helps, out, shell32, explorer) == 0
        theirs = table(out) if made else None
        if theirs != {1: "Holds \"them\".", 28689: "Deletes them.",
                      30794: "Third, \"quoted\", of mine."}:
            failures.append("Windows 95's words: %r" % theirs)
        if run(tool, "rc", helps, out, explorer, explorer) == 0:
            failures.append("a SHELL32 without string 4369's block was taken")
        with open(shell32, "wb") as handle:
            handle.write(pe_of({6: {274: strings({2: "Another."})}}))
        if run(tool, "rc", helps, out, shell32, explorer) == 0:
            failures.append("a SHELL32 without string 4369 was taken")
        # COMDLG32's sentences: a line's end written \n, a file named by its source.
        comdlg32 = os.path.join(scratch, "COMDLG32.DLL")
        with open(comdlg32, "wb") as handle:
            handle.write(pe_of({6: {70: strings({7: "There is none.\nInstall one."})}}))
        with open(helps, "w", encoding="ascii") as handle:
            handle.write("1111 COMDLG32:1111 No printer.\\nAdd one.\n"
                         "1112 - Mine, \\ kept.\n")
        ours = table(out) if run(tool, "rc", helps, out) == 0 else None
        if ours != {1111: "No printer.\\nAdd one.", 1112: "Mine, \\\\ kept."}:
            failures.append("our sentences: %r" % ours)
        made = run(tool, "rc", helps, out, "COMDLG32=" + comdlg32) == 0
        theirs = table(out) if made else None
        if theirs != {1111: "There is none.\\nInstall one.", 1112: "Mine, \\\\ kept."}:
            failures.append("COMDLG32's sentences: %r" % theirs)
        if run(tool, "rc", helps, out, "OTHER=" + comdlg32) == 0:
            failures.append("a file of no source was taken")
        # Display Properties' 16-bit half: strings 1250 and 1263 of an NE (blocks 79 and 79).
        deskcp16 = os.path.join(scratch, "DESKCP16.DLL")
        with open(deskcp16, "wb") as handle:
            handle.write(ne_of([(0x8006, [(79, ne_strings({2: "Two of mine.", 15: "Last."})),
                                          (80, ne_strings({0: "Next block."}))])]))
        with open(helps, "w", encoding="ascii") as handle:
            handle.write("3 DESKCP16:1250 Ours two.\n4 DESKCP16:1263 Ours last.\n"
                         "5 DESKCP16:1264 Ours next.\n6 - Ours alone.\n")
        made = run(tool, "rc", helps, out, "DESKCP16=" + deskcp16) == 0
        theirs = table(out) if made else None
        if theirs != {3: "Two of mine.", 4: "Last.", 5: "Next block.", 6: "Ours alone."}:
            failures.append("DESKCP16's sentences: %r" % theirs)
        with open(helps, "w", encoding="ascii") as handle:
            handle.write("3 DESKCP16:1251 Ours.\n")
        if run(tool, "rc", helps, out, "DESKCP16=" + deskcp16) == 0:
            failures.append("a DESKCP16 without string 1251 was taken")
        for bad in ("1 EXPLORER:800\n", "1 - Mine.\n1 - Again.\n", "1 OTHER:800 Mine.\n",
                    "0 - Mine.\n", "x - Mine.\n", "2 - Tab\there.\n"):
            with open(helps, "w", encoding="ascii") as handle:
                handle.write(bad)
            if run(tool, "rc", helps, out) == 0:
                failures.append("taken: %r" % bad)

    for failure in failures:
        print("shell_helps: " + failure)
    print("shell_helps: " + ("FAIL" if failures else "PASS"))
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
