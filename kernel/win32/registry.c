/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "registry.h"

#include "codepage.h"
#include "libk.h"
#include "registry_records.h"

/* An opened key's handle: high, as Windows 95's are, and clear of the predefined ones. */
#define HANDLE_BASE 0xC1000000U
#define HANDLE_STRIDE 16U

/* Each block of the arena starts with its size, header included, and whether it is used. */
#define BLOCK_HEADER 8U
#define BLOCK_ALIGN 4U
#define BLOCK_MIN 16U

/* What one value costs its key besides its name and data (REGISTRY_KEY_BYTES_MAX). */
#define VALUE_RECORD_BYTES 12U

static const char empty_string[1] = {'\0'};

/* ---- the arena --------------------------------------------------------------- */

static uint32_t read_word(const uint8_t *at)
{
    uint32_t word;

    memcpy(&word, at, sizeof(word));

    return word;
}

static void write_word(uint8_t *at, uint32_t word)
{
    memcpy(at, &word, sizeof(word));
}

static void arena_init(Registry *registry)
{
    write_word(registry->arena, registry->arena_size);
    write_word(registry->arena + 4, 0);
}

/* The lowest free block that fits, split when what is left is worth a block. */
static bool arena_alloc(Registry *registry, uint32_t length, uint32_t *offset_out)
{
    uint32_t needed = BLOCK_HEADER + ((length + BLOCK_ALIGN - 1U) & ~(BLOCK_ALIGN - 1U));

    for (uint32_t at = 0; at < registry->arena_size;) {
        uint32_t size = read_word(registry->arena + at);

        if (read_word(registry->arena + at + 4) == 0 && size >= needed) {
            if (size - needed >= BLOCK_MIN) {
                write_word(registry->arena + at + needed, size - needed);
                write_word(registry->arena + at + needed + 4, 0);
                size = needed;
            }

            write_word(registry->arena + at, size);
            write_word(registry->arena + at + 4, 1);
            *offset_out = at + BLOCK_HEADER;

            return true;
        }

        at += size;
    }

    return false;
}

/* Freed blocks are joined with every free block that follows them, so space comes back whole. */
static void arena_free(Registry *registry, uint32_t offset)
{
    write_word(registry->arena + offset - BLOCK_HEADER + 4, 0);

    for (uint32_t at = 0; at < registry->arena_size;) {
        uint32_t size = read_word(registry->arena + at);

        if (read_word(registry->arena + at + 4) == 0) {
            uint32_t next = at + size;

            while (next < registry->arena_size && read_word(registry->arena + next + 4) == 0) {
                size += read_word(registry->arena + next);
                next = at + size;
            }

            write_word(registry->arena + at, size);
        }

        at += size;
    }
}

static bool arena_copy(Registry *registry, const void *bytes, uint32_t length, uint32_t *offset_out)
{
    if (length == 0) {
        *offset_out = 0;
        return true;
    }

    if (!arena_alloc(registry, length, offset_out)) {
        return false;
    }

    memcpy(registry->arena + *offset_out, bytes, length);

    return true;
}

static void arena_release(Registry *registry, uint32_t offset, uint32_t length)
{
    if (length != 0) {
        arena_free(registry, offset);
    }
}

/* ---- names ------------------------------------------------------------------- */

static bool same_name(const char *stored, uint32_t stored_length, const char *name, uint32_t length)
{
    if (stored_length != length) {
        return false;
    }

    for (uint32_t i = 0; i < length; i++) {
        if (codepage_upper_1252((uint8_t) stored[i]) != codepage_upper_1252((uint8_t) name[i])) {
            return false;
        }
    }

    return true;
}

static const char *key_name(const Registry *registry, const RegistryKey *key)
{
    return key->name_length != 0 ? (const char *) registry->arena + key->name : empty_string;
}

static const char *value_name(const Registry *registry, const RegistryValue *value)
{
    return value->name_length != 0 ? (const char *) registry->arena + value->name : empty_string;
}

/* ---- keys -------------------------------------------------------------------- */

