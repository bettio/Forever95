/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "start_list.h"

#define LIST_SIZE 1024U
#define HEADER_SIZE 52U
#define ENTRY_SIZE (2U * COMPONENT_NAME_SIZE + 20U)
#define CHANNEL_SIZE 8U
#define REGION_SIZE 4U
#define MAP_SIZE 8U
#define IOPORT_SIZE 8U
#define IRQ_SIZE 4U
#define PADDR_SIZE 8U
#define PCI_IOPORT_SIZE 20U
#define PCI_IRQ_SIZE 8U
#define PATCH_SIZE 12U

static uint8_t bytes[LIST_SIZE];

typedef struct
{
    const char *name;
    const char *image;
    uint32_t priority;
    uint32_t stack_size;
    uint32_t first_patch;
    uint32_t patches;
    uint32_t flags;
} TestComponent;

typedef struct
{
    uint32_t address;
    uint32_t data_offset;
    uint32_t length;
} TestPatch;

typedef struct
{
    uint8_t first;
    uint8_t first_id;
    uint8_t second;
    uint8_t second_id;
    uint8_t flags;
} TestChannel;

typedef struct
{
    uint8_t component;
    uint8_t flags;
    uint16_t region;
    uint32_t address;
} TestMap;

typedef struct
{
    uint8_t component;
    uint8_t id;
    uint16_t base;
    uint16_t size;
} TestIoport;

typedef struct
{
    uint8_t component;
    uint8_t id;
    uint8_t line;
    uint8_t flags;
} TestIrq;

typedef struct
{
    uint8_t component;
    uint8_t length;
    uint16_t region;
    uint32_t address;
} TestPaddr;

typedef struct
{
    uint8_t component;
    uint8_t id;
    uint8_t bar;
    uint8_t flags;
    uint8_t class_code;
    uint8_t subclass;
    uint8_t prog_if;
    uint8_t prog_if_mask;
    uint16_t vendor;
    uint16_t device_id;
    uint16_t offset;
    uint16_t size;
    uint32_t address;
} TestPciIoport;

typedef struct
{
    uint8_t component;
    uint8_t id;
    uint8_t pci_ioport;
    uint8_t flags;
    uint32_t address;
} TestPciIrq;

/* The channels, regions and maps the next build writes, which the tests set before building. */
static const TestChannel *build_channels;
static uint32_t build_channel_count;
static const uint32_t *build_regions;
static uint32_t build_region_count;
static const TestMap *build_maps;
static uint32_t build_map_count;
static const TestIoport *build_ioports;
static uint32_t build_ioport_count;
static const TestIrq *build_irqs;
static uint32_t build_irq_count;
static const TestPaddr *build_paddrs;
static uint32_t build_paddr_count;
static const TestPciIoport *build_pci;
static uint32_t build_pci_count;
static const TestPciIrq *build_pci_irqs;
static uint32_t build_pci_irq_count;

static void put_u32(size_t offset, uint32_t value)
{
    memcpy(bytes + offset, &value, sizeof(value));
}

