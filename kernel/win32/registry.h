/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _REGISTRY_H_
#define _REGISTRY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "phys.h"

/*
 * The live registry: the machine's one tree of keys and values, kept in the
 * kernel for the boot (ADR-161). Every rule here is one Q42SYS or Q58REG saw
 * Windows 95 follow:
 * - a key's handle is one value for every open of it in every process,
 *   counted: each open counts once more, each close once less, and a handle
 *   whose count reached 0 is refused with 1010 until the key is opened again,
 *   when it gets the same value back;
 * - names are matched without regard to case and keep the case they were
 *   made with, keys and values are listed in the order they were made, and a
 *   key's default value is the one with the empty name;
 * - HKEY_CLASSES_ROOT, HKEY_CURRENT_USER and HKEY_CURRENT_CONFIG are other
 *   keys under other names, and opening a root with no subkey hands out that
 *   key's own counted handle.
 *
 * Storage is the caller's: key and value records, and one arena for names
 * and data, so the machine's registry is taken whole at boot.
 */

/*
 * Room for a REGEDIT4 file of a few thousand keys imported (REGEDIT on the
 * shell's image); the links are 16 bits, REGISTRY_NONE apart.
 */
#define REGISTRY_KEY_CAPACITY 2048U
#define REGISTRY_VALUE_CAPACITY 4096U
#define REGISTRY_ARENA_SIZE 0x80000U

/* The longest key or value name (Q58REG kname, vname: 255 kept, 256 refused). */
#define REGISTRY_NAME_MAX 255U

/* One value's data: 16301 bytes kept, 16384 refused (Q58REG data; the bound between is
 * PROVISIONAL). */
#define REGISTRY_DATA_MAX 16383U

/*
 * What one key's values may hold together, names, data and the records of
 * each: three of 16000 bytes fit and a fourth did not (Q58REG total; the
 * bound itself is PROVISIONAL).
 */
#define REGISTRY_KEY_BYTES_MAX 64000U

/* The predefined keys as a program passes them. */
#define REGISTRY_CLASSES_ROOT 0x80000000U
#define REGISTRY_CURRENT_USER 0x80000001U
#define REGISTRY_LOCAL_MACHINE 0x80000002U
#define REGISTRY_USERS 0x80000003U
#define REGISTRY_PERFORMANCE_DATA 0x80000004U
#define REGISTRY_CURRENT_CONFIG 0x80000005U
#define REGISTRY_DYN_DATA 0x80000006U

/* REG_SZ: stored with its terminator, whatever length the program gave. */
#define REGISTRY_TYPE_SZ 1U

#define REGISTRY_NONE 0xFFFFU

/*
 * The answers, as the Win32 error codes the calls return. RegistryBadHandle
 * also leaves 1157 as the last error, as Windows 95 does.
 */
typedef enum
{
    RegistryOk = 0,
    RegistryNotFound = 2,
    RegistryNoMemory = 14,
    RegistryInvalidParameter = 87,
    RegistryMoreData = 234,
    RegistryNoMoreItems = 259,
    RegistryBadKey = 1010,
    RegistryKeyDeleted = 1018,
    RegistryBadHandle = 1114
} registry_result_t;

typedef enum
{
    RegistryKeyStateFree,
    RegistryKeyStateLive,
    /* Deleted while open: out of the tree, kept until its last close. */
    RegistryKeyStateDeleted
} registry_key_state_t;

typedef struct
{
    uint16_t parent;
    uint16_t first_child;
    uint16_t next_sibling;
    uint16_t first_value;
    uint16_t name_length;
    uint16_t opens;
    uint32_t name;
    uint8_t state;
    bool pinned;
} RegistryKey;

typedef struct
{
    uint16_t next;
    uint16_t name_length;
    uint32_t name;
    uint32_t type;
    uint32_t data;
    uint32_t data_length;
    bool used;
} RegistryValue;

