# Copyright 2026 Davide Bettio <davide@uninstall.it>
#
# SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later

"""Make a boot image's start list from a Microkit system description (ADR-177).

The description is Microkit's .system XML, of which the kernel supports a
subset; everything else in it is refused by name. What comes out is START.LST,
the boot module the kernel starts the components by: each component's name,
image, stack and start order, the channels between them, the memory regions
and where each component maps them, the ports and interrupts each is given,
the regions whose physical addresses each is told, and the patches the kernel writes into each once its image is loaded, as
Microkit's tool writes them into its images: its name, the channels it may
notify on and call on, the ids and addresses its setvars name, and the
configuration sections the build fills from files, sDDF's way. The ELF files
themselves are never changed.

Components start in descending priority, ties in the file's order: the order
Microkit's priorities give init() on seL4.

Several --system files make one list: each one's elements after the one
before's, in order, so that a boot can carry another's components beside its
own (the hand images' drives and the display driver, ADR-403).

  start_list.py --system FILE... --image ELF... [--section PD:SECTION=FILE...]
                --output START.LST [--report TXT]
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
VERSION = 7
NAME_SIZE = 64
COMPONENTS_MAX = 16
PRIORITY_MAX = 254
STACK_DEFAULT = 0x2000
STACK_MIN = 0x1000
STACK_MAX = 0x1000000
PAGE_SIZE = 0x1000

CHANNEL_IDS = 62
ARENA_BASE = 0x00400000
ARENA_END = 0x7FFD0000
GRANULARITY = 0x10000
REGION_MAX = 0x1000000
REGIONS_MAX = 32
MAPS_MAX = 64
IOPORTS_MAX = 16
# The ports a component may be given: the two ATA channels' (ADR-193), the Sound Blaster 16's
# (ADR-380), the DMA controller's channel 5 it plays through (ADR-384) and an FM chip's (ADR-729).
ALLOWED_PORTS = ((0x1F0, 8), (0x3F6, 1), (0x170, 8), (0x376, 1), (0x220, 16), (0xC4, 3),
                 (0xD4, 5), (0x8B, 1), (0x388, 4))
IRQS_MAX = 16
# A component's grants beyond Microkit's (ADR-401): the BIOS's megabyte, where
# the machine's real-mode code runs in virtual-8086 mode, and with it every
# port below 0x400 that neither the kernel nor another component of the list
# owns, for the video BIOS. One component of a list at most.
FLAG_BIOS = 0x1
FLAG_UNOWNED_PORTS = 0x2
# A framebuffer the component may map (ADR-402): any range of physical memory
# with no RAM in it, the display driver's.
FLAG_FRAMEBUFFER = 0x4
# The 8259 lines a component may be given (ADR-380): the Sound Blaster 16's.
ALLOWED_IRQS = (5, 14, 15)
# Microkit's x86 vectors, which the 8259 fixes here: accepted, and not used.
VECTOR_MAX = 107
IRQ_EDGE = 1
PADDRS_MAX = 32
# A region whose physical address a component is told is taken where an ISA device reaches it.
PHYSICAL_MAX = 0x100000

HEADER = struct.Struct("<4sIIIIIIIIIIII")
COMPONENT = struct.Struct(f"<{NAME_SIZE}s{NAME_SIZE}sIIIII")
CHANNEL = struct.Struct("<BBBBB3x")
REGION = struct.Struct("<I")
MAP = struct.Struct("<BBHI")
IOPORT = struct.Struct("<BBHH2x")
IRQ = struct.Struct("<BBBB")
PADDR = struct.Struct("<BBHI")
# A PCI port grant (ADR-571): component, id, register, flags, class, subclass, interface and
# its mask, vendor, device, offset, size, and the symbol its first port is written at.
PCI_IOPORT = struct.Struct("<BBBBBBBBHHHHI")
PCI_IOPORTS_MAX = 16
PCI_BARS = 6
PCI_PORTS_MAX = 0x100
PCI_IO_SPACE = 0x10000
PCI_ANY_ID = 0xFFFF
PCI_FLAG_BUS_MASTER = 1
PCI_FLAG_WIDE_SYMBOL = 2
# A PCI interrupt (ADR-690): component, channel id, its port grant's place in the list, flags, and
# the symbol its line is written at. A port grant has one at most, so they need no count of their own.
PCI_IRQ = struct.Struct("<BBBBI")
PCI_IRQ_FLAG_WIDE_SYMBOL = 1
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
    "memory_region": {"name", "size", "page_size"},
    "map": {"mr", "vaddr", "perms", "cached", "setvar_vaddr", "setvar_size"},
    "ioport": {"id", "addr", "size", "setvar_id", "setvar_addr"},
    "pci_ioport": {"id", "vendor", "device", "class", "subclass", "prog_if", "prog_if_mask", "bar",
                   "offset", "size", "bus_master", "setvar_id", "setvar_addr"},
    "pci_irq": {"id", "pci_ioport", "setvar_id", "setvar_line"},
    "irq": {"id", "pin", "vector", "ioapic", "trigger", "polarity", "setvar_id"},
    "setvar": {"symbol", "region_paddr"},
    "vm86": {"bios", "ports"},
    "framebuffer": set(),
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
        self.maps = []
        self.ioports = []
        self.ioport_ids = 0
        self.pci_ioports = []
        self.irqs = []
        self.irq_ids = 0
        self.pci_irqs = []
        self.paddrs = []
        self.addresses = []
        self.flags = 0


class Region:
    def __init__(self, index, name, size):
        self.index = index
        self.name = name
        self.size = size
        self.physical = False


class Map:
    def __init__(self, region, vaddr, writable):
        self.region = region
        self.vaddr = vaddr
        self.writable = writable


def read_region(index, element):
    check_attributes(element)
    name = element.get("name")
    if name is None:
        raise DescriptionError("a memory_region has no name")
    check_name(name, "the memory region name")
    size = number(element.get("size", ""), f"{name}'s size")
    if not 0 < size <= REGION_MAX or size % PAGE_SIZE != 0:
        raise DescriptionError(f"{name}'s size 0x{size:X} is not a page multiple up to "
                               f"0x{REGION_MAX:X}")
    page_size = number(element.get("page_size", str(PAGE_SIZE)), f"{name}'s page_size")
    if page_size != PAGE_SIZE:
        raise DescriptionError(f"{name}'s page_size 0x{page_size:X}: only 0x1000 is supported")
    return Region(index, name, size)


def read_map(element, component, regions):
    check_attributes(element)
    name = element.get("mr")
    if name not in regions:
        raise DescriptionError(f"{component.name} maps {name}, which is not a memory_region")
    region = regions[name]
    vaddr = number(element.get("vaddr", ""), f"{component.name}'s map of {name}")
    if vaddr % GRANULARITY != 0:
        raise DescriptionError(f"{component.name} maps {name} at 0x{vaddr:X}, not on a "
                               f"0x{GRANULARITY:X} boundary")
    if vaddr < ARENA_BASE or vaddr + region.size > ARENA_END:
        raise DescriptionError(f"{component.name} maps {name} at 0x{vaddr:X}, outside the arena")
    perms = element.get("perms", "rw")
    if perms not in ("r", "rw"):
        raise DescriptionError(f"{component.name}'s map of {name} has perms {perms}: "
                               "only r and rw are supported")
    if not boolean(element.get("cached", "true"), f"{component.name}'s cached"):
        raise DescriptionError(f"{component.name}'s map of {name} is not cached: "
                               "uncached maps are not supported")
    for setvar, value in (("setvar_vaddr", vaddr), ("setvar_size", region.size)):
        if element.get(setvar) is not None:
            component.setvars.append((element.get(setvar), value))
    component.maps.append(Map(region, vaddr, perms == "rw"))

def read_ioport(element, component):
    """Microkit's x86 I/O ports: an id the component names them by, the first port and how many."""
    check_attributes(element)
    ioport_id = number(element.get("id", ""), f"{component.name}'s ioport id")
    if not 0 <= ioport_id < CHANNEL_IDS:
        raise DescriptionError(f"{component.name}'s ioport id {ioport_id} is not between 0 and "
                               f"{CHANNEL_IDS - 1}")
    if component.ioport_ids & (1 << ioport_id):
        raise DescriptionError(f"{component.name} has two ioports with id {ioport_id}")
    base = number(element.get("addr", ""), f"{component.name}'s ioport addr")
    size = number(element.get("size", ""), f"{component.name}'s ioport size")
    if not any(size > 0 and start <= base and base + size <= start + count
               for start, count in ALLOWED_PORTS):
        raise DescriptionError(f"{component.name} asks for ports 0x{base:X}+{size}, which no "
                               "component may be given")
    component.ioport_ids |= 1 << ioport_id
    component.ioports.append((ioport_id, base, size))
    for setvar, value in (("setvar_id", ioport_id), ("setvar_addr", base)):
        if element.get(setvar) is not None:
            component.setvars.append((element.get(setvar), value))