/* A list as tools/start_list.py writes one; its size, which data_size fills to the end. */
static size_t build(const TestComponent *components, uint32_t count, const TestPatch *patches,
                    uint32_t patch_count, uint32_t data_size)
{
    memset(bytes, 0, sizeof(bytes));
    memcpy(bytes, "F95S", 4);
    put_u32(4, START_LIST_VERSION);
    put_u32(8, count);
    put_u32(12, build_channel_count);
    put_u32(16, build_region_count);
    put_u32(20, build_map_count);
    put_u32(24, build_ioport_count);
    put_u32(28, build_irq_count);
    put_u32(32, build_paddr_count);
    put_u32(36, build_pci_count);
    put_u32(40, build_pci_irq_count);
    put_u32(44, patch_count);
    put_u32(48, data_size);
    for (uint32_t i = 0; i < count; i++) {
        size_t entry = HEADER_SIZE + i * ENTRY_SIZE;

        memcpy(bytes + entry, components[i].name, strlen(components[i].name));
        memcpy(bytes + entry + COMPONENT_NAME_SIZE, components[i].image,
               strlen(components[i].image));
        put_u32(entry + 2 * COMPONENT_NAME_SIZE, components[i].priority);
        put_u32(entry + 2 * COMPONENT_NAME_SIZE + 4, components[i].stack_size);
        put_u32(entry + 2 * COMPONENT_NAME_SIZE + 8, components[i].first_patch);
        put_u32(entry + 2 * COMPONENT_NAME_SIZE + 12, components[i].patches);
        put_u32(entry + 2 * COMPONENT_NAME_SIZE + 16, components[i].flags);
    }
    size_t channels_at = HEADER_SIZE + count * ENTRY_SIZE;
    for (uint32_t i = 0; i < build_channel_count; i++) {
        uint8_t *entry = bytes + channels_at + i * CHANNEL_SIZE;

        entry[0] = build_channels[i].first;
        entry[1] = build_channels[i].first_id;
        entry[2] = build_channels[i].second;
        entry[3] = build_channels[i].second_id;
        entry[4] = build_channels[i].flags;
    }
    size_t regions_at = channels_at + build_channel_count * CHANNEL_SIZE;
    for (uint32_t i = 0; i < build_region_count; i++) {
        put_u32(regions_at + i * REGION_SIZE, build_regions[i]);
    }
    size_t maps_at = regions_at + build_region_count * REGION_SIZE;
    for (uint32_t i = 0; i < build_map_count; i++) {
        uint8_t *entry = bytes + maps_at + i * MAP_SIZE;

        entry[0] = build_maps[i].component;
        entry[1] = build_maps[i].flags;
        memcpy(entry + 2, &build_maps[i].region, sizeof(build_maps[i].region));
        put_u32(maps_at + i * MAP_SIZE + 4, build_maps[i].address);
    }
    size_t ioports_at = maps_at + build_map_count * MAP_SIZE;
    for (uint32_t i = 0; i < build_ioport_count; i++) {
        uint8_t *entry = bytes + ioports_at + i * IOPORT_SIZE;

        entry[0] = build_ioports[i].component;
        entry[1] = build_ioports[i].id;
        memcpy(entry + 2, &build_ioports[i].base, sizeof(build_ioports[i].base));
        memcpy(entry + 4, &build_ioports[i].size, sizeof(build_ioports[i].size));
    }
    size_t irqs_at = ioports_at + build_ioport_count * IOPORT_SIZE;
    for (uint32_t i = 0; i < build_irq_count; i++) {
        uint8_t *entry = bytes + irqs_at + i * IRQ_SIZE;

        entry[0] = build_irqs[i].component;
        entry[1] = build_irqs[i].id;
        entry[2] = build_irqs[i].line;
        entry[3] = build_irqs[i].flags;
    }
    size_t paddrs_at = irqs_at + build_irq_count * IRQ_SIZE;
    for (uint32_t i = 0; i < build_paddr_count; i++) {
        uint8_t *entry = bytes + paddrs_at + i * PADDR_SIZE;

        entry[0] = build_paddrs[i].component;
        entry[1] = build_paddrs[i].length;
        memcpy(entry + 2, &build_paddrs[i].region, sizeof(build_paddrs[i].region));
        put_u32(paddrs_at + i * PADDR_SIZE + 4, build_paddrs[i].address);
    }
    size_t pci_at = paddrs_at + build_paddr_count * PADDR_SIZE;
    for (uint32_t i = 0; i < build_pci_count; i++) {
        uint8_t *entry = bytes + pci_at + i * PCI_IOPORT_SIZE;

        entry[0] = build_pci[i].component;
        entry[1] = build_pci[i].id;
        entry[2] = build_pci[i].bar;
        entry[3] = build_pci[i].flags;
        entry[4] = build_pci[i].class_code;
        entry[5] = build_pci[i].subclass;
        entry[6] = build_pci[i].prog_if;
        entry[7] = build_pci[i].prog_if_mask;
        memcpy(entry + 8, &build_pci[i].vendor, sizeof(build_pci[i].vendor));
        memcpy(entry + 10, &build_pci[i].device_id, sizeof(build_pci[i].device_id));
        memcpy(entry + 12, &build_pci[i].offset, sizeof(build_pci[i].offset));
        memcpy(entry + 14, &build_pci[i].size, sizeof(build_pci[i].size));
        put_u32(pci_at + i * PCI_IOPORT_SIZE + 16, build_pci[i].address);
    }
    size_t pci_irqs_at = pci_at + build_pci_count * PCI_IOPORT_SIZE;
    for (uint32_t i = 0; i < build_pci_irq_count; i++) {
        uint8_t *entry = bytes + pci_irqs_at + i * PCI_IRQ_SIZE;

        entry[0] = build_pci_irqs[i].component;
        entry[1] = build_pci_irqs[i].id;
        entry[2] = build_pci_irqs[i].pci_ioport;
        entry[3] = build_pci_irqs[i].flags;
        put_u32(pci_irqs_at + i * PCI_IRQ_SIZE + 4, build_pci_irqs[i].address);
    }
    size_t patches_at = pci_irqs_at + build_pci_irq_count * PCI_IRQ_SIZE;
    for (uint32_t i = 0; i < patch_count; i++) {
        put_u32(patches_at + i * PATCH_SIZE, patches[i].address);
        put_u32(patches_at + i * PATCH_SIZE + 4, patches[i].data_offset);
        put_u32(patches_at + i * PATCH_SIZE + 8, patches[i].length);
    }
    size_t data_at = patches_at + patch_count * PATCH_SIZE;
    for (uint32_t i = 0; i < data_size; i++) {
        bytes[data_at + i] = (uint8_t) ('a' + i);
    }

    return data_at + data_size;
}

static const TestComponent server = {"server", "server.elf", 200, 0x2000, 0, 1, 0};
static const TestComponent client = {"client", "client.elf", 100, 0x4000, 1, 1, 0};
static const TestPatch name_patch = {0x00402000, 0, 4};
static const TestPatch other_patch = {0x00402040, 4, 2};

static start_list_error_t read_pair(TestComponent first, TestComponent second, TestPatch patch)
{
    TestComponent components[2] = {first, second};
    TestPatch patches[2] = {name_patch, patch};
    StartList list;
    size_t size = build(components, 2, patches, 2, 6);

    return start_list_read(bytes, size, &list);
}

static void test_start_list_opens_a_list(void)
{
    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartList list;
    StartListComponent entry;
    StartListPatch patch;
    size_t size = build(components, 2, patches, 2, 6);

    host_expect_u32("a list is read", start_list_read(bytes, size, &list), StartListOk);
    host_expect_u32("its components", list.components, 2);
    host_expect_u32("its patches", list.patches, 2);

    start_list_component(&list, 1, &entry);
    host_expect_string("the second's name", entry.name, "client");
    host_expect_string("its image", entry.image, "client.elf");
    host_expect_u32("its priority", entry.priority, 100);
    host_expect_u32("its stack", entry.stack_size, 0x4000);
    host_expect_u32("its first patch", entry.first_patch, 1);
    host_expect_u32("its patches", entry.patches, 1);

    start_list_patch(&list, 1, &patch);
    host_expect_u32("the patch's address", patch.address, 0x00402040);
    host_expect_u32("its length", patch.length, 2);
    host_expect("its bytes", memcmp(start_list_patch_data(&list, &patch), "ef", 2) == 0);

    TestComponent equal = client;

    equal.priority = server.priority;
    host_expect_u32("equal priorities keep their order", read_pair(server, equal, other_patch),
                    StartListOk);
}

