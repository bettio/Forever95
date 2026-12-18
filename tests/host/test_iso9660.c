/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The CD server's ISO 9660 reader (components/cdfs/iso9660.c, ADR-466) on
 * the build's two discs of tests/cds/iso.txt, one with Joliet's long names:
 * the volume, the root's and a folder's entries in their order, names,
 * attributes, sizes and stamps, paths found without case and by 8.3 names,
 * and a disc's damage: a hidden entry, no volume, an unreadable block and a
 * broken record.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "iso9660.h"

#define ISO9660_TEST_STRINGIFY_(text) #text
#define ISO9660_TEST_STRINGIFY(text) ISO9660_TEST_STRINGIFY_(text)
#define ISO9660_TEST_DISCS ISO9660_TEST_STRINGIFY(FOREVER95_CDS_DIR) "/"

/* The stamps tests/cds/iso.txt gives, as FAT keeps them. */
#define ISO9660_TEST_README_DATE ((15U << 9) | (8U << 5) | 24U)
#define ISO9660_TEST_README_TIME ((12U << 11) | (0U << 5) | 5U)
#define ISO9660_TEST_LONG_DATE ((16U << 9) | (2U << 5) | 29U)
#define ISO9660_TEST_LONG_TIME ((23U << 11) | (59U << 5) | 29U)
#define ISO9660_TEST_LAST_DATE ((19U << 9) | (12U << 5) | 31U)

typedef struct
{
    uint8_t *bytes;
    size_t size;
    bool broken;
} Iso9660TestDisc;

static uint8_t iso9660_test_scratch[ISO9660_BLOCK_SIZE];

static bool iso9660_test_read(void *context, uint32_t number, uint8_t *block)
{
    const Iso9660TestDisc *disc = context;

    if (disc->broken || (size_t) (number + 1U) * ISO9660_BLOCK_SIZE > disc->size) {
        return false;
    }
    memcpy(block, disc->bytes + (size_t) number * ISO9660_BLOCK_SIZE, ISO9660_BLOCK_SIZE);

    return true;
}

static bool iso9660_test_load(const char *name, Iso9660TestDisc *disc)
{
    char path[512];
    FILE *file;
    long size;

    snprintf(path, sizeof(path), "%s%s", ISO9660_TEST_DISCS, name);
    file = fopen(path, "rb");
    memset(disc, 0, sizeof(*disc));
    if (file == NULL) {
        host_expect(name, false);
        return false;
    }
    fseek(file, 0, SEEK_END);
    size = ftell(file);
    fseek(file, 0, SEEK_SET);
    disc->bytes = malloc((size_t) size);
    disc->size = (size_t) size;
    if (disc->bytes == NULL || fread(disc->bytes, 1, disc->size, file) != disc->size) {
        host_expect(name, false);
        fclose(file);
        return false;
    }
    fclose(file);

    return true;
}

static iso9660_result_t iso9660_test_mount(Iso9660TestDisc *disc, Iso9660Volume *volume)
{
    return iso9660_mount(iso9660_test_read, disc, iso9660_test_scratch, volume);
}

static iso9660_result_t iso9660_test_find(Iso9660TestDisc *disc, const Iso9660Volume *volume,
                                          const char *path, Iso9660Entry *entry)
{
    return iso9660_find(iso9660_test_read, disc, iso9660_test_scratch, volume, path, entry);
}

/* A directory's entries, their names joined by '|', and how many. */
static uint32_t iso9660_test_list(Iso9660TestDisc *disc, const Iso9660Directory *directory,
                                  char *names, size_t size)
{
    Iso9660Entry entry;
    uint32_t offset = 0;
    uint32_t count = 0;

    names[0] = '\0';
    while (iso9660_next(iso9660_test_read, disc, iso9660_test_scratch, directory, &offset,
                        &entry) == Iso9660Found) {
        if (count != 0) {
            strncat(names, "|", size - strlen(names) - 1U);
        }
        strncat(names, entry.name, size - strlen(names) - 1U);
        count++;
    }

    return count;
}

