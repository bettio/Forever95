# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""The licences gathered for the releases (tools/notices.py).

  test_notices.py TOOLS_DIR THIRD_PARTY
"""

import os
import subprocess
import sys
import tempfile

TOOL = os.path.join(sys.argv[1], "notices.py")
RULE = "#" * 79

failures = []


def expect(what, passed):
    if not passed:
        failures.append(what)


def gather(third_party, output, *options):
    return subprocess.run([sys.executable, "-I", "-B", TOOL, third_party, output, *options],
                          capture_output=True, text=True)


def read(path):
    with open(path, encoding="utf-8", newline="") as text:
        return text.read()


def write(folder, name, text):
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, name), "w", encoding="utf-8") as output:
        output.write(text)


def check_small(folder):
    third_party, output = os.path.join(folder, "parts"), os.path.join(folder, "out.txt")
    write(f"{third_party}/two", "SOURCE.txt", "Two, by somebody\nwith a longer name\n\nLicense: X\n")
    write(f"{third_party}/two", "NOTICES.txt", "\nNo warranty.\n")
    write(f"{third_party}/one", "SOURCE.txt", "One, by Ann\n")
    write(f"{third_party}/one", "LICENSE", "Do as you like.\n\n")
    write(f"{third_party}/zero", "SOURCE.txt", "Zero, for the tests\n\nReleases:  none\n")
    write(f"{third_party}/zero", "LICENSE", "Tests only.\n")
    expect("two parts are gathered", gather(third_party, output).returncode == 0)
    text = read(output)
    expect("a list of them first", "\n  - One, by Ann\n  - Two, by somebody\n"
           "    with a longer name\n\n" in text)
    expect("then each one's words", text.endswith(
        f"\n\n{RULE}\nOne, by Ann\n{RULE}\n\nDo as you like.\n"
        f"\n{RULE}\nTwo, by somebody\nwith a longer name\n{RULE}\n\nNo warranty.\n"))
    gather(third_party, f"{output}.cd", "--crlf")
    expect("DOS's line ends for a CD", read(f"{output}.cd") == text.replace("\n", "\r\n"))

    expect("a part no release carries is left out", "Zero" not in text and "Tests" not in text)

    os.unlink(f"{third_party}/zero/LICENSE")
    without = gather(third_party, f"{output}.none")
    expect("but not without its licence", without.returncode == 1
           and "parts/zero:" in without.stderr and not os.path.exists(f"{output}.none"))
    write(f"{third_party}/zero", "LICENSE", "Tests only.\n")
    os.unlink(f"{third_party}/one/LICENSE")
    without = gather(third_party, f"{output}.none")
    expect("a part with no licence is an error", without.returncode == 1
           and "parts/one:" in without.stderr and not os.path.exists(f"{output}.none"))


def check_ours(folder, third_party):
    output = os.path.join(folder, "ours.txt")
    expect("ours are gathered", gather(third_party, output).returncode == 0)
    text = read(output)
    parts = [entry.name for entry in os.scandir(third_party) if entry.is_dir()]
    unreleased = [name for name in parts if "\nReleases:  none\n"
                  in read(os.path.join(third_party, name, "SOURCE.txt"))]
    expect("every one but the tests' own", text.count(RULE) == 2 * (len(parts) - len(unreleased)))
    expect("which is the engine", unreleased == ["tiny386"] and "Tiny386" not in text)
    for words in ("ChaN", "Frederic Cambus", "The NetBSD Foundation", "Wine's bitmap fonts",
                  "the Wine project authors", "UNSW", "Breakaway Consulting", "Stuart Caie",
                  "Mark Adler", "GNU GENERAL PUBLIC LICENSE", "GNU LESSER GENERAL PUBLIC LICENSE"):
        expect(f"with {words}", words in text)


def main():
    with tempfile.TemporaryDirectory(prefix="f95-notices-") as folder:
        check_small(folder)
        check_ours(folder, sys.argv[2])
    for failure in failures:
        print(f"FAIL {failure}")
    print("notices: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
