/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "bench.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <sys/wait.h>

#include "fat.h"
#include "forever95/block.h"
#include "forever95/fs_server.h"
#include "microkit.h"

/* A disk whose partition starts here, as on a PC. */
#define VOLUME_START 63U
#define RESERVED_16 1U
#define RESERVED_32 32U

/* What the start list gives the server in its component. */
extern uintptr_t requests_at;
extern uintptr_t requests_size;
extern uintptr_t block_window;
uint64_t microkit_pps = 1ULL << FAT_BLOCK_CHANNEL;

static uint8_t window[BLOCK_WINDOW_SIZE];
static FsRegion region;
static uint8_t *disk;
static uint32_t disk_sectors;
static BenchDisk shape;
static uint32_t fat_first;
static uint32_t fat_sectors;
static uint32_t root_first;
static uint32_t data_first;

static uint32_t writes_left;
static bench_end_t ending;
static bool is_cut;
/* How many after the one that ended fail too, with nothing of them on the disk. */
static uint32_t fail_after;
static bool has_ended;
/* Until the one that fails. */
static uint32_t reads_left;
static uint32_t moment;
static uint32_t chance;

static void fail(const char *what)
{
    printf("the bench: %s\n", what);
    exit(3);
}

/* The component's surroundings. */
/* What the server says of itself is of use only to who looks for a fault of the bench. */
void microkit_dbg_putc(int c)
{
    if (getenv("BENCH_SAYS") != NULL) {
        putchar(c);
    }
}

void microkit_dbg_puts(const char *s)
{
    for (; *s != '\0'; s++) {
        microkit_dbg_putc(*s);
    }
}

void microkit_notify(microkit_channel ch)
{
    (void) ch;
}

uint32_t forever95_offer_drive(char letter, FsRegion *offered, uint32_t channel)
{
    (void) letter;
    (void) offered;
    (void) channel;

    return 1;
}

static uint32_t block_answer(uint32_t label)
{
    uint32_t first = microkit_mr_get(0);
    uint32_t count = microkit_mr_get(1);

    switch (label) {
    case BLOCK_INFO:
        microkit_mr_set(0, disk_sectors);
        microkit_mr_set(1, BLOCK_SECTOR_SIZE);
        return BLOCK_OK;
    case BLOCK_SYNC:
        return BLOCK_OK;
    default:
        break;
    }
    if (count == 0 || count > BLOCK_WINDOW_SECTORS || first >= disk_sectors ||
        count > disk_sectors - first) {
        fail("sectors that are not on the disk");
    }

    uint8_t *at = disk + (size_t) first * BLOCK_SECTOR_SIZE;

    if (label == BLOCK_READ) {
        if (reads_left != 0 && --reads_left == 0) {
            return BLOCK_ERROR_IO;
        }
        memcpy(window, at, count * BLOCK_SECTOR_SIZE);
        return BLOCK_OK;
    }
    /* Nothing that is written once the power is gone is on the disk. */
    if (is_cut) {
        return BLOCK_OK;
    }

    if (has_ended && fail_after != 0) {
        fail_after--;
        return BLOCK_ERROR_IO;
    }

    bool last = writes_left != 0 && --writes_left == 0;

    count = last && ending != BenchWriteLies ? count / 2 : count;
    memcpy(at, window, count * BLOCK_SECTOR_SIZE);
    is_cut = last && ending == BenchPowerGoes;
    has_ended = has_ended || last;

    return last && ending != BenchPowerGoes ? BLOCK_ERROR_IO : BLOCK_OK;
}

microkit_msginfo microkit_ppcall(microkit_channel ch, microkit_msginfo msginfo)
{
    (void) ch;

    return microkit_msginfo_new(block_answer(microkit_msginfo_get_label(msginfo)), 2);
}

static uint8_t *sector_at(uint32_t sector)
{
    return disk + (size_t) sector * BLOCK_SECTOR_SIZE;
}

static uint32_t cluster_sector(uint32_t cluster)
{
    return data_first + (cluster - 2) * shape.cluster_sectors;
}

/* The volume, made by hand. */
static void put16(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
}

static void put32(uint8_t *at, uint32_t value)
{
    put16(at, value);
    put16(at + 2, value >> 16);
}

