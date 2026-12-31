#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Verify and mutate the linked PE32 test fixture.

The positive fixture is a real binary produced by clang and GNU ld. Negative
fixtures are copies of it with exactly one field changed or one truncation
applied, so a rejection test can only fail for the reason it names.
"""

import argparse
import hashlib
import os
import struct
import sys

DOS_SIGNATURE = 0x5A4D
NT_SIGNATURE = 0x00004550
MACHINE_I386 = 0x014C
PE32_MAGIC = 0x010B
PE32PLUS_MAGIC = 0x020B
SUBSYSTEM_GUI = 2
SUBSYSTEM_CUI = 3

LFANEW_OFFSET = 0x3C
SIGNATURE_SIZE = 4
FILE_HEADER_SIZE = 20
OPTIONAL_HEADER_SIZE = 224
SECTION_HEADER_SIZE = 40

EXPORT_DIRECTORY = 0
IMPORT_DIRECTORY = 1
BASERELOC_DIRECTORY = 5
TLS_DIRECTORY = 9
RELOCS_STRIPPED = 0x0001
FILE_DLL = 0x2000
DYNAMIC_BASE = 0x0040
REL_BASED_ABSOLUTE = 0
REL_BASED_HIGH = 1
REL_BASED_HIGHLOW = 3
BASE_RELOCATION_SIZE = 8
IMPORT_DESCRIPTOR_SIZE = 20
IMPORT_NAME_FIELD = 12
IMPORT_FIRST_THUNK_FIELD = 16
IMPORT_HINT_SIZE = 2
ORDINAL_FLAG = 0x80000000

# 0xAA rather than zero: the mapper zeroes the image before copying, so only
# bytes that are both present and non-zero can make a name run off the end.
FILLER_BYTE = 0xAA


class Pe:
    """The few header fields the fixtures are built and mutated through."""

    def __init__(self, data):
        self.data = bytearray(data)

        if self.u16(0) != DOS_SIGNATURE:
            raise ValueError("not an MZ image")

        self.pe = self.u32(LFANEW_OFFSET)
        if self.u32(self.pe) != NT_SIGNATURE:
            raise ValueError("not a PE image")

        self.coff = self.pe + SIGNATURE_SIZE
        self.opt = self.coff + FILE_HEADER_SIZE
        self.sections_at = self.opt + self.u16(self.coff + 16)

    def u16(self, offset):
        return struct.unpack_from("<H", self.data, offset)[0]

    def u32(self, offset):
        return struct.unpack_from("<I", self.data, offset)[0]

    def put_u16(self, offset, value):
        struct.pack_into("<H", self.data, offset, value)

    def put_u32(self, offset, value):
        struct.pack_into("<I", self.data, offset, value)

    @property
    def section_count(self):
        return self.u16(self.coff + 2)

    @property
    def time_stamp(self):
        return self.u32(self.coff + 4)

    @property
    def characteristics(self):
        return self.u16(self.coff + 18)

    @property
    def dll_characteristics(self):
        return self.u16(self.opt + 70)

    @property
    def machine(self):
        return self.u16(self.coff)

    @property
    def magic(self):
        return self.u16(self.opt)

    @property
    def entry_point(self):
        return self.u32(self.opt + 16)

    @property
    def image_base(self):
        return self.u32(self.opt + 28)

    @property
    def size_of_image(self):
        return self.u32(self.opt + 56)

    @property
    def made_for(self):
        """The subsystem version, which says what Windows a program was made for."""
        return "%d.%02d" % (self.u16(self.opt + 48), self.u16(self.opt + 50))

    @property
    def subsystem(self):
        return self.u16(self.opt + 68)

    def section_offset(self, index):
        return self.sections_at + (index * SECTION_HEADER_SIZE)

    def sections(self):
        for i in range(self.section_count):
            at = self.section_offset(i)
            yield {
                "index": i,
                "at": at,
                "name": self.data[at:at + 8].rstrip(b"\0").decode("ascii", "replace"),
                "virtual_size": self.u32(at + 8),
                "virtual_address": self.u32(at + 12),
                "raw_size": self.u32(at + 16),
                "raw_pointer": self.u32(at + 20),
                "characteristics": self.u32(at + 36),
            }

    def section(self, name):
        for entry in self.sections():
            if entry["name"] == name:
                return entry
        raise ValueError("no section named %s" % name)

    def data_directory_offset(self, index):
        return self.opt + 96 + (index * 8)

    def put_data_directory(self, index, rva, size):
        at = self.data_directory_offset(index)
        self.put_u32(at, rva)
        self.put_u32(at + 4, size)

    def rva_to_offset(self, rva):
        """Where an RVA's bytes live in the file, through the section table."""
        for entry in self.sections():
            span = max(entry["virtual_size"], entry["raw_size"])

            if entry["virtual_address"] <= rva < entry["virtual_address"] + span:
                return entry["raw_pointer"] + (rva - entry["virtual_address"])

        raise ValueError("rva 0x%08X is not inside any section" % rva)

    def relocation_directory(self):
        at = self.data_directory_offset(BASERELOC_DIRECTORY)

        return self.u32(at), self.u32(at + 4)

    def relocation_blocks(self):
        """(file offset, page rva, [(type, offset)]) for each relocation block."""
        rva, size = self.relocation_directory()
        blocks = []
        done = 0

        while done < size:
            at = self.rva_to_offset(rva + done)
            page = self.u32(at)
            block_size = self.u32(at + 4)

            if block_size < BASE_RELOCATION_SIZE:
                raise ValueError("relocation block of %d bytes" % block_size)

            entries = []
            for entry_at in range(at + BASE_RELOCATION_SIZE, at + block_size, 2):
                value = self.u16(entry_at)
                entries.append((value >> 12, value & 0x0FFF))

            blocks.append((at, page, entries))
            done += block_size

        return blocks

    def import_descriptor_offset(self, index=0):
        directory = self.u32(self.data_directory_offset(IMPORT_DIRECTORY))

        return self.rva_to_offset(directory) + (index * IMPORT_DESCRIPTOR_SIZE)

    def import_dll_name_offset(self, index=0):
        at = self.import_descriptor_offset(index)

        return self.rva_to_offset(self.u32(at + IMPORT_NAME_FIELD))

    def import_lookup_offset(self, index=0, thunk=0):
        at = self.import_descriptor_offset(index)
        lookup = self.u32(at) or self.u32(at + IMPORT_FIRST_THUNK_FIELD)

        return self.rva_to_offset(lookup) + (thunk * 4)

    def import_symbol_name_offset(self, index=0, thunk=0):
        entry = self.u32(self.import_lookup_offset(index, thunk))

        return self.rva_to_offset(entry) + IMPORT_HINT_SIZE

    def c_string(self, offset):
        end = self.data.index(b"\0", offset)

        return self.data[offset:end].decode("ascii", "replace")

    def export_directory_offset(self):
        return self.rva_to_offset(self.u32(self.data_directory_offset(EXPORT_DIRECTORY)))

    def first_export_name_offset(self):
        """Where the first name in the sorted name table is, in the file."""
        names = self.u32(self.export_directory_offset() + 32)
        return self.rva_to_offset(self.u32(self.rva_to_offset(names)))

    def first_export_function_offset(self):
        """Where the address of the function the first name names is, in the file."""
        at = self.export_directory_offset()
        functions = self.rva_to_offset(self.u32(at + 28))
        index = self.u16(self.rva_to_offset(self.u32(at + 36)))
        return functions + 4 * index

    def exports(self):
        """The export table as (ordinal base, function RVAs, {name: ordinal})."""
        rva = self.u32(self.data_directory_offset(EXPORT_DIRECTORY))
        if rva == 0:
            return 0, [], {}

        at = self.rva_to_offset(rva)
        base, functions_len, names_len, functions, names, ordinals = \
            struct.unpack_from("<IIIIII", self.data, at + 16)

        rvas = [self.u32(self.rva_to_offset(functions) + 4 * i) for i in range(functions_len)]
        named = {}

        for i in range(names_len):
            name = self.c_string(self.rva_to_offset(self.u32(self.rva_to_offset(names) + 4 * i)))
            named[name] = base + self.u16(self.rva_to_offset(ordinals) + 2 * i)

        return base, rvas, named

    def imports(self):
        """Every (dll, symbol) the import table names, in table order.

        Walked out of the linked image rather than taken from the .def file it
        was linked against, because the two can disagree and only the image is
        what the loader will see.
        """
        if self.u32(self.data_directory_offset(IMPORT_DIRECTORY)) == 0:
            return []

        found = []
        index = 0

        while self.u32(self.import_descriptor_offset(index) + IMPORT_NAME_FIELD) != 0:
            dll = self.c_string(self.import_dll_name_offset(index))
            thunk = 0

            while True:
                entry = self.u32(self.import_lookup_offset(index, thunk))
                if entry == 0:
                    break

                if entry & ORDINAL_FLAG:
                    found.append((dll, "#%d" % (entry & 0xFFFF)))
                else:
                    found.append((dll, self.c_string(self.import_symbol_name_offset(index, thunk))))

                thunk += 1

            index += 1

        return found