static void test_start_list_refuses_structure(void)
{
    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartList list;
    size_t size = build(components, 2, patches, 2, 6);

    host_expect_u32("shorter than its header", start_list_read(bytes, 19, &list),
                    StartListTruncated);
    host_expect_u32("cut short", start_list_read(bytes, size - 1, &list), StartListTruncated);
    host_expect_u32("with more after it", start_list_read(bytes, size + 1, &list),
                    StartListTruncated);

    bytes[3] = 'T';
    host_expect_u32("no magic", start_list_read(bytes, size, &list), StartListBadMagic);

    size = build(components, 2, patches, 2, 6);
    put_u32(4, 1);
    host_expect_u32("the version before ports", start_list_read(bytes, size, &list),
                    StartListBadVersion);

    size = build(components, 2, patches, 2, 6);
    put_u32(4, 2);
    host_expect_u32("the version before interrupts", start_list_read(bytes, size, &list),
                    StartListBadVersion);

    size = build(components, 2, patches, 2, 6);
    put_u32(4, 3);
    host_expect_u32("the version before physical addresses", start_list_read(bytes, size, &list),
                    StartListBadVersion);

    size = build(components, 2, patches, 2, 6);
    put_u32(4, 4);
    host_expect_u32("the version before the BIOS", start_list_read(bytes, size, &list),
                    StartListBadVersion);

    size = build(components, 2, patches, 2, 6);
    put_u32(4, 5);
    host_expect_u32("the version before PCI grants", start_list_read(bytes, size, &list),
                    StartListBadVersion);

    size = build(components, 2, patches, 2, 6);
    put_u32(4, 6);
    host_expect_u32("the version before PCI interrupts", start_list_read(bytes, size, &list),
                    StartListBadVersion);

    size = build(components, 2, patches, 2, 6);
    put_u32(36, START_LIST_PCI_IOPORTS_MAX + 1);
    host_expect_u32("too many PCI grants", start_list_read(bytes, size, &list), StartListBadCounts);

    size = build(components, 2, patches, 2, 6);
    put_u32(40, START_LIST_PCI_IRQS_MAX + 1);
    host_expect_u32("too many PCI interrupts", start_list_read(bytes, size, &list),
                    StartListBadCounts);

    size = build(components, 0, patches, 0, 0);
    host_expect_u32("no components", start_list_read(bytes, size, &list), StartListBadCounts);

    size = build(components, 2, patches, 2, 6);
    put_u32(8, START_LIST_COMPONENTS_MAX + 1);
    host_expect_u32("too many components", start_list_read(bytes, size, &list), StartListBadCounts);

    size = build(components, 2, patches, 2, 6);
    put_u32(44, START_LIST_PATCHES_MAX + 1);
    host_expect_u32("too many patches", start_list_read(bytes, size, &list), StartListBadCounts);

    size = build(components, 2, patches, 2, 6);
    put_u32(32, START_LIST_PADDRS_MAX + 1);
    host_expect_u32("too many physical addresses", start_list_read(bytes, size, &list),
                    StartListBadCounts);

    size = build(components, 2, patches, 2, 6);
    put_u32(24, START_LIST_IOPORTS_MAX + 1);
    host_expect_u32("too many ports", start_list_read(bytes, size, &list), StartListBadCounts);

    size = build(components, 2, patches, 2, 6);
    put_u32(28, START_LIST_IRQS_MAX + 1);
    host_expect_u32("too many interrupts", start_list_read(bytes, size, &list), StartListBadCounts);

    size = build(components, 2, patches, 2, 6);
    put_u32(16, START_LIST_REGIONS_MAX + 1);
    host_expect_u32("too many regions", start_list_read(bytes, size, &list), StartListBadCounts);

    size = build(components, 2, patches, 2, 6);
    put_u32(20, START_LIST_MAPS_MAX + 1);
    host_expect_u32("too many maps", start_list_read(bytes, size, &list), StartListBadCounts);

    size = build(components, 2, patches, 2, 6);
    put_u32(12, START_LIST_CHANNELS_MAX + 1);
    host_expect_u32("too many channels", start_list_read(bytes, size, &list), StartListBadCounts);
}