class PciIoport:
    def __init__(self, ioport_id, match, bar, offset, size, bus_master, symbol):
        self.ioport_id = ioport_id
        self.match = match
        self.bar = bar
        self.offset = offset
        self.size = size
        self.bus_master = bus_master
        self.symbol = symbol
        self.address = 0
        self.wide = False


def read_pci_ioport(element, component):
    """A slice of a PCI function's I/O register, found by the kernel when it starts the list.

    The function is the first a match names: vendor and device (any when left out), class,
    subclass, and the programming interface's bits under prog_if_mask (ADR-571). The id is one
    of the component's I/O port ids; setvar_addr's symbol is written by the kernel.
    """
    check_attributes(element)
    what = f"{component.name}'s pci_ioport"
    ioport_id = number(element.get("id", ""), f"{what} id")
    if not 0 <= ioport_id < CHANNEL_IDS:
        raise DescriptionError(f"{what} id {ioport_id} is not between 0 and {CHANNEL_IDS - 1}")
    if component.ioport_ids & (1 << ioport_id):
        raise DescriptionError(f"{component.name} has two ioports with id {ioport_id}")
    match = (number(element.get("vendor", str(PCI_ANY_ID)), f"{what} vendor"),
             number(element.get("device", str(PCI_ANY_ID)), f"{what} device"),
             number(element.get("class", ""), f"{what} class"),
             number(element.get("subclass", ""), f"{what} subclass"),
             number(element.get("prog_if", "0"), f"{what} prog_if"),
             number(element.get("prog_if_mask", "0"), f"{what} prog_if_mask"))
    if not all(0 <= value <= 0xFFFF for value in match[:2]) or \
            not all(0 <= value <= 0xFF for value in match[2:]):
        raise DescriptionError(f"{what} {ioport_id} matches values out of range")
    bar = number(element.get("bar", ""), f"{what} bar")
    offset = number(element.get("offset", "0"), f"{what} offset")
    size = number(element.get("size", ""), f"{what} size")
    if not 0 <= bar < PCI_BARS:
        raise DescriptionError(f"{what} {ioport_id} names register {bar}, not 0 to {PCI_BARS - 1}")
    if not 0 < size <= PCI_PORTS_MAX or offset < 0 or offset + size > PCI_IO_SPACE:
        raise DescriptionError(f"{what} {ioport_id} asks for {size} ports at {offset}: at most "
                               f"{PCI_PORTS_MAX}, inside the I/O space")
    bus_master = boolean(element.get("bus_master", "false"), f"{what} bus_master")
    component.ioport_ids |= 1 << ioport_id
    if element.get("setvar_id") is not None:
        component.setvars.append((element.get("setvar_id"), ioport_id))
    component.pci_ioports.append(PciIoport(ioport_id, match, bar, offset, size, bus_master,
                                           element.get("setvar_addr")))