static uint16_t find_child(const Registry *registry, uint16_t parent, const char *name,
                           uint32_t length)
{
    for (uint16_t child = registry->keys[parent].first_child; child != REGISTRY_NONE;
         child = registry->keys[child].next_sibling) {
        const RegistryKey *key = &registry->keys[child];

        if (same_name(key_name(registry, key), key->name_length, name, length)) {
            return child;
        }
    }

    return REGISTRY_NONE;
}

static void link_child(Registry *registry, uint16_t parent, uint16_t child)
{
    uint16_t *link = &registry->keys[parent].first_child;

    while (*link != REGISTRY_NONE) {
        link = &registry->keys[*link].next_sibling;
    }

    *link = child;
}

static void unlink_child(Registry *registry, uint16_t parent, uint16_t child)
{
    uint16_t *link = &registry->keys[parent].first_child;

    while (*link != child) {
        link = &registry->keys[*link].next_sibling;
    }

    *link = registry->keys[child].next_sibling;
    registry->keys[child].next_sibling = REGISTRY_NONE;
}

static uint16_t make_key(Registry *registry, uint16_t parent, const char *name, uint32_t length)
{
    for (uint32_t index = 0; index < registry->key_capacity; index++) {
        RegistryKey *key = &registry->keys[index];

        if (key->state != RegistryKeyStateFree) {
            continue;
        }

        uint32_t stored;

        if (!arena_copy(registry, name, length + 1U, &stored)) {
            return REGISTRY_NONE;
        }

        memset(key, 0, sizeof(*key));
        key->parent = parent;
        key->first_child = REGISTRY_NONE;
        key->next_sibling = REGISTRY_NONE;
        key->first_value = REGISTRY_NONE;
        key->name = stored;
        key->name_length = (uint16_t) length;
        key->state = RegistryKeyStateLive;
        ((char *) registry->arena)[stored + length] = '\0';

        if (parent != REGISTRY_NONE) {
            link_child(registry, parent, (uint16_t) index);
        }

        return (uint16_t) index;
    }

    return REGISTRY_NONE;
}

static void free_value(Registry *registry, uint16_t index)
{
    RegistryValue *value = &registry->values[index];

    arena_release(registry, value->name, value->name_length);
    arena_release(registry, value->data, value->data_length);
    value->used = false;
}

/* A key's record and values go; one still open stays, out of the tree, until its last close. */
static void retire_key(Registry *registry, uint16_t index)
{
    RegistryKey *key = &registry->keys[index];

    if (key->opens != 0) {
        key->state = RegistryKeyStateDeleted;
        key->parent = REGISTRY_NONE;
        return;
    }

    for (uint16_t value = key->first_value; value != REGISTRY_NONE;) {
        uint16_t next = registry->values[value].next;

        free_value(registry, value);
        value = next;
    }

    arena_release(registry, key->name, (uint32_t) key->name_length + 1U);
    key->state = RegistryKeyStateFree;
}

/* Depth first, a key's subkeys before it, with no stack of its own. */
static void delete_tree(Registry *registry, uint16_t top)
{
    uint16_t parent = registry->keys[top].parent;

    if (parent != REGISTRY_NONE) {
        unlink_child(registry, parent, top);
    }
    registry->keys[top].parent = REGISTRY_NONE;

    for (uint16_t at = top;;) {
        uint16_t child = registry->keys[at].first_child;

        if (child != REGISTRY_NONE) {
            registry->keys[at].first_child = registry->keys[child].next_sibling;
            registry->keys[child].next_sibling = REGISTRY_NONE;
            registry->keys[child].parent = at;
            at = child;
            continue;
        }

        uint16_t up = registry->keys[at].parent;

        retire_key(registry, at);

        if (at == top) {
            return;
        }

        at = up;
    }
}

/* ---- handles ----------------------------------------------------------------- */

uint32_t registry_handle(uint16_t key)
{
    return HANDLE_BASE + (uint32_t) key * HANDLE_STRIDE;
}