static start_list_error_t read_channels(const TestChannel *channels, uint32_t count)
{
    TestComponent components[3] = {server, client, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartList list;

    components[2].name = "third";
    build_channels = channels;
    build_channel_count = count;

    size_t size = build(components, 3, patches, 2, 6);
    start_list_error_t error = start_list_read(bytes, size, &list);

    build_channels = NULL;
    build_channel_count = 0;

    return error;
}

static void test_start_list_reads_channels(void)
{
    static const TestChannel channels[2] = {{0, 3, 1, 61, START_LIST_FIRST_NOTIFIES},
                                            {2, 0, 0, 4, 0x3}};
    TestComponent components[3] = {server, client, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartListChannel channel;
    StartList list;

    components[2].name = "third";
    build_channels = channels;
    build_channel_count = 2;

    size_t size = build(components, 3, patches, 2, 6);

    host_expect_u32("a list with channels is read", start_list_read(bytes, size, &list),
                    StartListOk);
    host_expect_u32("its channels", list.channels, 2);
    start_list_channel(&list, 1, &channel);
    host_expect_u32("the first end's component", channel.first, 2);
    host_expect_u32("its id", channel.first_id, 0);
    host_expect_u32("the second end's component", channel.second, 0);
    host_expect_u32("its id", channel.second_id, 4);
    host_expect_u32("who notifies", channel.flags, 0x3);
    build_channels = NULL;
    build_channel_count = 0;

    TestChannel bad = {0, 0, 1, 0, 0};

    bad.second = 3;
    host_expect_u32("an end past the components", read_channels(&bad, 1), StartListBadChannel);
    bad.second = 0;
    host_expect_u32("a component to itself", read_channels(&bad, 1), StartListBadChannel);
    bad.second = 1;
    bad.first_id = COMPONENT_CHANNELS;
    host_expect_u32("an id past the last", read_channels(&bad, 1), StartListBadChannel);
    bad.first_id = 0;
    bad.second_id = COMPONENT_CHANNELS;
    host_expect_u32("the other end's id past the last", read_channels(&bad, 1),
                    StartListBadChannel);

    TestChannel call = {1, 0, 0, 0, START_LIST_FIRST_CALLS};

    host_expect_u32("a call to a higher priority", read_channels(&call, 1), StartListOk);
    call.flags = START_LIST_SECOND_CALLS;
    host_expect_u32("a call to a lower priority", read_channels(&call, 1), StartListBadChannel);
    call.first = 2;
    call.second = 1;
    call.flags = START_LIST_FIRST_CALLS;
    host_expect_u32("a call to an equal priority", read_channels(&call, 1), StartListBadChannel);
    call.first = 1;
    call.second = 0;
    call.flags = START_LIST_FIRST_CALLS | START_LIST_SECOND_CALLS;
    host_expect_u32("both ends calling", read_channels(&call, 1), StartListBadChannel);
    call.flags = 0x10;
    host_expect_u32("a flag of nobody's", read_channels(&call, 1), StartListBadChannel);

    TestChannel twice[2] = {{0, 7, 1, 0, 0}, {2, 0, 0, 7, 0}};

    host_expect_u32("one component's id used twice", read_channels(twice, 2), StartListBadChannel);
    twice[1].second_id = 8;
    host_expect_u32("different ids are fine", read_channels(twice, 2), StartListOk);

    TestChannel first_twice[2] = {{1, 0, 0, 7, 0}, {0, 7, 2, 0, 0}};

    host_expect_u32("an id used again at a channel's first end", read_channels(first_twice, 2),
                    StartListBadChannel);
}

static void test_start_list_refuses_components(void)
{
    TestComponent bad = client;

    bad.name = "";
    host_expect_u32("a nameless component", read_pair(server, bad, other_patch), StartListBadName);
    bad.name = "two words";
    host_expect_u32("a name with a blank", read_pair(server, bad, other_patch), StartListBadName);
    bad.name = "a,b";
    host_expect_u32("a name with a comma", read_pair(server, bad, other_patch), StartListBadName);
    bad.name = "a123456789012345678901234567890123456789012345678901234567890123";
    host_expect_u32("a name filling its field", read_pair(server, bad, other_patch),
                    StartListBadName);
    bad.name = client.name;
    bad.image = "";
    host_expect_u32("an imageless component", read_pair(server, bad, other_patch),
                    StartListBadName);

    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartList list;
    size_t size = build(components, 2, patches, 2, 6);

    bytes[HEADER_SIZE + ENTRY_SIZE + 10] = 'x';
    host_expect_u32("something after a name's end", start_list_read(bytes, size, &list),
                    StartListBadName);

    bad = client;
    bad.priority = START_LIST_PRIORITY_MAX + 1;
    host_expect_u32("a priority too high", read_pair(bad, client, other_patch),
                    StartListBadComponent);
    bad = client;
    bad.stack_size = 0x800;
    host_expect_u32("a stack too small", read_pair(server, bad, other_patch),
                    StartListBadComponent);
    bad.stack_size = START_LIST_STACK_MAX + 0x1000;
    host_expect_u32("a stack too large", read_pair(server, bad, other_patch),
                    StartListBadComponent);
    bad.stack_size = 0x2800;
    host_expect_u32("a stack off a page", read_pair(server, bad, other_patch),
                    StartListBadComponent);

    host_expect_u32("a lower priority first", read_pair(client, server, other_patch),
                    StartListBadOrder);
}

static start_list_error_t read_maps(const uint32_t *regions, uint32_t region_count,
                                    const TestMap *maps, uint32_t map_count)
{
    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartList list;

    build_regions = regions;
    build_region_count = region_count;
    build_maps = maps;
    build_map_count = map_count;

    size_t size = build(components, 2, patches, 2, 6);
    start_list_error_t error = start_list_read(bytes, size, &list);

    build_regions = NULL;
    build_region_count = 0;
    build_maps = NULL;
    build_map_count = 0;

    return error;
}

static void test_start_list_reads_maps(void)
{
    static const uint32_t regions[2] = {2, 0x20};
    static const TestMap maps[3] = {
        {0, 1, 0, 0x10000000}, {1, 0, 0, 0x20000000}, {1, 1, 1, 0x20010000}};
    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartListRegion region;
    StartListMap map;
    StartList list;

    build_regions = regions;
    build_region_count = 2;
    build_maps = maps;
    build_map_count = 3;

    size_t size = build(components, 2, patches, 2, 6);

    host_expect_u32("a list with regions is read", start_list_read(bytes, size, &list),
                    StartListOk);
    host_expect_u32("its regions", list.regions, 2);
    host_expect_u32("its maps", list.maps, 3);
    start_list_region(&list, 1, &region);
    host_expect_u32("the second region's pages", region.pages, 0x20);
    start_list_map(&list, 2, &map);
    host_expect_u32("the third map's component", map.component, 1);
    host_expect_u32("its region", map.region, 1);
    host_expect_u32("its address", map.address, 0x20010000);
    host_expect("read-write", map.writable);
    start_list_map(&list, 1, &map);
    host_expect("the second is read-only", !map.writable);
    build_regions = NULL;
    build_region_count = 0;
    build_maps = NULL;
    build_map_count = 0;

    uint32_t empty = 0;
    uint32_t huge = START_LIST_REGION_PAGES_MAX + 1;
    TestMap good = {0, 1, 0, 0x10000000};
    TestMap bad = good;

    host_expect_u32("an empty region", read_maps(&empty, 1, &good, 1), StartListBadRegion);
    host_expect_u32("a region too large", read_maps(&huge, 1, &good, 1), StartListBadRegion);
    bad.component = 2;
    host_expect_u32("a map of no component", read_maps(regions, 1, &bad, 1), StartListBadMap);
    bad = good;
    bad.region = 1;
    host_expect_u32("a map of no region", read_maps(regions, 1, &bad, 1), StartListBadMap);
    bad = good;
    bad.flags = 2;
    host_expect_u32("a map's unknown flag", read_maps(regions, 1, &bad, 1), StartListBadMap);
    bad = good;
    bad.address = 0x10001000;
    host_expect_u32("a map off a reservation's boundary", read_maps(regions, 1, &bad, 1),
                    StartListBadMap);
    bad.address = 0x00300000;
    host_expect_u32("a map below the arena", read_maps(regions, 1, &bad, 1), StartListBadMap);
    bad.address = COMPONENT_ARENA_END - 0x10000;
    host_expect_u32("a map that fits below the component's page", read_maps(regions, 1, &bad, 1),
                    StartListOk);
    host_expect_u32("a map over the component's page", read_maps(&regions[1], 1, &bad, 1),
                    StartListBadMap);

    TestMap overlapping[2] = {{0, 1, 0, 0x10000000}, {0, 0, 1, 0x10000000}};

    host_expect_u32("two maps of one component overlapping", read_maps(regions, 2, overlapping, 2),
                    StartListBadMap);
    overlapping[1].component = 1;
    host_expect_u32("two components' maps at one address", read_maps(regions, 2, overlapping, 2),
                    StartListOk);
}

static void test_start_list_refuses_patches(void)
{
    TestComponent bad = client;

    bad.first_patch = 2;
    host_expect_u32("patches past the list's", read_pair(server, bad, other_patch),
                    StartListBadPatch);
    bad.first_patch = 1;
    bad.patches = 2;
    host_expect_u32("more patches than there are", read_pair(server, bad, other_patch),
                    StartListBadPatch);

    TestPatch patch = other_patch;

    patch.length = 0;
    host_expect_u32("an empty patch", read_pair(server, client, patch), StartListBadPatch);
    patch = other_patch;
    patch.data_offset = 5;
    host_expect_u32("bytes past the data", read_pair(server, client, patch), StartListBadPatch);
    patch = other_patch;
    patch.address = 0x00300000;
    host_expect_u32("below the arena", read_pair(server, client, patch), StartListBadPatch);
    patch.address = COMPONENT_ARENA_END - 1;
    host_expect_u32("over the component's page", read_pair(server, client, patch),
                    StartListBadPatch);
}

/* ADR-193: ports given to components, only the ATA channels', each once, an id once a component. */
static void test_start_list_reads_ioports(void)
{
    static const TestIoport ata[3] = {{0, 3, 0x1F0, 8}, {0, 4, 0x3F6, 1}, {1, 0, 0x170, 8}};
    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartList list;
    StartListIoport grant;
    TestIoport bad[2];
    size_t size;

    build_ioports = ata;
    build_ioport_count = 3;
    size = build(components, 2, patches, 2, 6);
    host_expect_u32("ports given", start_list_read(bytes, size, &list), StartListOk);
    host_expect_u32("three grants", list.ioports, 3);
    start_list_ioport(&list, 1, &grant);
    host_expect("the second",
                grant.component == 0 && grant.id == 4 && grant.base == 0x3F6 && grant.size == 1);
    start_list_ioport(&list, 2, &grant);
    host_expect("the third", grant.component == 1 && grant.id == 0 && grant.base == 0x170);

    static const TestIoport refused[][2] = {
        {{0, 0, 0x3F8, 8}, {0, 1, 0x1F0, 1}},  /* COM1's */
        {{0, 0, 0x1F0, 9}, {0, 1, 0x3F6, 1}},  /* past the channel */
        {{0, 0, 0x1F0, 0}, {0, 1, 0x3F6, 1}},  /* no port */
        {{0, 0, 0x1F0, 8}, {0, 0, 0x3F6, 1}},  /* an id twice */
        {{0, 0, 0x1F0, 8}, {1, 0, 0x1F7, 1}},  /* a port twice */
        {{2, 0, 0x1F0, 8}, {0, 1, 0x3F6, 1}},  /* no such component */
        {{0, 62, 0x1F0, 8}, {0, 1, 0x3F6, 1}}, /* an id past 61 */
    };

    for (uint32_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++) {
        memcpy(bad, refused[i], sizeof(bad));
        build_ioports = bad;
        build_ioport_count = 2;
        size = build(components, 2, patches, 2, 6);
        host_expect_u32("ports refused", start_list_read(bytes, size, &list), StartListBadIoport);
    }

    build_ioports = ata;
    build_ioport_count = 1;
    size = build(components, 2, patches, 2, 6);
    bytes[HEADER_SIZE + 2 * ENTRY_SIZE + 6] = 1;
    host_expect_u32("padding that is not 0", start_list_read(bytes, size, &list),
                    StartListBadIoport);
    host_expect("the ATA channels' and no others",
                start_list_ports_allowed(0x1F0, 8) && start_list_ports_allowed(0x376, 1) &&
                    !start_list_ports_allowed(0x376, 2) && !start_list_ports_allowed(0x60, 1));
    host_expect("and the Sound Blaster 16's",
                start_list_ports_allowed(0x220, 16) && start_list_ports_allowed(0x22F, 1) &&
                    !start_list_ports_allowed(0x220, 17) && !start_list_ports_allowed(0x21F, 2));
    host_expect("and the DMA controller's channel 5, no other",
                start_list_ports_allowed(0xC4, 3) && start_list_ports_allowed(0xD4, 5) &&
                    start_list_ports_allowed(0x8B, 1) && !start_list_ports_allowed(0xC0, 4) &&
                    !start_list_ports_allowed(0xD4, 6) && !start_list_ports_allowed(0x87, 1));
    host_expect("and an FM chip's", start_list_ports_allowed(0x388, 4) &&
                                        !start_list_ports_allowed(0x388, 5) &&
                                        !start_list_ports_allowed(0x387, 2));
    build_ioports = NULL;
    build_ioport_count = 0;
}

/* Two regions: one a page, one of more pages than a physical region may have. */
static start_list_error_t read_paddrs(const TestPaddr *paddrs, uint32_t count, StartList *list)
{
    static const uint32_t regions[2] = {16, START_LIST_PHYSICAL_PAGES_MAX + 1};
    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};

    build_regions = regions;
    build_region_count = 2;
    build_paddrs = paddrs;
    build_paddr_count = count;

    size_t size = build(components, 2, patches, 2, 6);
    start_list_error_t error = start_list_read(bytes, size, list);

    build_regions = NULL;
    build_region_count = 0;
    build_paddrs = NULL;
    build_paddr_count = 0;

    return error;
}

static void test_start_list_reads_paddrs(void)
{
    static const TestPaddr told[2] = {{0, 4, 0, 0x00402100}, {1, 8, 0, 0x00402108}};
    StartList list;
    StartListPaddr paddr;

    host_expect_u32("physical addresses told", read_paddrs(told, 2, &list), StartListOk);
    host_expect_u32("two of them", list.paddrs, 2);
    start_list_paddr(&list, 1, &paddr);
    host_expect("the second's component, region, symbol and length",
                paddr.component == 1 && paddr.region == 0 && paddr.address == 0x00402108 &&
                    paddr.length == 8);
    host_expect("the region told is physical, the other not",
                start_list_region_physical(&list, 0) && !start_list_region_physical(&list, 1));

    static const TestPaddr refused[] = {
        {2, 4, 0, 0x00402100}, /* no such component */
        {0, 4, 2, 0x00402100}, /* no such region */
        {0, 2, 0, 0x00402100}, /* neither four bytes nor eight */
        {0, 4, 0, 0x00300000}, /* below the arena */
        {0, 8, 0, 0x7FFCFFFC}, /* past its end */
        {0, 4, 1, 0x00402100}, /* a region too big to be physical */
    };

    for (uint32_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++) {
        host_expect_u32("a physical address refused", read_paddrs(&refused[i], 1, &list),
                        StartListBadPaddr);
    }
}

static start_list_error_t read_irqs(const TestIrq *irqs, uint32_t count)
{
    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartList list;

    build_irqs = irqs;
    build_irq_count = count;

    size_t size = build(components, 2, patches, 2, 6);
    start_list_error_t error = start_list_read(bytes, size, &list);

    build_irqs = NULL;
    build_irq_count = 0;

    return error;
}

static void test_start_list_reads_irqs(void)
{
    static const TestIrq card = {0, 10, 5, START_LIST_IRQ_EDGE};
    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartList list;
    StartListIrq grant;

    build_irqs = &card;
    build_irq_count = 1;

    size_t size = build(components, 2, patches, 2, 6);

    host_expect_u32("an interrupt given", start_list_read(bytes, size, &list), StartListOk);
    host_expect_u32("one grant", list.irqs, 1);
    start_list_irq(&list, 0, &grant);
    host_expect("its component, channel, line and trigger", grant.component == 0 &&
                                                                grant.id == 10 && grant.line == 5 &&
                                                                grant.flags == START_LIST_IRQ_EDGE);
    build_irqs = NULL;
    build_irq_count = 0;

    static const TestIrq refused[] = {
        {0, 10, 1, START_LIST_IRQ_EDGE},  /* the keyboard's line */
        {0, 10, 16, START_LIST_IRQ_EDGE}, /* no such line */
        {0, 10, 5, 0},                    /* level-triggered */
        {0, 10, 5, 3},                    /* flags it does not know */
        {2, 10, 5, START_LIST_IRQ_EDGE},  /* no such component */
        {0, 62, 5, START_LIST_IRQ_EDGE},  /* an id past 61 */
    };

    for (uint32_t i = 0; i < sizeof(refused) / sizeof(refused[0]); i++) {
        host_expect_u32("an interrupt refused", read_irqs(&refused[i], 1), StartListBadIrq);
    }

    static const TestIrq twice[2] = {{0, 10, 5, START_LIST_IRQ_EDGE},
                                     {1, 11, 5, START_LIST_IRQ_EDGE}};

    host_expect_u32("a line given twice", read_irqs(twice, 2), StartListBadIrq);

    static const TestChannel channel = {0, 10, 1, 0, START_LIST_FIRST_NOTIFIES};

    build_channels = &channel;
    build_channel_count = 1;
    host_expect_u32("an id a channel of its uses", read_irqs(&card, 1), StartListBadIrq);
    build_channels = NULL;
    build_channel_count = 0;

    host_expect("the Sound Blaster 16's line and the IDE channels', no other",
                start_list_irq_allowed(5) && start_list_irq_allowed(14) &&
                    start_list_irq_allowed(15) && !start_list_irq_allowed(0) &&
                    !start_list_irq_allowed(7) && !start_list_irq_allowed(13));
}

static start_list_error_t read_pci(const TestPciIoport *grants, uint32_t count)
{
    static const TestIoport fixed[1] = {{0, 0, 0x1F0, 8}};
    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartList list;
    start_list_error_t error;

    build_ioports = fixed;
    build_ioport_count = 1;
    build_pci = grants;
    build_pci_count = count;
    error = start_list_read(bytes, build(components, 2, patches, 2, 6), &list);
    build_ioports = NULL;
    build_ioport_count = 0;
    build_pci = NULL;
    build_pci_count = 0;

    return error;
}

/*
 * PCI port grants (ADR-571): read back as written, and refused when no
 * kernel could resolve them, whatever the machine: an unknown component or
 * register, too many ports or none, ports past the I/O space, flags it does
 * not know, a symbol outside the arena, an id another grant of its
 * component uses.
 */
static void test_start_list_reads_pci_ioports(void)
{
    static const TestPciIoport ide = {
        0, 2, 4,         START_LIST_PCI_BUS_MASTER, 0x01, 0x01, 0x80, 0x81, 0xFFFF, 0xFFFF,
        0, 8, 0x00402000};
    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartList list;
    StartListPciIoport grant;

    build_pci = &ide;
    build_pci_count = 1;
    host_expect_u32("a PCI grant read",
                    start_list_read(bytes, build(components, 2, patches, 2, 6), &list),
                    StartListOk);
    build_pci = NULL;
    build_pci_count = 0;
    host_expect_u32("one PCI grant", list.pci_ioports, 1);
    start_list_pci_ioport(&list, 0, &grant);
    host_expect("its fields",
                grant.component == 0 && grant.id == 2 && grant.bar == 4 &&
                    grant.flags == START_LIST_PCI_BUS_MASTER && grant.class_code == 0x01 &&
                    grant.subclass == 0x01 && grant.prog_if == 0x80 && grant.prog_if_mask == 0x81 &&
                    grant.vendor == 0xFFFF && grant.device_id == 0xFFFF && grant.offset == 0 &&
                    grant.size == 8 && grant.address == 0x00402000);

    TestPciIoport refused[9];

    for (uint32_t i = 0; i < 9; i++) {
        refused[i] = ide;
    }
    refused[0].component = 2;
    refused[1].id = 62;
    refused[2].bar = 6;
    refused[3].size = 0;
    refused[4].size = START_LIST_PCI_PORTS_MAX + 1;
    refused[5].offset = 0xFFFC;
    refused[6].flags = 0x4;
    refused[7].address = 0x1000;
    refused[8].id = 0; /* the fixed ports' id */
    for (uint32_t i = 0; i < 9; i++) {
        host_expect_u32("a PCI grant refused", read_pci(&refused[i], 1), StartListBadPciIoport);
    }

    TestPciIoport twice[2] = {ide, ide};

    host_expect_u32("an id twice in a component", read_pci(twice, 2), StartListBadPciIoport);
    twice[1].component = 1;
    host_expect_u32("the same id in another component", read_pci(twice, 2), StartListOk);
    refused[0] = ide;
    refused[0].address = 0;
    host_expect_u32("no symbol", read_pci(&refused[0], 1), StartListOk);
}

/* Two port grants of the server's and one of the client's, and an ISA line of each. */
static start_list_error_t read_pci_irqs(const TestPciIrq *irqs, uint32_t count, StartList *list)
{
    static const TestPciIoport cards[3] = {
        {0, 2, 0, 0, 0x02, 0x00, 0, 0, 0x10EC, 0x8139, 0, 256, 0},
        {0, 3, 0, 0, 0x02, 0x00, 0, 0, 0x10EC, 0x8029, 0, 32, 0},
        {1, 2, 0, 0, 0x02, 0x00, 0, 0, 0x10EC, 0x8029, 0, 32, 0}};
    static const TestIrq fixed[2] = {{0, 10, 5, START_LIST_IRQ_EDGE},
                                     {1, 11, 14, START_LIST_IRQ_EDGE}};
    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};
    start_list_error_t error;

    build_pci = cards;
    build_pci_count = 3;
    build_irqs = fixed;
    build_irq_count = 2;
    build_pci_irqs = irqs;
    build_pci_irq_count = count;
    error = start_list_read(bytes, build(components, 2, patches, 2, 6), list);
    build_pci = NULL;
    build_pci_count = 0;
    build_irqs = NULL;
    build_irq_count = 0;
    build_pci_irqs = NULL;
    build_pci_irq_count = 0;

    return error;
}

