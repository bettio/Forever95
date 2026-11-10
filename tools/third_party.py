# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Hold code taken from upstream to the hashes its SOURCE.txt pins.

A directory under third_party/ keeps upstream's files byte for byte and a
SOURCE.txt that names each one with "sha256 <hex> <name>". Before anything
is built from such a file it is checked here, and the build compiles a copy
in its own directory, so a change to the tree's file can never slip into a
binary unnoticed, and the tree's files stay as upstream wrote them.

  third_party.py verify RECORD [NAME...]   every file the record pins, or the named ones
  third_party.py copy RECORD OUTDIR NAME... [--patch FILE]...
                                           check the named files and copy them to OUTDIR,
                                           with the patches applied, in the order given

Where our code needs upstream's to behave otherwise, a patch file of our own
says how, and is applied to the copy, never to the tree's file. The copy is
made and patched aside, and only moved into OUTDIR once every patch applies.
"""

import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import tempfile


class PinError(Exception):
    """A file that is not the one its record pins."""


def read_record(record):
    """The record's pins as {name: sha256}, in its own order."""
    pins = {}
    with open(record, encoding="utf-8") as handle:
        for number, line in enumerate(handle, 1):
            fields = line.split()
            if not fields or fields[0] != "sha256":
                continue
            if len(fields) != 3 or len(fields[1]) != 64:
                raise PinError("%s:%d: a pin is \"sha256 <64 hex digits> <name>\"" % (record, number))
            if fields[2] in pins:
                raise PinError("%s:%d: %s is pinned twice" % (record, number, fields[2]))
            pins[fields[2]] = fields[1].lower()
    if not pins:
        raise PinError("%s pins no file" % record)
    return pins


def check(record, pins, name):
    """The bytes of NAME, beside RECORD, once they are the ones pinned."""
    if name not in pins:
        raise PinError("%s does not pin %s" % (record, name))
    path = os.path.join(os.path.dirname(os.path.abspath(record)), name)
    try:
        with open(path, "rb") as handle:
            data = handle.read()
    except OSError as error:
        raise PinError("%s: %s" % (path, error.strerror)) from error
    actual = hashlib.sha256(data).hexdigest()
    if actual != pins[name]:
        raise PinError("%s has SHA-256 %s, %s pins %s" % (path, actual, record, pins[name]))
    return data


def verify(record, names):
    pins = read_record(record)
    for name in names or list(pins):
        check(record, pins, name)


def apply(patch, directory):
    """One patch, applied in DIRECTORY with GNU patch, its line ends kept as they are."""
    result = subprocess.run(["patch", "--batch", "--binary", "--silent", "-p1", "-d", directory,
                             "-i", os.path.abspath(patch)], capture_output=True, text=True)
    if result.returncode != 0:
        raise PinError("%s does not apply: %s" % (patch, (result.stdout + result.stderr).strip()))


def copy(record, outdir, names, patches=()):
    pins = read_record(record)
    # Every file is checked before any is written, so a refusal leaves no mix behind.
    contents = [(name, check(record, pins, name)) for name in names]
    os.makedirs(outdir, exist_ok=True)
    staging = tempfile.mkdtemp(prefix=".staging-", dir=outdir)
    try:
        for name, data in contents:
            with open(os.path.join(staging, name), "wb") as handle:
                handle.write(data)
        for patch in patches:
            apply(patch, staging)
        for name, _ in contents:
            os.replace(os.path.join(staging, name), os.path.join(outdir, name))
    finally:
        shutil.rmtree(staging, ignore_errors=True)


def main(argv):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    verify_parser = commands.add_parser("verify")
    verify_parser.add_argument("record")
    verify_parser.add_argument("names", nargs="*")
    copy_parser = commands.add_parser("copy")
    copy_parser.add_argument("record")
    copy_parser.add_argument("outdir")
    copy_parser.add_argument("names", nargs="+")
    copy_parser.add_argument("--patch", action="append", default=[], dest="patches")
    args = parser.parse_args(argv)
    try:
        if args.command == "verify":
            verify(args.record, args.names)
        else:
            copy(args.record, args.outdir, args.names, args.patches)
    except PinError as error:
        print("third_party: %s" % error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
