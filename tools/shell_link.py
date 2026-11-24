#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""Write a shortcut, a .LNK file, as Windows 95's shell writes one (ADR-221).

Run 10's Q94PM read the two links Windows 95 made for PROGMAN's AddItem, and
this writes them again byte for byte from what they say (the test holds it):

  the header: 0x4C, the CLSID, the flags, the target's attributes, its
      creation, access and write times, its size, the icon's index, the
      show command, no hot key;
  the IDList: My Computer, the drive, then each folder (type 0x31) and the
      file (0x32), named in display case, with their DOS dates and times and
      attributes 0x8010 and 0x8020;
  LinkInfo: a fixed disk's volume (its serial, no label) and the local path
      as passed;
  the path relative to the link's own folder, the working directory, and an
      icon location when one is given, each counted.

The disk images carry links made here for the programs in their Start Menu.
"""

import struct

HEADER_SIZE = 0x4C
LINK_CLSID = bytes.fromhex("0114020000000000C000000000000046")
MY_COMPUTER = bytes.fromhex("E04FD020EA3A6910A2D808002B30309D")

HAS_ID_LIST = 0x01
HAS_LINK_INFO = 0x02
HAS_RELATIVE_PATH = 0x08
HAS_WORKING_DIR = 0x10
HAS_ICON_LOCATION = 0x40

DRIVE_ITEM_SIZE = 0x19
# What the drive item ends with in both of Q94PM's links: not understood, so kept as it was.
DRIVE_ITEM_TAIL = bytes([0x11, 0xEE])
FOLDER_ATTRIBUTES = 0x8010
FILE_ATTRIBUTES = 0x8020
DRIVE_FIXED = 3


def display_case(name):
    """An 8.3 name as Explorer shows it: its first letter capital, the rest small."""
    return name[:1].upper() + name[1:].lower()


def counted(text):
    data = text.encode("latin-1")
    return struct.pack("<H", len(data)) + data


def id_item(kind, size, date, time, attributes, name, short_name=""):
    """A folder's or a file's item: its kind, size, DOS date and time, attributes, then its
    name and its short name, empty for a name that is short already (Q94PM)."""
    body = struct.pack("<BBIHHH", kind, 0, size, date, time, attributes)
    body += name.encode("latin-1") + b"\0" + short_name.encode("latin-1") + b"\0"
    return struct.pack("<H", len(body) + 2) + body


def id_list(drive, components):
    """My Computer, the drive and @p components: (name, size, date, time, is_folder)."""
    items = struct.pack("<H", 20) + bytes([0x1F, 0x00]) + MY_COMPUTER
    drive_body = bytes([0x23]) + (drive + ":\\").encode("latin-1")
    drive_body = drive_body.ljust(DRIVE_ITEM_SIZE - 2 - len(DRIVE_ITEM_TAIL), b"\0")
    items += struct.pack("<H", DRIVE_ITEM_SIZE) + drive_body + DRIVE_ITEM_TAIL
    for name, size, date, time, is_folder in components:
        items += id_item(0x31 if is_folder else 0x32, size, date, time,
                         FOLDER_ATTRIBUTES if is_folder else FILE_ATTRIBUTES, display_case(name))
    # A long name would carry its short one after it; the disks' links reach 8.3 names only.
    items += b"\0\0"
    return struct.pack("<H", len(items)) + items


def link_info(local_path, serial, unused=0):
    """LinkInfo for a fixed disk with no label: its volume, then the local path and no suffix.

    @p unused fills the network part's offset, which a local path does not use and Windows 95
    left as it found it (Q94PM's Calculator link: 0x18000073; its Notepad link: 0).
    """
    volume = struct.pack("<IIII", 0x11, DRIVE_FIXED, serial, 0x10) + b"\0"
    path = local_path.encode("latin-1") + b"\0"
    header = 0x1C
    volume_at = header
    path_at = volume_at + len(volume)
    suffix_at = path_at + len(path)
    size = suffix_at + 1
    return struct.pack("<IIIIIII", size, header, 1, volume_at, path_at, unused, suffix_at) + \
        volume + path + b"\0"


def link_bytes(target, components, link_folder, working_directory, serial, times, size,
               attributes=0x20, icon_location=None, icon_index=0, show=1, unused=0):
    """A link to @p target (C:\\...), made in @p link_folder (C:\\...).

    @p components are the IDList's folders and file, as id_list takes them;
    @p times the target's creation, access and write FILETIMEs.
    """
    flags = HAS_ID_LIST | HAS_LINK_INFO | HAS_RELATIVE_PATH | HAS_WORKING_DIR
    if icon_location is not None:
        flags |= HAS_ICON_LOCATION
    created, accessed, written = times
    header = struct.pack("<I16sII", HEADER_SIZE, LINK_CLSID, flags, attributes)
    header += struct.pack("<QQQIiIH", created, accessed, written, size, icon_index, show, 0)
    header += bytes(HEADER_SIZE - len(header))
    data = header + id_list(target[0], components) + link_info(target, serial, unused)
    data += counted(relative_path(link_folder, target)) + counted(working_directory)
    if icon_location is not None:
        data += counted(icon_location)
    return data


def relative_path(folder, target):
    """@p target as reached from @p folder: up to their common part, then down."""
    from_parts = folder.rstrip("\\").split("\\")
    to_parts = target.split("\\")
    common = 0
    while (common < len(from_parts) and common < len(to_parts) - 1 and
           from_parts[common].upper() == to_parts[common].upper()):
        common += 1
    return "\\".join([".."] * (len(from_parts) - common) + to_parts[common:])