registry_result_t registry_key_of(const Registry *registry, uint32_t handle, uint16_t *key_out)
{
    switch (handle) {
    case REGISTRY_CLASSES_ROOT:
        *key_out = registry->classes;
        return RegistryOk;
    case REGISTRY_CURRENT_USER:
        *key_out = registry->current_user;
        return RegistryOk;
    case REGISTRY_LOCAL_MACHINE:
        *key_out = registry->local_machine;
        return RegistryOk;
    case REGISTRY_USERS:
        *key_out = registry->users;
        return RegistryOk;
    case REGISTRY_CURRENT_CONFIG:
        *key_out = registry->current_config;
        return RegistryOk;
    case REGISTRY_DYN_DATA:
        *key_out = registry->dyn_data;
        return RegistryOk;
    case REGISTRY_PERFORMANCE_DATA:
        return RegistryKeyDeleted;
    case 0:
        return RegistryBadKey;
    default:
        break;
    }

    uint32_t offset = handle - HANDLE_BASE;

    if (handle < HANDLE_BASE || offset % HANDLE_STRIDE != 0 ||
        offset / HANDLE_STRIDE >= registry->key_capacity) {
        return RegistryBadHandle;
    }

    const RegistryKey *key = &registry->keys[offset / HANDLE_STRIDE];

    if (key->state == RegistryKeyStateFree || key->opens == 0) {
        return RegistryBadKey;
    }

    if (key->state == RegistryKeyStateDeleted) {
        return RegistryKeyDeleted;
    }

    *key_out = (uint16_t) (offset / HANDLE_STRIDE);

    return RegistryOk;
}

static bool is_predefined(uint32_t handle)
{
    return handle >= REGISTRY_CLASSES_ROOT && handle <= REGISTRY_DYN_DATA;
}

/* ---- the tree ---------------------------------------------------------------- */

bool registry_init(Registry *registry, RegistryKey *keys, uint32_t key_capacity,
                   RegistryValue *values, uint32_t value_capacity, uint8_t *arena,
                   uint32_t arena_size)
{
    memset(keys, 0, key_capacity * sizeof(keys[0]));
    memset(values, 0, value_capacity * sizeof(values[0]));
    registry->keys = keys;
    registry->key_capacity = key_capacity < REGISTRY_NONE ? key_capacity : REGISTRY_NONE - 1U;
    registry->values = values;
    registry->value_capacity = value_capacity < REGISTRY_NONE ? value_capacity : REGISTRY_NONE - 1U;
    registry->arena = arena;
    registry->arena_size = arena_size & ~(BLOCK_ALIGN - 1U);
    arena_init(registry);

    registry->local_machine = make_key(registry, REGISTRY_NONE, "", 0);
    registry->users = make_key(registry, REGISTRY_NONE, "", 0);
    registry->dyn_data = make_key(registry, REGISTRY_NONE, "", 0);
    if (registry->local_machine == REGISTRY_NONE || registry->users == REGISTRY_NONE ||
        registry->dyn_data == REGISTRY_NONE) {
        return false;
    }

    uint16_t software = make_key(registry, registry->local_machine, "SOFTWARE", 8);
    uint16_t config = make_key(registry, registry->local_machine, "Config", 6);

    registry->classes =
        software != REGISTRY_NONE ? make_key(registry, software, "Classes", 7) : REGISTRY_NONE;
    registry->current_config =
        config != REGISTRY_NONE ? make_key(registry, config, "0001", 4) : REGISTRY_NONE;
    registry->current_user = make_key(registry, registry->users, ".Default", 8);
    if (registry->classes == REGISTRY_NONE || registry->current_config == REGISTRY_NONE ||
        registry->current_user == REGISTRY_NONE) {
        return false;
    }

    uint16_t pinned[] = {
        registry->local_machine, registry->users,          registry->dyn_data,    software, config,
        registry->classes,       registry->current_config, registry->current_user};

    for (uint32_t i = 0; i < sizeof(pinned) / sizeof(pinned[0]); i++) {
        registry->keys[pinned[i]].pinned = true;
    }
    registry->generation = 1;

    return true;
}

/* A change under a kept root moves the generation; HKEY_DYN_DATA's never does. */
static void changed(Registry *registry, uint16_t key)
{
    while (registry->keys[key].parent != REGISTRY_NONE) {
        key = registry->keys[key].parent;
    }
    if (key == registry->dyn_data) {
        return;
    }
    registry->generation = (registry->generation + 1U) & 0x7FFFFFFFU;
    if (registry->generation == 0) {
        registry->generation = 1;
    }
}

