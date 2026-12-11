/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The registry's rules, as Q42SYS and Q58REG saw Windows 95 follow them.
 * Q58REG's limits ran only in a child process, which this system cannot
 * start yet, so they are replayed here from its trace as it stands,
 * w95tests/REF/OSR2/RESULTS/AUTO/Q58REG.TXT: every data size, name length,
 * key total and deep path it tried, and what each was answered.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "registry.h"
#include "registry_records.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q58REG.TXT"

#define REG_BINARY 3U
#define HKCU REGISTRY_CURRENT_USER
#define HKLM REGISTRY_LOCAL_MACHINE

static RegistryKey keys[REGISTRY_KEY_CAPACITY];
static RegistryValue values[REGISTRY_VALUE_CAPACITY];
static uint8_t arena[REGISTRY_ARENA_SIZE];
static Registry registry;
static uint8_t big[66 * 1024];
static char text[512];

/* The kernel takes the registry's frames at boot without zeroing them: so is the arena here. */
static void fresh(void)
{
    memset(arena, 0xA5, sizeof(arena));
    host_expect("made", registry_init(&registry, keys, REGISTRY_KEY_CAPACITY, values,
                                      REGISTRY_VALUE_CAPACITY, arena, sizeof(arena)));
}

static uint32_t open_key(uint32_t parent, const char *path, bool create)
{
    uint32_t handle = 0;

    if (registry_open(&registry, parent, path, create, &handle, NULL) != RegistryOk) {
        return 0;
    }

    return handle;
}

/* Q42SYS registry and Q58REG reopen: one handle per key, counted. */
static void registry_handles_rules(void)
{
    uint32_t key;
    uint32_t again = 0;
    uint32_t reopened = 0;
    bool created = false;

    fresh();
    host_expect("a new key is made", registry_open(&registry, HKCU, "Software\\W95T\\Q42", true,
                                                   &key, &created) == RegistryOk &&
                                         created);
    host_expect("made again, it is the same key, not made",
                registry_open(&registry, HKCU, "Software\\W95T\\Q42", true, &again, &created) ==
                        RegistryOk &&
                    !created && again == key);
    host_expect("opened in any case, still the same",
                registry_open(&registry, HKCU, "SOFTWARE\\w95t\\q42", false, &reopened, NULL) ==
                        RegistryOk &&
                    reopened == key);
    host_expect("high, and none of the predefined", key >= 0x80000100U);

    host_expect("each close counts one", registry_close(&registry, key) == RegistryOk &&
                                             registry_close(&registry, key) == RegistryOk &&
                                             registry_close(&registry, key) == RegistryOk);
    host_expect("then the handle is refused",
                registry_close(&registry, key) == RegistryBadKey &&
                    registry_set(&registry, key, "sz", REG_BINARY, big, 1) == RegistryBadKey &&
                    registry_delete_key(&registry, key, "sub") == RegistryBadKey);
    host_expect("until the key is opened again, which gives the value back",
                open_key(HKCU, "Software\\W95T\\Q42", false) == key);

    /* W1: Acrobat's installer made its key with a backslash after it. */
    host_expect("a backslash at the end ends the path",
                open_key(HKCU, "Software\\W95T\\Q42\\", true) == key &&
                    open_key(HKCU, "Software\\W95T\\Q42\\", false) == key);
    host_expect("a new key made so has no empty name under it",
                registry_open(&registry, HKCU, "Software\\Trailing\\", true, &again, &created) ==
                        RegistryOk &&
                    created && open_key(HKCU, "Software\\Trailing", false) == again);
    host_expect("two at the end, or one inside, are still refused",
                registry_open(&registry, HKCU, "Software\\Two\\\\", true, &again, NULL) ==
                        RegistryBadKey &&
                    registry_open(&registry, HKCU, "Software\\\\Inside", false, &again, NULL) ==
                        RegistryNotFound);

    host_expect("NULL is refused as a key", registry_close(&registry, 0) == RegistryBadKey);
    host_expect("something else as no key",
                registry_close(&registry, 0x00012345U) == RegistryBadHandle &&
                    registry_close(&registry, 0x80000007U) == RegistryBadHandle);
    host_expect("performance data is no key Windows 95 had",
                registry_open(&registry, REGISTRY_PERFORMANCE_DATA, NULL, false, &again, NULL) ==
                    RegistryKeyDeleted);
}

