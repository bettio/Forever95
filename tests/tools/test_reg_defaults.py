#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/reg_defaults.py, held on text of my own and on the committed defaults.

Every kind of line REGEDIT4 text holds comes back as the entry it stands for,
the C it becomes escapes what could run into the next character, text that
is not REGEDIT4 or misplaces a value is refused, and the committed defaults
still make every key Q42SYS and Q58REG read.

  test_reg_defaults.py TOOLS_DIR DEFAULTS_REG
"""
import importlib.util
import os
import sys

sys.dont_write_bytecode = True


def load(directory, name):
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main():
    tools, defaults = sys.argv[1], sys.argv[2]
    reg = load(tools, "reg_defaults")
    failures = []

    def expect(what, condition):
        if not condition:
            failures.append(what)

    text = "\n".join([
        "REGEDIT4",
        "",
        "[HKEY_CURRENT_USER\\Software\\Mine]",
        '@="default"',
        '"quoted"="a \\"b\\" c\\\\d"',
        '"number"=dword:0000ABCD',
        '"bytes"=hex:01,ff,10',
        '"expand"=hex(2):25,00',
        "",
        "[HKEY_DYN_DATA\\Empty Key]",
        "",
    ])
    entries = reg.parse(text)
    expect("the key comes first, with no value", entries[0] == (
        "REGISTRY_CURRENT_USER", "Software\\Mine", None, 0, b""))
    expect("@ is the default value, a string with its terminator",
           entries[1] == ("REGISTRY_CURRENT_USER", "Software\\Mine", "", 1, b"default\0"))
    expect("quotes and backslashes are undone",
           entries[2][2] == "quoted" and entries[2][4] == b'a "b" c\\d\0')
    expect("a dword is four bytes, low first", entries[3][3:] == (4, b"\xcd\xab\x00\x00"))
    expect("hex: is binary", entries[4][3:] == (3, b"\x01\xff\x10"))
    expect("hex(n): keeps its type", entries[5][3:] == (2, b"%\0"))
    expect("a key with nothing in it is made too",
           entries[6] == ("REGISTRY_DYN_DATA", "Empty Key", None, 0, b""))
    expect("CR LF lines read as LF ones", reg.parse(text.replace("\n", "\r\n")) == entries)

    emitted = reg.emit(entries, "mine.reg")
    expect("a backslash never runs into the next character",
           '"Software\\134Mine"' in emitted)
    expect("data is octal, three digits each", '"\\001\\377\\020"' in emitted)

    for bad, why in [("REGEDIT5\n", "not REGEDIT4"),
                     ('REGEDIT4\n"x"="y"\n', "a value before any key"),
                     ("REGEDIT4\n[HKEY_NOWHERE\\x]\n", "an unknown root"),
                     ("REGEDIT4\n[HKEY_USERS]\n", "a root alone"),
                     ('REGEDIT4\n[HKEY_USERS\\x]\n"n"=dword:12\n', "a short dword"),
                     ('REGEDIT4\n[HKEY_USERS\\x]\n"n="y"\n', "an unterminated name")]:
        try:
            reg.parse(bad)
            failures.append(f"refused: {why}")
        except reg.DefaultsError:
            pass

    with open(defaults, encoding="cp1252") as handle:
        committed = reg.parse(handle.read())
    keys = {(root, path.lower()) for root, path, name, kind, data in committed}
    for root, path in [("REGISTRY_LOCAL_MACHINE", "software\\classes\\.txt"),
                       ("REGISTRY_LOCAL_MACHINE", "config\\0001\\display"),
                       ("REGISTRY_USERS", ".default\\control panel\\desktop"),
                       ("REGISTRY_USERS", ".default\\appevents\\schemes\\apps\\.default"),
                       ("REGISTRY_DYN_DATA", "perfstats")]:
        expect(f"the defaults make {path}", (root, path) in keys)
    expect(".txt is a txtfile", ("REGISTRY_LOCAL_MACHINE", "SOFTWARE\\Classes\\.txt", "", 1,
                                 b"txtfile\0") in committed)

    for failure in failures:
        print(f"FAIL {failure}")
    print("reg_defaults: " + ("FAIL" if failures else "PASS"))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
