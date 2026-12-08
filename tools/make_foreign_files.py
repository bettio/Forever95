#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Write the small DOS and 16-bit Windows files the foreign-executable tests run.

Every byte is my own: a .COM and an MZ program that print a line through
INT 21h and end with codes of their own, an MZ stub in front of an LE header,
an NE program and an NE library, and a text file named as a .COM. None needs
a DOS or Windows toolchain, and the output is the same on every run.

Usage: make_foreign_files.py OUTPUT_DIRECTORY
"""

import os
import struct
import sys

COM_EXIT = 7
MZ_EXIT = 8
LE_EXIT = 9
NE_EXIT = 5

PARAGRAPH = 16
MZ_HEADER_SIZE = 0x40
DOS_RELOCATIONS_AT = 0x1C
NEW_HEADER_AT = 0x80
STACK_PARAGRAPHS = 0x40
NE_HEADER_SIZE = 0x40
NE_LIBRARY = 0x8000
NE_SINGLE_DATA = 0x0001
NE_TARGET_WINDOWS = 2
NE_SEGMENT_DATA = 0x0001
NE_ALIGNMENT_SHIFT = 4
PRINT_AND_EXIT_SIZE = 12


def print_and_exit(code, message_at):
    """INT 21h 09h with DS:DX the '$'-ended message, then 4Ch with a code."""
    program = bytes([0xBA]) + struct.pack("<H", message_at)  # mov dx, message
    program += bytes([0xB4, 0x09, 0xCD, 0x21])  # mov ah, 9; int 21h
    program += bytes([0xB8, code, 0x4C, 0xCD, 0x21])  # mov ax, 4C00h + code; int 21h
    assert len(program) == PRINT_AND_EXIT_SIZE
    return program


def com_program(message, code):
    """A .COM is loaded at 100h, with DS its PSP's segment."""
    return print_and_exit(code, 0x100 + PRINT_AND_EXIT_SIZE) + message + b"\r\n$"


def mz_program(message, code, new_header_at=0):
    """An MZ program whose code starts its image, DS set from CS, its stack after the image.

    With new_header_at it is the stub of a new-format file, whose header is
    found there, past the stub.
    """
    prologue = bytes([0x0E, 0x1F])  # push cs; pop ds
    body = prologue + print_and_exit(code, len(prologue) + PRINT_AND_EXIT_SIZE)
    body += message + b"\r\n$"
    image_size = MZ_HEADER_SIZE + len(body)
    assert not new_header_at or image_size <= new_header_at
    header = struct.pack(
        "<2sHHHHHHHHHHHHH",
        b"MZ",
        image_size % 512,
        (image_size + 511) // 512,
        0,  # relocations
        MZ_HEADER_SIZE // PARAGRAPH,
        STACK_PARAGRAPHS,  # the least memory past the image: the stack
        0xFFFF,  # the most
        (len(body) + PARAGRAPH - 1) // PARAGRAPH,  # SS, past the code
        STACK_PARAGRAPHS * PARAGRAPH - 2,  # SP
        0,  # checksum
        0,  # IP
        0,  # CS
        MZ_HEADER_SIZE if new_header_at else DOS_RELOCATIONS_AT,
        0,  # overlay
    )
    header += bytes(0x3C - len(header)) + struct.pack("<I", new_header_at)
    stub = header + body
    if new_header_at:
        stub += bytes(new_header_at - len(stub))
    return stub


def le_program():
    """An MZ stub in front of an LE header, which Windows 95 runs as DOS runs the stub."""
    return mz_program(b"LE stub", LE_EXIT, NEW_HEADER_AT) + b"LE" + bytes(0xAE)


def ne_file(module_name, flags, exit_code):
    """An NE file: one code segment that ends the task through INT 21h 4Ch, and one data segment."""
    stub = mz_program(b"This program requires Microsoft Windows.", 1, NEW_HEADER_AT)
    code = bytes([0xB8, exit_code, 0x4C, 0xCD, 0x21])  # mov ax, 4C00h + code; int 21h
    data = bytes(16)
    library = (flags & NE_LIBRARY) != 0

    name = module_name.encode("ascii")
    segment_table_at = NE_HEADER_SIZE
    resident_names_at = segment_table_at + 2 * 8
    resident_names = bytes([len(name)]) + name + struct.pack("<H", 0) + b"\0"
    imported_names_at = resident_names_at + len(resident_names)
    imported_names = b"\0"
    entry_table_at = imported_names_at + len(imported_names)
    entry_table = b"\0\0"
    nonresident_at = entry_table_at + len(entry_table)
    nonresident = bytes([len(name)]) + name + struct.pack("<H", 0) + b"\0"
    tables_end = nonresident_at + len(nonresident)

    unit = 1 << NE_ALIGNMENT_SHIFT
    code_at = (NEW_HEADER_AT + tables_end + unit - 1) // unit * unit
    data_at = (code_at + len(code) + unit - 1) // unit * unit
    segment_table = struct.pack("<HHHH", code_at >> NE_ALIGNMENT_SHIFT, len(code), 0, len(code))
    segment_table += struct.pack("<HHHH", data_at >> NE_ALIGNMENT_SHIFT, len(data), NE_SEGMENT_DATA,
                                 len(data))

    header = struct.pack(
        "<2sBBHHI" + "H" * 16 + "IHHHBBHHHH",
        b"NE",
        5,
        10,  # linker version
        entry_table_at,
        len(entry_table),
        0,  # CRC
        flags,
        2,  # the automatic data segment
        0x400,  # local heap
        0 if library else 0x1000,  # stack
        0,  # IP
        1,  # CS: the code segment
        0,  # SP: past the data, heap and stack
        0 if library else 2,  # SS: the data segment
        2,  # segments
        0,  # module references
        len(nonresident),
        segment_table_at,
        resident_names_at,  # resources: none
        resident_names_at,
        imported_names_at,  # module references: none
        imported_names_at,
        NEW_HEADER_AT + nonresident_at,
        0,  # movable entries
        NE_ALIGNMENT_SHIFT,
        0,  # resource segments
        NE_TARGET_WINDOWS,
        0,  # other flags
        0,
        0,  # gangload area
        0,  # minimum code swap
        0x030A,  # Windows 3.10
    )
    assert len(header) == NE_HEADER_SIZE
    tables = header + segment_table + resident_names + imported_names + entry_table + nonresident
    assert len(tables) == tables_end

    image = bytearray(stub + tables)
    image += bytes(code_at - len(image)) + code
    image += bytes(data_at - len(image)) + data
    return bytes(image)


def files():
    return {
        "HELLO.COM": com_program(b"Hello from a .COM", COM_EXIT),
        "HELLO.EXE": mz_program(b"Hello from an MZ program", MZ_EXIT),
        "LE.EXE": le_program(),
        "HELLO16.EXE": ne_file("HELLO16", NE_SINGLE_DATA, NE_EXIT),
        "NEDLL.DLL": ne_file("NEDLL", NE_LIBRARY | NE_SINGLE_DATA, 0),
        "TEXT.COM": b"This is a text file, not a program.\r\n",
    }


def main(argv):
    if len(argv) != 2:
        sys.stderr.write(__doc__)
        return 2
    os.makedirs(argv[1], exist_ok=True)
    for name, data in files().items():
        with open(os.path.join(argv[1], name), "wb") as out:
            out.write(data)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