static uint32_t get16(const uint8_t *at)
{
    return at[0] | (uint32_t) at[1] << 8;
}

static uint32_t get32(const uint8_t *at)
{
    return get16(at) | get16(at + 2) << 16;
}

static void format(void)
{
    bool wide = shape.bits == 32;
    uint32_t reserved = wide ? RESERVED_32 : RESERVED_16;
    uint32_t root_sectors = wide ? 0 : shape.root_entries / 16U;

    fat_sectors = ((shape.clusters + 2) * shape.bits / 8U + BLOCK_SECTOR_SIZE) / BLOCK_SECTOR_SIZE;
    fat_first = VOLUME_START + reserved;
    root_first = fat_first + 2 * fat_sectors;
    data_first = root_first + root_sectors;
    disk_sectors = data_first + shape.clusters * shape.cluster_sectors;
    disk = calloc(disk_sectors, BLOCK_SECTOR_SIZE);
    if (disk == NULL) {
        fail("no memory for the disk");
    }

    uint8_t *record = sector_at(0);
    uint8_t *boot = sector_at(VOLUME_START);
    uint8_t *table = sector_at(fat_first);

    record[446] = 0x80;
    record[446 + 4] = wide ? 0x0B : shape.bits == 16 ? 0x06 : 0x01;
    put32(record + 446 + 8, VOLUME_START);
    put32(record + 446 + 12, disk_sectors - VOLUME_START);
    put16(record + 510, 0xAA55);

    memcpy(boot,
           "\xEB\x3C\x90"
           "FOREVER9",
           11);
    put16(boot + 11, BLOCK_SECTOR_SIZE);
    boot[13] = (uint8_t) shape.cluster_sectors;
    put16(boot + 14, reserved);
    boot[16] = 2;
    put16(boot + 17, wide ? 0 : shape.root_entries);
    boot[21] = 0xF8;
    put16(boot + 24, 63);
    put16(boot + 26, 16);
    put32(boot + 28, VOLUME_START);
    /* A small volume has its size in the first of the two fields alone. */
    if (!wide && disk_sectors - VOLUME_START < 0x10000U) {
        put16(boot + 19, disk_sectors - VOLUME_START);
    } else {
        put32(boot + 32, disk_sectors - VOLUME_START);
    }
    if (wide) {
        uint8_t *info = sector_at(VOLUME_START + 1);

        put32(boot + 36, fat_sectors);
        put32(boot + 44, 2);
        put16(boot + 48, 1);
        boot[64] = 0x80;
        boot[66] = 0x29;
        memcpy(boot + 71, "BENCH      FAT32   ", 19);
        put32(info, 0x41615252);
        put32(info + 484, 0x61417272);
        put32(info + 488, 0xFFFFFFFF);
        put32(info + 492, 0xFFFFFFFF);
        put16(info + 510, 0xAA55);
    } else {
        put16(boot + 22, fat_sectors);
        boot[36] = 0x80;
        boot[38] = 0x29;
        memcpy(boot + 43, shape.bits == 16 ? "BENCH      FAT16   " : "BENCH      FAT12   ", 19);
    }
    put16(boot + 510, 0xAA55);

    for (uint32_t copy = 0; copy < 2; copy++, table += fat_sectors * BLOCK_SECTOR_SIZE) {
        memcpy(table,
               wide ? "\xF8\xFF\xFF\x0F\xFF\xFF\xFF\x0F\xFF\xFF\xFF\x0F" : "\xF8\xFF\xFF\xFF",
               wide               ? 12
               : shape.bits == 16 ? 4
                                  : 3);
    }
}

void bench_start(const BenchDisk *asked)
{
    void *page = mmap((void *) (uintptr_t) COMPONENT_PAGE_ADDRESS, 0x1000, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);

    if (page != (void *) (uintptr_t) COMPONENT_PAGE_ADDRESS) {
        fail("no message registers");
    }
    shape = *asked;
    format();
    block_window = (uintptr_t) window;
    requests_at = (uintptr_t) &region;
    requests_size = sizeof(region);
    init();
    if (bench_name(FS_OP_MOUNT, NULL, 0) != 0) {
        fail("its disk cannot be mounted");
    }
}

