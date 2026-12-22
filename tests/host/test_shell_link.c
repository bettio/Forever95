/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "idlist.h"
#include "link_read.h"
#include "link_write.h"

/* The two shortcuts Windows 95 made for PROGMAN's AddItem, as run 10's Q94PM read them. */
/* clang-format off */
static const uint8_t notepad_link[278] = {
    0x4C, 0x00, 0x00, 0x00, 0x01, 0x14, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46, 0x1B, 0x00, 0x00, 0x00,
    0x20, 0x00, 0x00, 0x00, 0x00, 0xDB, 0x2F, 0xF4, 0xAC, 0x91, 0xBB, 0x01,
    0x00, 0x80, 0x84, 0xEB, 0xB8, 0x77, 0xDD, 0x01, 0x00, 0xDB, 0x2F, 0xF4,
    0xAC, 0x91, 0xBB, 0x01, 0x00, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x61, 0x00, 0x14, 0x00, 0x1F, 0x00, 0xE0, 0x4F,
    0xD0, 0x20, 0xEA, 0x3A, 0x69, 0x10, 0xA2, 0xD8, 0x08, 0x00, 0x2B, 0x30,
    0x30, 0x9D, 0x19, 0x00, 0x23, 0x43, 0x3A, 0x5C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x11, 0xEE, 0x17, 0x00, 0x31, 0x00, 0x00, 0x00, 0x00, 0x00, 0x35,
    0x5D, 0xB9, 0x60, 0x10, 0x80, 0x57, 0x69, 0x6E, 0x64, 0x6F, 0x77, 0x73,
    0x00, 0x00, 0x1B, 0x00, 0x32, 0x00, 0x00, 0x86, 0x00, 0x00, 0x18, 0x21,
    0x65, 0x59, 0x20, 0x80, 0x4E, 0x6F, 0x74, 0x65, 0x70, 0x61, 0x64, 0x2E,
    0x65, 0x78, 0x65, 0x00, 0x00, 0x00, 0x00, 0x45, 0x00, 0x00, 0x00, 0x1C,
    0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x2D,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x44, 0x00, 0x00, 0x00, 0x11,
    0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x22, 0x13, 0x55, 0x3D, 0x10,
    0x00, 0x00, 0x00, 0x00, 0x43, 0x3A, 0x5C, 0x57, 0x49, 0x4E, 0x44, 0x4F,
    0x57, 0x53, 0x5C, 0x4E, 0x4F, 0x54, 0x45, 0x50, 0x41, 0x44, 0x2E, 0x45,
    0x58, 0x45, 0x00, 0x00, 0x14, 0x00, 0x2E, 0x2E, 0x5C, 0x2E, 0x2E, 0x5C,
    0x2E, 0x2E, 0x5C, 0x4E, 0x4F, 0x54, 0x45, 0x50, 0x41, 0x44, 0x2E, 0x45,
    0x58, 0x45, 0x0A, 0x00, 0x43, 0x3A, 0x5C, 0x57, 0x49, 0x4E, 0x44, 0x4F,
    0x57, 0x53,
};

static const uint8_t calculator_link[290] = {
    0x4C, 0x00, 0x00, 0x00, 0x01, 0x14, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46, 0x5B, 0x00, 0x00, 0x00,
    0x20, 0x00, 0x00, 0x00, 0x00, 0xDB, 0x2F, 0xF4, 0xAC, 0x91, 0xBB, 0x01,
    0x00, 0x80, 0x84, 0xEB, 0xB8, 0x77, 0xDD, 0x01, 0x00, 0xDB, 0x2F, 0xF4,
    0xAC, 0x91, 0xBB, 0x01, 0x00, 0xE8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x5E, 0x00, 0x14, 0x00, 0x1F, 0x00, 0xE0, 0x4F,
    0xD0, 0x20, 0xEA, 0x3A, 0x69, 0x10, 0xA2, 0xD8, 0x08, 0x00, 0x2B, 0x30,
    0x30, 0x9D, 0x19, 0x00, 0x23, 0x43, 0x3A, 0x5C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x11, 0xEE, 0x17, 0x00, 0x31, 0x00, 0x00, 0x00, 0x00, 0x00, 0x35,
    0x5D, 0xB9, 0x60, 0x10, 0x80, 0x57, 0x69, 0x6E, 0x64, 0x6F, 0x77, 0x73,
    0x00, 0x00, 0x18, 0x00, 0x32, 0x00, 0x00, 0xE8, 0x00, 0x00, 0x18, 0x21,
    0x65, 0x59, 0x20, 0x80, 0x43, 0x61, 0x6C, 0x63, 0x2E, 0x65, 0x78, 0x65,
    0x00, 0x00, 0x00, 0x00, 0x42, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x2D, 0x00, 0x00, 0x00,
    0x73, 0x00, 0x00, 0x18, 0x41, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00, 0x00,
    0x03, 0x00, 0x00, 0x00, 0x22, 0x13, 0x55, 0x3D, 0x10, 0x00, 0x00, 0x00,
    0x00, 0x43, 0x3A, 0x5C, 0x57, 0x49, 0x4E, 0x44, 0x4F, 0x57, 0x53, 0x5C,
    0x43, 0x41, 0x4C, 0x43, 0x2E, 0x45, 0x58, 0x45, 0x00, 0x00, 0x11, 0x00,
    0x2E, 0x2E, 0x5C, 0x2E, 0x2E, 0x5C, 0x2E, 0x2E, 0x5C, 0x43, 0x41, 0x4C,
    0x43, 0x2E, 0x45, 0x58, 0x45, 0x0A, 0x00, 0x43, 0x3A, 0x5C, 0x57, 0x49,
    0x4E, 0x44, 0x4F, 0x57, 0x53, 0x13, 0x00, 0x43, 0x3A, 0x5C, 0x57, 0x49,
    0x4E, 0x44, 0x4F, 0x57, 0x53, 0x5C, 0x43, 0x41, 0x4C, 0x43, 0x2E, 0x45,
    0x58, 0x45,
};

