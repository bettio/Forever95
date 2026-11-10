#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/start_list.py, held on descriptions of my own and the hello component.

A description in the supported subset comes out as the list the kernel
reads, in descending priority with equals in the file's order, its channels
between components named by their place in that order, each component
patched with its name, the channels it may notify on and its setvar_ids;
everything outside the subset, and every description the kernel could not
start, is refused for its own reason.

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


HEADER = struct.Struct("<4sIIIII")
ENTRY = struct.Struct("<64s64sIIII")


def read_list(data):
    """The list's parts: header fields, components, channels, patches with their bytes."""
    magic, version, count, channels, patches, data_size = HEADER.unpack_from(data)
    components = []
    for index in range(count):
        name, image, priority, stack, first, many = ENTRY.unpack_from(
            data, HEADER.size + index * ENTRY.size)
        components.append((name.rstrip(b"\0").decode(), image.rstrip(b"\0").decode(), priority,
                           stack, first, many))
    channels_at = HEADER.size + count * ENTRY.size
    links = [struct.unpack_from("<BBBBB", data, channels_at + index * 8)
             for index in range(channels)]
    patches_at = channels_at + channels * 8
    data_at = patches_at + patches * 12
    written = []
    for index in range(patches):
        address, offset, length = struct.unpack_from("<III", data, patches_at + index * 12)
        written.append((address, data[data_at + offset:data_at + offset + length]))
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
    if header != (b"F95S", 1, True):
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
    refused("a map, until regions come",
            system('<protection_domain name="a"><program_image path="hello.elf" />'
                   '<map mr="m" vaddr="0x1000000" /></protection_domain>'), "element map")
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
    refused("seventeen domains", system(*[domain(f"d{index}") for index in range(17)]),
            "more than 16")

    for failure in failures:
        print(f"start_list: FAIL {failure}")
    print("start_list: FAIL" if failures else "start_list: PASS")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
