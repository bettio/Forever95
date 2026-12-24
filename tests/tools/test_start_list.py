#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/start_list.py, held on descriptions of my own and the hello component.

A description in the supported subset comes out as the list the kernel
reads, in descending priority with equals in the file's order, its channels
between components named by their place in that order, its regions and
maps, each component patched with its name, the channels it may notify and
call on, its setvars and its configuration sections; everything outside the
subset, and every description the kernel could not start, is refused for its
own reason.

  test_start_list.py TOOLS_DIR HELLO_ELF
"""
import importlib.util
import os
import shutil
import struct
import sys
import tempfile

sys.dont_write_bytecode = True


def load(directory, name):
    sys.path.insert(0, directory)
    spec = importlib.util.spec_from_file_location(name, os.path.join(directory, name + ".py"))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def domain(name, image="hello.elf", **attributes):
    extra = "".join(f' {key}="{value}"' for key, value in attributes.items())
    return (f'<protection_domain name="{name}"{extra}>'
            f'<program_image path="{image}" /></protection_domain>')


def system(*parts):
    return "<system>" + "".join(parts) + "</system>"


def channel(*ends):
    return "<channel>" + "".join(f"<end {end} />" for end in ends) + "</channel>"


HEADER = struct.Struct("<4sIIIIIIIIIIII")
ENTRY = struct.Struct("<64s64sIIIII")


def read_list(data, with_maps=False, with_ioports=False, with_irqs=False, with_paddrs=False,
              with_pci=False, with_pci_irqs=False):
    """The list's parts: header fields, components, channels, patches with their bytes."""
    (magic, version, count, channels, regions, maps, ioports, irqs, paddrs, pci_ioports, pci_irqs,
     patches, data_size) = HEADER.unpack_from(data)
    components = []
    for index in range(count):
        name, image, priority, stack, first, many, _ = ENTRY.unpack_from(
            data, HEADER.size + index * ENTRY.size)
        components.append((name.rstrip(b"\0").decode(), image.rstrip(b"\0").decode(), priority,
                           stack, first, many))
    channels_at = HEADER.size + count * ENTRY.size
    links = [struct.unpack_from("<BBBBB", data, channels_at + index * 8)
             for index in range(channels)]
    regions_at = channels_at + channels * 8
    areas = [struct.unpack_from("<I", data, regions_at + index * 4)[0] for index in range(regions)]
    maps_at = regions_at + regions * 4
    placed = [struct.unpack_from("<BBHI", data, maps_at + index * 8) for index in range(maps)]
    ioports_at = maps_at + maps * 8
    given = [struct.unpack_from("<BBHH", data, ioports_at + index * 8) for index in range(ioports)]
    irqs_at = ioports_at + ioports * 8
    lines = [struct.unpack_from("<BBBB", data, irqs_at + index * 4) for index in range(irqs)]
    paddrs_at = irqs_at + irqs * 4
    told = [struct.unpack_from("<BBHI", data, paddrs_at + index * 8) for index in range(paddrs)]
    pci_at = paddrs_at + paddrs * 8
    found = [struct.unpack_from("<BBBBBBBBHHHHI", data, pci_at + index * 20)
             for index in range(pci_ioports)]
    pci_irqs_at = pci_at + pci_ioports * 20
    raised = [struct.unpack_from("<BBBBI", data, pci_irqs_at + index * 8)
              for index in range(pci_irqs)]
    patches_at = pci_irqs_at + pci_irqs * 8
    data_at = patches_at + patches * 12
    written = []
    for index in range(patches):
        address, offset, length = struct.unpack_from("<III", data, patches_at + index * 12)
        written.append((address, data[data_at + offset:data_at + offset + length]))
    if with_ioports:
        return given, written
    if with_irqs:
        return lines, written
    if with_paddrs:
        return told, written
    if with_pci:
        return found, written
    if with_pci_irqs:
        return raised, written
    if with_maps:
        return areas, placed, written
    return (magic, version, data_size == len(data) - data_at), components, links, written


