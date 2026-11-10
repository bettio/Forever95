# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Read a 32-bit little-endian ELF file: its header, segments, sections and symbols.

The native components' tools share it (ADR-176): component_image.py holds an
image to the shape the kernel loads, and start_list.py finds the symbols and
sections a start list writes into. It reads; it never writes an ELF file.
"""

import struct

PT_NULL = 0
PT_LOAD = 1
PT_DYNAMIC = 2
PT_INTERP = 3
PT_NOTE = 4
PT_TLS = 7
PT_GNU_STACK = 0x6474E551
PT_GNU_PROPERTY = 0x6474E553

PF_X = 1
PF_W = 2
PF_R = 4

SHT_SYMTAB = 2
SHT_STRTAB = 3
SHT_RELA = 4
SHT_NOBITS = 8
SHT_REL = 9

ET_EXEC = 2
EM_386 = 3

HEADER_SIZE = 52
SEGMENT_SIZE = 32
SECTION_SIZE = 40
SYMBOL_SIZE = 16


class ElfError(Exception):
    """The bytes are not an ELF file this module can read."""


class Segment:
    def __init__(self, fields):
        (self.type, self.offset, self.vaddr, self.paddr, self.filesz, self.memsz,
         self.flags, self.align) = fields


class Section:
    def __init__(self, name, fields):
        self.name = name
        (_, self.type, self.flags, self.addr, self.offset, self.size,
         self.link, self.info, self.addralign, self.entsize) = fields


class Symbol:
    def __init__(self, name, value, size, info, shndx):
        self.name = name
        self.value = value
        self.size = size
        self.binding = info >> 4
        self.kind = info & 0xF
        self.shndx = shndx


class Image:
    """What one ELF file holds, with its bytes."""

    def __init__(self, data):
        self.data = data
        self.ident = data[:16]
        (self.type, self.machine, self.version, self.entry, self.phoff, self.shoff,
         self.flags, self.ehsize, self.phentsize, self.phnum, self.shentsize, self.shnum,
         self.shstrndx) = struct.unpack_from("<HHIIIIIHHHHHH", data, 16)
        self.segments = []
        self.sections = []
        self.symbols = []

    def section(self, name):
        for section in self.sections:
            if section.name == name:
                return section
        return None

    def symbol(self, name):
        found = [symbol for symbol in self.symbols if symbol.name == name and symbol.shndx != 0]
        if len(found) > 1:
            raise ElfError(f"symbol {name} is defined more than once")
        return found[0] if found else None

    def file_offset(self, vaddr, size):
        """Where size bytes at vaddr lie in the file, or None if not all of them are there."""
        for segment in self.segments:
            if segment.type != PT_LOAD:
                continue
            if segment.vaddr <= vaddr and vaddr + size <= segment.vaddr + segment.filesz:
                return segment.offset + (vaddr - segment.vaddr)
        return None


def _string(table, offset):
    end = table.find(b"\0", offset)
    if end < 0:
        raise ElfError("a name runs off its string table")
    return table[offset:end].decode("latin-1")


def _within(data, offset, size, what):
    if offset < 0 or size < 0 or offset + size > len(data):
        raise ElfError(f"{what} lies outside the file")


def read(data):
    """Parse data as a 32-bit little-endian ELF file."""
    if len(data) < HEADER_SIZE:
        raise ElfError("shorter than an ELF header")
    if data[:4] != b"\x7fELF":
        raise ElfError("no ELF magic")
    if data[4] != 1:
        raise ElfError("not a 32-bit ELF file")
    if data[5] != 1:
        raise ElfError("not little-endian")

    image = Image(data)

    if image.phnum and image.phentsize != SEGMENT_SIZE:
        raise ElfError(f"program headers of {image.phentsize} bytes")
    _within(data, image.phoff, image.phnum * SEGMENT_SIZE, "the program headers")
    for index in range(image.phnum):
        fields = struct.unpack_from("<IIIIIIII", data, image.phoff + index * SEGMENT_SIZE)
        image.segments.append(Segment(fields))

    if image.shnum == 0:
        return image
    if image.shentsize != SECTION_SIZE:
        raise ElfError(f"section headers of {image.shentsize} bytes")
    _within(data, image.shoff, image.shnum * SECTION_SIZE, "the section headers")
    raw = [struct.unpack_from("<IIIIIIIIII", data, image.shoff + index * SECTION_SIZE)
           for index in range(image.shnum)]
    if image.shstrndx >= image.shnum:
        raise ElfError("no section name table")
    names = raw[image.shstrndx]
    _within(data, names[4], names[5], "the section name table")
    name_table = data[names[4]:names[4] + names[5]]
    for fields in raw:
        image.sections.append(Section(_string(name_table, fields[0]), fields))

    for section in image.sections:
        if section.type != SHT_SYMTAB:
            continue
        if section.link >= len(image.sections):
            raise ElfError("a symbol table without its strings")
        strings = image.sections[section.link]
        _within(data, section.offset, section.size, "the symbol table")
        _within(data, strings.offset, strings.size, "the symbol names")
        string_table = data[strings.offset:strings.offset + strings.size]
        for index in range(section.size // SYMBOL_SIZE):
            name, value, size, info, _, shndx = struct.unpack_from(
                "<IIIBBH", data, section.offset + index * SYMBOL_SIZE)
            image.symbols.append(Symbol(_string(string_table, name), value, size, info, shndx))

    return image


def read_file(path):
    with open(path, "rb") as stream:
        return read(stream.read())