/* The primary descriptor's bytes summed four apart, as the reader's serial is. */
static uint32_t iso9660_test_serial(const Iso9660TestDisc *disc)
{
    uint8_t sums[4] = {0, 0, 0, 0};
    const uint8_t *descriptor = disc->bytes + 16U * ISO9660_BLOCK_SIZE;

    for (uint32_t i = 0; i < ISO9660_BLOCK_SIZE; i++) {
        sums[i % 4U] = (uint8_t) (sums[i % 4U] + descriptor[i]);
    }

    return ((uint32_t) sums[3] << 24) | ((uint32_t) sums[2] << 16) | ((uint32_t) sums[1] << 8) |
           sums[0];
}

static void iso9660_test_plain(void)
{
    Iso9660TestDisc disc;
    Iso9660Volume volume;
    Iso9660Entry entry;
    char names[256];

    if (!iso9660_test_load("iso_plain.ISO", &disc)) {
        return;
    }
    host_expect("plain: mounted", iso9660_test_mount(&disc, &volume) == Iso9660Found);
    host_expect_string("plain: label", volume.label, "ISOTEST");
    host_expect_u32("plain: blocks", volume.blocks, (uint32_t) (disc.size / ISO9660_BLOCK_SIZE));
    host_expect("plain: ISO 9660's names", !volume.root.joliet);
    host_expect_u32("plain: serial", volume.serial, iso9660_test_serial(&disc));

    host_expect_u32("plain: the root's entries",
                    iso9660_test_list(&disc, &volume.root, names, sizeof(names)), 5);
    host_expect_string("plain: the root's names", names, ".|..|A_LONG_F.TXT|DIR|README.TXT");

    host_expect("plain: README.TXT",
                iso9660_test_find(&disc, &volume, "\\README.TXT", &entry) == Iso9660Found);
    host_expect_string("plain: its name", entry.name, "README.TXT");
    host_expect_u32("plain: a file is read only", entry.attributes, ISO9660_ATTRIBUTE_READ_ONLY);
    host_expect_u32("plain: its size", entry.place.size, 100);
    host_expect_u32("plain: its date", entry.dos_date, ISO9660_TEST_README_DATE);
    host_expect_u32("plain: its time", entry.dos_time, ISO9660_TEST_README_TIME);

    host_expect("plain: a path without case, three folders down",
                iso9660_test_find(&disc, &volume, "\\dir\\Sub\\deeper\\last.txt", &entry) ==
                    Iso9660Found);
    host_expect_u32("plain: its size", entry.place.size, 5000);
    host_expect_u32("plain: its date", entry.dos_date, ISO9660_TEST_LAST_DATE);
    host_expect_u32("plain: midnight", entry.dos_time, 0);

    host_expect("plain: a folder",
                iso9660_test_find(&disc, &volume, "DIR\\SUB\\", &entry) == Iso9660Found);
    host_expect_u32("plain: a folder is a directory alone", entry.attributes,
                    ISO9660_ATTRIBUTE_DIRECTORY);
    host_expect_u32("plain: a folder's size is its blocks'", entry.place.size, 2048);
    host_expect_u32("plain: its entries",
                    iso9660_test_list(&disc, &entry.place, names, sizeof(names)), 3);
    host_expect_string("plain: dots first", names, ".|..|DEEPER");

    host_expect("plain: a name in mixed case is recorded in capitals",
                iso9660_test_find(&disc, &volume, "\\DIR\\MIXED.TXT", &entry) == Iso9660Found &&
                    strcmp(entry.name, "MIXED.TXT") == 0);
    host_expect("plain: the root, nameless",
                iso9660_test_find(&disc, &volume, "\\", &entry) == Iso9660Found &&
                    entry.name[0] == '\0' && entry.attributes == ISO9660_ATTRIBUTE_DIRECTORY);
    host_expect("plain: a name not there",
                iso9660_test_find(&disc, &volume, "\\NOTHING", &entry) == Iso9660None);
    host_expect("plain: a path through a file",
                iso9660_test_find(&disc, &volume, "\\README.TXT\\X", &entry) == Iso9660None);
    host_expect("plain: a long name is no name here",
                iso9660_test_find(&disc, &volume, "\\A long file name.txt", &entry) == Iso9660None);

    free(disc.bytes);
}

