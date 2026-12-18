/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Where each file of a set of cabinets lies (ADR-456): the cabinet its
 * folder starts in, that folder, and the file's stretch of the folder's
 * bytes. A file that goes on from one cabinet into the next is listed in
 * both; added in the set's order, it is found where it starts, the only
 * place its folder's stream can be followed from. Names compare without
 * regard to case, as DOS's do.
 *
 * Taking files is then one pass through each folder that holds any of them:
 * cab_index_order puts them in that order.
 */

#ifndef _CAB_INDEX_H_
#define _CAB_INDEX_H_

#include <stdbool.h>
#include <stdint.h>

#include "cab.h"

#define CAB_INDEX_NAME_SIZE 64

typedef struct CabIndexEntry
{
    char name[CAB_INDEX_NAME_SIZE];
    /* The caller's number for the cabinet the file's folder starts in. */
    uint32_t cabinet;
    uint32_t folder;
    uint32_t offset;
    uint32_t size;
} CabIndexEntry;

typedef struct CabIndex
{
    CabIndexEntry *entries;
    uint32_t capacity;
    uint32_t count;
    /* A file found with no room left for it: the index is incomplete. */
    bool overrun;
} CabIndex;

void cab_index_start(CabIndex *index, CabIndexEntry *room, uint32_t capacity);

/**
 * @brief Add the files a cabinet lists, as @p number, the caller's for it
 *
 * A file that goes on from an earlier cabinet is skipped: it is the earlier
 * one's, or, without it, cannot be taken.
 */
cab_result_t cab_index_add(CabIndex *index, const CabCabinet *cabinet, uint32_t number);

/**
 * @brief The file of that name, or NULL
 */
const CabIndexEntry *cab_index_find(const CabIndex *index, const char *name);

/**
 * @brief Put files in the order one pass through each folder takes them:
 *        by cabinet, folder, then place in the folder
 */
void cab_index_order(const CabIndexEntry **files, uint32_t count);

#endif