uint32_t registry_generation(const Registry *registry)
{
    return registry->generation;
}

/* One part of a path: its length up to the next backslash or the end. */
static uint32_t part_length(const char *part)
{
    uint32_t length = 0;

    while (part[length] != '\0' && part[length] != '\\') {
        length++;
    }

    return length;
}

/*
 * Where a path from a key leads, making what is missing when asked to. A
 * part longer than a name may be is one no key has, and one that cannot be
 * made: 2 to an open, 1010 to a create (Q58REG kname). One backslash at the
 * end ends the path, as Windows 95 made Acrobat Reader 3.01's installer's
 * "Software\Adobe\Acrobat Reader 3.01\3.01\" (W1); any other empty part is
 * answered as a long one (PROVISIONAL).
 */
static registry_result_t walk(Registry *registry, uint16_t from, const char *path, bool create,
                              uint16_t *key_out, bool *created_out)
{
    uint16_t at = from;

    *created_out = false;

    if (path == NULL || path[0] == '\0') {
        *key_out = at;
        return RegistryOk;
    }

    for (const char *part = path;;) {
        uint32_t length = part_length(part);

        if (length == 0 || length > REGISTRY_NAME_MAX) {
            return create ? RegistryBadKey : RegistryNotFound;
        }

        uint16_t next = find_child(registry, at, part, length);

        *created_out = false;
        if (next == REGISTRY_NONE) {
            if (!create) {
                return RegistryNotFound;
            }

            next = make_key(registry, at, part, length);
            if (next == REGISTRY_NONE) {
                return RegistryNoMemory;
            }
            *created_out = true;
            changed(registry, next);
        }

        at = next;
        if (part[length] == '\0' || part[length + 1U] == '\0') {
            break;
        }

        part += length + 1U;
    }

    *key_out = at;

    return RegistryOk;
}

registry_result_t registry_open(Registry *registry, uint32_t handle, const char *path, bool create,
                                uint32_t *handle_out, bool *created_out)
{
    uint16_t from;
    uint16_t key;
    bool created;
    registry_result_t result = registry_key_of(registry, handle, &from);

    if (result != RegistryOk) {
        return result;
    }

    result = walk(registry, from, path, create, &key, &created);
    if (created_out != NULL) {
        *created_out = created;
    }

    if (result != RegistryOk) {
        return result;
    }

    registry->keys[key].opens++;
    *handle_out = registry_handle(key);

    return RegistryOk;
}

registry_result_t registry_close(Registry *registry, uint32_t handle)
{
    uint16_t key;

    if (is_predefined(handle)) {
        return RegistryOk;
    }

    uint32_t offset = handle - HANDLE_BASE;
    registry_result_t result = registry_key_of(registry, handle, &key);

    /* A key deleted while open is still counted, and goes with its last close. */
    if (result == RegistryKeyDeleted && handle >= HANDLE_BASE) {
        RegistryKey *deleted = &registry->keys[offset / HANDLE_STRIDE];

        if (--deleted->opens == 0) {
            retire_key(registry, (uint16_t) (offset / HANDLE_STRIDE));
        }

        return RegistryOk;
    }

    if (result != RegistryOk) {
        return result;
    }

    registry->keys[key].opens--;

    return RegistryOk;
}

registry_result_t registry_delete_key(Registry *registry, uint32_t handle, const char *path)
{
    uint16_t from;
    uint16_t key;
    bool created;
    registry_result_t result = registry_key_of(registry, handle, &from);

    if (result != RegistryOk) {
        return result;
    }

    if (path == NULL || path[0] == '\0') {
        return RegistryBadKey;
    }

    result = walk(registry, from, path, false, &key, &created);
    if (result != RegistryOk) {
        return result;
    }

    if (registry->keys[key].pinned) {
        return RegistryBadKey;
    }

    changed(registry, key);
    delete_tree(registry, key);

    return RegistryOk;
}

/* ---- values ------------------------------------------------------------------ */