/* Q85SHL2's Q85doc.lnk, which SHAddToRecentDocs made for C:\W95T\TMP\Q85\Q85DOC.TXT (85:84-104). */
static const uint8_t document_link[330] = {
    0x4C, 0x00, 0x00, 0x00, 0x01, 0x14, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46, 0x1B, 0x00, 0x00, 0x00,
    0x20, 0x00, 0x00, 0x00, 0xC0, 0x2A, 0x70, 0x87, 0x43, 0x78, 0xDD, 0x01,
    0x00, 0x80, 0x84, 0xEB, 0xB8, 0x77, 0xDD, 0x01, 0x00, 0xFB, 0x8B, 0x88,
    0x43, 0x78, 0xDD, 0x01, 0x0A, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x83, 0x00, 0x14, 0x00, 0x1F, 0x00, 0xE0, 0x4F,
    0xD0, 0x20, 0xEA, 0x3A, 0x69, 0x10, 0xA2, 0xD8, 0x08, 0x00, 0x2B, 0x30,
    0x30, 0x9D, 0x19, 0x00, 0x23, 0x43, 0x3A, 0x5C, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00, 0x11, 0xEE, 0x14, 0x00, 0x31, 0x00, 0x00, 0x00, 0x00, 0x00, 0x35,
    0x5D, 0xB6, 0x65, 0x10, 0x80, 0x57, 0x39, 0x35, 0x74, 0x00, 0x00, 0x13,
    0x00, 0x31, 0x00, 0x00, 0x00, 0x00, 0x00, 0x73, 0x5D, 0x01, 0x84, 0x10,
    0x80, 0x54, 0x6D, 0x70, 0x00, 0x00, 0x13, 0x00, 0x31, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x73, 0x5D, 0x07, 0x84, 0x10, 0x80, 0x51, 0x38, 0x35, 0x00,
    0x00, 0x1A, 0x00, 0x32, 0x00, 0x0A, 0x00, 0x00, 0x00, 0x73, 0x5D, 0x07,
    0x84, 0x20, 0x80, 0x51, 0x38, 0x35, 0x64, 0x6F, 0x63, 0x2E, 0x74, 0x78,
    0x74, 0x00, 0x00, 0x00, 0x00, 0x49, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00,
    0x00, 0x01, 0x00, 0x00, 0x00, 0x1C, 0x00, 0x00, 0x00, 0x2D, 0x00, 0x00,
    0x00, 0xEE, 0x14, 0x00, 0x31, 0x48, 0x00, 0x00, 0x00, 0x11, 0x00, 0x00,
    0x00, 0x03, 0x00, 0x00, 0x00, 0x22, 0x13, 0x55, 0x3D, 0x10, 0x00, 0x00,
    0x00, 0x00, 0x43, 0x3A, 0x5C, 0x57, 0x39, 0x35, 0x54, 0x5C, 0x54, 0x4D,
    0x50, 0x5C, 0x51, 0x38, 0x35, 0x5C, 0x51, 0x38, 0x35, 0x44, 0x4F, 0x43,
    0x2E, 0x54, 0x58, 0x54, 0x00, 0x00, 0x1D, 0x00, 0x2E, 0x2E, 0x5C, 0x2E,
    0x2E, 0x5C, 0x57, 0x39, 0x35, 0x54, 0x5C, 0x54, 0x4D, 0x50, 0x5C, 0x51,
    0x38, 0x35, 0x5C, 0x51, 0x38, 0x35, 0x44, 0x4F, 0x43, 0x2E, 0x54, 0x58,
    0x54, 0x0F, 0x00, 0x43, 0x3A, 0x5C, 0x57, 0x39, 0x35, 0x54, 0x5C, 0x54,
    0x4D, 0x50, 0x5C, 0x51, 0x38, 0x35,
};
/* clang-format on */

