/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "start_list.h"

#define LIST_SIZE 1024U
#define HEADER_SIZE 24U
#define ENTRY_SIZE (2U * COMPONENT_NAME_SIZE + 16U)
#define CHANNEL_SIZE 8U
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

/* The channels the next build writes, which the tests set before building. */
static const TestChannel *build_channels;
static uint32_t build_channel_count;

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
    put_u32(16, patch_count);
    put_u32(20, data_size);
    for (uint32_t i = 0; i < count; i++) {
        size_t entry = HEADER_SIZE + i * ENTRY_SIZE;

        memcpy(bytes + entry, components[i].name, strlen(components[i].name));
        memcpy(bytes + entry + COMPONENT_NAME_SIZE, components[i].image,
               strlen(components[i].image));
        put_u32(entry + 2 * COMPONENT_NAME_SIZE, components[i].priority);
        put_u32(entry + 2 * COMPONENT_NAME_SIZE + 4, components[i].stack_size);
        put_u32(entry + 2 * COMPONENT_NAME_SIZE + 8, components[i].first_patch);
        put_u32(entry + 2 * COMPONENT_NAME_SIZE + 12, components[i].patches);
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
    size_t patches_at = channels_at + build_channel_count * CHANNEL_SIZE;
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

static const TestComponent server = {"server", "server.elf", 200, 0x2000, 0, 1};
static const TestComponent client = {"client", "client.elf", 100, 0x4000, 1, 1};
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
    put_u32(4, 2);
    host_expect_u32("another version", start_list_read(bytes, size, &list), StartListBadVersion);

    size = build(components, 0, patches, 0, 0);
    host_expect_u32("no components", start_list_read(bytes, size, &list), StartListBadCounts);

    size = build(components, 2, patches, 2, 6);
    put_u32(8, START_LIST_COMPONENTS_MAX + 1);
    host_expect_u32("too many components", start_list_read(bytes, size, &list), StartListBadCounts);

    size = build(components, 2, patches, 2, 6);
    put_u32(16, START_LIST_PATCHES_MAX + 1);
    host_expect_u32("too many patches", start_list_read(bytes, size, &list), StartListBadCounts);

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

static void test_start_list_names_errors(void)
{
    for (int error = StartListTruncated; error <= StartListBadPatch; error++) {
        host_expect("every refusal has its words",
                    strcmp(start_list_error_text((start_list_error_t) error), "unknown") != 0);
    }
}

void test_start_list(void)
{
    test_start_list_opens_a_list();
    test_start_list_refuses_structure();
    test_start_list_reads_channels();
    test_start_list_refuses_components();
    test_start_list_refuses_patches();
    test_start_list_names_errors();
}