def verify(path, options):
    data = open(path, "rb").read()
    image = Pe(data)
    problems = []

    def require(condition, message):
        if not condition:
            problems.append(message)

    require(image.machine == MACHINE_I386, "machine is 0x%04X, expected i386" % image.machine)
    require(image.magic == PE32_MAGIC, "magic is 0x%04X, expected PE32" % image.magic)
    require(image.image_base == options.image_base,
            "image base is 0x%08X, expected 0x%08X" % (image.image_base, options.image_base))
    require(image.section_count <= 32, "%d sections, the loader accepts 32" % image.section_count)
    require(image.time_stamp == 0, "a time stamp is set, so two links of the same objects differ")

    # A library is held to what Visual C++ 2.0 links: /DLL with
    # /SUBSYSTEM:WINDOWS, as every preserved DLL is. It may have no entry
    # point at all, which is how a DLL without DllMain is built.
    if options.library:
        require(image.characteristics & FILE_DLL != 0, "the DLL flag is clear")
        require(image.subsystem == SUBSYSTEM_GUI, "subsystem is %d, expected GUI" % image.subsystem)
    else:
        require(image.characteristics & FILE_DLL == 0, "the DLL flag is set on a program")
        wanted = SUBSYSTEM_GUI if options.gui else SUBSYSTEM_CUI
        require(image.subsystem == wanted, "subsystem is %d, expected %s" %
                (image.subsystem, "GUI" if options.gui else "CUI"))
        major, minor = (int(part) for part in options.made_for.split("."))
        require(image.made_for == "%d.%02d" % (major, minor), "made for Windows %s, expected %s" %
                (image.made_for, options.made_for))
        require(image.entry_point != 0, "entry point is zero")

    if image.entry_point != 0 or not options.library:
        executable = [entry for entry in image.sections()
                      if entry["characteristics"] & 0x20000000 != 0
                      and entry["virtual_address"] <= image.entry_point <
                      entry["virtual_address"] + entry["virtual_size"]]
        require(executable, "entry point is not inside an executable section")

    names = [entry["name"] for entry in image.sections()]

    # The mapping suites read specific sections out of the image; without them
    # every check they make would pass against anything.
    if options.profile == "mapping":
        for required in (".text", ".data", ".bss"):
            require(required in names, "no %s section; the mapping tests need one" % required)

        if ".bss" in names:
            bss = image.section(".bss")
            # Without this the virtual tail zeroing test asserts nothing.
            require(bss["raw_size"] == 0, ".bss has raw data, so it is not really .bss")
            require(bss["virtual_size"] >= 4096,
                    ".bss is %d bytes, too small to prove zeroing" % bss["virtual_size"])

        if ".data" in names:
            data_section = image.section(".data")
            # ADR-009 only bites when the raw size overruns the virtual size.
            require(0 < data_section["virtual_size"] < data_section["raw_size"],
                    ".data has virtual size %d and raw size %d, so nothing tests ADR-009" %
                    (data_section["virtual_size"], data_section["raw_size"]))

        if ".text" in names:
            text = image.section(".text")
            require(text["characteristics"] & 0x20000000 != 0, ".text is not executable")
            require(text["virtual_address"] <= image.entry_point <
                    text["virtual_address"] + text["virtual_size"],
                    "entry point is not inside .text")

    # A stripped fixture is what the preferred-base tests rely on being unable
    # to move, and a relocatable one is only worth running if its table has the
    # entries the loader has to get right: HIGHLOW sites and an ABSOLUTE pad.
    relocation_rva, relocation_size = image.relocation_directory()
    if options.relocatable or options.library:
        require(image.characteristics & RELOCS_STRIPPED == 0,
                "relocations are marked stripped")
        require(relocation_size != 0, "no base relocation table")
        require(image.dll_characteristics & DYNAMIC_BASE == 0,
                "the image asks to be moved, which no Windows 95 era binary does")

        # A library only has to be movable; how many sites it has is up to its
        # code, as with D01LIB, whose table has none at all. So does a program
        # with an export table, which ld relocates whatever it is told.
        if relocation_size != 0 and not options.library and not options.exports_path:
            types = [kind for _, _, entries in image.relocation_blocks() for kind, _ in entries]
            unexpected = sorted(set(types) - {REL_BASED_ABSOLUTE, REL_BASED_HIGHLOW})
            require(not unexpected, "relocation types %s beyond ABSOLUTE and HIGHLOW" % unexpected)
            require(types.count(REL_BASED_HIGHLOW) >= 4,
                    "%d HIGHLOW entries, too few to show relocation working" %
                    types.count(REL_BASED_HIGHLOW))
            require(REL_BASED_ABSOLUTE in types,
                    "no ABSOLUTE entry, so nothing shows padding is skipped")
    else:
        require(image.characteristics & RELOCS_STRIPPED != 0,
                "relocations are not marked stripped")
        require(relocation_size == 0 and relocation_rva == 0, "a base relocation table is present")

    # A name the .def publishes but the program never calls is dropped by the
    # linker, so the .def alone overstates what the image imports.
    # Pairs, because a program linked against several import libraries has to
    # take each name from the DLL that publishes it.
    if options.def_path:
        imported = sorted((dll.upper(), symbol) for dll, symbol in image.imports())
        published = sorted(pair for path in options.def_path for pair in def_file_imports(path))
        require(imported == published,
                "the image imports %s but the .def files publish %s" %
                (" ".join("%s!%s" % pair for pair in imported) or "nothing",
                 " ".join("%s!%s" % pair for pair in published) or "nothing"))

    # The linker writes the export table from the .def, but an entry can still
    # go missing or come out decorated, and the loader only sees the image.
    if options.exports_path:
        base, functions, named = image.exports()
        _, entries = parse_def(options.exports_path)
        expected = sorted(name for name, _, noname in entries if not noname)
        require(sorted(named) == expected,
                "the image exports %s but %s publishes %s" %
                (" ".join(sorted(named)) or "nothing", options.exports_path,
                 " ".join(expected) or "nothing"))

        for name, ordinal, noname in entries:
            if ordinal is None:
                continue
            present = base <= ordinal < base + len(functions) and functions[ordinal - base] != 0
            require(present, "ordinal %d (%s) is not exported" % (ordinal, name))
            if not noname and name in named:
                require(named[name] == ordinal,
                        "%s is ordinal %d, the .def says %d" % (name, named[name], ordinal))

    if problems:
        for problem in problems:
            sys.stderr.write("fixture check failed: %s\n" % problem)
        return 1

    if options.report:
        write_report(options.report, path, data, image, options)
    if options.place:
        place(path, data, options.place)

    return 0