/*
 * PCI interrupts (ADR-690): read back as written, and refused where no
 * kernel could give them: a component, a port grant or a flag that does not
 * exist, another component's port grant, a symbol not whole inside the
 * arena, a channel id its component uses, a port grant named twice.
 */
static void test_start_list_reads_pci_irqs(void)
{
    static const TestPciIrq card = {0, 4, 1, START_LIST_PCI_IRQ_WIDE_SYMBOL, 0x00402000};
    StartList list;
    StartListPciIrq grant;

    host_expect_u32("a PCI interrupt read", read_pci_irqs(&card, 1, &list), StartListOk);
    host_expect_u32("one PCI interrupt", list.pci_irqs, 1);
    start_list_pci_irq(&list, 0, &grant);
    host_expect("a PCI interrupt's fields",
                grant.component == 0 && grant.id == 4 && grant.pci_ioport == 1 &&
                    grant.flags == START_LIST_PCI_IRQ_WIDE_SYMBOL && grant.address == 0x00402000);
    host_expect_u32("the ISA lines beside it", start_list_irq_lines(&list), 0x4020);

    TestPciIrq refused[9];

    for (uint32_t i = 0; i < 9; i++) {
        refused[i] = card;
    }
    refused[0].component = 2;
    refused[1].id = 62;
    refused[2].pci_ioport = 3;
    refused[3].pci_ioport = 2; /* the client's */
    refused[4].flags = 0x2;
    refused[5].address = 0x1000;
    refused[6].address = COMPONENT_ARENA_END - 4U;
    refused[7].address = COMPONENT_ARENA_END;
    refused[8].id = 10; /* the server's ISA line's */
    for (uint32_t i = 0; i < 9; i++) {
        host_expect_u32("a PCI interrupt refused", read_pci_irqs(&refused[i], 1, &list),
                        StartListBadPciIrq);
    }

    TestPciIrq accepted = card;

    accepted.flags = 0;
    accepted.address = COMPONENT_ARENA_END - 4U;
    host_expect_u32("a symbol of four bytes at the arena's end", read_pci_irqs(&accepted, 1, &list),
                    StartListOk);
    accepted.address = 0;
    host_expect_u32("a line written nowhere", read_pci_irqs(&accepted, 1, &list), StartListOk);
    accepted.id = 3;
    host_expect_u32("a port grant's id for a channel", read_pci_irqs(&accepted, 1, &list),
                    StartListOk);

    TestPciIrq both[2] = {card, card};

    both[1].id = 5;
    host_expect_u32("a port grant named twice", read_pci_irqs(both, 2, &list), StartListBadPciIrq);
    both[1].id = 4;
    both[1].pci_ioport = 0;
    host_expect_u32("a PCI interrupt's id twice", read_pci_irqs(both, 2, &list),
                    StartListBadPciIrq);
    both[1].component = 1;
    both[1].pci_ioport = 2;
    host_expect_u32("the same id in the client", read_pci_irqs(both, 2, &list), StartListOk);

    static const TestChannel channel = {0, 4, 1, 0, START_LIST_FIRST_NOTIFIES};

    build_channels = &channel;
    build_channel_count = 1;
    host_expect_u32("a PCI interrupt on a channel's id", read_pci_irqs(&card, 1, &list),
                    StartListBadPciIrq);
    build_channels = NULL;
    build_channel_count = 0;
}

