/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _BENCH_H_
#define _BENCH_H_

#include <stdbool.h>
#include <stdint.h>

#include "forever95/fs_protocol.h"

/*
 * The FAT server as it runs in its component, FatFs inside and not a line of it
 * changed, over a disk in memory: what the host's tests ask it goes the way of
 * the kernel's requests. The server keeps its state for good, as a component
 * does, so a round that is to begin afresh runs in a process of its own
 * (bench_apart).
 */

typedef struct
{
    /* 12, 16 or 32. */
    uint32_t bits;
    uint32_t cluster_sectors;
    uint32_t clusters;
    /* The root folder's entries; a FAT32's root is a folder like any other. */
    uint32_t root_entries;
} BenchDisk;

/**
 * @brief An empty disk of this shape, its volume mounted
 */
void bench_start(const BenchDisk *shape);

typedef struct
{
    uint32_t op;
    const char *name;
    const char *name2;
    uint32_t arguments[6];
    const uint8_t *data;
    uint32_t length;
} BenchAsk;

/**
 * @brief A request, answered; the slot is good until the next one
 */
const FsSlot *bench_ask(const BenchAsk *ask);

/** @brief A request that names one thing, or two; its error */
uint32_t bench_name(uint32_t op, const char *name, uint32_t argument);
uint32_t bench_names(uint32_t op, const char *name, const char *name2, uint32_t argument);

/** @brief A file made anew, or written over, with these bytes; the first error */
uint32_t bench_store(const char *name, const uint8_t *bytes, uint32_t size);

/** @brief A file of a length, its bytes whatever the disk had there; the first error */
uint32_t bench_stretch(const char *name, uint32_t size);

/** @brief The free clusters as the server counts them, and how many bytes one has */
uint32_t bench_free(uint32_t *bytes_out);

/** @brief A file's bytes, FS_DATA_SIZE of them at most; the first error */
uint32_t bench_load(const char *name, uint8_t *bytes, uint32_t *size_out);

/**
 * @brief Each entry of a folder but "." and "..", "\" for the root; false for
 *        one that cannot be listed
 *
 * @p take may ask the server itself.
 */
bool bench_list(const char *folder, void (*take)(const FsFindEntry *entry, void *context),
                void *context);

/**
 * @brief What is wrong with the volume as it lies on the disk, or NULL
 *
 * Read from the sectors alone: each chain of clusters belongs to one file or
 * folder and is as long as that is, no cluster is taken that belongs to none,
 * each folder's ".." leads to the one it is in, no name is there twice, and the
 * two tables are the same. For a moment when no file is open.
 */
const char *bench_fault(void);

/**
 * @brief Whether two files have one cluster, so that either takes the other's
 *        bytes along when it goes
 */
bool bench_crossed(void);

typedef enum
{
    /* Half of it is on the disk, the server is told, and the ones after it do. */
    BenchWriteFails,
    /* Half of it is on the disk, and nothing that is written after it. */
    BenchPowerGoes,
    /* All of it is on the disk, and the server is told that it failed. */
    BenchWriteLies
} bench_end_t;

/** @brief What happens at the nth write from now on; 0 for nothing, and the power back */
void bench_end_at(uint32_t nth, bench_end_t how);

/** @brief So many writes after that one fail as well, and nothing of them is on the disk */
void bench_fail_after(uint32_t count);

/** @brief The nth read from now on fails, and no other; 0 for none */
void bench_fail_read(uint32_t nth);

/** @brief Whether that one has come */
bool bench_read_failed(void);

/** @brief Whether that many writes were made */
bool bench_ended(void);

/* Numbers by chance, the same ones after the same seed. */
void bench_seed(uint32_t seed);
uint32_t bench_any(uint32_t below);
bool bench_chance(uint32_t percent);

/**
 * @brief A round in a process of its own, from a server never used on
 *
 * @return What it returned; false too when it ended in any other way
 */
bool bench_apart(bool (*round)(uint32_t seed), uint32_t seed);

#endif /* _BENCH_H_ */