static uint16_t find_value(const Registry *registry, uint16_t key, const char *name)
{
    uint32_t length = (uint32_t) strlen(name);

    for (uint16_t value = registry->keys[key].first_value; value != REGISTRY_NONE;
         value = registry->values[value].next) {
        const RegistryValue *record = &registry->values[value];

        if (same_name(value_name(registry, record), record->name_length, name, length)) {
            return value;
        }
    }

    return REGISTRY_NONE;
}

static uint32_t key_bytes(const Registry *registry, uint16_t key, uint16_t except)
{
    uint32_t bytes = 0;

    for (uint16_t value = registry->keys[key].first_value; value != REGISTRY_NONE;
         value = registry->values[value].next) {
        if (value != except) {
            bytes += VALUE_RECORD_BYTES + registry->values[value].name_length +
                     registry->values[value].data_length;
        }
    }

    return bytes;
}

static void view_of(const Registry *registry, const RegistryValue *value, RegistryValueView *view)
{
    view->name = value_name(registry, value);
    view->name_length = value->name_length;
    view->type = value->type;
    view->data = value->data_length != 0 ? registry->arena + value->data : NULL;
    view->data_length = value->data_length;
}

registry_result_t registry_set(Registry *registry, uint32_t handle, const char *name, uint32_t type,
                               const uint8_t *data, uint32_t length)
{
    uint16_t key;
    registry_result_t result = registry_key_of(registry, handle, &key);

    if (result != RegistryOk) {
        return result;
    }

    const char *given = name != NULL ? name : empty_string;
    uint32_t name_length = (uint32_t) strlen(given);

    if (type == REGISTRY_TYPE_SZ) {
        length = (uint32_t) strlen((const char *) data) + 1U;
    }

    if (name_length > REGISTRY_NAME_MAX || length > REGISTRY_DATA_MAX) {
        return RegistryInvalidParameter;
    }

    uint16_t existing = find_value(registry, key, given);

    if (key_bytes(registry, key, existing) + VALUE_RECORD_BYTES + name_length + length >
        REGISTRY_KEY_BYTES_MAX) {
        return RegistryNoMemory;
    }

    uint32_t stored_data;

    if (!arena_copy(registry, data, length, &stored_data)) {
        return RegistryNoMemory;
    }

    if (existing != REGISTRY_NONE) {
        RegistryValue *value = &registry->values[existing];

        arena_release(registry, value->data, value->data_length);
        value->type = type;
        value->data = stored_data;
        value->data_length = length;
        changed(registry, key);

        return RegistryOk;
    }

    for (uint32_t index = 0; index < registry->value_capacity; index++) {
        RegistryValue *value = &registry->values[index];
        uint32_t stored_name;

        if (value->used) {
            continue;
        }

        /* With its NUL, as a key's name is: RegEnumValueA hands out a string. */
        if (!arena_copy(registry, given, name_length != 0 ? name_length + 1U : 0, &stored_name)) {
            arena_release(registry, stored_data, length);
            return RegistryNoMemory;
        }

        value->used = true;
        value->next = REGISTRY_NONE;
        value->name = stored_name;
        value->name_length = (uint16_t) name_length;
        value->type = type;
        value->data = stored_data;
        value->data_length = length;

        uint16_t *link = &registry->keys[key].first_value;

        while (*link != REGISTRY_NONE) {
            link = &registry->values[*link].next;
        }
        *link = (uint16_t) index;
        changed(registry, key);

        return RegistryOk;
    }

    arena_release(registry, stored_data, length);

    return RegistryNoMemory;
}

registry_result_t registry_query(const Registry *registry, uint32_t handle, const char *name,
                                 RegistryValueView *value_out)
{
    uint16_t key;
    registry_result_t result = registry_key_of(registry, handle, &key);

    if (result != RegistryOk) {
        return result;
    }

    const char *given = name != NULL ? name : empty_string;
    uint16_t value = find_value(registry, key, given);

    if (value != REGISTRY_NONE) {
        view_of(registry, &registry->values[value], value_out);
        return RegistryOk;
    }

    if (given[0] != '\0') {
        return RegistryNotFound;
    }

    /* Q58REG q_def, q_nodef: a key with no default value answers with an empty string. */
    value_out->name = empty_string;
    value_out->name_length = 0;
    value_out->type = REGISTRY_TYPE_SZ;
    value_out->data = (const uint8_t *) empty_string;
    value_out->data_length = 1;

    return RegistryOk;
}