def place(path, data, target):
    """Move a checked image to where the build looks for it.

    With the same bytes there already, that file stays, its date with it, and
    ninja makes none of the disks and CDs that hold it again.
    """
    try:
        with open(target, "rb") as there:
            same = there.read() == data
    except FileNotFoundError:
        same = False

    if same:
        os.unlink(path)
    else:
        os.replace(path, target)


def parse_def(path):
    """A .def file as (library, [(name, ordinal or None, noname)]).

    An entry is "Name@N [@ordinal] [NONAME] [DATA]": the @N byte count is
    decoration the import library keeps and the export drops.
    """
    library = ""
    entries = []
    exporting = False

    for line in open(path):
        words = line.split(";")[0].split()

        if not words:
            continue

        if words[0].upper() == "LIBRARY":
            library = words[1] if len(words) > 1 else ""
            continue

        if words[0].upper() == "EXPORTS":
            exporting = True
            continue

        if not exporting:
            continue

        name = words[0].split("@")[0]
        ordinal = None
        noname = False

        for word in words[1:]:
            if word.startswith("@"):
                ordinal = int(word[1:])
            elif word.upper() == "NONAME":
                noname = True

        entries.append((name, ordinal, noname))

    return library, entries


def def_file_imports(path):
    """What an image linked against the .def's import library would name.

    (DLL, symbol) pairs, with a NONAME entry spelled as the "#ordinal" the
    import walk reports for it.
    """
    library, entries = parse_def(path)

    return [(library.upper(), "#%d" % ordinal if noname else name)
            for name, ordinal, noname in entries]


