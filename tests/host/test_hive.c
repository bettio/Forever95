/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INIT.EXE's REGEDIT4 text (programs/init/hive.c, ADR-192): the difference
 * two snapshots of the registry make, each kind of value written as REGEDIT
 * writes it, and the text read back as the keys and values to make and
 * delete, with the lines it refuses.
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "hive.h"

/* A snapshot built by hand, as the kernel's walk would make it. */
typedef struct
{
    uint8_t bytes[8192];
    uint32_t length;
} Snapshot;

static void add(Snapshot *snapshot, uint16_t kind, uint16_t root, const char *name, uint32_t type,
                const void *data, uint32_t data_length)
{
    RegistryRecord record = {.kind = kind,
                             .root = root,
                             .name_length = (uint32_t) strlen(name),
                             .type = type,
                             .data_length = data_length};
    uint32_t at = snapshot->length;

    memset(snapshot->bytes + at, 0, REGISTRY_RECORD_BYTES(record.name_length, data_length));
    memcpy(snapshot->bytes + at, &record, sizeof(record));
    memcpy(snapshot->bytes + at + sizeof(record), name, record.name_length);
    if (data_length != 0) {
        memcpy(snapshot->bytes + at + sizeof(record) + record.name_length, data, data_length);
    }
    snapshot->length += REGISTRY_RECORD_BYTES(record.name_length, data_length);
}

static void key(Snapshot *snapshot, uint16_t root, const char *path)
{
    add(snapshot, REGISTRY_RECORD_KEY, root, path, 0, NULL, 0);
}

static void value(Snapshot *snapshot, const char *name, uint32_t type, const void *data,
                  uint32_t length)
{
    add(snapshot, REGISTRY_RECORD_VALUE, 0, name, type, data, length);
}