registry_result_t registry_delete_value(Registry *registry, uint32_t handle, const char *name)
{
    uint16_t key;
    registry_result_t result = registry_key_of(registry, handle, &key);

    if (result != RegistryOk) {
        return result;
    }

    uint16_t value = find_value(registry, key, name != NULL ? name : empty_string);

    if (value == REGISTRY_NONE) {
        return RegistryNotFound;
    }

    uint16_t *link = &registry->keys[key].first_value;

    while (*link != value) {
        link = &registry->values[*link].next;
    }
    *link = registry->values[value].next;
    free_value(registry, value);
    changed(registry, key);

    return RegistryOk;
}

registry_result_t registry_enum_key(const Registry *registry, uint32_t handle, uint32_t index,
                                    const char **name_out, uint32_t *length_out)
{
    uint16_t key;
    registry_result_t result = registry_key_of(registry, handle, &key);

    if (result != RegistryOk) {
        return result;
    }

    uint16_t child = registry->keys[key].first_child;

    for (uint32_t i = 0; i < index && child != REGISTRY_NONE; i++) {
        child = registry->keys[child].next_sibling;
    }

    if (child == REGISTRY_NONE) {
        return RegistryNoMoreItems;
    }

    *name_out = key_name(registry, &registry->keys[child]);
    *length_out = registry->keys[child].name_length;

    return RegistryOk;
}

registry_result_t registry_enum_value(const Registry *registry, uint32_t handle, uint32_t index,
                                      RegistryValueView *value_out)
{
    uint16_t key;
    registry_result_t result = registry_key_of(registry, handle, &key);

    if (result != RegistryOk) {
        return result;
    }

    uint16_t value = registry->keys[key].first_value;

    for (uint32_t i = 0; i < index && value != REGISTRY_NONE; i++) {
        value = registry->values[value].next;
    }

    if (value == REGISTRY_NONE) {
        return RegistryNoMoreItems;
    }

    view_of(registry, &registry->values[value], value_out);

    return RegistryOk;
}

registry_result_t registry_info(const Registry *registry, uint32_t handle, RegistryInfo *info_out)
{
    uint16_t key;
    registry_result_t result = registry_key_of(registry, handle, &key);

    if (result != RegistryOk) {
        return result;
    }

    memset(info_out, 0, sizeof(*info_out));

    for (uint16_t child = registry->keys[key].first_child; child != REGISTRY_NONE;
         child = registry->keys[child].next_sibling) {
        uint32_t length = registry->keys[child].name_length + 1U;

        info_out->subkeys++;
        if (length > info_out->longest_subkey) {
            info_out->longest_subkey = length;
        }
    }

    for (uint16_t value = registry->keys[key].first_value; value != REGISTRY_NONE;
         value = registry->values[value].next) {
        const RegistryValue *record = &registry->values[value];

        info_out->values++;
        if (record->name_length > info_out->longest_value_name) {
            info_out->longest_value_name = record->name_length;
        }
        if (record->data_length > info_out->longest_data) {
            info_out->longest_data = record->data_length;
        }
    }

    return RegistryOk;
}

uint32_t registry_keys_live(const Registry *registry)
{
    uint32_t live = 0;

    for (uint32_t index = 0; index < registry->key_capacity; index++) {
        if (registry->keys[index].state != RegistryKeyStateFree) {
            live++;
        }
    }

    return live;
}

uint32_t registry_opens_live(const Registry *registry)
{
    uint32_t opens = 0;

    for (uint32_t index = 0; index < registry->key_capacity; index++) {
        opens += registry->keys[index].opens;
    }

    return opens;
}

/* ---- snapshots (ADR-192) ------------------------------------------------------ */

/* A snapshot being taken: where its next record goes, and whether it goes anywhere yet. */
typedef struct
{
    registry_emit_t emit;
    void *context;
    uint32_t at;
    bool failed;
} RegistrySnapshot;