def write_report(report_path, path, data, image, options):
    sources = options.source or ["?"]
    definitions = options.definition or []
    libraries = "".join(" lib%s.a" % name.rsplit(".", 1)[0] for name in definitions)

    lines = [
        "file: %s" % path.rsplit("/", 1)[-1],
        "sha256: %s" % hashlib.sha256(data).hexdigest(),
        "size: %d" % len(data),
        "",
        "built with:",
    ]

    for name in definitions:
        lines.append("  llvm-dlltool -m i386 -k -d %s -l lib%s.a" % (name, name.rsplit(".", 1)[0]))

    if options.relocatable or options.library:
        relocation_options = "--enable-reloc-section --disable-dynamicbase"
    else:
        relocation_options = "--disable-reloc-section"

    subsystem = "%s:%s" % ("windows" if options.gui else "console", options.made_for)
    entry = options.entry or "mainCRTStartup"

    if options.library:
        link = "--dll --kill-at --subsystem windows:4.0 -e %s" % (options.entry or "0")
        exports = " " + options.exports_path.rsplit("/", 1)[-1]
    elif options.exports_path:
        link = "--kill-at --subsystem %s -e %s" % (subsystem, entry)
        exports = " " + options.exports_path.rsplit("/", 1)[-1]
    else:
        link = "--subsystem %s -e %s" % (subsystem, entry)
        exports = ""

    objects = "".join(" %s.o" % source.rsplit(".", 1)[0] for source in sources)

    for source in sources:
        lines.append("  clang --target=i386-pc-windows-gnu -ffreestanding -march=i386"
                     " -fno-stack-protector -O1 -c %s -o %s.o"
                     % (source, source.rsplit(".", 1)[0]))

    lines += [
        "  ld -m i386pe --no-insert-timestamp %s --image-base 0x%X %s%s%s%s -o %s"
        % (link, options.image_base, relocation_options, objects, exports, libraries,
           path.rsplit("/", 1)[-1]),
        "",
        "machine: 0x%04X (i386)" % image.machine,
        "magic: 0x%04X (PE32)" % image.magic,
        "subsystem: %d (%s)" % (image.subsystem,
                                "GUI" if image.subsystem == SUBSYSTEM_GUI else "CUI"),
        "image base: 0x%08X" % image.image_base,
        "size of image: 0x%08X" % image.size_of_image,
        "entry point rva: 0x%08X" % image.entry_point,
        "",
        "sections:",
    ]

    for entry in image.sections():
        lines.append("  %-8s va=0x%08X vsize=0x%08X raw=0x%08X rsize=0x%08X flags=0x%08X" %
                     (entry["name"], entry["virtual_address"], entry["virtual_size"],
                      entry["raw_pointer"], entry["raw_size"], entry["characteristics"]))

    if image.relocation_directory()[1] != 0:
        blocks = image.relocation_blocks()
        types = [kind for _, _, entries in blocks for kind, _ in entries]
        lines += ["", "relocations: %d HIGHLOW, %d ABSOLUTE in %d blocks" %
                  (types.count(REL_BASED_HIGHLOW), types.count(REL_BASED_ABSOLUTE), len(blocks))]
    else:
        lines += ["", "relocations: stripped"]

    imports = image.imports()
    lines += ["", "imports:" if imports else "imports: none"]
    lines += ["  %s!%s" % entry for entry in imports]

    if options.library:
        base, functions, named = image.exports()
        by_ordinal = {ordinal: name for name, ordinal in named.items()}
        lines += ["", "exports (ordinal base %d):" % base]
        lines += ["  @%d %s rva=0x%08X" % (base + i, by_ordinal.get(base + i, "(no name)"), rva)
                  for i, rva in enumerate(functions) if rva != 0]

    if options.exit_code is not None:
        lines.append("expected exit code: %d" % options.exit_code)

    if options.output_text:
        lines.append("expected output: %s" % options.output_text)

    lines.append("")

    open(report_path, "w").write("\n".join(lines))


