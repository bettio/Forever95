#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""The registry's defaults, from REGEDIT4 text into a C table.

The registry a boot starts with is written as REGEDIT4 text in the source
tree, Windows' own way of writing one down, and turned into a table the
kernel reads at boot, so no parser of that text runs in the kernel. Each
section makes its key; each value line sets a value: @ is the default value,
and a value is a string, dword:, hex: or hex(n): bytes.

  reg_defaults.py --input defaults.reg --output registry_defaults.inc
"""
import argparse
import sys

sys.dont_write_bytecode = True

ROOTS = {
    "HKEY_CLASSES_ROOT": "REGISTRY_CLASSES_ROOT",
    "HKEY_CURRENT_USER": "REGISTRY_CURRENT_USER",
    "HKEY_LOCAL_MACHINE": "REGISTRY_LOCAL_MACHINE",
    "HKEY_USERS": "REGISTRY_USERS",
    "HKEY_CURRENT_CONFIG": "REGISTRY_CURRENT_CONFIG",
    "HKEY_DYN_DATA": "REGISTRY_DYN_DATA",
}

REG_SZ = 1
REG_BINARY = 3
REG_DWORD = 4


class DefaultsError(Exception):
    pass


def unquote(text, where):
    """A quoted REGEDIT4 string and what follows it, with \\\\ and \\" undone."""
    if not text.startswith('"'):
        raise DefaultsError(f"{where}: expected a quoted string")
    out = []
    at = 1
    while at < len(text):
        char = text[at]
        if char == "\\" and at + 1 < len(text):
            out.append(text[at + 1])
            at += 2
            continue
        if char == '"':
            return "".join(out), text[at + 1:]
        out.append(char)
        at += 1
    raise DefaultsError(f"{where}: unterminated string")


def value_of(text, where):
    """(type, bytes) for the text after a value's '='."""
    if text.startswith('"'):
        string, rest = unquote(text, where)
        if rest.strip():
            raise DefaultsError(f"{where}: text after a string")
        return REG_SZ, string.encode("cp1252") + b"\0"
    if text.startswith("dword:"):
        number = text[len("dword:"):].strip()
        if len(number) != 8:
            raise DefaultsError(f"{where}: a dword is eight hex digits")
        return REG_DWORD, int(number, 16).to_bytes(4, "little")
    kind = REG_BINARY
    if text.startswith("hex("):
        close = text.index(")")
        kind = int(text[4:close], 16)
        text = "hex" + text[close + 1:]
    if text.startswith("hex:"):
        digits = text[len("hex:"):].strip()
        data = bytes(int(pair, 16) for pair in digits.split(",")) if digits else b""
        return kind, data
    raise DefaultsError(f"{where}: a value is a string, dword: or hex:")


def parse(text):
    """Every key and value the text holds, in order: (root, path, name, type, bytes)."""
    lines = text.replace("\r\n", "\n").split("\n")
    if not lines or lines[0].strip() != "REGEDIT4":
        raise DefaultsError("line 1: not REGEDIT4 text")
    entries = []
    key = None
    for number, line in enumerate(lines[1:], start=2):
        where = f"line {number}"
        line = line.strip()
        if not line:
            continue
        if line.startswith("[") and line.endswith("]"):
            root, _, path = line[1:-1].partition("\\")
            if root not in ROOTS or not path:
                raise DefaultsError(f"{where}: a key goes under a root and has a path")
            key = (ROOTS[root], path)
            entries.append((key[0], key[1], None, 0, b""))
            continue
        if key is None:
            raise DefaultsError(f"{where}: a value before any key")
        if line.startswith("@="):
            name, rest = "", line[2:]
        else:
            name, rest = unquote(line, where)
            if not rest.startswith("="):
                raise DefaultsError(f"{where}: expected = after the name")
            rest = rest[1:]
        kind, data = value_of(rest, where)
        entries.append((key[0], key[1], name, kind, data))
    return entries


def c_char(byte):
    """One byte in a C string: three-digit octal escapes never run into what follows."""
    if byte in b'"\\?' or not 32 <= byte < 127:
        return f"\\{byte:03o}"
    return chr(byte)


def c_string(text):
    return '"' + "".join(c_char(byte) for byte in text.encode("cp1252")) + '"'


def c_bytes(data):
    return '"' + "".join(f"\\{byte:03o}" for byte in data) + '"'


def emit(entries, source):
    lines = [f"/* Made by tools/reg_defaults.py from {source}; edit that, not this. */",
             "static const RegistryDefault registry_defaults[] = {"]
    for root, path, name, kind, data in entries:
        if name is None:
            lines.append(f"    {{{root}, {c_string(path)}, NULL, 0, NULL, 0}},")
        else:
            lines.append(f"    {{{root}, {c_string(path)}, {c_string(name)}, {kind}U,")
            lines.append(f"     (const uint8_t *) {c_bytes(data)}, {len(data)}U}},")
    lines.append("};")
    return "\n".join(lines) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--input", required=True)
    parser.add_argument("--output", required=True)
    parser.add_argument("--source-name", default=None)
    args = parser.parse_args()
    with open(args.input, encoding="cp1252") as handle:
        text = handle.read()
    try:
        entries = parse(text)
    except DefaultsError as error:
        sys.exit(f"{args.input}: {error}")
    with open(args.output, "w", encoding="ascii") as handle:
        handle.write(emit(entries, args.source_name or args.input))


if __name__ == "__main__":
    main()