const FsSlot *bench_ask(const BenchAsk *ask)
{
    FsSlot *slot = &region.slot[0];

    memset(slot, 0xCC, sizeof(*slot) - sizeof(slot->data));
    slot->op = ask->op;
    slot->sequence = moment;
    /* A moment later each time, from a day in 1996 on. */
    slot->dos_date = (uint16_t) (16U << 9 | 5U << 5 | 5U);
    slot->dos_time =
        (uint16_t) (moment / 1800U % 24U << 11 | moment / 30U % 60U << 5 | moment % 30U);
    slot->hundredths = moment % 200U;
    moment++;
    memcpy(slot->arguments, ask->arguments, sizeof(ask->arguments));
    slot->name[0] = '\0';
    slot->name2[0] = '\0';
    if (ask->name != NULL) {
        snprintf(slot->name, sizeof(slot->name), "%s", ask->name);
    }
    if (ask->name2 != NULL) {
        snprintf(slot->name2, sizeof(slot->name2), "%s", ask->name2);
    }
    slot->data_length = ask->length;
    if (ask->length != 0) {
        memcpy(slot->data, ask->data, ask->length);
    }
    slot->state = FS_SLOT_ASKED;
    notified(FAT_KERNEL_CHANNEL);
    if (slot->state != FS_SLOT_ANSWERED) {
        fail("a request without an answer");
    }
    slot->state = FS_SLOT_FREE;

    return slot;
}

uint32_t bench_names(uint32_t op, const char *name, const char *name2, uint32_t argument)
{
    return bench_ask(&(BenchAsk) {.op = op, .name = name, .name2 = name2, .arguments = {argument}})
        ->error;
}

uint32_t bench_name(uint32_t op, const char *name, uint32_t argument)
{
    return bench_names(op, name, NULL, argument);
}

/* Shared with all, so that a file held open by a test can be looked at beside it. */
static uint32_t open_it(const char *name, uint32_t access, uint32_t disposition, uint32_t *open_out,
                        uint32_t *size_out)
{
    const FsSlot *slot =
        bench_ask(&(BenchAsk) {.op = FS_OP_OPEN,
                               .name = name,
                               .arguments = {access, FS_SHARE_READ | FS_SHARE_WRITE, disposition}});

    *open_out = slot->results[0];
    *size_out = slot->results[2];

    return slot->error;
}

uint32_t bench_store(const char *name, const uint8_t *bytes, uint32_t size)
{
    uint32_t open;
    uint32_t had;
    uint32_t error = open_it(name, FS_ACCESS_READ | FS_ACCESS_WRITE, 2, &open, &had);

    if (error != 0) {
        return error;
    }
    for (uint32_t done = 0; error == 0 && done < size;) {
        uint32_t part = size - done < 3000U ? size - done : 3000U;

        error = bench_ask(&(BenchAsk) {.op = FS_OP_WRITE,
                                       .arguments = {open, done, size - done},
                                       .data = bytes + done,
                                       .length = part})
                    ->error;
        done += part;
    }
    (void) bench_ask(&(BenchAsk) {.op = FS_OP_CLOSE, .arguments = {open}});

    return error;
}

uint32_t bench_stretch(const char *name, uint32_t size)
{
    uint32_t open;
    uint32_t had;
    uint32_t error = open_it(name, FS_ACCESS_READ | FS_ACCESS_WRITE, 2, &open, &had);

    if (error == 0) {
        error = bench_ask(&(BenchAsk) {.op = FS_OP_SET_END, .arguments = {open, size}})->error;
        (void) bench_ask(&(BenchAsk) {.op = FS_OP_CLOSE, .arguments = {open}});
    }

    return error;
}

uint32_t bench_free(uint32_t *bytes_out)
{
    const FsSlot *slot = bench_ask(&(BenchAsk) {.op = FS_OP_FREE_SPACE});

    *bytes_out = slot->results[0] * slot->results[1];

    return slot->results[2];
}