def write_c_string(data, at, text, room):
    """Overwrite a NUL terminated string in place, padding out the old one."""
    if len(text) >= room + 1:
        raise ValueError("%s does not fit in %d bytes" % (text, room + 1))

    data[at:at + room + 1] = text.encode("ascii") + b"\0" * (room + 1 - len(text))


def extend_last_section(image):
    """Fill the image out to SizeOfImage and return the first filler RVA.

    The mapper zeroes the whole image before copying anything into it, so a
    string in the file is always followed by zeros and is always terminated.
    An unterminated name can only exist where non-zero bytes reach the very
    end of the image, which means the last section has to be grown to cover
    it and backed by raw bytes the whole way.
    """
    last = None
    for entry in image.sections():
        if last is None or entry["virtual_address"] > last["virtual_address"]:
            last = entry

    virtual_size = image.size_of_image - last["virtual_address"]
    alignment = image.u32(image.opt + 36)
    raw_pointer = (len(image.data) + alignment - 1) // alignment * alignment

    original = bytes(image.data[last["raw_pointer"]:last["raw_pointer"] + last["raw_size"]])
    body = original + bytes([FILLER_BYTE]) * (virtual_size - len(original))

    image.data[len(image.data):] = bytes(raw_pointer - len(image.data))
    image.data[raw_pointer:] = body

    image.put_u32(last["at"] + 8, virtual_size)
    image.put_u32(last["at"] + 16, virtual_size)
    image.put_u32(last["at"] + 20, raw_pointer)

    return image.size_of_image - 16