def read_irq_id(element, component):
    """An interrupt's id: a channel's, so no channel of the component may use it too."""
    irq_id = number(element.get("id", ""), f"{component.name}'s {element.tag} id")
    if not 0 <= irq_id < CHANNEL_IDS:
        raise DescriptionError(f"{component.name}'s {element.tag} id {irq_id} is not between 0 and "
                               f"{CHANNEL_IDS - 1}")
    if component.irq_ids & (1 << irq_id):
        raise DescriptionError(f"{component.name} has two irqs with id {irq_id}")
    component.irq_ids |= 1 << irq_id
    if element.get("setvar_id") is not None:
        component.setvars.append((element.get("setvar_id"), irq_id))
    return irq_id


class PciIrq:
    def __init__(self, irq_id, grant, symbol):
        self.irq_id = irq_id
        self.grant = grant
        self.symbol = symbol
        self.address = 0
        self.wide = False


def read_pci_irq(element, component):
    """The interrupt of the PCI function one of the component's pci_ioports finds (ADR-690).

    The firmware chose its line, which other cards may share: setvar_line's symbol is written by
    the kernel, 0 when the component cannot have it.
    """
    check_attributes(element)
    irq_id = read_irq_id(element, component)
    ioport_id = number(element.get("pci_ioport", ""), f"{component.name}'s pci_irq pci_ioport")
    found = [grant for grant in component.pci_ioports if grant.ioport_id == ioport_id]
    if not found:
        raise DescriptionError(f"{component.name}'s pci_irq {irq_id} names pci_ioport {ioport_id}, "
                               "which it does not have")
    if any(irq.grant is found[0] for irq in component.pci_irqs):
        raise DescriptionError(f"{component.name} has two pci_irqs of pci_ioport {ioport_id}")
    component.pci_irqs.append(PciIrq(irq_id, found[0], element.get("setvar_line")))