static void test_notepad(void)
{
    ShellLink link;

    host_expect("Notepad's link reads", link_read(notepad_link, sizeof(notepad_link), &link));
    host_expect_string("its target, LinkInfo's path", link.target, "C:\\WINDOWS\\NOTEPAD.EXE");
    host_expect_string("its folder", link.working_directory, "C:\\WINDOWS");
    host_expect_string("no icon of its own", link.icon_file, "");
    host_expect_u32("shown normally", link.show, 1);
}

static void test_calculator(void)
{
    ShellLink link;

    host_expect("the Calculator's reads",
                link_read(calculator_link, sizeof(calculator_link), &link));
    host_expect_string("its target", link.target, "C:\\WINDOWS\\CALC.EXE");
    host_expect_string("its icon file", link.icon_file, "C:\\WINDOWS\\CALC.EXE");
    host_expect_u32("its icon index", (uint32_t) link.icon_index, 0);
}

static void test_refused(void)
{
    ShellLink link;
    uint8_t cut[100];

    memcpy(cut, notepad_link, sizeof(cut));
    host_expect("a link cut short is refused", !link_read(cut, sizeof(cut), &link));
    cut[4] = 0;
    host_expect("another CLSID is refused", !link_read(cut, sizeof(cut), &link));
}

/* A list of entries under a C: with no label, which every list measured is under. */
static uint32_t c_list(const IdListEntry *entries, uint32_t count, uint8_t *out, uint32_t capacity)
{
    uint8_t drive[IDLIST_DRIVE_SIZE];

    idlist_drive_item('c', 3, " (C:)", drive);

    return idlist_build(drive, entries, count, out, capacity);
}

/* The Windows folder and Notepad as Q94PM's links name them. */
static const IdListEntry q94_windows = {"WINDOWS", "", 0, 0x5D35, 0x60B9, 0x10, true};

static void link_times(LinkSpec *spec, uint32_t created_high, uint32_t created_low,
                       uint32_t accessed_high, uint32_t accessed_low, uint32_t written_high,
                       uint32_t written_low)
{
    spec->created[0] = created_low;
    spec->created[1] = created_high;
    spec->accessed[0] = accessed_low;
    spec->accessed[1] = accessed_high;
    spec->written[0] = written_low;
    spec->written[1] = written_high;
}

/* A link to a program in C:\WINDOWS, from Q94PM's folder, as both of its links were made. */
static uint32_t q94_link(const char *target, const IdListEntry *program, const char *icon,
                         uint32_t unused, uint8_t *out, uint32_t capacity)
{
    IdListEntry entries[2] = {q94_windows, *program};
    uint8_t list[256];
    LinkSpec spec;

    memset(&spec, 0, sizeof(spec));
    spec.id_list = list;
    spec.id_list_size = c_list(entries, 2, list, sizeof(list));
    spec.target = target;
    spec.link_folder = "C:\\WINDOWS\\Start Menu\\Programs\\W95T Q94";
    spec.working_directory = "C:\\WINDOWS";
    spec.icon_location = icon;
    spec.show = 1;
    spec.attributes = 0x20;
    spec.size = program->size;
    spec.serial = 0x3D551322;
    spec.unused = unused;
    link_times(&spec, 0x01BB91AC, 0xF42FDB00, 0x01DD77B8, 0xEB848000, 0x01BB91AC, 0xF42FDB00);

    return link_write(&spec, out, capacity);
}

static void test_write_programs(void)
{
    static const IdListEntry notepad = {"NOTEPAD.EXE", "", 0x8600, 0x2118, 0x5965, 0x20, false};
    static const IdListEntry calculator = {"CALC.EXE", "", 0xE800, 0x2118, 0x5965, 0x20, false};
    uint8_t out[512];
    uint32_t size = q94_link("C:\\WINDOWS\\NOTEPAD.EXE", &notepad, NULL, 0, out, sizeof(out));

    host_expect_u32("Notepad's link: its size", size, sizeof(notepad_link));
    host_expect("Notepad's link: Windows 95's bytes",
                size == sizeof(notepad_link) && memcmp(out, notepad_link, size) == 0);
    size = q94_link("C:\\WINDOWS\\CALC.EXE", &calculator, "C:\\WINDOWS\\CALC.EXE", 0x18000073, out,
                    sizeof(out));
    host_expect_u32("the Calculator's link: its size", size, sizeof(calculator_link));
    host_expect("the Calculator's link: Windows 95's bytes",
                size == sizeof(calculator_link) && memcmp(out, calculator_link, size) == 0);
    host_expect_u32("no room, no link",
                    q94_link("C:\\WINDOWS\\NOTEPAD.EXE", &notepad, NULL, 0, out, 200), 0);
}