/* Q58REG reopen and alias: the predefined names stand for keys, with handles of their own. */
static void registry_alias_rules(void)
{
    uint32_t user;
    uint32_t classes;

    fresh();
    user = open_key(HKCU, NULL, false);
    host_expect("a root opened with no subkey hands out its key's handle",
                user >= 0x80000100U && open_key(HKCU, "", false) == user &&
                    open_key(REGISTRY_USERS, ".Default", false) == user);

    classes = open_key(HKLM, "SOFTWARE\\Classes", false);
    host_expect("the classes are the machine's",
                classes != 0 && open_key(REGISTRY_CLASSES_ROOT, NULL, false) == classes);
    host_expect("the current configuration is Config\\0001",
                open_key(HKLM, "Config\\0001", false) ==
                    open_key(REGISTRY_CURRENT_CONFIG, NULL, false));
    host_expect("a key made under one name is there under the other",
                open_key(HKCU, "Software\\W95T", true) ==
                    open_key(REGISTRY_USERS, ".Default\\Software\\W95T", false));
    host_expect("a root's own keys cannot be deleted",
                registry_delete_key(&registry, HKLM, "SOFTWARE") != RegistryOk &&
                    registry_delete_key(&registry, REGISTRY_USERS, ".Default") != RegistryOk);
}

/* Q42SYS set, query and enumvalue; Q58REG misc. */
static void registry_value_rules(void)
{
    uint32_t key;
    RegistryValueView view;
    RegistryInfo info;
    const char *name;
    uint32_t length;

    fresh();
    key = open_key(HKCU, "Software\\W95T\\Q42", true);
    open_key(key, "sub", true);
    registry_set(&registry, key, "sz", REGISTRY_TYPE_SZ, (const uint8_t *) "hello", 6);
    registry_set(&registry, key, "dw", 4, (const uint8_t *) "\x78\x56\x34\x12", 4);
    registry_set(&registry, key, "bin", REG_BINARY, (const uint8_t *) "\1\2\3\4\5", 5);
    registry_set(&registry, key, "", REGISTRY_TYPE_SZ, (const uint8_t *) "default", 8);
    host_expect("a string keeps its terminator, whatever length it came with",
                registry_set(&registry, key, "nonul", REGISTRY_TYPE_SZ, (const uint8_t *) "abc",
                             3) == RegistryOk &&
                    registry_query(&registry, key, "nonul", &view) == RegistryOk &&
                    view.data_length == 4 && view.data[3] == '\0');

    host_expect("a value is found in any case",
                registry_query(&registry, key, "SZ", &view) == RegistryOk &&
                    view.type == REGISTRY_TYPE_SZ && view.data_length == 6);
    host_expect("a missing one is not",
                registry_query(&registry, key, "missing", &view) == RegistryNotFound);
    host_expect("listed in the order they were made, the default in its place",
                registry_enum_value(&registry, key, 0, &view) == RegistryOk &&
                    strcmp(view.name, "sz") == 0 &&
                    registry_enum_value(&registry, key, 3, &view) == RegistryOk &&
                    view.name_length == 0 && view.data_length == 8 &&
                    registry_enum_value(&registry, key, 5, &view) == RegistryNoMoreItems);
    host_expect("a listed name ends in a NUL, which RegEnumValueA hands out with it",
                registry_enum_value(&registry, key, 1, &view) == RegistryOk &&
                    view.name_length == 2 && view.name[2] == '\0');
    host_expect("Q42SYS info: the longest subkey counts its terminator, the longest name not",
                registry_info(&registry, key, &info) == RegistryOk && info.subkeys == 1 &&
                    info.longest_subkey == 4 && info.values == 5 && info.longest_value_name == 5 &&
                    info.longest_data == 8);
    host_expect("subkeys listed in order",
                registry_enum_key(&registry, key, 0, &name, &length) == RegistryOk &&
                    strcmp(name, "sub") == 0 && length == 3 &&
                    registry_enum_key(&registry, key, 1, &name, &length) == RegistryNoMoreItems);

    host_expect("the default value deleted reads as an empty string",
                registry_delete_value(&registry, key, "") == RegistryOk &&
                    registry_query(&registry, key, NULL, &view) == RegistryOk &&
                    view.type == REGISTRY_TYPE_SZ && view.data_length == 1);
    host_expect("but is not there to delete again",
                registry_delete_value(&registry, key, "") == RegistryNotFound &&
                    registry_delete_value(&registry, key, NULL) == RegistryNotFound);
    host_expect("a set value keeps its place",
                registry_set(&registry, key, "sz", REG_BINARY, (const uint8_t *) "x", 1) ==
                        RegistryOk &&
                    registry_enum_value(&registry, key, 0, &view) == RegistryOk &&
                    view.data_length == 1 && view.type == REG_BINARY);
}