uint32_t bench_load(const char *name, uint8_t *bytes, uint32_t *size_out)
{
    uint32_t open;
    uint32_t error = open_it(name, FS_ACCESS_READ, 3, &open, size_out);

    if (error != 0) {
        return error;
    }

    const FsSlot *slot =
        bench_ask(&(BenchAsk) {.op = FS_OP_READ, .arguments = {open, 0, FS_DATA_SIZE}});

    error = slot->error;
    memcpy(bytes, slot->data, slot->data_length);
    if (error == 0 && slot->data_length != *size_out) {
        error = 0xFFFFFFFFU;
    }
    (void) bench_ask(&(BenchAsk) {.op = FS_OP_CLOSE, .arguments = {open}});

    return error;
}

bool bench_list(const char *folder, void (*take)(const FsFindEntry *entry, void *context),
                void *context)
{
    char pattern[FS_NAME_SIZE + 8];
    size_t length = strlen(folder);
    FsFindEntry entry;

    snprintf(pattern, sizeof(pattern), "%s%s*.*", folder, folder[length - 1] == '\\' ? "" : "\\");

    const FsSlot *slot = bench_ask(&(BenchAsk) {.op = FS_OP_FIND_FIRST, .name = pattern});
    uint32_t search = slot->results[0];

    /* Nothing that matches: an empty root, which has no "." either. */
    if (slot->error != 0) {
        return slot->error == 2;
    }
    while (slot->error == 0) {
        memcpy(&entry, slot->data, sizeof(entry));
        if (strcmp(entry.name, ".") != 0 && strcmp(entry.name, "..") != 0) {
            take(&entry, context);
        }
        slot = bench_ask(&(BenchAsk) {.op = FS_OP_FIND_NEXT, .arguments = {search}});
    }

    uint32_t error = slot->error;

    (void) bench_ask(&(BenchAsk) {.op = FS_OP_FIND_CLOSE, .arguments = {search}});

    return error == 18;
}

/* The volume's own state, read from its sectors: nothing of the server's or of FatFs's is used. */
static uint8_t *taken_by;
static const char *fault;

static uint32_t table_entry(uint32_t cluster)
{
    const uint8_t *table = sector_at(fat_first);

    if (shape.bits == 32) {
        return get32(table + 4 * cluster) & 0x0FFFFFFFU;
    }
    if (shape.bits == 16) {
        return get16(table + 2 * cluster);
    }

    uint32_t pair = get16(table + cluster + cluster / 2);

    return cluster % 2 != 0 ? pair >> 4 : pair & 0xFFFU;
}

static bool is_end(uint32_t entry)
{
    return entry >= (shape.bits == 32 ? 0x0FFFFFF8U : shape.bits == 16 ? 0xFFF8U : 0xFF8U);
}

/* A chain's clusters taken; how many they are. */
static const char crossed[] = "a cluster is in two chains, or twice in one";

static uint32_t take_chain(uint32_t cluster)
{
    uint32_t count = 0;

    while (fault == NULL) {
        if (cluster < 2 || cluster >= shape.clusters + 2) {
            fault = "a chain leads off the volume, or into what is free";
        } else if (taken_by[cluster] != 0) {
            fault = crossed;
        } else {
            taken_by[cluster] = 1;
            count++;
            cluster = table_entry(cluster);
            if (is_end(cluster)) {
                break;
            }
        }
    }

    return count;
}

/* A folder's sector: of a FAT12's or FAT16's root by its number, of others by the chain. */
static const uint8_t *folder_sector(uint32_t cluster, uint32_t number)
{
    if (cluster == 0) {
        return number < data_first - root_first ? sector_at(root_first + number) : NULL;
    }
    for (; number >= shape.cluster_sectors; number -= shape.cluster_sectors) {
        cluster = table_entry(cluster);
        if (is_end(cluster)) {
            return NULL;
        }
    }

    return sector_at(cluster_sector(cluster) + number);
}