static void test_write_document(void)
{
    static const IdListEntry entries[4] = {
        {"W95T", "", 0, 0x5D35, 0x65B6, 0x10, true},
        {"TMP", "", 0, 0x5D73, 0x8401, 0x10, true},
        {"Q85", "", 0, 0x5D73, 0x8407, 0x10, true},
        {"Q85DOC.TXT", "", 10, 0x5D73, 0x8407, 0x20, false},
    };
    uint8_t list[256];
    uint8_t out[512];
    LinkSpec spec;

    memset(&spec, 0, sizeof(spec));
    spec.id_list = list;
    spec.id_list_size = c_list(entries, 4, list, sizeof(list));
    host_expect_u32("the document's list: Q85SHL2's 131 bytes", spec.id_list_size, 131);
    spec.target = "C:\\W95T\\TMP\\Q85\\Q85DOC.TXT";
    spec.link_folder = "C:\\WINDOWS\\Recent";
    spec.working_directory = "C:\\W95T\\TMP\\Q85";
    spec.show = 1;
    spec.attributes = 0x20;
    spec.size = 10;
    spec.serial = 0x3D551322;
    spec.unused = 0x310014EE;
    link_times(&spec, 0x01DD7843, 0x87702AC0, 0x01DD77B8, 0xEB848000, 0x01DD7843, 0x888BFB00);

    uint32_t size = link_write(&spec, out, sizeof(out));

    host_expect_u32("the document's link: its size", size, sizeof(document_link));
    host_expect("the document's link: Windows 95's bytes",
                size == sizeof(document_link) && memcmp(out, document_link, size) == 0);
}

/*
 * AddItem's link (98P2:30-45): the command line's rest as arguments, after
 * the working directory and before the icon location (flag 0x20), the
 * show command 7 for "minimized" and hot key 1601 kept as 0x0641.
 */
static void test_write_arguments(void)
{
    static const IdListEntry entries[2] = {
        {"WINDOWS", "", 0, 0x5D35, 0x65B6, 0x10, true},
        {"NOTEPAD.EXE", "", 34304, 0x2165, 0x6000, 0x20, false},
    };
    static const char words[] = "C:\\README.TXT";
    uint8_t list[256];
    uint8_t out[512];
    LinkSpec spec;

    memset(&spec, 0, sizeof(spec));
    spec.id_list = list;
    spec.id_list_size = c_list(entries, 2, list, sizeof(list));
    spec.target = "C:\\WINDOWS\\NOTEPAD.EXE";
    spec.link_folder = "C:\\WINDOWS\\Start Menu\\Programs\\Group";
    spec.working_directory = "C:\\WINDOWS";
    spec.arguments = words;
    spec.icon_location = "C:\\WINDOWS\\NOTEPAD.EXE";
    spec.show = 7;
    spec.hot_key = 0x0641;

    uint32_t size = link_write(&spec, out, sizeof(out));
    uint32_t flags = out[0x14] | (uint32_t) out[0x15] << 8;
    /* The strings' tail: working directory, arguments, icon location, each counted. */
    uint32_t icon_at = size - 2 - 22;
    uint32_t words_at = icon_at - 2 - (sizeof(words) - 1);

    host_expect("an AddItem link is written", size != 0);
    host_expect_u32("arguments and an icon location flagged", flags & 0x60U, 0x60U);
    host_expect_u32("minimized: show 7", out[0x3C], 7);
    host_expect_u32("hot key 1601 kept as 0x0641", out[0x40] | (uint32_t) out[0x41] << 8, 0x0641);
    host_expect("the arguments before the icon location",
                size > words_at + 2 && out[words_at] == sizeof(words) - 1 &&
                    memcmp(out + words_at + 2, words, sizeof(words) - 1) == 0);
}

/*
 * A description, as IShellLinkA's SetDescription gives one (ADR-289; W1's
 * links have none, PROVISIONAL): flagged 04h and counted first among the
 * strings, before the relative path; read back by link_read.
 */
static void test_write_description(void)
{
    static const IdListEntry entries[2] = {
        {"WINDOWS", "", 0, 0x5D35, 0x65B6, 0x10, true},
        {"NOTEPAD.EXE", "", 34304, 0x2165, 0x6000, 0x20, false},
    };
    static const char words[] = "Edits text files";
    uint8_t list[256];
    uint8_t out[512];
    LinkSpec spec;
    ShellLink read;

    memset(&spec, 0, sizeof(spec));
    spec.id_list = list;
    spec.id_list_size = c_list(entries, 2, list, sizeof(list));
    spec.target = "C:\\WINDOWS\\NOTEPAD.EXE";
    spec.link_folder = "C:\\WINDOWS\\Start Menu\\Programs\\Group";
    spec.description = words;
    spec.working_directory = "C:\\WINDOWS";
    spec.show = 1;

    uint32_t size = link_write(&spec, out, sizeof(out));
    uint32_t flags = out[0x14] | (uint32_t) out[0x15] << 8;
    /* After the header, the item ID list and LinkInfo. */
    uint32_t info_at = 0x4CU + 2U + spec.id_list_size;
    uint32_t words_at = info_at + (out[info_at] | (uint32_t) out[info_at + 1] << 8);
    uint32_t relative_at = words_at + 2 + (sizeof(words) - 1);

    host_expect("a link with a description is written", size != 0);
    host_expect_u32("the description flagged 04h", flags, 0x1FU);
    host_expect("the description counted first",
                size > relative_at && out[words_at] == sizeof(words) - 1 &&
                    memcmp(out + words_at + 2, words, sizeof(words) - 1) == 0);
    host_expect("the relative path after it",
                size > relative_at + 2 && out[relative_at] == 20 &&
                    memcmp(out + relative_at + 2, "..\\..\\..\\NOTEPAD.EXE", 20) == 0);
    host_expect("read back", link_read(out, size, &read) && strcmp(read.description, words) == 0 &&
                                 strcmp(read.target, "C:\\WINDOWS\\NOTEPAD.EXE") == 0 &&
                                 strcmp(read.working_directory, "C:\\WINDOWS") == 0);
}