def main():
    tools, hello = sys.argv[1], sys.argv[2]
    start_list = load(tools, "start_list")
    elf32 = load(tools, "elf32")
    failures = []

    def refused(what, text, words, images=(hello,)):
        try:
            start_list.make(text, list(images))
        except start_list.DescriptionError as error:
            if words not in str(error):
                failures.append(f"{what}: refused as {error}")
            return
        failures.append(f"{what}: accepted")

    image = elf32.read_file(hello)
    name_at = image.symbol("microkit_name").value
    notifications_at = image.symbol("microkit_notifications").value
    pps_at = image.symbol("microkit_pps").value

    data, report = start_list.make(system(
        domain("alpha", priority="10"),
        domain("beta", priority="50", stack_size="0x4000"),
        domain("gamma", priority="10"),
        channel('pd="alpha" id="3"', 'pd="beta" id="61" notify="false"'),
        channel('pd="gamma" id="0" setvar_id="microkit_pps"', 'pd="alpha" id="4"'),
    ), [hello])
    header, components, links, written = read_list(data)
    if header != (b"F95S", 7, True):
        failures.append(f"the header reads {header}")
    expected = [("beta", "hello.elf", 50, 0x4000, 0, 3), ("alpha", "hello.elf", 10, 0x2000, 3, 3),
                ("gamma", "hello.elf", 10, 0x2000, 6, 4)]
    if components != expected:
        failures.append(f"the components read {components}")
    if links != [(1, 3, 0, 61, 1), (2, 0, 1, 4, 3)]:
        failures.append(f"the channels read {links}")
    nothing = (0).to_bytes(8, "little")
    expected_patches = [
        (name_at, b"beta".ljust(64, b"\0")), (notifications_at, nothing), (pps_at, nothing),
        (name_at, b"alpha".ljust(64, b"\0")),
        (notifications_at, ((1 << 3) | (1 << 4)).to_bytes(8, "little")), (pps_at, nothing),
        (name_at, b"gamma".ljust(64, b"\0")), (notifications_at, (1).to_bytes(8, "little")),
        (pps_at, nothing), (pps_at, nothing)]
    if written != expected_patches:
        failures.append(f"the patches read {written}")
    if "0: beta hello.elf priority 50" not in report or "channel alpha:3 notifies" not in report:
        failures.append(f"the report reads {report!r}")

    refused("not XML", "<system>", "not XML")
    refused("another root", "<systems></systems>", "root element")
    refused("nothing in it", system(), "no protection domains")
    shared_at = image.symbol("microkit_pps").value
    mapped = ('<memory_region name="m" size="0x3000" /><memory_region name="n" size="0x1000" />'
              '<protection_domain name="a" priority="5"><program_image path="hello.elf" />'
              '<map mr="m" vaddr="0x10000000" perms="r" setvar_vaddr="microkit_pps" />'
              '<map mr="n" vaddr="0x10010000" setvar_size="microkit_notifications" />'
              '</protection_domain>')
    data, report = start_list.make(system(mapped), [hello])
    areas, placed, written = read_list(data, with_maps=True)
    if areas != [3, 1] or placed != [(0, 0, 0, 0x10000000), (0, 1, 1, 0x10010000)]:
        failures.append(f"the regions and maps read {areas} {placed}")
    if (shared_at, (0x10000000).to_bytes(8, "little")) not in written or (
            notifications_at, (0x1000).to_bytes(8, "little")) not in written:
        failures.append(f"the maps' setvars read {written}")
    if "map m at 0x10000000 r" not in report or "region n 0x1000 bytes" not in report:
        failures.append(f"the report reads {report!r}")

    # A section of the image's own, filled from outside as sDDF's are.
    rodata = image.section(".rodata")
    blob = bytes(index % 251 for index in range(rodata.size))
    data, _ = start_list.make(system(domain("a")), [hello], [("a", ".rodata", blob)])
    if (rodata.addr, blob) not in read_list(data, with_maps=True)[2]:
        failures.append("a section's bytes are not patched in")
    for what, sections, words in (
            ("data for nobody", [("b", ".rodata", b"x")], "section data for b"),
            ("a section it has not", [("a", ".nowhere", b"x")], "no section .nowhere"),
            ("bytes of another size", [("a", ".rodata", b"x")], "its data 1"),
            ("a section not loaded", [("a", ".symtab", b"x")], "is not loaded")):
        try:
            start_list.make(system(domain("a")), [hello], sections)
        except start_list.DescriptionError as error:
            if words not in str(error):
                failures.append(f"{what}: refused as {error}")
            continue
        failures.append(f"{what}: accepted")

    def region(name="m", size="0x2000", extra=""):
        return f'<memory_region name="{name}" size="{size}"{extra} />'

    def mapping(vaddr="0x10000000", mr="m", extra=""):
        return (f'<protection_domain name="a"><program_image path="hello.elf" />'
                f'<map mr="{mr}" vaddr="{vaddr}"{extra} /></protection_domain>')

    refused("a region with no name", system('<memory_region size="0x1000" />', domain("a")),
            "has no name")
    refused("two regions of one name", system(region(), region(), domain("a")),
            "two memory regions")
    refused("a region off pages", system(region(size="0x1800"), domain("a")), "page multiple")
    refused("a region too large", system(region(size="0x2000000"), domain("a")), "page multiple")
    refused("large pages", system(region(extra=' page_size="0x200000"'), domain("a")),
            "only 0x1000")
    refused("a region at a physical address", system(region(extra=' phys_addr="0x1000"'),
                                                     domain("a")), "attribute phys_addr")
    refused("a map of no region", system(region(), mapping(mr="z")), "not a memory_region")
    refused("a map off a boundary", system(region(), mapping(vaddr="0x10001000")),
            "not on a 0x10000 boundary")
    refused("a map over the image", system(region(), mapping(vaddr="0x00400000")),
            "overlaps its image")
    refused("a map past the arena", system(region(size="0x20000"), mapping(vaddr="0x7FFC0000")),
            "outside the arena")
    refused("an executable map", system(region(), mapping(extra=' perms="rx"')),
            "only r and rw")
    refused("a write-only map", system(region(), mapping(extra=' perms="w"')), "only r and rw")
    refused("an uncached map", system(region(), mapping(extra=' cached="false"')),
            "uncached maps are not supported")
    refused("two maps overlapping", system(
        region(), region(name="n"),
        '<protection_domain name="a"><program_image path="hello.elf" />'
        '<map mr="m" vaddr="0x10000000" /><map mr="n" vaddr="0x10000000" />'
        '</protection_domain>'), "overlap")

    refused("an unknown element", system(domain("a"), "<irq />"), "element irq")
    refused("a channel of one end", system(domain("a"), domain("b"), channel('pd="a" id="0"')),
            "has 1 ends")
    refused("a channel of three ends", system(domain("a"), domain("b"), channel(
        'pd="a" id="0"', 'pd="b" id="0"', 'pd="b" id="1"')), "has 3 ends")
    refused("something else in a channel", system(domain("a"), domain("b"),
                                                  '<channel><map /></channel>'), "element map")
    refused("an end with no domain", system(domain("a"), domain("b"),
                                            channel('id="0"', 'pd="b" id="0"')), "names no")
    refused("an end naming nobody", system(domain("a"), domain("b"),
                                           channel('pd="c" id="0"', 'pd="b" id="0"')),
            "names c, which is not")
    refused("an id too high", system(domain("a"), domain("b"),
                                     channel('pd="a" id="62"', 'pd="b" id="0"')),
            "not between 0 and 61")
    refused("an id in words", system(domain("a"), domain("b"),
                                     channel('pd="a" id="one"', 'pd="b" id="0"')), "not a number")
    refused("an id used twice", system(domain("a"), domain("b"), domain("c"),
                                       channel('pd="a" id="0"', 'pd="b" id="0"'),
                                       channel('pd="a" id="0"', 'pd="c" id="0"')),
            "two channels with id 0")
    refused("a channel to itself", system(domain("a"),
                                          channel('pd="a" id="0"', 'pd="a" id="1"')),
            "joins a to itself")
    data, _ = start_list.make(system(
        domain("caller", priority="5"), domain("callee", priority="6"),
        channel('pd="caller" id="2" pp="true"', 'pd="callee" id="9"')), [hello])
    _, components, links, written = read_list(data)
    if links != [(1, 2, 0, 9, 1 | 2 | 4)]:
        failures.append(f"a protected call's channel reads {links}")
    caller_pps = [data for address, data in written if address == pps_at][1]
    if caller_pps != (1 << 2).to_bytes(8, "little"):
        failures.append(f"the caller's channels to call on read {caller_pps!r}")
    refused("both ends calling", system(
        domain("a", priority="5"), domain("b", priority="6"),
        channel('pd="a" id="0" pp="true"', 'pd="b" id="0" pp="true"')), "both ends")
    refused("a call to a lower priority", system(
        domain("a", priority="7"), domain("b", priority="6"),
        channel('pd="a" id="0" pp="true"', 'pd="b" id="0"')), "a calls b, whose priority")
    refused("a call to an equal priority", system(
        domain("a", priority="6"), domain("b", priority="6"),
        channel('pd="a" id="0"', 'pd="b" id="0" pp="true"')), "b calls a, whose priority")
    refused("pp in other words", system(domain("a"), domain("b"), channel(
        'pd="a" id="0" pp="yes"', 'pd="b" id="0"')), "not true or false")
    refused("notify in other words", system(domain("a"), domain("b"),
                                            channel('pd="a" id="0" notify="no"', 'pd="b" id="0"')),
            "not true or false")
    refused("an attribute of an end's", system(domain("a"), domain("b"), channel(
        'pd="a" id="0" setvar_size="4"', 'pd="b" id="0"')), "attribute setvar_size of end")
    refused("a setvar_id with no symbol", system(domain("a"), domain("b"), channel(
        'pd="a" id="0" setvar_id="nowhere"', 'pd="b" id="0"')), "no symbol nowhere")
    refused("a setvar_id on more than a word", system(domain("a"), domain("b"), channel(
        'pd="a" id="0" setvar_id="microkit_name"', 'pd="b" id="0"')), "not a word")
    refused("an attribute of seL4's", system(domain("a", budget="100")),
            "attribute budget of protection_domain")
    refused("a passive server", system(domain("a", passive="true")), "attribute passive")
    refused("a nameless domain",
            system('<protection_domain><program_image path="hello.elf" /></protection_domain>'),
            "has no name")
    refused("a name used twice", system(domain("a"), domain("a")), "two protection domains")
    refused("a name with a blank", system(domain("a b")), "a character")
    refused("a name with a comma", system(domain("a,b")), "a character")
    refused("a name too long", system(domain("n" * 64)), "longer than 63")
    refused("a priority too high", system(domain("a", priority="255")), "not between 0 and 254")
    refused("a priority below nothing", system(domain("a", priority="-1")), "not between")
    refused("a priority in words", system(domain("a", priority="high")), "not a number")
    refused("a stack too small", system(domain("a", stack_size="0x800")), "stack_size")
    refused("a stack off a page", system(domain("a", stack_size="0x2001")), "stack_size")
    refused("a stack too large", system(domain("a", stack_size="0x2000000")), "stack_size")
    refused("no image", system('<protection_domain name="a"></protection_domain>'),
            "0 program images")
    refused("two images",
            system('<protection_domain name="a"><program_image path="hello.elf" />'
                   '<program_image path="hello.elf" /></protection_domain>'), "2 program images")
    refused("an image without a path",
            system('<protection_domain name="a"><program_image /></protection_domain>'),
            "has no path")
    refused("an image not given", system(domain("a", image="other.elf")),
            "other.elf was not given")
    with tempfile.TemporaryDirectory() as directory:
        other = os.path.join(directory, "other.elf")
        shutil.copyfile(hello, other)
        refused("an image given and not named", system(domain("a", image="hello.elf")),
                "the image other.elf is not in the description", images=(hello, other))
        with open(other, "r+b") as stream:
            stream.seek(18)
            stream.write(b"\x3e\x00")
        refused("an image the kernel would refuse", system(domain("a", image="other.elf")),
                "not for the 80386", images=(other,))
    # Ports (ADR-193): Microkit's ioport element, its setvars, the ids written, the allowlist.
    def ported(name, priority, *ports):
        return (f'<protection_domain name="{name}" priority="{priority}">'
                '<program_image path="hello.elf" />' + "".join(ports) + "</protection_domain>")

    irqs_at = image.symbol("microkit_irqs").value
    ioports_at = image.symbol("microkit_ioports").value
    data, report = start_list.make(system(
        ported("disk", 20, '<ioport id="3" addr="0x1F0" size="8" setvar_id="microkit_irqs" />',
               '<ioport id="1" addr="0x3F6" size="1" />'),
        domain("other", priority="10"),
    ), [hello])
    given, written = read_list(data, with_ioports=True)
    if given != [(0, 3, 0x1F0, 8), (0, 1, 0x3F6, 1)]:
        failures.append(f"the ioports read {given}")
    if (irqs_at, (3).to_bytes(8, "little")) not in written:
        failures.append("an ioport's setvar_id was not written")
    if written.count((ioports_at, ((1 << 3) | (1 << 1)).to_bytes(8, "little"))) != 1:
        failures.append("the ids given were not written once")
    if sum(1 for address, _ in written if address == ioports_at) != 1:
        failures.append("a component given no ports had its ids written")
    if "ioport 3 0x1F0 8 ports" not in report:
        failures.append("the report does not say the ports")
    refused("COM1's ports", system(ported("a", 1, '<ioport id="0" addr="0x3F8" size="8" />')),
            "which no component may be given")
    refused("no ports", system(ported("a", 1, '<ioport id="0" addr="0x1F0" size="0" />')),
            "which no component may be given")
    refused("past the channel", system(ported("a", 1, '<ioport id="0" addr="0x1F0" size="9" />')),
            "which no component may be given")
    refused("an id twice", system(ported("a", 1, '<ioport id="0" addr="0x1F0" size="1" />',
                                         '<ioport id="0" addr="0x1F1" size="1" />')),
            "two ioports with id 0")
    refused("an id past 61", system(ported("a", 1, '<ioport id="62" addr="0x1F0" size="1" />')),
            "is not between 0 and 61")
    refused("a port given twice", system(
        ported("a", 2, '<ioport id="0" addr="0x1F0" size="8" />'),
        ported("b", 1, '<ioport id="0" addr="0x1F7" size="1" />')),
            "are both given port 0x1F7")
    refused("an ioport's unknown attribute",
            system(ported("a", 1, '<ioport id="0" addr="0x1F0" size="1" cached="true" />')),
            "attribute cached of ioport is not supported")
    sound = '<ioport id="0" addr="0x220" size="16" />'
    data, report = start_list.make(system(ported("card", 1, sound)), [hello])
    given, _ = read_list(data, with_ioports=True)
    if given != [(0, 0, 0x220, 16)]:
        failures.append(f"the Sound Blaster's ports read {given}")
    data, report = start_list.make(
        system(ported("chip", 1, '<ioport id="0" addr="0x388" size="4" />')), [hello])
    given, _ = read_list(data, with_ioports=True)
    if given != [(0, 0, 0x388, 4)]:
        failures.append(f"an FM chip's ports read {given}")
    data, report = start_list.make(system(ported(
        "card", 1, '<ioport id="1" addr="0xC4" size="3" />',
        '<ioport id="2" addr="0xD4" size="5" />', '<ioport id="3" addr="0x8B" size="1" />')),
        [hello])
    given, _ = read_list(data, with_ioports=True)
    if given != [(0, 1, 0xC4, 3), (0, 2, 0xD4, 5), (0, 3, 0x8B, 1)]:
        failures.append(f"the DMA controller's channel 5 reads {given}")
    refused("the DMA controller's channel 4", system(
        ported("a", 1, '<ioport id="0" addr="0xC0" size="4" />')),
            "which no component may be given")

    # Interrupts (ADR-380): Microkit's x86 irq element, its pin the 8259's line.
    data, report = start_list.make(system(
        ported("card", 20, '<irq id="10" pin="5" vector="37" trigger="edge" '
                           'setvar_id="microkit_ioports" />'),
        domain("other", priority="10"),
    ), [hello])
    lines, written = read_list(data, with_irqs=True)
    if lines != [(0, 10, 5, 1)]:
        failures.append(f"the irqs read {lines}")
    if written.count((irqs_at, (1 << 10).to_bytes(8, "little"))) != 1:
        failures.append("the interrupt's channel was not written once into microkit_irqs")
    if sum(1 for address, _ in written if address == irqs_at) != 1:
        failures.append("a component given no interrupt had microkit_irqs written")
    if (ioports_at, (10).to_bytes(8, "little")) not in written:
        failures.append("an irq's setvar_id was not written")
    if "irq 10 line 5 edge" not in report:
        failures.append("the report does not say the interrupt")

    def irq(**attributes):
        attributes = {"id": "10", "pin": "5", "trigger": "edge", **attributes}
        return ("<irq" + "".join(f' {key}="{value}"' for key, value in attributes.items()
                                if value is not None) + " />")

    refused("the keyboard's interrupt", system(ported("a", 1, irq(pin="1"))),
            "asks for interrupt 1, which no component may be given")
    refused("no pin", system(ported("a", 1, irq(pin=None))), "irq pin is not a number")
    refused("a level-triggered line, Microkit's default", system(ported("a", 1, irq(trigger=None))),
            "is not edge triggered")
    refused("a level-triggered line", system(ported("a", 1, irq(trigger="level"))),
            "is not edge triggered")
    refused("another IOAPIC", system(ported("a", 1, irq(ioapic="1"))),
            "names an IOAPIC other than 0")
    refused("an active-low line", system(ported("a", 1, irq(polarity="low"))),
            "is active low")
    refused("a vector past 107", system(ported("a", 1, irq(vector="108"))),
            "is not between 0 and 107")
    refused("an irq id twice", system(ported("a", 1, irq(), irq())), "two irqs with id 10")
    refused("an irq id past 61", system(ported("a", 1, irq(id="62"))), "is not between 0 and 61")
    refused("an irq id a channel uses", system(
        ported("a", 2, irq(id="0")), domain("b", priority="1"),
        channel('pd="a" id="0"', 'pd="b" id="0"')),
            "channel id 0 is its irq's")
    refused("a line given twice", system(ported("a", 2, irq()), ported("b", 1, irq(id="3"))),
            "are both given interrupt 5")
    refused("the ARM form", system(ported("a", 1, '<irq id="10" irq="5" trigger="edge" />')),
            "attribute irq of irq is not supported")
    # The IDE channels' lines (ADR-571), edge-triggered as a compatibility-mode controller's.
    data, report = start_list.make(system(ported("disk", 2, irq(id="2", pin="14")),
                                          ported("cd", 1, irq(id="2", pin="15"))), [hello])
    lines, _ = read_list(data, with_irqs=True)
    if lines != [(0, 2, 14, 1), (1, 2, 15, 1)]:
        failures.append(f"the IDE channels' irqs read {lines}")

    # PCI port grants (ADR-571): a slice of a matched function's I/O register, found by the
    # kernel, its id one of the component's ioport ids, its setvar_addr written by the kernel.
    def pci(**attributes):
        attributes = {"id": "2", "class": "0x01", "subclass": "0x01", "prog_if": "0x80",
                      "prog_if_mask": "0x81", "bar": "4", "offset": "0", "size": "8",
                      **attributes}
        return ("<pci_ioport" + "".join(f' {key}="{value}"' for key, value in attributes.items()
                                       if value is not None) + " />")

    data, report = start_list.make(system(
        ported("disk", 20, '<ioport id="0" addr="0x1F0" size="8" />',
               pci(bus_master="true", setvar_id="microkit_irqs", setvar_addr="microkit_pps")),
        ported("cd", 10, pci(id="1", prog_if_mask="0x84", offset="8", vendor="0x8086",
                             device="0x7010")),
    ), [hello])
    found, written = read_list(data, with_pci=True)
    pps_at = image.symbol("microkit_pps").value
    if found != [(0, 2, 4, 3, 1, 1, 0x80, 0x81, 0xFFFF, 0xFFFF, 0, 8, pps_at),
                 (1, 1, 4, 0, 1, 1, 0x80, 0x84, 0x8086, 0x7010, 8, 8, 0)]:
        failures.append(f"the PCI port grants read {found}")
    if written.count((ioports_at, ((1 << 0) | (1 << 2)).to_bytes(8, "little"))) != 1:
        failures.append("a PCI grant's id was not written with the fixed ports' into "
                        "microkit_ioports")
    if (ioports_at, (1 << 1).to_bytes(8, "little")) not in written:
        failures.append("a component given only a PCI grant had its id not written")
    if (irqs_at, (2).to_bytes(8, "little")) not in written:
        failures.append("a PCI grant's setvar_id was not written")
    if (pps_at, (0).to_bytes(8, "little")) not in written or \
            sum(1 for address, _ in written if address == pps_at) != 2:
        failures.append("a PCI grant's setvar_addr was patched at build time")
    if "pci_ioport 2 class 01:01 interface 80/81 bar 4+0 8 ports bus master" not in report:
        failures.append("the report does not say the PCI port grant")
    refused("a PCI grant's id an ioport uses", system(ported(
        "a", 1, '<ioport id="2" addr="0x1F0" size="8" />', pci())), "two ioports with id 2")
    refused("a PCI grant's register past 5", system(ported("a", 1, pci(bar="6"))),
            "names register 6")
    refused("a PCI grant of no ports", system(ported("a", 1, pci(size="0"))), "asks for 0 ports")
    refused("a PCI grant past a register's ports", system(ported("a", 1, pci(size="257"))),
            "asks for 257 ports")
    refused("a PCI grant with no class", system(ported("a", 1, pci(**{"class": None}))),
            "class is not a number")
    refused("a PCI grant's unknown attribute", system(ported("a", 1, pci(cached="true"))),
            "attribute cached of pci_ioport is not supported")
    refused("more PCI grants than the list holds", system(
        *[ported(f"p{index}", 1, pci()) for index in range(17)]), "more than 16 pci_ioports")
    refused("a PCI grant's symbol that is missing",
            system(ported("a", 1, pci(setvar_addr="no_such_symbol"))), "no symbol no_such_symbol")

    # PCI interrupts (ADR-690): each that of the function one of its component's port grants finds,
    # which the list names by its place in the whole list; its id is a channel's, and its line the
    # kernel's to write.
    def pci_irq(**attributes):
        attributes = {"id": "10", "pci_ioport": "2", **attributes}
        return ("<pci_irq" + "".join(f' {key}="{value}"' for key, value in attributes.items()
                                    if value is not None) + " />")

    data, report = start_list.make(system(
        ported("lan", 20,
               pci_irq(pci_ioport="3", setvar_id="microkit_notifications",
                       setvar_line="microkit_pps"),
               pci(), pci(id="3")),
        ported("cd", 10, pci(), pci_irq(id="4")),
    ), [hello])
    raised, written = read_list(data, with_pci_irqs=True)
    if raised != [(0, 10, 1, 1, pps_at), (1, 4, 2, 0, 0)]:
        failures.append(f"the PCI interrupts read {raised}")
    if (irqs_at, (1 << 10).to_bytes(8, "little")) not in written or \
            (irqs_at, (1 << 4).to_bytes(8, "little")) not in written:
        failures.append("a PCI interrupt's id was not written into microkit_irqs")
    if (notifications_at, (10).to_bytes(8, "little")) not in written:
        failures.append("a PCI interrupt's setvar_id was not written")
    if any(address == pps_at and value != (0).to_bytes(8, "little") for address, value in written):
        failures.append("a PCI interrupt's setvar_line was patched at build time")
    if "pci_irq 10 of pci_ioport 3" not in report:
        failures.append("the report does not say the PCI interrupt")
    refused("a PCI interrupt with no port grant", system(ported("a", 1, pci_irq())),
            "a's pci_irq 10 names pci_ioport 2, which it does not have")
    refused("another component's port grant",
            system(ported("a", 2, pci_irq()), ported("b", 1, pci())),
            "a's pci_irq 10 names pci_ioport 2, which it does not have")
    refused("a fixed grant of ports", system(ported(
        "a", 1, '<ioport id="2" addr="0x1F0" size="8" />', pci_irq())),
            "names pci_ioport 2, which it does not have")
    refused("a port grant's interrupt twice", system(ported(
        "a", 1, pci(), pci_irq(), pci_irq(id="11"))), "two pci_irqs of pci_ioport 2")
    refused("a PCI interrupt's id an irq uses", system(ported("a", 1, pci(), irq(), pci_irq())),
            "two irqs with id 10")
    refused("a PCI interrupt's id past 61", system(ported("a", 1, pci(), pci_irq(id="62"))),
            "is not between 0 and 61")
    refused("a PCI interrupt's id a channel uses", system(
        ported("a", 2, pci(), pci_irq(id="0")), domain("b", priority="1"),
        channel('pd="a" id="0"', 'pd="b" id="0"')), "channel id 0 is its irq's")
    refused("a PCI interrupt of no port grant", system(ported(
        "a", 1, pci(), pci_irq(pci_ioport=None))), "a's pci_irq pci_ioport is not a number")
    refused("a PCI interrupt's line", system(ported("a", 1, pci(), pci_irq(line="11"))),
            "attribute line of pci_irq is not supported")
    refused("a PCI interrupt's symbol that is missing",
            system(ported("a", 1, pci(), pci_irq(setvar_line="no_such_symbol"))),
            "no symbol no_such_symbol for its setvar_line")
    refused("a PCI interrupt's symbol that is not a word",
            system(ported("a", 1, pci(), pci_irq(setvar_line="microkit_name"))),
            "microkit_name is 64 bytes, not a word")

    # Physical addresses (ADR-381): Microkit's region_paddr setvar, written by the kernel.
    def told(name, priority, vaddr="0x10000000", mr="dma", symbol="microkit_ioports", maps=True):
        mapping = f'<map mr="{mr}" vaddr="{vaddr}" perms="rw" />' if maps else ""
        return (f'<protection_domain name="{name}" priority="{priority}">'
                '<program_image path="hello.elf" />' + mapping +
                f'<setvar symbol="{symbol}" region_paddr="{mr}" /></protection_domain>')

    dma = '<memory_region name="dma" size="0x10000" />'
    data, report = start_list.make(system(dma, '<memory_region name="other" size="0x1000" />',
                                          told("card", 20), domain("rest", priority="10")),
                                   [hello])
    paddrs, written = read_list(data, with_paddrs=True)
    if paddrs != [(0, 8, 0, ioports_at)]:
        failures.append(f"the physical addresses read {paddrs}")
    if any(address == ioports_at for address, _ in written):
        failures.append("the tool wrote a physical address it cannot know")
    if "paddr microkit_ioports of dma" not in report:
        failures.append("the report does not say the physical address")
    refused("a region that is not one", system(dma, told("a", 1, mr="nowhere", maps=False)),
            "names nowhere, which is not a memory_region")
    refused("a region it does not map", system(dma, told("a", 1, maps=False)),
            "which it does not map")
    refused("a region too big", system('<memory_region name="dma" size="0x101000" />',
                                       told("a", 1)),
            "is 0x101000 bytes: a region whose physical address is told is at most 0x100000")
    refused("no such symbol", system(dma, told("a", 1, symbol="nothing_of_the_sort")),
            "no symbol nothing_of_the_sort for its setvar")
    refused("a symbol that is not a word", system(dma, told("a", 1, symbol="microkit_name")),
            "microkit_name is 64 bytes, not a word")
    refused("a setvar of another kind", system(
        dma, '<protection_domain name="a" priority="1"><program_image path="hello.elf" />'
             '<setvar symbol="x" region_paddr="dma" other="1" /></protection_domain>'),
            "attribute other of setvar is not supported")
    refused("a fixed physical address",
            system('<memory_region name="dma" size="0x10000" phys_addr="0x100000" />',
                   domain("a", priority="1")),
            "attribute phys_addr of memory_region is not supported")
    refused("seventeen domains", system(*[domain(f"d{index}") for index in range(17)]),
            "more than 16")

    # The BIOS's grants (ADR-401): its flags in the component's entry, one
    # component of a list at most, and the unowned ports only with the megabyte.
    def bios_domain(name, vm86):
        return (f'<protection_domain name="{name}"><program_image path="hello.elf" />'
                f'{vm86}</protection_domain>')

    def flags_of(data):
        count = HEADER.unpack_from(data)[2]
        return [ENTRY.unpack_from(data, HEADER.size + index * ENTRY.size)[6]
                for index in range(count)]

    data, _ = start_list.make(system(bios_domain("video", '<vm86 bios="true" ports="unowned" />'),
                                     domain("plain")), [hello])
    if flags_of(data) != [3, 0]:
        failures.append(f"the BIOS and its ports read {flags_of(data)}")
    data, _ = start_list.make(system(bios_domain("video", '<vm86 bios="true" />')), [hello])
    if flags_of(data) != [1]:
        failures.append(f"the BIOS alone reads {flags_of(data)}")
    refused("the ports without the BIOS",
            system(bios_domain("video", '<vm86 ports="unowned" />')), "has no bios")
    refused("bios not true", system(bios_domain("video", '<vm86 bios="false" />')), "has no bios")
    refused("ports other than unowned",
            system(bios_domain("video", '<vm86 bios="true" ports="all" />')), "not unowned")
    refused("two vm86 elements",
            system(bios_domain("video", '<vm86 bios="true" /><vm86 bios="true" />')),
            "has 2 vm86")
    refused("the BIOS given twice",
            system(bios_domain("video", '<vm86 bios="true" />'),
                   bios_domain("other", '<vm86 bios="true" />')), "both given the BIOS")
    refused("an attribute of no meaning",
            system(bios_domain("video", '<vm86 bios="true" irq="1" />')), "not supported")
    # Several descriptions make one list (ADR-403): each one's after the one before's,
    # the rules held across them.
    merged = start_list.merge_systems([system(domain("drives", priority="20")),
                                       system(domain("display", priority="10"))])
    data, _ = start_list.make(merged, [hello])
    names = [component[0] for component in read_list(data)[1]]
    if names != ["drives", "display"]:
        failures.append(f"a merged list's components read {names}")
    refused("a component named in two descriptions",
            start_list.merge_systems([system(domain("a")), system(domain("a"))]),
            "two protection domains are called a")
    region_line = '<memory_region name="window" size="0x1000" />'
    refused("a region named in two descriptions",
            start_list.merge_systems([system(region_line, domain("a")),
                                      system(region_line, domain("b"))]),
            "two memory regions are called window")
    # A framebuffer the display driver may map (ADR-402), one element at most.
    data, _ = start_list.make(system(bios_domain("video", '<vm86 bios="true" /><framebuffer />')),
                              [hello])
    if flags_of(data) != [5]:
        failures.append(f"the BIOS and a framebuffer read {flags_of(data)}")
    refused("two framebuffer elements",
            system(bios_domain("video", "<framebuffer /><framebuffer />")),
            "has 2 framebuffer")
    refused("a framebuffer's attribute", system(bios_domain("video", '<framebuffer addr="1" />')),
            "not supported")

    for failure in failures:
        print(f"start_list: FAIL {failure}")
    print("start_list: FAIL" if failures else "start_list: PASS")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
