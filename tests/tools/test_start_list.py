#!/usr/bin/env python3
# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
"""tools/start_list.py, held on descriptions of my own and the hello component.

A description in the supported subset comes out as the list the kernel
reads, in descending priority with equals in the file's order, each component
patched with its name; everything outside the subset, and every description
the kernel could not start, is refused for its own reason.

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

    data, report = start_list.make(system(
        domain("alpha", priority="10"),
        domain("beta", priority="50", stack_size="0x4000"),
        domain("gamma", priority="10"),
    ), [hello])
    magic, version, count, patches, data_size = struct.unpack_from("<4sIIII", data)
    if (magic, version, count, patches) != (b"F95S", 1, 3, 3):
        failures.append(f"the header reads {magic} {version} {count} {patches}")
    names = []
    for index in range(count):
        name, image, priority, stack, first, many = struct.unpack_from(
            "<64s64sIIII", data, 20 + index * 144)
        names.append((name.rstrip(b"\0").decode(), image.rstrip(b"\0").decode(), priority, stack,
                      first, many))
    expected = [("beta", "hello.elf", 50, 0x4000, 0, 1), ("alpha", "hello.elf", 10, 0x2000, 1, 1),
                ("gamma", "hello.elf", 10, 0x2000, 2, 1)]
    if names != expected:
        failures.append(f"the components read {names}")

    symbol = elf32.read_file(hello).symbol("microkit_name")
    patches_at = 20 + count * 144
    data_at = patches_at + patches * 12
    address, offset, length = struct.unpack_from("<III", data, patches_at + 12)
    written = data[data_at + offset:data_at + offset + length]
    if (address, length) != (symbol.value, 64) or written != b"alpha".ljust(64, b"\0"):
        failures.append(f"alpha's name patch is {address:08X} {length} {written[:8]!r}")
    if data_size != len(data) - data_at:
        failures.append("the data does not end the list")
    if "0: beta hello.elf priority 50" not in report:
        failures.append(f"the report reads {report!r}")

    refused("not XML", "<system>", "not XML")
    refused("another root", "<systems></systems>", "root element")
    refused("nothing in it", system(), "no protection domains")
    refused("a channel, until channels come", system(domain("a"), "<channel/>"),
            "element channel")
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