/*
 * No working directory, as an installer's IShellLinkA given an empty one
 * writes it (a game's installer's uninstall link on Windows 95): no 10h flag,
 * and the arguments straight after the relative path.
 */
static void test_write_no_working_directory(void)
{
    static const IdListEntry entries[2] = {
        {"WINDOWS", "", 0, 0x5D35, 0x65B6, 0x10, true},
        {"NOTEPAD.EXE", "", 34304, 0x2165, 0x6000, 0x20, false},
    };
    static const char words[] = "-f";
    uint8_t list[256];
    uint8_t out[512];
    LinkSpec spec;

    memset(&spec, 0, sizeof(spec));
    spec.id_list = list;
    spec.id_list_size = c_list(entries, 2, list, sizeof(list));
    spec.target = "C:\\WINDOWS\\NOTEPAD.EXE";
    spec.link_folder = "C:\\WINDOWS\\Start Menu\\Programs\\Group";
    spec.arguments = words;
    spec.show = 1;

    uint32_t size = link_write(&spec, out, sizeof(out));
    uint32_t flags = out[0x14] | (uint32_t) out[0x15] << 8;
    uint32_t words_at = size - 2 - (sizeof(words) - 1);
    uint32_t relative_at = words_at - 2 - 20;

    host_expect("a link with no working directory is written", size != 0);
    host_expect_u32("no working directory flagged", flags, 0x2BU);
    host_expect("the relative path, then the arguments",
                size > relative_at + 22 && out[relative_at] == 20 &&
                    memcmp(out + relative_at + 2, "..\\..\\..\\NOTEPAD.EXE", 20) == 0 &&
                    out[words_at] == sizeof(words) - 1 &&
                    memcmp(out + words_at + 2, words, sizeof(words) - 1) == 0);
}

static void test_relative(void)
{
    char out[64];

    host_expect("a sibling's file",
                link_relative_path("C:\\A\\B", "C:\\A\\X.EXE", out, sizeof(out)));
    host_expect_string("one level up", out, "..\\X.EXE");
    host_expect("from the root", link_relative_path("C:\\", "C:\\A\\X.EXE", out, sizeof(out)));
    host_expect_string("straight down", out, "A\\X.EXE");
    host_expect(
        "names compared without case",
        link_relative_path("c:\\windows\\Recent", "C:\\WINDOWS\\README.TXT", out, sizeof(out)));
    host_expect_string("the target's spelling kept", out, "..\\README.TXT");
    host_expect("too long is refused",
                !link_relative_path("C:\\A\\B\\C\\D", "C:\\X\\Y.TXT", out, 12));
}

/* Item @p index of a list: what it holds after its fixed part, and its attributes. */
static uint32_t item_attributes(const uint8_t *list, uint32_t index, char *name, size_t size)
{
    while (index-- != 0) {
        list += (uint32_t) list[0] | (uint32_t) list[1] << 8;
    }
    if (!idlist_item_name(list, (uint32_t) list[0] | (uint32_t) list[1] << 8, name, size)) {
        name[0] = '\0';
    }

    return (uint32_t) list[12] | (uint32_t) list[13] << 8;
}

/*
 * How an item keeps its name: one in capitals that is its entry's only one
 * as Explorer shows it, 8000h in its attributes; any other as it is, its
 * alias after it, without that bit (BRX:112-163, 98P2:82-103). A path has
 * the first back in capitals.
 */