static void put_record(RegistrySnapshot *snapshot, const RegistryRecord *record, const void *name,
                       const void *data)
{
    static const uint8_t padding[4] = {0, 0, 0, 0};
    uint32_t bytes = REGISTRY_RECORD_BYTES(record->name_length, record->data_length);
    uint32_t used = (uint32_t) sizeof(*record) + record->name_length + record->data_length;

    if (snapshot->emit != NULL && !snapshot->failed) {
        uint32_t at = snapshot->at;

        snapshot->failed =
            !snapshot->emit(snapshot->context, at, record, sizeof(*record)) ||
            !snapshot->emit(snapshot->context, at + sizeof(*record), name, record->name_length) ||
            !snapshot->emit(snapshot->context, at + sizeof(*record) + record->name_length, data,
                            record->data_length) ||
            !snapshot->emit(snapshot->context, at + used, padding, bytes - used);
    }
    snapshot->at += bytes;
}

/* A key's record, its path @p length bytes of @p path, then its values'. */
static void put_key(RegistrySnapshot *snapshot, const Registry *registry, uint16_t key,
                    uint16_t root, const char *path, uint32_t length)
{
    RegistryRecord record = {.kind = REGISTRY_RECORD_KEY, .root = root, .name_length = length};

    put_record(snapshot, &record, path, NULL);
    for (uint16_t index = registry->keys[key].first_value; index != REGISTRY_NONE;
         index = registry->values[index].next) {
        const RegistryValue *value = &registry->values[index];
        RegistryRecord entry = {.kind = REGISTRY_RECORD_VALUE,
                                .root = root,
                                .name_length = value->name_length,
                                .type = value->type,
                                .data_length = value->data_length};

        put_record(snapshot, &entry, value_name(registry, value),
                   value->data_length != 0 ? registry->arena + value->data : NULL);
    }
}

/*
 * One root's tree, parents first, with no stack: the path grows by a key's
 * name going down and shrinks by it going up. A key whose path would pass
 * REGISTRY_RECORD_PATH_MAX is left out, and its subkeys with it.
 */
static void put_tree(RegistrySnapshot *snapshot, const Registry *registry, uint16_t root,
                     uint16_t root_kind, char *path)
{
    uint32_t length = 0;

    put_key(snapshot, registry, root, root_kind, path, 0);
    for (uint16_t at = registry->keys[root].first_child; at != REGISTRY_NONE;) {
        const RegistryKey *key = &registry->keys[at];
        uint32_t grown = length + (length != 0 ? 1U : 0U) + key->name_length;

        if (grown <= REGISTRY_RECORD_PATH_MAX) {
            if (length != 0) {
                path[length] = '\\';
            }
            memcpy(path + grown - key->name_length, key_name(registry, key), key->name_length);
            length = grown;
            put_key(snapshot, registry, at, root_kind, path, length);
            if (key->first_child != REGISTRY_NONE) {
                at = key->first_child;
                continue;
            }
        } else {
            /* Left out with its subkeys: as if its name had been added and taken off at once. */
            grown = length;
            length = grown + (grown != 0 ? 1U : 0U) + key->name_length;
        }
        for (;;) {
            const RegistryKey *here = &registry->keys[at];

            length -= here->name_length;
            length -= length != 0 ? 1U : 0U;
            if (here->next_sibling != REGISTRY_NONE) {
                at = here->next_sibling;
                break;
            }
            at = here->parent;
            if (at == root) {
                at = REGISTRY_NONE;
                break;
            }
        }
    }
}

uint32_t registry_snapshot(const Registry *registry, char *path, uint32_t capacity,
                           registry_emit_t emit, void *context)
{
    RegistrySnapshot measure = {.emit = NULL};

    put_tree(&measure, registry, registry->local_machine, REGISTRY_RECORD_ROOT_MACHINE, path);
    put_tree(&measure, registry, registry->users, REGISTRY_RECORD_ROOT_USERS, path);
    if (measure.at > capacity || emit == NULL) {
        return measure.at;
    }

    RegistrySnapshot snapshot = {.emit = emit, .context = context};

    put_tree(&snapshot, registry, registry->local_machine, REGISTRY_RECORD_ROOT_MACHINE, path);
    put_tree(&snapshot, registry, registry->users, REGISTRY_RECORD_ROOT_USERS, path);

    return snapshot.failed ? 0 : snapshot.at;
}
