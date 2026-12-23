#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/component_image.py, held on images of my own and on a built component.

An image made here the way the linker makes a component passes; the same
image broken in one way at a time is refused for that reason and no other;
and the hello component the build made passes. Of what a boot carries of an
image, only what is loaded just as the whole one passes, with no symbols.

  test_component_image.py TOOLS_DIR HELLO_ELF
"""
import importlib.util
import os
import struct
import sys

sys.dont_write_bytecode = True


def load(directory, name):
    sys.path.insert(0, directory)
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


PF_X, PF_W, PF_R = 1, 2, 4


def build(segments=None, entry=0x00400000, machine=3, kind=2, symbols=True, rel=False,
          ident_class=1, extra_types=()):
    """An ELF image: segments as (vaddr, size, flags, file bytes), at file offsets of pages."""
    if segments is None:
        segments = [(0x00400000, 0x100, PF_R | PF_X, 0x100), (0x00402000, 0x80, PF_R | PF_W, 0x10)]
    program = []
    body = bytearray()
    offset = 0x1000
    for vaddr, memsz, flags, filesz in segments:
        program.append((1, offset, vaddr, vaddr, filesz, memsz, flags, 0x1000))
        body += b"\x90" * filesz + b"\0" * (-filesz % 0x1000)
        offset += filesz + (-filesz % 0x1000)
    for kind_value in extra_types:
        program.append((kind_value, 0, 0, 0, 0, 0, PF_R, 4))

    names = b"\0.shstrtab\0.symtab\0.strtab\0.rel.text\0"
    strtab = b"\0_start\0"
    symtab = b"\0" * 16 + struct.pack("<IIIBBH", 1, entry, 0, 0x12, 0, 1)
    sections = [(0, 0, 0, 0, 0, 0, 0, 0, 0, 0)]
    tail = bytearray()
    tail_base = 0x1000 + len(body)

    def add(name, kind_value, data, link=0, entsize=0):
        sections.append((name, kind_value, 0, 0, tail_base + len(tail), len(data), link, 0, 1,
                         entsize))
        tail.extend(data)

    add(1, 3, names)
    if symbols:
        add(19, 3, strtab)
        add(11, 2, symtab, link=2, entsize=16)
    if rel:
        add(27, 9, b"\0" * 8, entsize=8)

    shoff = tail_base + len(tail)
    header = b"\x7fELF" + bytes([ident_class, 1, 1]) + b"\0" * 9
    header += struct.pack("<HHIIIIIHHHHHH", kind, machine, 1, entry, 52, shoff, 0, 52, 32,
                          len(program), 40, len(sections), 1)
    phdrs = b"".join(struct.pack("<IIIIIIII", *fields) for fields in program)
    image = bytearray(header + phdrs)
    image += b"\0" * (0x1000 - len(image))
    image += body + tail
    image += b"".join(struct.pack("<IIIIIIIIII", *fields) for fields in sections)
    return bytes(image)


def main():
    tools, hello = sys.argv[1], sys.argv[2]
    elf32 = load(tools, "elf32")
    component_image = load(tools, "component_image")
    failures = []

    def reason(data):
        try:
            component_image.check(elf32.read(data))
        except (elf32.ElfError, component_image.ImageError) as error:
            return str(error)
        return None

    def expect_refused(what, data, words):
        found = reason(data)
        if found is None or words not in found:
            failures.append(f"{what}: {found!r}")

    good = reason(build())
    if good is not None:
        failures.append(f"a component's shape is refused: {good}")

    expect_refused("no magic", b"\x7fELG" + build()[4:], "no ELF magic")
    expect_refused("64 bits", build(ident_class=2), "not a 32-bit")
    expect_refused("another machine", build(machine=62), "not for the 80386")
    expect_refused("a shared object", build(kind=3), "not an executable")
    expect_refused("a dynamic segment", build(extra_types=(2,)), "a dynamic segment")
    expect_refused("an interpreter", build(extra_types=(3,)), "an interpreter")
    expect_refused("thread-local storage", build(extra_types=(7,)), "thread-local storage")
    expect_refused("an unknown segment", build(extra_types=(0x70000000,)), "type 0x70000000")
    if reason(build(extra_types=(4, 0x6474E551))) is not None:
        failures.append("a note or a stack segment is not ignored")
    expect_refused("below the arena", build(
        segments=[(0x00300000, 0x100, PF_R | PF_X, 0x100)], entry=0x00300000), "outside the arena")
    expect_refused("over the component's page", build(
        segments=[(0x00400000, 0x100, PF_R | PF_X, 0x100),
                  (0x7FFC0000, 0x11000, PF_R | PF_W, 0)]), "outside the arena")
    expect_refused("off a page", build(
        segments=[(0x00400100, 0x100, PF_R | PF_X, 0x100)], entry=0x00400100), "not on a page")
    expect_refused("more file than memory", build(
        segments=[(0x00400000, 0x10, PF_R | PF_X, 0x100)]), "more in the file")
    expect_refused("written and executed", build(
        segments=[(0x00400000, 0x100, PF_R | PF_W | PF_X, 0x100)]), "both written and executed")
    expect_refused("not readable", build(
        segments=[(0x00400000, 0x100, PF_X, 0x100)]), "cannot be read")
    expect_refused("a shared page", build(
        segments=[(0x00400000, 0x1100, PF_R | PF_X, 0x100),
                  (0x00401000, 0x100, PF_R | PF_W, 0x10)]), "share a page")
    expect_refused("entered in its data", build(entry=0x00402000), "not in its code")
    expect_refused("no symbols", build(symbols=False), "no symbol table")
    expect_refused("relocations", build(rel=True), "relocations in .rel.text")

    def boot_reason(stripped, whole=build()):
        try:
            component_image.check_for_boot(elf32.read(whole), elf32.read(stripped))
        except (elf32.ElfError, component_image.ImageError) as error:
            return str(error)
        return None

    if boot_reason(build(symbols=False)) is not None:
        failures.append(f"an image without symbols for a boot: {boot_reason(build(symbols=False))}")
    code, data = (0x00400000, 0x100, PF_R | PF_X, 0x100), (0x00402000, 0x80, PF_R | PF_W, 0x10)
    for what, stripped in (
            ("another start", build(symbols=False, entry=0x00400004)),
            ("less memory", build(symbols=False, segments=[code, data[:1] + (0x40,) + data[2:]])),
            ("another place", build(symbols=False, segments=[code, (0x00403000,) + data[1:]])),
            ("other rights", build(symbols=False, segments=[code, data[:2] + (PF_R,) + data[3:]])),
            ("one segment less", build(symbols=False, segments=[code])),
            ("other bytes", build(symbols=False).replace(b"\x90" * 16 + b"\0", b"\x91" * 16 + b"\0"))):
        if boot_reason(stripped) != "is not loaded as the whole image is":
            failures.append(f"{what} for a boot: {boot_reason(stripped)!r}")
    if ".symtab, which" not in (boot_reason(build()) or ""):
        failures.append(f"symbols for a boot: {boot_reason(build())!r}")

    built = reason(open(hello, "rb").read())
    if built is not None:
        failures.append(f"the built hello component is refused: {built}")

    for failure in failures:
        print(f"component_image: FAIL {failure}")
    print("component_image: FAIL" if failures else "component_image: PASS")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