static void test_start_list_names_errors(void)
{
    for (int error = StartListTruncated; error <= StartListBadPciIrq; error++) {
        host_expect("every refusal has its words",
                    strcmp(start_list_error_text((start_list_error_t) error), "unknown") != 0);
    }
}

/* Which places a restart's set holds, as one bit each. */
static uint32_t callers_of(const StartList *list, uint32_t index)
{
    bool members[START_LIST_COMPONENTS_MAX];
    uint32_t bits = 0;

    start_list_callers(list, index, members);
    for (uint32_t i = 0; i < START_LIST_COMPONENTS_MAX; i++) {
        bits |= members[i] ? 1U << i : 0U;
    }

    return bits;
}

/*
 * A block driver (0), a file server calling it (1), a client calling the
 * file server (2), a component that only notifies the file server (3), and
 * one at a channel's second end calling the driver (4).
 */
static void test_start_list_callers(void)
{
    static const TestChannel channels[4] = {{1, 0, 0, 0, START_LIST_FIRST_CALLS},
                                            {2, 0, 1, 1, START_LIST_FIRST_CALLS},
                                            {3, 0, 1, 2, START_LIST_FIRST_NOTIFIES},
                                            {0, 1, 4, 0, START_LIST_SECOND_CALLS}};
    TestComponent components[5] = {server, server, client, client, client};
    TestPatch patches[1] = {name_patch};
    StartList list;

    components[0].name = "driver";
    components[1].name = "files";
    components[1].priority = 150;
    components[1].patches = 0;
    components[2].patches = 0;
    components[3].name = "notifier";
    components[3].patches = 0;
    components[4].name = "other";
    components[4].priority = 90;
    components[4].patches = 0;
    build_channels = channels;
    build_channel_count = 4;

    size_t size = build(components, 5, patches, 1, 4);

    host_expect_u32("a list of callers is read", start_list_read(bytes, size, &list), StartListOk);
    host_expect_u32("the driver's restart takes every caller, however far", callers_of(&list, 0),
                    0x17);
    host_expect_u32("the file server's, its client", callers_of(&list, 1), 0x06);
    host_expect_u32("a component nobody calls goes alone", callers_of(&list, 2), 0x04);
    host_expect_u32("a notification is no call", callers_of(&list, 3), 0x08);
    host_expect_u32("a caller at the second end", callers_of(&list, 4), 0x10);
    build_channels = NULL;
    build_channel_count = 0;
}