def read_irq(element, component):
    """Microkit's x86 IOAPIC interrupt, its pin read as the 8259's line (ADR-380)."""
    check_attributes(element)
    irq_id = read_irq_id(element, component)
    line = number(element.get("pin", ""), f"{component.name}'s irq pin")
    if line not in ALLOWED_IRQS:
        raise DescriptionError(f"{component.name} asks for interrupt {line}, which no component "
                               "may be given")
    if element.get("trigger", "level") != "edge":
        raise DescriptionError(f"{component.name}'s irq {irq_id} is not edge triggered: only "
                               "edge-triggered lines are supported")
    if number(element.get("ioapic", "0"), f"{component.name}'s irq ioapic") != 0:
        raise DescriptionError(f"{component.name}'s irq {irq_id} names an IOAPIC other than 0")
    if element.get("polarity", "high") != "high":
        raise DescriptionError(f"{component.name}'s irq {irq_id} is active low: only active-high "
                               "lines are supported")
    vector = element.get("vector")
    if vector is not None and not 0 <= number(vector, f"{component.name}'s irq vector") <= VECTOR_MAX:
        raise DescriptionError(f"{component.name}'s irq vector {vector} is not between 0 and "
                               f"{VECTOR_MAX}")
    component.irqs.append((irq_id, line))


def read_setvar(element, component, regions):
    """Microkit's region_paddr setvar (ADR-381): the symbol that is told a region's address."""
    check_attributes(element)
    symbol = element.get("symbol")
    name = element.get("region_paddr")
    if not symbol:
        raise DescriptionError(f"a setvar of {component.name}'s names no symbol")
    if name is None:
        raise DescriptionError(f"{component.name}'s setvar {symbol} has no region_paddr")
    if name not in regions:
        raise DescriptionError(f"{component.name}'s setvar {symbol} names {name}, which is not a "
                               "memory_region")
    region = regions[name]
    # A restart takes again only the regions its components map, so the address stays true.
    if not any(mapping.region is region for mapping in component.maps):
        raise DescriptionError(f"{component.name} is told the physical address of {name}, which "
                               "it does not map")
    region.physical = True
    component.paddrs.append((region, symbol))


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
    if component.irq_ids & (1 << channel_id):
        raise DescriptionError(f"{name}'s channel id {channel_id} is its irq's")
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


def read_vm86(element, component):
    check_attributes(element)
    if element.get("bios") != "true":
        raise DescriptionError(f"{component.name}'s vm86 has no bios=\"true\"")
    component.flags |= FLAG_BIOS
    ports = element.get("ports")
    if ports is not None:
        if ports != "unowned":
            raise DescriptionError(f"{component.name}'s vm86 ports are {ports!r}, not unowned")
        component.flags |= FLAG_UNOWNED_PORTS