/* Q42SYS delkey_tree and open_gone; a key deleted while open stays until its last close. */
static void registry_delete_rules(void)
{
    uint32_t key;
    uint32_t deeper;
    uint32_t live;

    fresh();
    live = registry_keys_live(&registry);
    key = open_key(HKCU, "Software\\W95T\\Q42", true);
    deeper = open_key(key, "sub\\deeper", true);
    registry_set(&registry, deeper, "v", REG_BINARY, big, 1000);

    host_expect("a missing key is not found to delete",
                registry_delete_key(&registry, HKCU, "Software\\W95T\\nope") == RegistryNotFound);
    host_expect("a key with subkeys goes whole",
                registry_delete_key(&registry, key, "sub") == RegistryOk &&
                    open_key(key, "sub", false) == 0);
    host_expect("one still open is out of the tree but answers as deleted",
                registry_set(&registry, deeper, "w", REG_BINARY, big, 1) == RegistryKeyDeleted);
    host_expect("and goes at its last close",
                registry_close(&registry, deeper) == RegistryOk &&
                    registry_close(&registry, deeper) == RegistryBadKey);

    registry_close(&registry, key);
    registry_delete_key(&registry, HKCU, "Software\\W95T");
    host_expect("every key made is gone again", registry_keys_live(&registry) == live + 1);
    registry_delete_key(&registry, HKCU, "Software");
    host_expect(
        "and so is all their space: the arena still holds its largest values",
        registry_keys_live(&registry) == live &&
            registry_set(&registry, HKCU, "a", REG_BINARY, big, REGISTRY_DATA_MAX) == RegistryOk &&
            registry_set(&registry, HKCU, "b", REG_BINARY, big, REGISTRY_DATA_MAX) == RegistryOk);
}

