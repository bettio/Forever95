# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Make a boot image's start list from a Microkit system description (ADR-177).

The description is Microkit's .system XML, of which the kernel supports a
subset; everything else in it is refused by name. What comes out is START.LST,
the boot module the kernel starts the components by: each component's name,
image, stack and start order, the channels between them, and the patches the
kernel writes into each once its image is loaded, as Microkit's tool writes
them into its images: its name, the channels it may notify on, the ids a
setvar_id names. The ELF files themselves are never changed.

Components start in descending priority, ties in the file's order: the order
Microkit's priorities give init() on seL4.

  start_list.py --system FILE --image ELF... --output START.LST [--report TXT]
"""

import argparse
import os
import struct
import sys
import xml.etree.ElementTree as ElementTree

# The build runs this from the source tree, which must stay free of bytecode.
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import component_image  # noqa: E402
import elf32  # noqa: E402

MAGIC = b"F95S"
VERSION = 1
NAME_SIZE = 64
COMPONENTS_MAX = 16
PRIORITY_MAX = 254
STACK_DEFAULT = 0x2000
STACK_MIN = 0x1000
STACK_MAX = 0x1000000
PAGE_SIZE = 0x1000

CHANNEL_IDS = 62

HEADER = struct.Struct("<4sIIIII")
COMPONENT = struct.Struct(f"<{NAME_SIZE}s{NAME_SIZE}sIIII")
CHANNEL = struct.Struct("<BBBBB3x")
PATCH = struct.Struct("<III")

# A channel's flags: which end may notify the other, and which may call it.
FLAG_FIRST_NOTIFIES = 1
FLAG_SECOND_NOTIFIES = 2
FLAG_FIRST_CALLS = 4
FLAG_SECOND_CALLS = 8

ALLOWED_ATTRIBUTES = {
    "system": set(),
    "protection_domain": {"name", "priority", "stack_size"},
    "program_image": {"path"},
    "channel": set(),
    "end": {"pd", "id", "pp", "notify", "setvar_id"},
}


class DescriptionError(Exception):
    """A description the kernel could not start, and why."""


def number(text, what):
    try:
        return int(text, 0)
    except ValueError:
        raise DescriptionError(f"{what} is not a number: {text!r}") from None


def check_attributes(element):
    allowed = ALLOWED_ATTRIBUTES[element.tag]
    for attribute in element.attrib:
        if attribute not in allowed:
            raise DescriptionError(f"attribute {attribute} of {element.tag} is not supported")


def check_name(text, what):
    if not text:
        raise DescriptionError(f"{what} is empty")
    if len(text.encode("ascii", "replace")) >= NAME_SIZE:
        raise DescriptionError(f"{what} {text!r} is longer than {NAME_SIZE - 1} characters")
    if any(not 0x21 <= ord(character) <= 0x7E or character == "," for character in text):
        raise DescriptionError(f"{what} {text!r} has a character a boot cannot carry")


def boolean(text, what):
    if text not in ("true", "false"):
        raise DescriptionError(f"{what} is {text!r}, not true or false")
    return text == "true"


class Component:
    def __init__(self, index, name, priority, stack_size, image):
        self.index = index
        self.name = name
        self.priority = priority
        self.stack_size = stack_size
        self.image = image
        self.patches = []
        self.channel_ids = set()
        self.notifications = 0
        self.calls = 0
        self.setvars = []


class End:
    def __init__(self, component, channel_id, notify, calls, setvar):
        self.component = component
        self.channel_id = channel_id
        self.notify = notify
        self.calls = calls
        self.setvar = setvar


def read_end(element, components):
    check_attributes(element)
    name = element.get("pd")
    if name is None:
        raise DescriptionError("a channel's end names no protection domain")
    found = [component for component in components if component.name == name]
    if not found:
        raise DescriptionError(f"a channel's end names {name}, which is not in the description")
    component = found[0]
    channel_id = number(element.get("id", ""), f"{name}'s channel id")
    if not 0 <= channel_id < CHANNEL_IDS:
        raise DescriptionError(f"{name}'s channel id {channel_id} is not between 0 and "
                               f"{CHANNEL_IDS - 1}")
    if channel_id in component.channel_ids:
        raise DescriptionError(f"{name} has two channels with id {channel_id}")
    calls = boolean(element.get("pp", "false"), f"{name}'s pp")
    notify = boolean(element.get("notify", "true"), f"{name}'s notify")
    component.channel_ids.add(channel_id)
    return End(component, channel_id, notify, calls, element.get("setvar_id"))


def read_channel(element, components):
    check_attributes(element)
    ends = []
    for child in element:
        if child.tag != "end":
            raise DescriptionError(f"element {child.tag} in a channel is not supported")
        ends.append(read_end(child, components))
    if len(ends) != 2:
        raise DescriptionError(f"a channel has {len(ends)} ends, not two")
    first, second = ends
    if first.component is second.component:
        raise DescriptionError(f"a channel joins {first.component.name} to itself")
    if first.calls and second.calls:
        raise DescriptionError(f"both ends of the channel between {first.component.name} and "
                               f"{second.component.name} call")
    # Microkit's rule, which keeps calls from ever going round in a circle.
    for caller, callee in ((first, second), (second, first)):
        if caller.calls and caller.component.priority >= callee.component.priority:
            raise DescriptionError(f"{caller.component.name} calls {callee.component.name}, "
                                   "whose priority is not higher")
    for end in ends:
        if end.notify:
            end.component.notifications |= 1 << end.channel_id
        if end.calls:
            end.component.calls |= 1 << end.channel_id
        if end.setvar is not None:
            end.component.setvars.append((end.setvar, end.channel_id))
    return (first, second)


def read_component(index, element):
    check_attributes(element)
    name = element.get("name")
    if name is None:
        raise DescriptionError("a protection_domain has no name")
    check_name(name, "the protection domain name")

    priority = number(element.get("priority", "0"), f"{name}'s priority")
    if not 0 <= priority <= PRIORITY_MAX:
        raise DescriptionError(f"{name}'s priority {priority} is not between 0 and {PRIORITY_MAX}")
    stack_size = number(element.get("stack_size", str(STACK_DEFAULT)), f"{name}'s stack_size")
    if not STACK_MIN <= stack_size <= STACK_MAX or stack_size % PAGE_SIZE != 0:
        raise DescriptionError(f"{name}'s stack_size 0x{stack_size:X} is not a page multiple "
                          f"between 0x{STACK_MIN:X} and 0x{STACK_MAX:X}")

    images = []
    for child in element:
        if child.tag != "program_image":
            raise DescriptionError(f"element {child.tag} in {name} is not supported")
        check_attributes(child)
        if child.get("path") is None:
            raise DescriptionError(f"{name}'s program_image has no path")
        images.append(child.get("path"))
    if len(images) != 1:
        raise DescriptionError(f"{name} has {len(images)} program images")

    image = os.path.basename(images[0])
    check_name(image, f"{name}'s image")
    return Component(index, name, priority, stack_size, image)


def read_system(text):
    """The components a description names, in their start order."""
    try:
        root = ElementTree.fromstring(text)
    except ElementTree.ParseError as error:
        raise DescriptionError(f"not XML: {error}") from None
    if root.tag != "system":
        raise DescriptionError(f"the root element is {root.tag}, not system")
    check_attributes(root)

    components = []
    channel_elements = []
    for element in root:
        if element.tag == "protection_domain":
            components.append(read_component(len(components), element))
        elif element.tag == "channel":
            channel_elements.append(element)
        else:
            raise DescriptionError(f"element {element.tag} is not supported")

    if not components:
        raise DescriptionError("no protection domains")
    if len(components) > COMPONENTS_MAX:
        raise DescriptionError(f"{len(components)} protection domains, more than {COMPONENTS_MAX}")
    names = [component.name for component in components]
    for name in names:
        if names.count(name) > 1:
            raise DescriptionError(f"two protection domains are called {name}")

    channels = [read_channel(element, components) for element in channel_elements]
    ordered = sorted(components, key=lambda component: (-component.priority, component.index))
    return ordered, channels


def symbol_patch(image, name, data):
    """Where data goes for the symbol name, which must hold it exactly."""
    symbol = image.symbol(name)
    if symbol is None:
        return None
    if symbol.size != len(data):
        raise DescriptionError(f"{name} is {symbol.size} bytes, not {len(data)}")
    if not any(segment.type == elf32.PT_LOAD and segment.vaddr <= symbol.value and
               symbol.value + symbol.size <= segment.vaddr + segment.memsz
               for segment in image.segments):
        raise DescriptionError(f"{name} is not in a segment the image loads")
    return (symbol.value, data)


def setvar_patch(image, name, value):
    """A word-sized symbol set to value: four bytes or eight, as sources declare them."""
    symbol = image.symbol(name)
    if symbol is None:
        raise DescriptionError(f"no symbol {name} for its setvar")
    if symbol.size not in (4, 8):
        raise DescriptionError(f"{name} is {symbol.size} bytes, not a word")
    return symbol_patch(image, name, value.to_bytes(symbol.size, "little"))


def add_patches(component, image):
    for name, data in (("microkit_name", component.name.encode("ascii").ljust(NAME_SIZE, b"\0")),
                       ("microkit_notifications", component.notifications.to_bytes(8, "little")),
                       ("microkit_pps", component.calls.to_bytes(8, "little"))):
        patch = symbol_patch(image, name, data)
        if patch is not None:
            component.patches.append(patch)
    for name, value in component.setvars:
        component.patches.append(setvar_patch(image, name, value))


def load_images(paths):
    images = {}
    for path in paths:
        name = os.path.basename(path)
        try:
            image = elf32.read_file(path)
            component_image.check(image)
        except (OSError, elf32.ElfError, component_image.ImageError) as error:
            raise DescriptionError(f"{name}: {error}") from None
        images[name] = image
    return images


def encode(components, channels):
    patches = []
    data = bytearray()
    entries = []
    for component in components:
        first = len(patches)
        for address, bytes_ in component.patches:
            patches.append(PATCH.pack(address, len(data), len(bytes_)))
            data += bytes_
        entries.append(COMPONENT.pack(component.name.encode("ascii"),
                                      component.image.encode("ascii"), component.priority,
                                      component.stack_size, first, len(component.patches)))
    order = {component.name: position for position, component in enumerate(components)}
    links = []
    for first, second in channels:
        flags = ((FLAG_FIRST_NOTIFIES if first.notify else 0) |
                 (FLAG_SECOND_NOTIFIES if second.notify else 0) |
                 (FLAG_FIRST_CALLS if first.calls else 0) | (FLAG_SECOND_CALLS if second.calls else 0))
        links.append(CHANNEL.pack(order[first.component.name], first.channel_id,
                                  order[second.component.name], second.channel_id, flags))
    header = HEADER.pack(MAGIC, VERSION, len(entries), len(links), len(patches), len(data))
    return (header + b"".join(entries) + b"".join(links) + b"".join(patches) + bytes(data))


def make(system_text, image_paths):
    """START.LST's bytes and a report, from a description and the component images."""
    components, channels = read_system(system_text)
    images = load_images(image_paths)
    used = set()
    for component in components:
        if component.image not in images:
            raise DescriptionError(f"{component.name}'s image {component.image} was not given")
        used.add(component.image)
        add_patches(component, images[component.image])
    for name in images:
        if name not in used:
            raise DescriptionError(f"the image {name} is not in the description")

    report = []
    for order, component in enumerate(components):
        report.append(f"{order}: {component.name} {component.image} priority {component.priority} "
                      f"stack 0x{component.stack_size:X}")
        for address, data in component.patches:
            report.append(f"   patch 0x{address:08X} {len(data)} bytes")
    for first, second in channels:
        report.append(f"channel {first.component.name}:{first.channel_id}"
                      f"{' notifies' if first.notify else ''}{' calls' if first.calls else ''} - "
                      f"{second.component.name}:{second.channel_id}"
                      f"{' notifies' if second.notify else ''}{' calls' if second.calls else ''}")
    return encode(components, channels), "\n".join(report) + "\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--system", required=True, help="the Microkit .system description")
    parser.add_argument("--image", action="append", default=[], help="a component's ELF image")
    parser.add_argument("--output", required=True, help="where START.LST goes")
    parser.add_argument("--report", help="where to write the order and patches")
    args = parser.parse_args()

    try:
        with open(args.system, encoding="utf-8") as stream:
            text = stream.read()
        data, report = make(text, args.image)
    except (OSError, DescriptionError) as error:
        print(f"START_LIST: {args.system}: {error}")
        return 1

    with open(args.output, "wb") as stream:
        stream.write(data)
    if args.report:
        with open(args.report, "w", encoding="utf-8") as stream:
            stream.write(report)
    return 0


if __name__ == "__main__":
    sys.exit(main())