def read_component(index, element, regions):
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
    maps = []
    ioports = []
    pci_ioports = []
    irqs = []
    pci_irqs = []
    setvars = []
    vm86 = []
    framebuffers = []
    for child in element:
        if child.tag == "vm86":
            vm86.append(child)
            continue
        if child.tag == "framebuffer":
            check_attributes(child)
            framebuffers.append(child)
            continue
        if child.tag == "map":
            maps.append(child)
            continue
        if child.tag == "ioport":
            ioports.append(child)
            continue
        if child.tag == "pci_ioport":
            pci_ioports.append(child)
            continue
        if child.tag == "irq":
            irqs.append(child)
            continue
        if child.tag == "pci_irq":
            pci_irqs.append(child)
            continue
        if child.tag == "setvar":
            setvars.append(child)
            continue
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
    component = Component(index, name, priority, stack_size, image)
    for element_map in maps:
        read_map(element_map, component, regions)
    for element_ioport in ioports:
        read_ioport(element_ioport, component)
    for element_pci in pci_ioports:
        read_pci_ioport(element_pci, component)
    for element_irq in irqs:
        read_irq(element_irq, component)
    for element_irq in pci_irqs:
        read_pci_irq(element_irq, component)
    for element_setvar in setvars:
        read_setvar(element_setvar, component, regions)
    if len(vm86) > 1:
        raise DescriptionError(f"{name} has {len(vm86)} vm86 elements")
    for element_vm86 in vm86:
        read_vm86(element_vm86, component)
    if len(framebuffers) > 1:
        raise DescriptionError(f"{name} has {len(framebuffers)} framebuffer elements")
    if framebuffers:
        component.flags |= FLAG_FRAMEBUFFER
    ordered = sorted(component.maps, key=lambda mapping: mapping.vaddr)
    for before, after in zip(ordered, ordered[1:]):
        if before.vaddr + before.region.size > after.vaddr:
            raise DescriptionError(f"{name}'s maps of {before.region.name} and "
                                   f"{after.region.name} overlap")
    return component


def read_system(text):
    """The components a description names, in their start order."""
    try:
        root = ElementTree.fromstring(text)
    except ElementTree.ParseError as error:
        raise DescriptionError(f"not XML: {error}") from None
    if root.tag != "system":
        raise DescriptionError(f"the root element is {root.tag}, not system")
    check_attributes(root)

    regions = {}
    for element in root:
        if element.tag == "memory_region":
            region = read_region(len(regions), element)
            if region.name in regions:
                raise DescriptionError(f"two memory regions are called {region.name}")
            regions[region.name] = region
    if len(regions) > REGIONS_MAX:
        raise DescriptionError(f"{len(regions)} memory regions, more than {REGIONS_MAX}")

    components = []
    channel_elements = []
    for element in root:
        if element.tag == "protection_domain":
            components.append(read_component(len(components), element, regions))
        elif element.tag == "channel":
            channel_elements.append(element)
        elif element.tag != "memory_region":
            raise DescriptionError(f"element {element.tag} is not supported")
    if sum(len(component.maps) for component in components) > MAPS_MAX:
        raise DescriptionError(f"more than {MAPS_MAX} maps")
    grants = [(component, base, size) for component in components
              for _, base, size in component.ioports]
    if len(grants) > IOPORTS_MAX:
        raise DescriptionError(f"more than {IOPORTS_MAX} ioports")
    if sum(len(component.pci_ioports) for component in components) > PCI_IOPORTS_MAX:
        raise DescriptionError(f"more than {PCI_IOPORTS_MAX} pci_ioports")
    for position, (component, base, size) in enumerate(grants):
        for other, other_base, other_size in grants[:position]:
            if other_base < base + size and base < other_base + other_size:
                raise DescriptionError(f"{other.name} and {component.name} are both given "
                                       f"port 0x{max(base, other_base):X}")
    for region in regions.values():
        if region.physical and region.size > PHYSICAL_MAX:
            raise DescriptionError(f"{region.name} is 0x{region.size:X} bytes: a region whose "
                                   f"physical address is told is at most 0x{PHYSICAL_MAX:X}")
    if sum(len(component.paddrs) for component in components) > PADDRS_MAX:
        raise DescriptionError(f"more than {PADDRS_MAX} region_paddr setvars")
    lines = [(component, line) for component in components for _, line in component.irqs]
    if len(lines) > IRQS_MAX:
        raise DescriptionError(f"more than {IRQS_MAX} irqs")
    for position, (component, line) in enumerate(lines):
        for other, other_line in lines[:position]:
            if other_line == line:
                raise DescriptionError(f"{other.name} and {component.name} are both given "
                                       f"interrupt {line}")

    holders = [component.name for component in components if component.flags & FLAG_BIOS]
    if len(holders) > 1:
        raise DescriptionError(f"{holders[0]} and {holders[1]} are both given the BIOS")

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
    return ordered, channels, list(regions.values())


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