def mutate(input_path, defect, output_path):
    image = Pe(open(input_path, "rb").read())
    data = image.data

    if defect == "bad-mz":
        data[0] = ord("X")
    elif defect == "truncated-lfanew":
        data = data[:LFANEW_OFFSET + 2]
    elif defect == "bad-signature":
        data[image.pe + 1] = ord("X")
    elif defect == "wrong-machine":
        image.put_u16(image.coff, 0x8664)
    elif defect == "pe32plus":
        image.put_u16(image.opt, PE32PLUS_MAGIC)
    elif defect == "truncated-optional":
        data = data[:image.opt + 64]
    elif defect == "many-sections":
        image.put_u16(image.coff + 2, 64)
    elif defect == "base-conflict":
        # Where the kernel itself is loaded, so the range cannot be granted.
        image.put_u32(image.opt + 28, 0x00100000)
    elif defect == "raw-outside-file":
        at = image.section(".data")["at"]
        image.put_u32(at + 20, len(image.data) - 16)
    elif defect == "virtual-outside-image":
        at = image.section(".data")["at"]
        image.put_u32(at + 12, image.size_of_image - 16)
    elif defect == "rva-overflow":
        at = image.section(".data")["at"]
        image.put_u32(at + 12, 0xFFFFFFF0)
    elif defect == "clipped-raw":
        # Still inside the file, but now spanning the next section's raw
        # bytes. A literal SizeOfRawData copy drags them into .data.
        at = image.section(".data")["at"]
        image.put_u32(at + 16, 0x400)
    elif defect == "sized-bss":
        # As Watcom's and older Microsoft linkers write .bss: its size as the
        # raw one, no virtual size and no place in the file. A copy that
        # looks at the size alone takes the headers and the code for it.
        bss = image.section(".bss")
        alignment = image.u32(image.opt + 36)
        blocks = (bss["virtual_size"] + alignment - 1) // alignment
        image.put_u32(bss["at"] + 8, 0)
        image.put_u32(bss["at"] + 16, blocks * alignment)
        image.put_u32(bss["at"] + 20, 0)
    elif defect == "unknown-dll":
        # A name no system DLL has: GDI32, the first choice, became one when
        # the GUI arrived.
        at = image.import_dll_name_offset()
        write_c_string(data, at, "MISSING.dll", len("KERNEL32.dll"))
    elif defect == "unknown-symbol":
        # The same length as the name it replaces, so nothing else in the
        # table has to move. The specification's own example, CreateFileA,
        # became a real export with the file calls; no system DLL will ever
        # export this one.
        at = image.import_symbol_name_offset(thunk=2)
        write_c_string(data, at, "MissingName", len("ExitProcess"))
    elif defect == "ordinal-import":
        # Windows 95's #1, VxDCall0, which KERNEL32 here does not have.
        image.put_u32(image.import_lookup_offset(), ORDINAL_FLAG | 1)
    elif defect == "ordinal-import-advapi32":
        # ADVAPI32's #1, AbortSystemShutdownA, which ADVAPI32 here does not
        # have: the same length as the name it replaces, so nothing else has
        # to move.
        at = image.import_dll_name_offset()
        write_c_string(data, at, "ADVAPI32.dll", len("KERNEL32.dll"))
        image.put_u32(image.import_lookup_offset(), ORDINAL_FLAG | 1)
    elif defect == "bad-import-rva":
        # Inside the image, so the header check passes, but too close to the
        # end for a descriptor to fit: the walk itself has to notice.
        image.put_data_directory(IMPORT_DIRECTORY, image.size_of_image - 16, 16)
    elif defect == "tls-directory":
        image.put_data_directory(TLS_DIRECTORY, image.section(".idata")["virtual_address"], 0x18)
    elif defect == "reloc-stripped":
        # The table is still there; the flag disowns it.
        image.put_u16(image.coff + 18, image.characteristics | RELOCS_STRIPPED)
    elif defect == "reloc-no-directory":
        image.put_data_directory(BASERELOC_DIRECTORY, 0, 0)
    elif defect == "reloc-bad-type":
        at, _, entries = image.relocation_blocks()[0]
        index = [kind for kind, _ in entries].index(REL_BASED_HIGHLOW)
        entry_at = at + BASE_RELOCATION_SIZE + index * 2
        image.put_u16(entry_at, (REL_BASED_HIGH << 12) | (image.u16(entry_at) & 0x0FFF))
    elif defect == "reloc-block-empty":
        # The walk would never advance past this block if it were accepted.
        at, _, _ = image.relocation_blocks()[0]
        image.put_u32(at + 4, 0)
    elif defect == "reloc-block-overrun":
        at, _, _ = image.relocation_blocks()[0]
        image.put_u32(at + 4, image.relocation_directory()[1] + BASE_RELOCATION_SIZE)
    elif defect == "reloc-target-outside":
        # Every entry is now an offset past the end of the image.
        at, _, _ = image.relocation_blocks()[0]
        image.put_u32(at, image.size_of_image)
    elif defect == "export-renamed":
        # The last letter moved on by one, which keeps the table sorted, so the
        # name is simply not there rather than hidden by a broken search.
        at = image.first_export_name_offset()
        end = data.index(b"\0", at) - 1
        data[end] += 1
    elif defect == "export-names-overflow":
        at = image.export_directory_offset()
        image.put_u32(at + 24, image.u32(at + 20) + 1)
    elif defect == "export-forwarded":
        # Into the directory itself, which is what makes an address a forwarder.
        directory = image.u32(image.data_directory_offset(EXPORT_DIRECTORY))
        image.put_u32(image.first_export_function_offset(), directory + 40)
    elif defect == "dll-flag-clear":
        image.put_u16(image.coff + 18, image.characteristics & ~FILE_DLL)
    elif defect == "unterminated-dll-name":
        filler = extend_last_section(image)
        image.put_u32(image.import_descriptor_offset() + IMPORT_NAME_FIELD, filler)
        data = image.data
    elif defect == "unterminated-import-name":
        filler = extend_last_section(image)
        image.put_u32(image.import_lookup_offset(), filler - IMPORT_HINT_SIZE)
        data = image.data
    else:
        sys.stderr.write("unknown defect %s\n" % defect)
        return 1

    open(output_path, "wb").write(bytes(data))

    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)

    check = commands.add_parser("verify", help="fail unless the fixture has the expected shape")
    check.add_argument("file")
    check.add_argument("--profile", choices=("mapping", "minimal"), default="mapping")
    check.add_argument("--report")
    check.add_argument("--source", action="append",
                       help="a source file name, for the record; one for each source")
    check.add_argument("--def", dest="definition", action="append",
                       help="import .def file name, for the record; once per import library")
    check.add_argument("--def-path", action="append",
                       help="path to an import .def file; together they must equal the imports")
    check.add_argument("--library", action="store_true", help="the fixture is a DLL")
    check.add_argument("--gui", action="store_true",
                       help="the program is linked for the Windows subsystem, not the console")
    check.add_argument("--made-for", default="4.0",
                       help="the Windows the program is marked for, as the linker takes it: 3.10")
    check.add_argument("--exports-path", help="the DLL's .def, checked against its export table")
    check.add_argument("--entry", help="the entry symbol, for the record")
    check.add_argument("--exit-code", type=int)
    check.add_argument("--output-text")
    check.add_argument("--image-base", type=lambda text: int(text, 0), default=0x400000)
    check.add_argument("--relocatable", action="store_true",
                       help="require a base relocation table rather than its absence")
    check.add_argument("--place", metavar="FILE",
                       help="move the checked image there, unless the file there has its bytes")

    change = commands.add_parser("mutate", help="write a copy with one defect applied")
    change.add_argument("--input", required=True)
    change.add_argument("--defect", required=True)
    change.add_argument("--output", required=True)

    args = parser.parse_args()

    if args.command == "verify":
        return verify(args.file, args)

    return mutate(args.input, args.defect, args.output)


if __name__ == "__main__":
    sys.exit(main())