static bool port_open(const uint8_t map[START_LIST_IO_MAP_BYTES], uint32_t port)
{
    return (map[port / 8U] & (1U << (port % 8U))) == 0;
}

/*
 * The BIOS's grants (ADR-401): one component of a list at most, and the
 * unowned ports only with the megabyte; its map every port below 0x400 but
 * the kernel's and another component's, the other component's its own alone.
 */
static void test_start_list_reads_bios(void)
{
    static const TestIoport sound[1] = {{1, 0, 0x220, 16}};
    TestComponent components[2] = {server, client};
    TestPatch patches[2] = {name_patch, other_patch};
    StartList list;
    StartListComponent entry;
    uint8_t map[START_LIST_IO_MAP_BYTES];
    size_t size;

    components[0].flags = START_LIST_BIOS | START_LIST_UNOWNED_PORTS;
    build_ioports = sound;
    build_ioport_count = 1;
    size = build(components, 2, patches, 2, 6);
    host_expect_u32("the BIOS given", start_list_read(bytes, size, &list), StartListOk);
    start_list_component(&list, 0, &entry);
    host_expect_u32("its flags", entry.flags, START_LIST_BIOS | START_LIST_UNOWNED_PORTS);

    host_expect("the unowned ports, some open", start_list_port_map(&list, 0, map));
    host_expect("the video card's open", port_open(map, 0x3C0) && port_open(map, 0x3DA) &&
                                             port_open(map, 0x1CE) && port_open(map, 0x1CF));
    host_expect("port B and the POST port open", port_open(map, 0x61) && port_open(map, 0x80));
    host_expect("another component's closed",
                !port_open(map, 0x220) && !port_open(map, 0x22F) && port_open(map, 0x230));
    host_expect("the BIOS's map below 0x400 alone, PCI's configuration ports the kernel's",
                START_LIST_IO_MAP_BYTES * 8U == 0x400U && start_list_port_kernels(0xCF8) &&
                    start_list_port_kernels(0xCFF) && !start_list_port_kernels(0xD00));
    host_expect("the interrupt controllers' edge/level registers the kernel's",
                !start_list_port_kernels(0x4CF) && start_list_port_kernels(0x4D0) &&
                    start_list_port_kernels(0x4D1) && !start_list_port_kernels(0x4D2));
    host_expect("the kernel's closed",
                !port_open(map, 0x00) && !port_open(map, 0x21) && !port_open(map, 0x43) &&
                    !port_open(map, 0x60) && !port_open(map, 0x64) && !port_open(map, 0x71) &&
                    !port_open(map, 0x81) && !port_open(map, 0x8F) && !port_open(map, 0x92) &&
                    !port_open(map, 0xA1) && !port_open(map, 0xC4) && !port_open(map, 0xF4) &&
                    !port_open(map, 0x3F8) && !port_open(map, 0x3FF));
    host_expect("the other's map its own alone",
                start_list_port_map(&list, 1, map) && port_open(map, 0x220) &&
                    !port_open(map, 0x21F) && !port_open(map, 0x3C0));

    build_ioports = NULL;
    build_ioport_count = 0;
    components[0].flags = START_LIST_UNOWNED_PORTS;
    size = build(components, 2, patches, 2, 6);
    host_expect_u32("unowned ports without the BIOS", start_list_read(bytes, size, &list),
                    StartListBadComponent);
    components[0].flags = START_LIST_FRAMEBUFFER;
    size = build(components, 2, patches, 2, 6);
    host_expect_u32("a framebuffer alone", start_list_read(bytes, size, &list), StartListOk);
    components[0].flags = 0x8;
    size = build(components, 2, patches, 2, 6);
    host_expect_u32("a grant unknown", start_list_read(bytes, size, &list), StartListBadComponent);
    components[0].flags = START_LIST_BIOS;
    components[1].flags = START_LIST_BIOS;
    size = build(components, 2, patches, 2, 6);
    host_expect_u32("the BIOS given twice", start_list_read(bytes, size, &list),
                    StartListBadComponent);
    components[1].flags = 0;
    size = build(components, 2, patches, 2, 6);
    host_expect_u32("the BIOS alone", start_list_read(bytes, size, &list), StartListOk);
    host_expect("no ports with it", !start_list_port_map(&list, 0, map) && !port_open(map, 0x3C0));
}

void test_start_list(void)
{
    test_start_list_opens_a_list();
    test_start_list_reads_bios();
    test_start_list_reads_ioports();
    test_start_list_reads_irqs();
    test_start_list_reads_paddrs();
    test_start_list_reads_pci_ioports();
    test_start_list_reads_pci_irqs();
    test_start_list_refuses_structure();
    test_start_list_reads_channels();
    test_start_list_callers();
    test_start_list_reads_maps();
    test_start_list_refuses_components();
    test_start_list_refuses_patches();
    test_start_list_names_errors();
}