typedef struct
{
    RegistryKey *keys;
    uint32_t key_capacity;
    RegistryValue *values;
    uint32_t value_capacity;
    uint8_t *arena;
    uint32_t arena_size;
    uint16_t local_machine;
    uint16_t users;
    uint16_t dyn_data;
    uint16_t classes;
    uint16_t current_user;
    uint16_t current_config;
    /* Moved by every change under HKEY_LOCAL_MACHINE or HKEY_USERS (ADR-192); never 0. */
    uint32_t generation;
} Registry;

/* What one of a key's values is, as a lookup or a listing gives it. */
typedef struct
{
    /* name_length bytes, then a NUL. */
    const char *name;
    uint32_t name_length;
    uint32_t type;
    const uint8_t *data;
    uint32_t data_length;
} RegistryValueView;

/* What RegQueryInfoKeyA answers. */
typedef struct
{
    uint32_t subkeys;
    uint32_t longest_subkey;
    uint32_t values;
    uint32_t longest_value_name;
    uint32_t longest_data;
} RegistryInfo;

/*
 * Where a snapshot's records go: @p count bytes at @p offset from the start;
 * false stops the snapshot.
 */
typedef bool (*registry_emit_t)(void *context, uint32_t offset, const void *bytes, uint32_t count);

/**
 * @brief Make a registry with its roots, over storage the caller provides
 *
 * The roots are HKEY_LOCAL_MACHINE, HKEY_USERS and HKEY_DYN_DATA; the keys
 * the other names stand for (SOFTWARE\Classes and Config\0001 under the
 * machine, .Default under the users) are made with them and kept for good.
 *
 * @return false when the storage cannot hold even those
 */
bool registry_init(Registry *registry, RegistryKey *keys, uint32_t key_capacity,
                   RegistryValue *values, uint32_t value_capacity, uint8_t *arena,
                   uint32_t arena_size);

/**
 * @brief The handle every open of a key gets
 */
uint32_t registry_handle(uint16_t key);

/**
 * @brief The key a handle a program passes stands for
 *
 * A predefined key's stands for its key at any time. An opened key's stands
 * for it while its count is above 0. NULL, and a handle of ours whose count
 * reached 0, are RegistryBadKey; anything else is RegistryBadHandle, and
 * HKEY_PERFORMANCE_DATA, which Windows 95 never had, RegistryKeyDeleted.
 */
registry_result_t registry_key_of(const Registry *registry, uint32_t handle, uint16_t *key_out);

/**
 * @brief Open a key below another, or make it and the keys on its way
 *
 * The path's parts are separated by backslashes; NULL or "" is the key
 * itself. The key's count goes up by one, and its handle is the answer.
 *
 * @param[out] created_out Whether the key itself was made, or NULL
 */
registry_result_t registry_open(Registry *registry, uint32_t handle, const char *path, bool create,
                                uint32_t *handle_out, bool *created_out);

/**
 * @brief Count one open of a key fewer
 *
 * A predefined key closes without counting. A key deleted while open goes at
 * its last close.
 */
registry_result_t registry_close(Registry *registry, uint32_t handle);

/**
 * @brief Delete a key below another and every key below it
 *
 * Windows 95 deletes a key with subkeys whole (Q42SYS delkey_tree). A key
 * still open stays, out of the tree, until its last close.
 */
registry_result_t registry_delete_key(Registry *registry, uint32_t handle, const char *path);

/**
 * @brief Set a value, made in the order values are made
 *
 * A REG_SZ keeps its string and terminator, whatever length was given.
 *
 * @param name NULL or "" for the key's default value
 */
registry_result_t registry_set(Registry *registry, uint32_t handle, const char *name, uint32_t type,
                               const uint8_t *data, uint32_t length);

/**
 * @brief Look a value up
 *
 * A key with no default value answers for it as an empty REG_SZ.
 *
 * @param name NULL or "" for the default value
 * @return RegistryOk, RegistryNotFound, or the handle's refusal
 */
registry_result_t registry_query(const Registry *registry, uint32_t handle, const char *name,
                                 RegistryValueView *value_out);

/**
 * @brief Delete a value; the default value too, which is then not found
 */
registry_result_t registry_delete_value(Registry *registry, uint32_t handle, const char *name);