static void test_item_names(void)
{
    static const IdListEntry entries[4] = {
        {"W95T", "", 0, 0, 0, 0x10, true},
        {"MiXed", "MIXED", 0, 0, 0, 0x10, true},
        {"Long Folder Name", "LONGFO~1", 0, 0, 0, 0x10, true},
        {"NOTES.TXT", "", 10, 0, 0, 0x20, false},
    };
    uint8_t list[256];
    char name[64];
    char path[64];
    uint32_t size = c_list(entries, 4, list, sizeof(list));

    host_expect_u32("a name in capitals is marked", item_attributes(list, 2, name, sizeof(name)),
                    0x8010);
    host_expect_string("and kept as it is shown", name, "W95t");
    host_expect_u32("a mixed-case one is not", item_attributes(list, 3, name, sizeof(name)),
                    0x0010);
    host_expect_string("and kept as it is", name, "MiXed");
    host_expect_u32("MiXed's item: 26 bytes", list[IDLIST_COMPUTER_SIZE + IDLIST_DRIVE_SIZE + 20],
                    26);
    host_expect_u32("nor is a long one", item_attributes(list, 4, name, sizeof(name)), 0x0010);
    host_expect_string("kept as it is", name, "Long Folder Name");
    host_expect_u32("a file's is marked too", item_attributes(list, 5, name, sizeof(name)), 0x8020);
    host_expect_string("shown", name, "Notes.txt");
    host_expect("their path", idlist_path(list, size, NULL, path, sizeof(path)));
    host_expect_string("each name as it was", path, "C:\\W95T\\MiXed\\Long Folder Name\\NOTES.TXT");

    /* The mark alone says so: a name with no alias and no mark is as it is. */
    list[IDLIST_COMPUTER_SIZE + IDLIST_DRIVE_SIZE + 13] = 0;
    host_expect("the path without the mark", idlist_path(list, size, NULL, path, sizeof(path)));
    host_expect_string("the name as the item has it", path,
                       "C:\\W95t\\MiXed\\Long Folder Name\\NOTES.TXT");
}

/*
 * A drive's item: 23h for a fixed disk and 11h EEh after " (C:)" (Q94PM), a
 * CD-ROM drive's 25h; and the check follows the name (PROVISIONAL but for "
 * (C:)"). Control Panel's item stands in a drive's place, and is no path.
 */
static void test_drive_items(void)
{
    static const uint8_t c_drive[IDLIST_DRIVE_SIZE] = {
        0x19, 0x00, 0x23, 0x43, 0x3A, 0x5C, 0, 0, 0, 0,    0,    0,   0,
        0,    0,    0,    0,    0,    0,    0, 0, 0, 0x00, 0x11, 0xEE};
    uint8_t item[IDLIST_DRIVE_SIZE];
    uint8_t list[64];
    char path[8];

    idlist_drive_item('C', 3, " (C:)", item);
    host_expect("C:'s item: Windows 95's bytes", memcmp(item, c_drive, sizeof(item)) == 0);
    idlist_drive_item('d', 5, "W95tflop (D:)", item);
    host_expect_u32("a CD-ROM drive's kind", item[2], 0x25);
    host_expect_u32("its letter", item[3], 'D');
    host_expect_u32("the check of a name with a label", (uint32_t) item[23] | item[24] << 8,
                    0xD9CD);

    uint32_t size = idlist_build(item, NULL, 0, list, sizeof(list));

    host_expect("a CD-ROM drive's path", idlist_path(list, size, NULL, path, sizeof(path)));
    host_expect_string("is its root", path, "D:\\");
    list[IDLIST_COMPUTER_SIZE + 2] = 0x2E;
    host_expect("Control Panel is no path", !idlist_path(list, size, NULL, path, sizeof(path)));
}

/*
 * A list that begins on the desktop: with nothing, it is the desktop's
 * folder; with a file or a folder, that starts there (Q113PARS, path child).
 */
static void test_desktop_lists(void)
{
    static const IdListEntry entries[2] = {
        {"FOLD", "", 0, 0x5D35, 0x60B9, 0x10, true},
        {"Read me.txt", "README~1.TXT", 120, 0x5D35, 0x60B9, 0x20, false}};
    static const uint8_t nothing[2] = {0, 0};
    uint8_t list[256];
    char path[64];
    uint32_t size = c_list(entries, 2, list, sizeof(list)) - IDLIST_ROOT_SIZE;
    const uint8_t *there = list + IDLIST_ROOT_SIZE;

    host_expect("C:'s list does not begin on the desktop", !idlist_on_desktop(list));
    host_expect("a folder's does", idlist_on_desktop(there));
    host_expect("and so does an empty one", idlist_on_desktop(nothing));
    host_expect("its path", idlist_path(there, size, "C:\\WINDOWS\\DESKTOP", path, sizeof(path)));
    host_expect_string("is under the desktop's folder", path,
                       "C:\\WINDOWS\\DESKTOP\\FOLD\\Read me.txt");
    host_expect("a desktop at a root", idlist_path(there, size, "D:\\", path, sizeof(path)));
    host_expect_string("needs no backslash more", path, "D:\\FOLD\\Read me.txt");
    host_expect("the empty list's path", idlist_path(nothing, 2, "C:\\DESK", path, sizeof(path)));
    host_expect_string("is the desktop's folder", path, "C:\\DESK");
    host_expect("no path without the desktop's",
                !idlist_path(there, size, NULL, path, sizeof(path)));
    host_expect("nor one too long", !idlist_path(there, size, "C:\\WINDOWS\\DESKTOP", path, 35));
    host_expect("My Computer alone has none", !idlist_path(list, 0, NULL, path, sizeof(path)));
}