static void look_at_folder(uint32_t cluster, uint32_t parent, bool is_root)
{
    uint32_t place = 0;
    uint8_t (*aliases)[11] = calloc(4096, 11);
    uint32_t count = 0;
    const uint8_t *sector;

    for (uint32_t number = 0; fault == NULL && (sector = folder_sector(cluster, number)) != NULL;
         number++) {
        for (uint32_t at = 0; at < BLOCK_SECTOR_SIZE; at += 32, place++) {
            const uint8_t *entry = sector + at;
            uint32_t attributes = entry[11];
            uint32_t first = get16(entry + 26) | (shape.bits == 32 ? get16(entry + 20) << 16 : 0);
            uint32_t size = get32(entry + 28);

            if (entry[0] == 0) {
                free(aliases);
                return;
            }
            if (entry[0] == 0xE5 || (attributes & 0x0F) == 0x0F || (attributes & 0x08) != 0) {
                continue;
            }
            if (!is_root && place < 2) {
                uint32_t leads = place == 0 ? cluster : parent;

                if (memcmp(entry, place == 0 ? ".          " : "..         ", 11) != 0 ||
                    first != leads) {
                    fault = "a folder's own \".\" or \"..\" leads elsewhere";
                }
                continue;
            }
            for (uint32_t other = 0; other < count; other++) {
                if (memcmp(aliases[other], entry, 11) == 0) {
                    fault = "two of a folder have one short name";
                }
            }
            if (count < 4096) {
                memcpy(aliases[count++], entry, 11);
            }
            if (fault != NULL) {
                break;
            }
            if ((attributes & 0x10) != 0) {
                (void) take_chain(first);
                if (fault == NULL) {
                    look_at_folder(first, is_root ? 0 : cluster, false);
                }
            } else {
                uint32_t bytes = shape.cluster_sectors * BLOCK_SECTOR_SIZE;
                uint32_t has = first != 0 ? take_chain(first) : 0;

                if (fault == NULL && has != (size + bytes - 1) / bytes) {
                    fault = "a file's chain is not as long as the file";
                }
            }
        }
    }
    free(aliases);
}

const char *bench_fault(void)
{
    uint32_t root = shape.bits == 32 ? 2U : 0U;

    fault = NULL;
    taken_by = calloc(shape.clusters + 2, 1);
    if (root != 0) {
        (void) take_chain(root);
    }
    look_at_folder(root, 0, true);
    for (uint32_t cluster = 2; fault == NULL && cluster < shape.clusters + 2; cluster++) {
        if (table_entry(cluster) != 0 && taken_by[cluster] == 0) {
            fault = "a cluster is taken and belongs to nothing";
        }
    }
    if (fault == NULL && memcmp(sector_at(fat_first), sector_at(fat_first + fat_sectors),
                                fat_sectors * BLOCK_SECTOR_SIZE) != 0) {
        fault = "the two tables differ";
    }
    free(taken_by);

    return fault;
}

void bench_end_at(uint32_t nth, bench_end_t how)
{
    writes_left = nth;
    ending = how;
    is_cut = false;
    has_ended = false;
    fail_after = 0;
}

void bench_fail_after(uint32_t count)
{
    fail_after = count;
}

void bench_fail_read(uint32_t nth)
{
    reads_left = nth;
}

bool bench_read_failed(void)
{
    return reads_left == 0;
}

bool bench_ended(void)
{
    return writes_left == 0;
}

void bench_seed(uint32_t seed)
{
    chance = seed * 2654435761U + 0x9E3779B9U;
}

uint32_t bench_any(uint32_t below)
{
    chance ^= chance << 13;
    chance ^= chance >> 17;
    chance ^= chance << 5;
    /* Never again from a state of 0. */
    chance += chance == 0 ? 1U : 0U;

    return (uint32_t) (((uint64_t) chance * below) >> 32);
}

bool bench_chance(uint32_t percent)
{
    return bench_any(100) < percent;
}

bool bench_apart(bool (*round)(uint32_t seed), uint32_t seed)
{
    int status = 0;

    fflush(stdout);

    pid_t child = fork();

    if (child == 0) {
        /* One that never ends is ended. */
        alarm(20);

        bool right = round(seed);

        fflush(stdout);
        _exit(right ? 0 : 1);
    }
    if (child < 0 || waitpid(child, &status, 0) != child) {
        return false;
    }
    if (!WIFEXITED(status)) {
        printf("round %u was ended by signal %d\n", seed, WTERMSIG(status));
    }

    return WIFEXITED(status) && WEXITSTATUS(status) == 0;
}

bool bench_crossed(void)
{
    return bench_fault() == crossed;
}