/**
 * @brief The name of a key's subkey by its place in the order they were made
 *
 * @return RegistryNoMoreItems past the last
 */
registry_result_t registry_enum_key(const Registry *registry, uint32_t handle, uint32_t index,
                                    const char **name_out, uint32_t *length_out);

/**
 * @brief A key's value by its place in the order they were made
 */
registry_result_t registry_enum_value(const Registry *registry, uint32_t handle, uint32_t index,
                                      RegistryValueView *value_out);

/**
 * @brief What a key holds: subkeys and values, and the longest of each
 *
 * The longest subkey name counts its terminator, the longest value name does
 * not (Q42SYS info).
 */
registry_result_t registry_info(const Registry *registry, uint32_t handle, RegistryInfo *info_out);

/*
 * Room for what one call copies in from a program: a path, a value name with
 * room to be one too long, and the most data a value takes plus one byte, so
 * a string one too long is seen to be. Taken at boot with the registry: one
 * call at a time uses it, since the kernel is never preempted and no
 * registry call waits.
 */
#define REGISTRY_PATH_SIZE 1024U

typedef struct
{
    char path[REGISTRY_PATH_SIZE];
    char name[REGISTRY_NAME_MAX + 2U];
    uint8_t data[REGISTRY_DATA_MAX + 1U];
} RegistryScratch;

/**
 * @brief The machine's scratch room for the registry calls
 */
RegistryScratch *registry_scratch(void);

/**
 * @brief Make the machine's registry in frames taken at boot, and fill it
 *        with the defaults the source tree writes as REGEDIT4 text
 *
 * @return false when the frames could not be had or a default did not fit
 */
bool registry_boot(PhysAllocator *allocator);

/**
 * @brief The machine's registry
 */
Registry *registry_machine(void);

/*
 * The machine's registry as INIT.EXE keeps it on C: (ADR-192): what its
 * private calls 0xF016 and 0xF017 do, and what tells the second.
 */

/**
 * @brief The machine's keys and values copied as records to init's @p buffer
 *        of @p size bytes when they fit, without waiting (0xF016)
 *
 * @return The bytes they take, or 0 when the buffer could not be written
 */
uint32_t registry_keep_snapshot(uint32_t buffer, uint32_t size, uint32_t *generation_out);

/**
 * @brief Wait until the registry's generation is not @p saved, or a flush was
 *        asked, or the machine shuts down (0xF017)
 *
 * @return The generation, bit 31 set when a flush was asked since the last
 *         answer; 0 once the machine shuts down
 */
uint32_t registry_keep_wait(uint32_t saved);

/**
 * @brief Let a waiter go if a call changed the registry since it last heard
 */
void registry_keep_changed(void);

/**
 * @brief RegFlushKey's ask for the registry to be written now
 */
void registry_keep_flush(void);

/**
 * @brief The machine shuts down: every wait answers 0 from now on
 */
void registry_keep_end(void);

/**
 * @brief How many keys are made, live or kept open after a delete
 */
uint32_t registry_keys_live(const Registry *registry);

/**
 * @brief How many opens are counted, over every key
 */
uint32_t registry_opens_live(const Registry *registry);

/**
 * @brief The generation the registry is at: moved by every key made or
 *        deleted and every value set or deleted under HKEY_LOCAL_MACHINE or
 *        HKEY_USERS, wrapping in 31 bits past 0 (ADR-192)
 */
uint32_t registry_generation(const Registry *registry);

/**
 * @brief The keys and values under HKEY_LOCAL_MACHINE and HKEY_USERS as
 *        records (forever95/registry_records.h), emitted only when they fit
 *        @p capacity
 *
 * The walk keeps no stack: it follows the keys' links, @p path (of
 * REGISTRY_RECORD_PATH_MAX + 1 bytes) holding the path it is at.
 *
 * @return The bytes the records take, or 0 when @p emit stopped it
 */
uint32_t registry_snapshot(const Registry *registry, char *path, uint32_t capacity,
                           registry_emit_t emit, void *context);

#ifdef __cplusplus
}
#endif

#endif /* _REGISTRY_H_ */