/* What a list names, and what an item says of its file (ADR-663). */
static void test_places(void)
{
    static const IdListEntry entries[2] = {
        {"FOLD", "", 0, 0x5D35, 0x60B9, 0x10, true},
        {"Read me.txt", "README~1.TXT", 0x12345, 0x5D35, 0x60B9, 0x21, false}};
    static const uint8_t nothing[2] = {0, 0};
    uint8_t list[256];
    IdListEntry entry;
    uint32_t size = c_list(entries, 0, list, sizeof(list));

    host_expect("nothing is the desktop", idlist_place(nothing) == IdListDesktop);
    host_expect("My Computer and C: is a drive", idlist_place(list) == IdListDrive);
    list[IDLIST_COMPUTER_SIZE] = 0;
    list[IDLIST_COMPUTER_SIZE + 1] = 0;
    host_expect("alone it is My Computer", idlist_place(list) == IdListComputer);
    list[4]++;
    host_expect("another item of its size is not", idlist_place(list) == IdListOther);

    size = c_list(entries, 1, list, sizeof(list));
    host_expect("a folder on C:", idlist_place(list) == IdListFolder);
    host_expect("the same on the desktop", idlist_place(list + IDLIST_ROOT_SIZE) == IdListFolder);
    host_expect("no list begins with a drive",
                idlist_place(list + IDLIST_COMPUTER_SIZE) == IdListOther);
    size = c_list(entries, 2, list, sizeof(list));
    host_expect("a file in it", size != 0 && idlist_place(list) == IdListFile);

    const uint8_t *file = list + IDLIST_ROOT_SIZE;

    host_expect("the folder's item is read", idlist_read_entry(file, &entry));
    host_expect_string("as it is shown", entry.name, "Fold");
    host_expect_string("with no alias", entry.alias, "");
    host_expect_u32("its attributes without the item's own bit", entry.attributes, 0x10);
    host_expect("a folder", entry.folder);
    file += file[0];
    host_expect("the file's item is read", idlist_read_entry(file, &entry));
    host_expect_string("its name", entry.name, "Read me.txt");
    host_expect_string("its alias", entry.alias, "README~1.TXT");
    host_expect_u32("its size", entry.size, 0x12345);
    host_expect_u32("its date", entry.date, 0x5D35);
    host_expect_u32("its time", entry.time, 0x60B9);
    host_expect_u32("its attributes", entry.attributes, 0x21);
    host_expect("no folder", !entry.folder);

    host_expect("My Computer's item is none", !idlist_read_entry(list, &entry));
    memset(list + IDLIST_ROOT_SIZE + 14, 'x', list[IDLIST_ROOT_SIZE] - 14U);
    host_expect("nor one whose name has no end",
                !idlist_read_entry(list + IDLIST_ROOT_SIZE, &entry));
}

/* The order of two single items, each a file or a folder of its own. */
static int32_t order_of(const IdListEntry *first, const IdListEntry *second, uint32_t by)
{
    uint8_t lists[2][128];

    if (c_list(first, 1, lists[0], sizeof(lists[0])) == 0 ||
        c_list(second, 1, lists[1], sizeof(lists[1])) == 0) {
        return 99;
    }

    return idlist_compare(lists[0] + IDLIST_ROOT_SIZE, lists[1] + IDLIST_ROOT_SIZE, by);
}

/* The orders CompareIDs has: Q113LIST's by name, and the others (PROVISIONAL). */
static void test_orders(void)
{
    static const IdListEntry apple = {"apple.txt", "", 9, 0x5D35, 0x60B9, 0, false};
    static const IdListEntry berry = {"BERRY.TXT", "", 5, 0x5D36, 0x0001, 0, false};
    static const IdListEntry later = {"cherry.txt", "", 9, 0x5D35, 0x60BA, 0, false};
    static const IdListEntry again = {"Apple.TXT", "", 9, 0x5D35, 0x60B9, 0, false};
    static const IdListEntry zebra = {"Zebra", "", 0, 0, 0, 0x10, true};
    const IdListEntry inside[2] = {zebra, apple};
    uint8_t drives[2][96];
    uint8_t list[128];

    host_expect("by name, whatever the case", order_of(&apple, &berry, IDLIST_BY_NAME) < 0);
    host_expect("and the other way", order_of(&berry, &apple, IDLIST_BY_NAME) > 0);
    host_expect("one name in two cases", order_of(&apple, &again, IDLIST_BY_NAME) == 0);
    host_expect("a folder first", order_of(&zebra, &apple, IDLIST_BY_NAME) < 0);
    host_expect("by whatever", order_of(&apple, &zebra, IDLIST_BY_SIZE) > 0);
    host_expect("the smaller first", order_of(&berry, &apple, IDLIST_BY_SIZE) < 0);
    host_expect("alike in size, by name", order_of(&later, &apple, IDLIST_BY_SIZE) > 0);
    host_expect("the newer day first", order_of(&berry, &apple, IDLIST_BY_DATE) < 0);
    host_expect("then the later time", order_of(&later, &apple, IDLIST_BY_DATE) < 0);
    host_expect("alike in date, by name", order_of(&apple, &again, IDLIST_BY_DATE) == 0);

    host_expect("both fit", c_list(inside, 2, list, sizeof(list)) != 0 &&
                                c_list(inside, 1, drives[0], sizeof(drives[0])) != 0);
    host_expect("a folder before what is in it", idlist_compare(drives[0], list, 0) < 0);
    host_expect("which comes after it", idlist_compare(list, drives[0], 0) > 0);
    host_expect("the first items alone but by name",
                idlist_compare(list + IDLIST_ROOT_SIZE, drives[0] + IDLIST_ROOT_SIZE, 4) == 0);

    for (int i = 0; i < 2; i++) {
        memset(drives[i], 0, sizeof(drives[i]));
        idlist_drive_item((char) ('C' + i), 3, " (C:)", drives[i]);
    }
    host_expect("drives by letter", idlist_compare(drives[0], drives[1], 0) < 0);
    host_expect("a drive before a file", idlist_compare(drives[0], list + IDLIST_ROOT_SIZE, 0) < 0);
    host_expect("My Computer before a drive", idlist_compare(list, drives[0], 0) < 0);
    idlist_drive_item('C', 3, "Other (C:)", drives[1]);
    host_expect("one drive under two names", idlist_compare(drives[0], drives[1], 0) != 0);
    idlist_drive_item('C', 5, " (C:)", drives[1]);
    host_expect("one letter, two kinds", idlist_compare(drives[0], drives[1], 0) < 0);
}