/* The lines of Q58REG's trace one kind of limit printed, replayed against the rules here. */
static void registry_limits_from_trace(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");
    char line[256];
    uint32_t base;
    uint32_t replayed = 0;

    host_expect("Q58REG's trace opens", file != NULL);
    if (file == NULL) {
        return;
    }

    fresh();
    base = open_key(HKCU, "Software\\W95T\\Q58\\lim", true);

    while (fgets(line, sizeof(line), file) != NULL) {
        unsigned n;
        unsigned levels;
        unsigned length;
        int answer;
        int queried;
        int opened;
        char label[96];

        if (sscanf(line, "Q58REG|data|n=%u|r=%d|err=%*u|qr=%d", &n, &answer, &queried) == 3) {
            uint32_t key = open_key(base, "s", true);
            RegistryValueView view;

            snprintf(label, sizeof(label), "data of %u bytes", n);
            host_expect_u32(label, (uint32_t) registry_set(&registry, key, "b", REG_BINARY, big, n),
                            (uint32_t) answer);
            host_expect_u32(label, (uint32_t) registry_query(&registry, key, "b", &view),
                            (uint32_t) queried);
            registry_close(&registry, key);
            registry_delete_key(&registry, base, "s");
            replayed++;
        } else if (sscanf(line, "Q58REG|vname|n=%u|r=%d|err=%*u|qr=%d", &n, &answer, &queried) ==
                   3) {
            uint32_t key = open_key(base, "n", true);
            RegistryValueView view;

            memset(text, 'v', n);
            text[n] = '\0';
            snprintf(label, sizeof(label), "a value name of %u", n);
            host_expect_u32(label,
                            (uint32_t) registry_set(&registry, key, text, REGISTRY_TYPE_SZ,
                                                    (const uint8_t *) "x", 2),
                            (uint32_t) answer);
            host_expect_u32(label, (uint32_t) registry_query(&registry, key, text, &view),
                            (uint32_t) queried);
            registry_close(&registry, key);
            registry_delete_key(&registry, base, "n");
            replayed++;
        } else if (sscanf(line, "Q58REG|kname|n=%u|r=%d|err=%*u|disp=%*u|or=%d", &n, &answer,
                          &opened) == 3) {
            uint32_t handle = 0;

            memset(text, 'k', n);
            text[n] = '\0';
            snprintf(label, sizeof(label), "a key name of %u, made", n);
            host_expect_u32(label,
                            (uint32_t) registry_open(&registry, base, text, true, &handle, NULL),
                            (uint32_t) answer);
            if (answer == RegistryOk) {
                registry_close(&registry, handle);
            }
            snprintf(label, sizeof(label), "a key name of %u, opened", n);
            host_expect_u32(label,
                            (uint32_t) registry_open(&registry, base, text, false, &handle, NULL),
                            (uint32_t) opened);
            if (opened == RegistryOk) {
                registry_close(&registry, handle);
                registry_delete_key(&registry, base, text);
            }
            replayed++;
        } else if (sscanf(line, "Q58REG|total|each=%u|ok=%u|r=%d", &n, &length, &answer) == 3) {
            uint32_t key = open_key(base, "tot", true);
            uint32_t count = 0;
            registry_result_t result = RegistryOk;
            char name[3] = {'v', '0', '\0'};

            for (; count < 8; count++) {
                name[1] = (char) ('0' + count);
                result = registry_set(&registry, key, name, REG_BINARY, big, n);
                if (result != RegistryOk) {
                    break;
                }
            }
            host_expect_u32("values of 16000 bytes that fit one key", count, length);
            host_expect_u32("and the answer to the one that did not", (uint32_t) result,
                            (uint32_t) answer);
            registry_close(&registry, key);
            registry_delete_key(&registry, base, "tot");
            replayed++;
        } else if (sscanf(line, "Q58REG|deep|lv=%u|len=%u|r=%d|err=%*u|or=%d", &levels, &length,
                          &answer, &opened) == 4) {
            uint32_t width = (length + 1) / levels - 1;
            uint32_t at = 0;
            uint32_t handle = 0;

            for (uint32_t level = 1; level <= levels; level++) {
                if (level > 1) {
                    text[at++] = '\\';
                }
                text[at++] = 'd';
                text[at++] = (char) ('0' + level / 10);
                text[at++] = (char) ('0' + level % 10);
                for (uint32_t i = 3; i < width; i++) {
                    text[at++] = 'x';
                }
            }
            text[at] = '\0';
            snprintf(label, sizeof(label), "a path of %u levels, %u long", levels, length);
            host_expect_u32(label, at, length);
            host_expect_u32(label,
                            (uint32_t) registry_open(&registry, base, text, true, &handle, NULL),
                            (uint32_t) answer);
            registry_close(&registry, handle);
            host_expect_u32(label,
                            (uint32_t) registry_open(&registry, base, text, false, &handle, NULL),
                            (uint32_t) opened);
            registry_close(&registry, handle);
            text[width] = '\0';
            host_expect(label, registry_delete_key(&registry, base, text) == RegistryOk);
            replayed++;
        }
    }
    fclose(file);

    /* 7 data sizes, 3 value names, 3 key names, the total and 2 paths. */
    host_expect_u32("every limit Q58REG tried", replayed, 16);
}

/* ADR-192: every change under the kept roots moves the generation, nothing else does. */
static void registry_generation_rules(void)
{
    uint32_t start;
    uint32_t key;
    RegistryValueView view;

    fresh();
    start = registry_generation(&registry);
    host_expect("a generation is never 0", start != 0);
    key = open_key(HKLM, "SOFTWARE\\Kept\\Deep", true);
    host_expect_u32("two keys made", registry_generation(&registry), start + 2);
    host_expect("opened", open_key(HKLM, "SOFTWARE\\Kept", false) != 0);
    host_expect_u32("an open moves nothing", registry_generation(&registry), start + 2);
    host_expect("set", registry_set(&registry, key, "v", REG_BINARY, (const uint8_t *) "ab", 2) ==
                           RegistryOk);
    host_expect("set again", registry_set(&registry, key, "v", REG_BINARY, (const uint8_t *) "ab",
                                          2) == RegistryOk);
    host_expect_u32("each set moves it", registry_generation(&registry), start + 4);
    host_expect("read", registry_query(&registry, key, "v", &view) == RegistryOk);
    host_expect_u32("a read moves nothing", registry_generation(&registry), start + 4);
    host_expect("deleted value", registry_delete_value(&registry, key, "v") == RegistryOk);
    host_expect_u32("a value deleted", registry_generation(&registry), start + 5);
    host_expect("not there", registry_delete_value(&registry, key, "v") == RegistryNotFound);
    host_expect_u32("nothing deleted moves nothing", registry_generation(&registry), start + 5);
    host_expect("dyn data", open_key(REGISTRY_DYN_DATA, "PerfStats", true) != 0);
    host_expect_u32("HKEY_DYN_DATA is never kept", registry_generation(&registry), start + 5);
    host_expect("users", open_key(REGISTRY_USERS, "Other", true) != 0);
    host_expect_u32("HKEY_USERS is", registry_generation(&registry), start + 6);
    host_expect("deleted key",
                registry_delete_key(&registry, HKLM, "SOFTWARE\\Kept") == RegistryOk);
    host_expect_u32("a key and its subkey deleted", registry_generation(&registry), start + 7);
}