/* The defaults as the boot makes them: the roots, their pinned keys, and txtfile. */
static void defaults_of(Snapshot *snapshot)
{
    snapshot->length = 0;
    key(snapshot, REGISTRY_RECORD_ROOT_MACHINE, "");
    key(snapshot, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE");
    key(snapshot, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes");
    key(snapshot, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes\\txtfile");
    value(snapshot, "", 1, "Text Document", 14);
    key(snapshot, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes\\txtfile\\shell");
    key(snapshot, REGISTRY_RECORD_ROOT_MACHINE, "Config");
    key(snapshot, REGISTRY_RECORD_ROOT_MACHINE, "Config\\0001");
    key(snapshot, REGISTRY_RECORD_ROOT_USERS, "");
    key(snapshot, REGISTRY_RECORD_ROOT_USERS, ".Default");
}

static char text[16384];

static uint32_t difference(const Snapshot *base, const Snapshot *live, uint16_t root,
                           uint32_t capacity)
{
    HiveRecords defaults = {.bytes = base->bytes, .length = base->length};
    HiveRecords now = {.bytes = live->bytes, .length = live->length};
    HiveText out = {.bytes = text, .capacity = capacity};

    memset(text, 0, sizeof(text));
    hive_difference(&defaults, &now, root, &out);

    return out.length;
}

static void expect_text(const char *what, uint32_t length, const char *expected)
{
    host_expect_u32(what, length, (uint32_t) strlen(expected));
    host_expect_string(what, text, expected);
}

/* A sink writing down what it was told, one line each, and refusing a key named "refused". */
static char told[4096];
static uint32_t told_length;

static bool told_key(void *context, uint16_t root, const char *path, bool deleted)
{
    (void) context;
    told_length += (uint32_t) snprintf(told + told_length, sizeof(told) - told_length, "%s%u:%s\n",
                                       deleted ? "-" : "", root, path);

    return strcmp(path, "refused") != 0;
}

static bool told_value(void *context, const char *name, uint32_t type, const uint8_t *data,
                       uint32_t length)
{
    (void) context;
    told_length +=
        (uint32_t) snprintf(told + told_length, sizeof(told) - told_length, " %s=", name);
    if (data == NULL) {
        told_length += (uint32_t) snprintf(told + told_length, sizeof(told) - told_length, "-\n");
        return true;
    }
    told_length += (uint32_t) snprintf(told + told_length, sizeof(told) - told_length, "%u:", type);
    for (uint32_t index = 0; index < length; index++) {
        told_length += (uint32_t) snprintf(told + told_length, sizeof(told) - told_length, "%02x",
                                           data[index]);
    }
    told_length += (uint32_t) snprintf(told + told_length, sizeof(told) - told_length, "\n");

    return true;
}

static HiveScratch scratch;

static hive_result_t read_told(const char *file, uint32_t *line)
{
    HiveSink sink = {.context = NULL, .key = told_key, .value = told_value};

    told_length = 0;
    told[0] = '\0';

    return hive_read(file, (uint32_t) strlen(file), &sink, &scratch, line);
}

static void expect_refused(const char *what, const char *file, uint32_t line)
{
    uint32_t at = 0;

    host_expect(what, hive_read(file, (uint32_t) strlen(file), NULL, &scratch, &at) == HiveBadText);
    host_expect_u32(what, at, line);
}

static void test_difference(void)
{
    static Snapshot base;
    static Snapshot live;
    static const uint8_t dword[4] = {0x78, 0x56, 0x34, 0x12};
    static const uint8_t binary[3] = {0x00, 0xAB, 0xFF};

    defaults_of(&base);
    live = base;
    expect_text("the defaults hold nothing", difference(&base, &live, 0, sizeof(text)),
                "REGEDIT4\r\n\r\n");

    /* txtfile deleted with its shell; a key made with every kind of value. */
    live.length = 0;
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "");
    value(&live, "top", 3, binary, 3);
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE");
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes");
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Kept");
    value(&live, "", 1, "say \"hi\" \\ there", 17);
    value(&live, "n", 4, dword, 4);
    value(&live, "b", 3, binary, 3);
    value(&live, "x", 2, "%PATH%", 7);
    value(&live, "lines", 1, "a\r\nb", 5);
    value(&live, "short", 4, dword, 2);
    value(&live, "q\"\\", 1, "", 1);
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "Config");
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "Config\\0001");
    key(&live, REGISTRY_RECORD_ROOT_USERS, "");
    key(&live, REGISTRY_RECORD_ROOT_USERS, ".Default");
    key(&live, REGISTRY_RECORD_ROOT_USERS, ".Default\\Mine");
    value(&live, "v", 4, dword, 4);
    expect_text("the machine's", difference(&base, &live, 0, sizeof(text)),
                "REGEDIT4\r\n\r\n"
                "[-HKEY_LOCAL_MACHINE\\SOFTWARE\\Classes\\txtfile]\r\n\r\n"
                "[HKEY_LOCAL_MACHINE]\r\n"
                "\"top\"=hex:00,ab,ff\r\n\r\n"
                "[HKEY_LOCAL_MACHINE\\SOFTWARE\\Kept]\r\n"
                "@=\"say \\\"hi\\\" \\\\ there\"\r\n"
                "\"n\"=dword:12345678\r\n"
                "\"b\"=hex:00,ab,ff\r\n"
                "\"x\"=hex(2):25,50,41,54,48,25,00\r\n"
                "\"lines\"=hex(1):61,0d,0a,62,00\r\n"
                "\"short\"=hex(4):78,56\r\n"
                "\"q\\\"\\\\\"=\"\"\r\n\r\n");
    expect_text("the users'", difference(&base, &live, 1, sizeof(text)),
                "REGEDIT4\r\n\r\n"
                "[HKEY_USERS\\.Default\\Mine]\r\n"
                "\"v\"=dword:12345678\r\n\r\n");
    host_expect_u32("a short buffer: the length wanted, as much as fits",
                    difference(&base, &live, 1, 12), 62);
    host_expect("cut", memcmp(text, "REGEDIT4\r\n\r\n", 12) == 0 && text[12] == '\0');

    /* A default's value changed and another deleted: only those, under its header. */
    base.length = 0;
    key(&base, REGISTRY_RECORD_ROOT_MACHINE, "");
    key(&base, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE");
    key(&base, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes");
    key(&base, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes\\txtfile");
    value(&base, "", 1, "Text Document", 14);
    value(&base, "gone", 1, "x", 2);
    key(&base, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes\\txtfile\\shell");
    key(&base, REGISTRY_RECORD_ROOT_MACHINE, "Config");
    key(&base, REGISTRY_RECORD_ROOT_MACHINE, "Config\\0001");
    key(&base, REGISTRY_RECORD_ROOT_USERS, "");
    key(&base, REGISTRY_RECORD_ROOT_USERS, ".Default");
    live.length = 0;
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "");
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE");
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes");
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes\\TXTFILE");
    value(&live, "", 1, "Words", 6);
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes\\txtfile\\shell");
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "Config");
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "Config\\0001");
    key(&live, REGISTRY_RECORD_ROOT_USERS, "");
    key(&live, REGISTRY_RECORD_ROOT_USERS, ".Default");
    expect_text("names match whatever their case", difference(&base, &live, 0, sizeof(text)),
                "REGEDIT4\r\n\r\n"
                "[HKEY_LOCAL_MACHINE\\SOFTWARE\\Classes\\TXTFILE]\r\n"
                "@=\"Words\"\r\n"
                "\"gone\"=-\r\n\r\n");
}

static void test_read(void)
{
    uint32_t line = 0;

    host_expect("a whole file", read_told("REGEDIT4\r\n"
                                          "\r\n"
                                          "; a comment\r\n"
                                          "[-HKEY_LOCAL_MACHINE\\SOFTWARE\\Classes\\txtfile]\r\n"
                                          "[HKEY_LOCAL_MACHINE]\r\n"
                                          "\"top\"=hex:00,ab,\\\r\n"
                                          "  ff\r\n"
                                          "[HKEY_CLASSES_ROOT\\.txt]\n"
                                          "@=\"say \\\"hi\\\" \\\\ there\"\n"
                                          "\"n\"=dword:12345678\n"
                                          "\"x\"=hex(2):25,00\n"
                                          "\"none\"=hex:\n"
                                          "\"gone\"=-\n"
                                          "[HKEY_CURRENT_USER\\Mine]\n"
                                          "[HKEY_CURRENT_CONFIG]\n"
                                          "[HKEY_USERS\\.Default]",
                                          &line) == HiveOk);
    host_expect_string("told in order", told,
                       "-0:SOFTWARE\\Classes\\txtfile\n"
                       "0:\n"
                       " top=3:00abff\n"
                       "0:SOFTWARE\\Classes\\.txt\n"
                       " =1:7361792022686922205c20746865726500\n"
                       " n=4:78563412\n"
                       " x=2:2500\n"
                       " none=3:\n"
                       " gone=-\n"
                       "1:.Default\\Mine\n"
                       "0:Config\\0001\n"
                       "1:.Default\n");

    host_expect("a key the sink refuses",
                read_told("REGEDIT4\r\n[HKEY_USERS\\x]\r\n[HKEY_LOCAL_MACHINE\\refused]\r\n",
                          &line) == HiveNotApplied);
    host_expect_u32("at its line", line, 3);

    expect_refused("no REGEDIT4", "[HKEY_USERS\\x]\r\n", 1);
    expect_refused("nothing at all", "", 1);
    expect_refused("REGEDIT5", "REGEDIT5\r\n", 1);
    expect_refused("a root nobody has", "REGEDIT4\r\n\r\n[HKEY_NOWHERE\\x]\r\n", 3);
    expect_refused("an empty part", "REGEDIT4\r\n[HKEY_USERS\\a\\\\b]\r\n", 2);
    expect_refused("a trailing backslash", "REGEDIT4\r\n[HKEY_USERS\\a\\]\r\n", 2);
    expect_refused("a root deleted", "REGEDIT4\r\n[-HKEY_USERS]\r\n", 2);
    expect_refused("a value before any key", "REGEDIT4\r\n@=\"x\"\r\n", 2);
    expect_refused("a value of a deleted key", "REGEDIT4\r\n[-HKEY_USERS\\x]\r\n@=\"x\"\r\n", 3);
    expect_refused("seven digits", "REGEDIT4\r\n[HKEY_USERS\\x]\r\n\"n\"=dword:1234567\r\n", 3);
    expect_refused("a bad pair", "REGEDIT4\r\n[HKEY_USERS\\x]\r\n\"n\"=hex:0g\r\n", 3);
    expect_refused("no closing quote", "REGEDIT4\r\n[HKEY_USERS\\x]\r\n\"n\"=\"open\r\n", 3);
    expect_refused("junk after a value", "REGEDIT4\r\n[HKEY_USERS\\x]\r\n\"n\"=\"v\" x\r\n", 3);
    expect_refused("no '='", "REGEDIT4\r\n[HKEY_USERS\\x]\r\n\"n\" \"v\"\r\n", 3);
    expect_refused("a line that is nothing", "REGEDIT4\r\n[HKEY_USERS\\x]\r\nwhat\r\n", 3);
    expect_refused("a continued list that ends badly",
                   "REGEDIT4\r\n[HKEY_USERS\\x]\r\n\"n\"=hex:01,\\\r\n  zz\r\n", 4);
}

/* What one snapshot's difference says, read back over the defaults, makes the other. */
static void test_round_trip(void)
{
    static Snapshot base;
    static Snapshot live;
    static const uint8_t dword[4] = {1, 0, 0, 0};
    uint32_t line = 0;
    uint32_t length;

    defaults_of(&base);
    live = base;
    live.length = 0;
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "");
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE");
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "SOFTWARE\\Classes");
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "Config");
    key(&live, REGISTRY_RECORD_ROOT_MACHINE, "Config\\0001");
    value(&live, "on", 4, dword, 4);
    length = difference(&base, &live, 0, sizeof(text));
    host_expect("read back", read_told(text, &line) == HiveOk);
    host_expect_u32("all of it", length, (uint32_t) strlen(text));
    host_expect_string("as written", told,
                       "-0:SOFTWARE\\Classes\\txtfile\n"
                       "0:Config\\0001\n"
                       " on=4:01000000\n");
}

void test_hive(void)
{
    test_difference();
    test_read();
    test_round_trip();
}