/* The lists SHGetSpecialFolderLocation answers with, and the names RecentDocs keeps. */
static void test_idlists(void)
{
    static const IdListEntry recent[2] = {
        {"WINDOWS", "", 0, 0, 0, 0x10, true},
        {"Recent", "RECENT", 0, 0, 0, 0x10, true},
    };
    static const IdListEntry programs[3] = {
        {"WINDOWS", "", 0, 0, 0, 0x10, true},
        {"Start Menu", "STARTM~1", 0, 0, 0, 0x10, true},
        {"Programs", "PROGRAMS", 0, 0, 0, 0x10, true},
    };
    uint8_t list[256];
    char path[64];
    uint32_t items = 0;
    uint32_t size = c_list(recent, 2, list, sizeof(list));

    host_expect_u32("Recent's list: 98 bytes (85:641)", size, 98);
    host_expect_u32("its size read back", idlist_size(list, sizeof(list), &items), 98);
    host_expect_u32("four items", items, 4);
    host_expect("its path", idlist_path(list, size, NULL, path, sizeof(path)));
    host_expect_string("C:\\WINDOWS\\Recent, as found", path, "C:\\WINDOWS\\Recent");
    host_expect_u32("Programs' list: 136 bytes (85:589)", c_list(programs, 3, list, sizeof(list)),
                    136);
    host_expect("a path too long for its room", !idlist_path(list, 136, NULL, path, 20));
    host_expect_u32("a list cut short has no size", idlist_size(list, 100, NULL), 0);

    size = c_list(recent, 0, list, sizeof(list));
    host_expect("the drive alone", idlist_path(list, size, NULL, path, sizeof(path)));
    host_expect_string("is its root", path, "C:\\");

    static const IdListEntry w95t[1] = {{"W95T", "", 0, 0, 0, 0x10, true}};

    size = c_list(w95t, 1, list, sizeof(list));
    host_expect_u32("a folder's list as shown: 67 bytes (98F:69)", size, 67);
    host_expect("its path", idlist_path(list, size, NULL, path, sizeof(path)));
    host_expect_string("an 8.3 name back in capitals (98F:74)", path, "C:\\W95T");

    char name[32];
    uint8_t item[64];

    host_expect_u32("a name item: 26 bytes for Q98d14.lnk (98R kdb)",
                    idlist_name_item("Q98d14.lnk", item, sizeof(item)), 26);
    host_expect_u32("its kind and flag", (uint32_t) item[2] | ((uint32_t) item[3] << 8), 0x8130);
    host_expect("its name read back", idlist_item_name(item, 26, name, sizeof(name)));
    host_expect_string("as written", name, "Q98d14.lnk");

    idlist_shown_name("Q85DOC.TXT", name, sizeof(name));
    host_expect_string("an 8.3 name in capitals is shown small", name, "Q85doc.txt");
    idlist_shown_name("Readme.txt", name, sizeof(name));
    host_expect_string("a name with small letters stays", name, "Readme.txt");
    idlist_shown_name("LONGNAMEX.TXT", name, sizeof(name));
    host_expect_string("a name past 8.3 stays", name, "LONGNAMEX.TXT");
}

void test_shell_link(void)
{
    test_notepad();
    test_calculator();
    test_refused();
    test_write_programs();
    test_write_document();
    test_write_arguments();
    test_write_description();
    test_write_no_working_directory();
    test_relative();
    test_item_names();
    test_drive_items();
    test_desktop_lists();
    test_places();
    test_orders();
    test_idlists();
}