/* A snapshot copied into memory. */
static uint8_t records[64 * 1024];
static char snapshot_path[REGISTRY_RECORD_PATH_MAX + 1U];
static uint32_t refuse_from;

static bool emit_record(void *context, uint32_t offset, const void *bytes, uint32_t count)
{
    (void) context;
    if (offset + count > refuse_from) {
        return false;
    }
    memcpy(records + offset, bytes, count);

    return true;
}

/* The next record from @p at, its name or path NUL-ended in @p name. */
static const RegistryRecord *next_record(uint32_t *at, uint32_t end, char *name,
                                         const uint8_t **data)
{
    const RegistryRecord *record = (const RegistryRecord *) (records + *at);

    if (*at >= end) {
        return NULL;
    }
    memcpy(name, records + *at + sizeof(*record), record->name_length);
    name[record->name_length] = '\0';
    *data = records + *at + sizeof(*record) + record->name_length;
    *at += REGISTRY_RECORD_BYTES(record->name_length, record->data_length);

    return record;
}

static void expect_key(uint32_t *at, uint32_t end, uint16_t root, const char *path)
{
    char name[REGISTRY_RECORD_PATH_MAX + 1U];
    const uint8_t *data;
    const RegistryRecord *record = next_record(at, end, name, &data);

    host_expect(path, record != NULL && record->kind == REGISTRY_RECORD_KEY &&
                          record->root == root && strcmp(name, path) == 0);
}

static void expect_value(uint32_t *at, uint32_t end, const char *value_name, uint32_t type,
                         const char *bytes, uint32_t length)
{
    char name[REGISTRY_NAME_MAX + 1U];
    const uint8_t *data;
    const RegistryRecord *record = next_record(at, end, name, &data);

    host_expect(value_name, record != NULL && record->kind == REGISTRY_RECORD_VALUE &&
                                strcmp(name, value_name) == 0 && record->type == type &&
                                record->data_length == length && memcmp(data, bytes, length) == 0);
}