SHF_ALLOC = 2


def section_patch(component, image, name, data):
    """A configuration section's bytes, made for this image's layout: they fill it exactly."""
    section = image.section(name)
    if section is None:
        raise DescriptionError(f"{component.name}'s image has no section {name}")
    if not section.flags & SHF_ALLOC:
        raise DescriptionError(f"{component.name}'s section {name} is not loaded")
    if section.size != len(data):
        raise DescriptionError(f"{component.name}'s section {name} is {section.size} bytes, "
                               f"its data {len(data)}")
    if not any(segment.type == elf32.PT_LOAD and segment.vaddr <= section.addr and
               section.addr + section.size <= segment.vaddr + segment.memsz
               for segment in image.segments):
        raise DescriptionError(f"{component.name}'s section {name} is in no loaded segment")
    return (section.addr, data)


def check_maps_clear_of_image(component, image):
    """The kernel reserves the image from its first 64 KiB boundary to the end of its last page."""
    loads = [segment for segment in image.segments if segment.type == elf32.PT_LOAD]
    base = min(segment.vaddr for segment in loads) // GRANULARITY * GRANULARITY
    end = max(-(-(segment.vaddr + segment.memsz) // PAGE_SIZE) * PAGE_SIZE for segment in loads)
    for mapping in component.maps:
        if mapping.vaddr < end and mapping.vaddr + mapping.region.size > base:
            raise DescriptionError(f"{component.name}'s map of {mapping.region.name} at "
                                   f"0x{mapping.vaddr:X} overlaps its image")


def kernel_written(image, name, setvar):
    """Where the kernel writes what it finds as it starts the list, and whether in eight bytes."""
    if name is None:
        return 0, False
    symbol = image.symbol(name)
    if symbol is None:
        raise DescriptionError(f"no symbol {name} for its {setvar}")
    if symbol.size not in (4, 8):
        raise DescriptionError(f"{name} is {symbol.size} bytes, not a word")
    symbol_patch(image, name, bytes(symbol.size))
    return symbol.value, symbol.size == 8


def add_patches(component, image, sections):
    for name, data in (("microkit_name", component.name.encode("ascii").ljust(NAME_SIZE, b"\0")),
                       ("microkit_notifications", component.notifications.to_bytes(8, "little")),
                       ("microkit_pps", component.calls.to_bytes(8, "little"))):
        patch = symbol_patch(image, name, data)
        if patch is not None:
            component.patches.append(patch)
    # Only a component given ports has their ids written; the others' stay 0 (ADR-193).
    if component.ioport_ids:
        patch = symbol_patch(image, "microkit_ioports", component.ioport_ids.to_bytes(8, "little"))
        if patch is None:
            raise DescriptionError(f"{component.name} is given ioports, and its image has no "
                                   "microkit_ioports")
        component.patches.append(patch)
    if component.irq_ids:
        patch = symbol_patch(image, "microkit_irqs", component.irq_ids.to_bytes(8, "little"))
        if patch is None:
            raise DescriptionError(f"{component.name} is given irqs, and its image has no "
                                   "microkit_irqs")
        component.patches.append(patch)
    for name, value in component.setvars:
        component.patches.append(setvar_patch(image, name, value))
    # Written by the kernel once it has taken the region: here only where, and how long.
    for region, name in component.paddrs:
        symbol = image.symbol(name)
        if symbol is None:
            raise DescriptionError(f"no symbol {name} for its setvar")
        if symbol.size not in (4, 8):
            raise DescriptionError(f"{name} is {symbol.size} bytes, not a word")
        symbol_patch(image, name, bytes(symbol.size))
        component.addresses.append((region.index, symbol.value, symbol.size))
    # A PCI grant's first port, and its function's interrupt line (ADR-571, ADR-690).
    for grant in component.pci_ioports:
        grant.address, grant.wide = kernel_written(image, grant.symbol, "setvar_addr")
    for irq in component.pci_irqs:
        irq.address, irq.wide = kernel_written(image, irq.symbol, "setvar_line")
    for name, data in sections:
        component.patches.append(section_patch(component, image, name, data))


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


def encode(components, channels, regions):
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
                                      component.stack_size, first, len(component.patches),
                                      component.flags))
    order = {component.name: position for position, component in enumerate(components)}
    links = []
    for first, second in channels:
        flags = ((FLAG_FIRST_NOTIFIES if first.notify else 0) |
                 (FLAG_SECOND_NOTIFIES if second.notify else 0) |
                 (FLAG_FIRST_CALLS if first.calls else 0) | (FLAG_SECOND_CALLS if second.calls else 0))
        links.append(CHANNEL.pack(order[first.component.name], first.channel_id,
                                  order[second.component.name], second.channel_id, flags))
    maps = []
    for position, component in enumerate(components):
        for mapping in component.maps:
            maps.append(MAP.pack(position, 1 if mapping.writable else 0, mapping.region.index,
                                 mapping.vaddr))
    areas = [REGION.pack(region.size // PAGE_SIZE) for region in regions]
    ports = [IOPORT.pack(position, ioport_id, base, size)
             for position, component in enumerate(components)
             for ioport_id, base, size in component.ioports]
    interrupts = [IRQ.pack(position, irq_id, line, IRQ_EDGE)
                  for position, component in enumerate(components)
                  for irq_id, line in component.irqs]
    addresses = [PADDR.pack(position, length, region, address)
                 for position, component in enumerate(components)
                 for region, address, length in component.addresses]
    pci = [PCI_IOPORT.pack(position, grant.ioport_id, grant.bar,
                           (PCI_FLAG_BUS_MASTER if grant.bus_master else 0) |
                           (PCI_FLAG_WIDE_SYMBOL if grant.wide else 0),
                           grant.match[2], grant.match[3], grant.match[4], grant.match[5],
                           grant.match[0], grant.match[1], grant.offset, grant.size,
                           grant.address)
           for position, component in enumerate(components)
           for grant in component.pci_ioports]
    grants = [grant for component in components for grant in component.pci_ioports]
    pci_interrupts = [PCI_IRQ.pack(position, irq.irq_id, grants.index(irq.grant),
                                   PCI_IRQ_FLAG_WIDE_SYMBOL if irq.wide else 0, irq.address)
                      for position, component in enumerate(components)
                      for irq in component.pci_irqs]
    header = HEADER.pack(MAGIC, VERSION, len(entries), len(links), len(areas), len(maps),
                         len(ports), len(interrupts), len(addresses), len(pci),
                         len(pci_interrupts), len(patches), len(data))
    return (header + b"".join(entries) + b"".join(links) + b"".join(areas) + b"".join(maps) +
            b"".join(ports) + b"".join(interrupts) + b"".join(addresses) + b"".join(pci) +
            b"".join(pci_interrupts) + b"".join(patches) + bytes(data))


def make(system_text, image_paths, sections=()):
    """START.LST's bytes and a report, from a description, the images and section data.

    sections holds (component, section, bytes) triples.
    """
    components, channels, regions = read_system(system_text)
    images = load_images(image_paths)
    names = {component.name for component in components}
    for component_name, _, _ in sections:
        if component_name not in names:
            raise DescriptionError(f"section data for {component_name}, which is not in the "
                                   "description")
    used = set()
    for component in components:
        if component.image not in images:
            raise DescriptionError(f"{component.name}'s image {component.image} was not given")
        used.add(component.image)
        check_maps_clear_of_image(component, images[component.image])
        add_patches(component, images[component.image],
                    [(section, data) for name, section, data in sections
                     if name == component.name])
    for name in images:
        if name not in used:
            raise DescriptionError(f"the image {name} is not in the description")

    report = []
    for order, component in enumerate(components):
        report.append(f"{order}: {component.name} {component.image} priority {component.priority} "
                      f"stack 0x{component.stack_size:X}")
        for address, data in component.patches:
            report.append(f"   patch 0x{address:08X} {len(data)} bytes")
        for mapping in component.maps:
            report.append(f"   map {mapping.region.name} at 0x{mapping.vaddr:08X} "
                          f"{'rw' if mapping.writable else 'r'}")
        for ioport_id, base, size in component.ioports:
            report.append(f"   ioport {ioport_id} 0x{base:X} {size} ports")
        for grant in component.pci_ioports:
            report.append(f"   pci_ioport {grant.ioport_id} class {grant.match[2]:02X}:"
                          f"{grant.match[3]:02X} interface {grant.match[4]:02X}/"
                          f"{grant.match[5]:02X} bar {grant.bar}+{grant.offset} {grant.size} ports"
                          f"{' bus master' if grant.bus_master else ''}")
        for irq_id, line in component.irqs:
            report.append(f"   irq {irq_id} line {line} edge")
        for irq in component.pci_irqs:
            report.append(f"   pci_irq {irq.irq_id} of pci_ioport {irq.grant.ioport_id}")
        for region, name in component.paddrs:
            report.append(f"   paddr {name} of {region.name}")
    for first, second in channels:
        report.append(f"channel {first.component.name}:{first.channel_id}"
                      f"{' notifies' if first.notify else ''}{' calls' if first.calls else ''} - "
                      f"{second.component.name}:{second.channel_id}"
                      f"{' notifies' if second.notify else ''}{' calls' if second.calls else ''}")
    for region in regions:
        report.append(f"region {region.name} 0x{region.size:X} bytes")
    return encode(components, channels, regions), "\n".join(report) + "\n"


def merge_systems(texts):
    """One description made of several: each one's elements after the one before's."""
    roots = []
    for text in texts:
        try:
            root = ElementTree.fromstring(text)
        except ElementTree.ParseError as error:
            raise DescriptionError(f"not XML: {error}") from None
        if root.tag != "system":
            raise DescriptionError(f"the root element is {root.tag}, not system")
        roots.append(root)
    for root in roots[1:]:
        roots[0].extend(list(root))
    return ElementTree.tostring(roots[0], encoding="unicode")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--system", action="append", required=True,
                        help="a Microkit .system description; several are merged in order")
    parser.add_argument("--image", action="append", default=[], help="a component's ELF image")
    parser.add_argument("--section", action="append", default=[],
                        help="PD:SECTION=FILE, a configuration section's bytes")
    parser.add_argument("--output", required=True, help="where START.LST goes")
    parser.add_argument("--report", help="where to write the order and patches")
    args = parser.parse_args()

    try:
        texts = []
        for path in args.system:
            with open(path, encoding="utf-8") as stream:
                texts.append(stream.read())
        text = texts[0] if len(texts) == 1 else merge_systems(texts)
        sections = []
        for given in args.section:
            target, _, path = given.partition("=")
            component, _, section = target.partition(":")
            if not path or not component or not section:
                raise DescriptionError(f"--section {given} is not PD:SECTION=FILE")
            with open(path, "rb") as stream:
                sections.append((component, section, stream.read()))
        data, report = make(text, args.image, sections)
    except (OSError, DescriptionError) as error:
        print(f"START_LIST: {' '.join(args.system)}: {error}")
        return 1

    with open(args.output, "wb") as stream:
        stream.write(data)
    if args.report:
        with open(args.report, "w", encoding="utf-8") as stream:
            stream.write(report)
    return 0


if __name__ == "__main__":
    sys.exit(main())