static void iso9660_test_joliet(void)
{
    Iso9660TestDisc disc;
    Iso9660Volume volume;
    Iso9660Entry entry;
    Iso9660Entry alias;
    char names[256];

    if (!iso9660_test_load("iso_joliet.ISO", &disc)) {
        return;
    }
    host_expect("joliet: mounted", iso9660_test_mount(&disc, &volume) == Iso9660Found);
    host_expect("joliet: Joliet's names", volume.root.joliet && !volume.primary.joliet);
    host_expect_string("joliet: the primary descriptor's label", volume.label, "ISOTEST");

    iso9660_test_list(&disc, &volume.root, names, sizeof(names));
    host_expect_string("joliet: the root's long names", names,
                       ".|..|A long file name.txt|DIR|README.TXT");
    host_expect("joliet: a long name without case",
                iso9660_test_find(&disc, &volume, "\\a LONG file NAME.TXT", &entry) ==
                    Iso9660Found);
    host_expect_string("joliet: as recorded", entry.name, "A long file name.txt");
    host_expect_u32("joliet: its size", entry.place.size, 2049);
    host_expect_u32("joliet: its date", entry.dos_date, ISO9660_TEST_LONG_DATE);
    host_expect_u32("joliet: its time, to the even second", entry.dos_time, ISO9660_TEST_LONG_TIME);
    host_expect("joliet: a name's case kept",
                iso9660_test_find(&disc, &volume, "\\dir\\mixed.txt", &entry) == Iso9660Found &&
                    strcmp(entry.name, "MiXeD.Txt") == 0);
    host_expect("joliet: an 8.3 name found in ISO 9660's tree",
                iso9660_test_find(&disc, &volume, "\\A_LONG_F.TXT", &alias) == Iso9660Found &&
                    strcmp(alias.name, "A_LONG_F.TXT") == 0);
    host_expect("joliet: the same file by both",
                iso9660_test_find(&disc, &volume, "\\A long file name.txt", &entry) ==
                        Iso9660Found &&
                    entry.place.extent == alias.place.extent);

    free(disc.bytes);
}

static void iso9660_test_damage(void)
{
    Iso9660TestDisc disc;
    Iso9660Volume volume;
    Iso9660Entry entry;
    uint8_t *root;
    uint32_t at = 0;

    if (!iso9660_test_load("iso_plain.ISO", &disc)) {
        return;
    }
    host_expect("damage: mounted", iso9660_test_mount(&disc, &volume) == Iso9660Found);

    /* README.TXT's record in the root, its flags marked hidden. */
    root = disc.bytes + (size_t) volume.root.extent * ISO9660_BLOCK_SIZE;
    while (root[at] != 0 && memcmp(&root[at + 33U], "README.TXT", 10) != 0) {
        at += root[at];
    }
    root[at + 25U] |= 0x01U;
    host_expect("damage: hidden",
                iso9660_test_find(&disc, &volume, "\\README.TXT", &entry) == Iso9660Found &&
                    entry.attributes == (ISO9660_ATTRIBUTE_READ_ONLY | ISO9660_ATTRIBUTE_HIDDEN));
    root[at] = 10;
    host_expect("damage: a record too short",
                iso9660_test_find(&disc, &volume, "\\README.TXT", &entry) == Iso9660Failed);

    disc.broken = true;
    host_expect("damage: a block not read", iso9660_test_mount(&disc, &volume) == Iso9660Failed);
    disc.broken = false;
    memset(disc.bytes + 16U * ISO9660_BLOCK_SIZE, 0, ISO9660_BLOCK_SIZE);
    host_expect("damage: no volume", iso9660_test_mount(&disc, &volume) == Iso9660NotIso);

    free(disc.bytes);
}

void test_iso9660(void)
{
    iso9660_test_plain();
    iso9660_test_joliet();
    iso9660_test_damage();
}