/* ADR-192: the kept roots' trees as records, parents first, values after their key. */
static void registry_snapshot_rules(void)
{
    uint32_t key;
    uint32_t size;
    uint32_t at = 0;
    char long_name[200];

    fresh();
    key = open_key(HKLM, "SOFTWARE\\Classes\\txtfile", true);
    host_expect("set", registry_set(&registry, key, "", REGISTRY_TYPE_SZ, (const uint8_t *) "Text",
                                    0) == RegistryOk);
    host_expect("set", registry_set(&registry, key, "n", REG_BINARY, (const uint8_t *) "\1\2", 2) ==
                           RegistryOk);
    host_expect("user", open_key(HKCU, "Control Panel", true) != 0);
    host_expect("dyn", open_key(REGISTRY_DYN_DATA, "Gone", true) != 0);
    key = open_key(HKLM, "", false);
    host_expect("a root's value", registry_set(&registry, key, "top", REG_BINARY,
                                               (const uint8_t *) "t", 1) == RegistryOk);

    refuse_from = 0xFFFFFFFFU;
    size = registry_snapshot(&registry, snapshot_path, 8, emit_record, NULL);
    host_expect("too small: its size, nothing written", size > 8 && records[0] == 0);
    host_expect_u32("the size it said",
                    registry_snapshot(&registry, snapshot_path, size, emit_record, NULL), size);
    expect_key(&at, size, REGISTRY_RECORD_ROOT_MACHINE, "");
    expect_value(&at, size, "top", REG_BINARY, "t", 1);
    expect_key(&at, size, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE");
    expect_key(&at, size, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes");
    expect_key(&at, size, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes\\txtfile");
    expect_value(&at, size, "", REGISTRY_TYPE_SZ, "Text", 5);
    expect_value(&at, size, "n", REG_BINARY, "\1\2", 2);
    expect_key(&at, size, REGISTRY_RECORD_ROOT_MACHINE, "Config");
    expect_key(&at, size, REGISTRY_RECORD_ROOT_MACHINE, "Config\\0001");
    expect_key(&at, size, REGISTRY_RECORD_ROOT_USERS, "");
    expect_key(&at, size, REGISTRY_RECORD_ROOT_USERS, ".Default");
    expect_key(&at, size, REGISTRY_RECORD_ROOT_USERS, ".Default\\Control Panel");
    host_expect_u32("nothing of HKEY_DYN_DATA", at, size);

    refuse_from = 40;
    host_expect_u32("a copy that fails answers 0",
                    registry_snapshot(&registry, snapshot_path, size, emit_record, NULL), 0);

    /* Six names of 199 make a path past 1023: that key and its subkey are left out. */
    fresh();
    memset(long_name, 'x', sizeof(long_name) - 1);
    long_name[sizeof(long_name) - 1] = '\0';
    key = HKLM;
    for (int depth = 0; depth < 7; depth++) {
        key = open_key(key, long_name, true);
        host_expect("deep", key != 0);
    }
    host_expect("a sibling after", open_key(HKLM, "After", true) != 0);
    refuse_from = 0xFFFFFFFFU;
    size = registry_snapshot(&registry, snapshot_path, sizeof(records), emit_record, NULL);
    at = 0;
    expect_key(&at, size, REGISTRY_RECORD_ROOT_MACHINE, "");
    expect_key(&at, size, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE");
    expect_key(&at, size, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes");
    expect_key(&at, size, REGISTRY_RECORD_ROOT_MACHINE, "Config");
    expect_key(&at, size, REGISTRY_RECORD_ROOT_MACHINE, "Config\\0001");
    for (int depth = 0; depth < 5; depth++) {
        char name[REGISTRY_RECORD_PATH_MAX + 1U];
        const uint8_t *data;
        const RegistryRecord *record = next_record(&at, size, name, &data);

        host_expect_u32("deep paths", record != NULL ? record->name_length : 0,
                        (uint32_t) (199 * (depth + 1) + depth));
    }
    expect_key(&at, size, REGISTRY_RECORD_ROOT_MACHINE, "After");
}

/* A REGEDIT4 file of two thousand keys, two values each, imported whole (REGEDIT on hand.shell). */
static void registry_room_rules(void)
{
    char path[48];
    uint32_t key = 0;
    bool made = true;
    RegistryValueView value;

    fresh();
    for (uint32_t index = 0; index < 2000U && made; index++) {
        uint8_t data[4] = {(uint8_t) index, (uint8_t) (index >> 8), 0, 0};

        snprintf(path, sizeof(path), "Software\\Import\\K%04u", (unsigned) index);
        made = registry_open(&registry, HKCU, path, true, &key, NULL) == RegistryOk &&
               registry_set(&registry, key, "a", REG_BINARY, data, sizeof(data)) == RegistryOk &&
               registry_set(&registry, key, "b", REG_BINARY, data, sizeof(data)) == RegistryOk &&
               registry_close(&registry, key) == RegistryOk;
    }
    host_expect("two thousand keys and four thousand values are made", made);
    key = open_key(HKCU, "Software\\Import\\K1999", false);
    host_expect("the last is read back",
                key != 0 && registry_query(&registry, key, "b", &value) == RegistryOk &&
                    value.data_length == 4 && value.data[0] == (uint8_t) 1999 &&
                    value.data[1] == (uint8_t) (1999 >> 8));
}

void test_registry(void)
{
    registry_handles_rules();
    registry_alias_rules();
    registry_value_rules();
    registry_delete_rules();
    registry_limits_from_trace();
    registry_generation_rules();
    registry_snapshot_rules();
    registry_room_rules();
}
