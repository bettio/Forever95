# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Hold a native component's ELF image to the shape the kernel loads (ADR-176).

The rules are the kernel's own (kernel/component/elf.c), so that an image
the build accepts is one the kernel starts: a static 32-bit executable for
the 80386, loadable segments only, each on pages of its own inside the
private arena, never both written and executed, and entered in its code. Two
more the kernel never needs: the image keeps its symbol table, which the
start list's patches are found by, and it carries no relocations, which
nothing would apply.

A boot carries another file of it, with neither its symbols nor its debugging
information: a machine keeps every module it was started with in its memory.
That one has to be loaded exactly as the first.
"""

import argparse
import os
import sys

# The build runs this from the source tree, which must stay free of bytecode.
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import elf32  # noqa: E402

PAGE_SIZE = 0x1000
ARENA_BASE = 0x00400000
ARENA_END = 0x7FFD0000
SEGMENTS_MAX = 8

IGNORED_SEGMENTS = {elf32.PT_NULL, elf32.PT_NOTE, elf32.PT_GNU_STACK, elf32.PT_GNU_PROPERTY}
REFUSED_SEGMENTS = {
    elf32.PT_DYNAMIC: "a dynamic segment",
    elf32.PT_INTERP: "an interpreter",
    elf32.PT_TLS: "thread-local storage",
}


class ImageError(Exception):
    """What makes an image one the kernel would not start."""


def check(image, for_boot=False):
    """Raise ImageError naming the first rule the image breaks; return its loadable segments."""
    if image.ident[6] != 1 or image.version != 1:
        raise ImageError("not ELF version 1")
    if image.type != elf32.ET_EXEC:
        raise ImageError("not an executable")
    if image.machine != elf32.EM_386:
        raise ImageError("not for the 80386")
    if image.ehsize < elf32.HEADER_SIZE:
        raise ImageError("a short ELF header")
    if not 1 <= image.phnum <= SEGMENTS_MAX:
        raise ImageError(f"{image.phnum} program headers")

    loads = []
    for segment in image.segments:
        if segment.type in IGNORED_SEGMENTS:
            continue
        if segment.type in REFUSED_SEGMENTS:
            raise ImageError(REFUSED_SEGMENTS[segment.type])
        if segment.type != elf32.PT_LOAD:
            raise ImageError(f"a segment of type 0x{segment.type:X}")
        loads.append(segment)

    if not loads:
        raise ImageError("nothing to load")
    for segment in loads:
        where = f"the segment at 0x{segment.vaddr:08X}"
        if segment.memsz == 0:
            raise ImageError(f"{where} is empty")
        if segment.vaddr % PAGE_SIZE != 0 or segment.offset % PAGE_SIZE != 0:
            raise ImageError(f"{where} is not on a page")
        if segment.filesz > segment.memsz:
            raise ImageError(f"{where} has more in the file than in memory")
        if segment.offset + segment.filesz > len(image.data):
            raise ImageError(f"{where} runs past the end of the file")
        if segment.vaddr < ARENA_BASE or segment.vaddr + segment.memsz > ARENA_END:
            raise ImageError(f"{where} lies outside the arena")
        if segment.flags & ~(elf32.PF_R | elf32.PF_W | elf32.PF_X):
            raise ImageError(f"{where} has flags 0x{segment.flags:X}")
        if not segment.flags & elf32.PF_R:
            raise ImageError(f"{where} cannot be read")
        if segment.flags & elf32.PF_W and segment.flags & elf32.PF_X:
            raise ImageError(f"{where} is both written and executed")

    ordered = sorted(loads, key=lambda segment: segment.vaddr)
    for before, after in zip(ordered, ordered[1:]):
        end = -(-(before.vaddr + before.memsz) // PAGE_SIZE) * PAGE_SIZE
        if end > after.vaddr:
            raise ImageError(f"the segments at 0x{before.vaddr:08X} and 0x{after.vaddr:08X} "
                             "share a page")

    if not any(segment.flags & elf32.PF_X and
               segment.vaddr <= image.entry < segment.vaddr + segment.memsz
               for segment in loads):
        raise ImageError(f"the entry 0x{image.entry:08X} is not in its code")

    if for_boot:
        for section in image.sections:
            if section.type == elf32.SHT_SYMTAB or section.name.startswith(".debug"):
                raise ImageError(f"{section.name}, which a boot has no use for")
    elif not any(section.type == elf32.SHT_SYMTAB for section in image.sections):
        raise ImageError("no symbol table")
    for section in image.sections:
        if section.type in (elf32.SHT_REL, elf32.SHT_RELA):
            raise ImageError(f"relocations in {section.name}")

    return ordered


def flags_text(flags):
    return "".join(letter if flags & bit else "-"
                   for letter, bit in (("R", elf32.PF_R), ("W", elf32.PF_W), ("X", elf32.PF_X)))


def loaded(image, loads):
    """What the kernel makes of an image: where it starts, and each segment with its bytes."""
    return image.entry, [(segment.vaddr, segment.memsz, segment.flags,
                          image.data[segment.offset:segment.offset + segment.filesz])
                         for segment in loads]


def check_for_boot(whole, stripped):
    """Raise ImageError unless the image a boot carries is the whole one but for what it left out."""
    if loaded(stripped, check(stripped, for_boot=True)) != loaded(whole, check(whole)):
        raise ImageError("is not loaded as the whole image is")


def verify_for_boot(whole, stripped):
    try:
        check_for_boot(elf32.read_file(whole), elf32.read_file(stripped))
    except (elf32.ElfError, ImageError) as error:
        print(f"COMPONENT_IMAGE: {stripped}: {error}")
        return 1
    return 0


def verify(path, report):
    try:
        image = elf32.read_file(path)
        loads = check(image)
    except (elf32.ElfError, ImageError) as error:
        print(f"COMPONENT_IMAGE: {path}: {error}")
        return 1

    if report:
        with open(report, "w", encoding="utf-8") as stream:
            stream.write(f"{os.path.basename(path)}: entry 0x{image.entry:08X}\n")
            for segment in loads:
                stream.write(f"  {flags_text(segment.flags)} 0x{segment.vaddr:08X} "
                             f"memory 0x{segment.memsz:X} file 0x{segment.filesz:X}\n")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    verify_parser = commands.add_parser("verify", help="check one image")
    verify_parser.add_argument("image")
    verify_parser.add_argument("--report", help="where to write what the image holds")
    boot_parser = commands.add_parser("boot", help="check what a boot carries of an image")
    boot_parser.add_argument("whole")
    boot_parser.add_argument("stripped")
    args = parser.parse_args()

    if args.command == "boot":
        return verify_for_boot(args.whole, args.stripped)
    return verify(args.image, args.report)


if __name__ == "__main__":
    sys.exit(main())
