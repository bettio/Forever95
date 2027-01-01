/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "model.h"

#include <stdio.h>
#include <string.h>

#include "bench.h"

/* A letter with an accent, in code page 1252, has its capital as far away as the others. */
static bool is_small(char letter)
{
    uint8_t byte = (uint8_t) letter;

    return (byte >= 'a' && byte <= 'z') || (byte >= 0xE0 && byte <= 0xFE && byte != 0xF7);
}

static char upper(char letter)
{
    return is_small(letter) ? (char) ((uint8_t) letter - ('a' - 'A')) : letter;
}

static bool same_name(const char *one, const char *other)
{
    while (*one != '\0' && upper(*one) == upper(*other)) {
        one++;
        other++;
    }

    return *one == '\0' && *other == '\0';
}

uint8_t model_byte(const ModelEntry *entry, uint32_t at)
{
    return (uint8_t) (entry->made_of * 31U + at * 7U + (at >> 8) * 13U + (entry->made_of >> 8));
}

int model_in(const Model *model, int folder, const char *name)
{
    for (int at = 0; at < model->count; at++) {
        const ModelEntry *entry = &model->entries[at];

        if (entry->there && entry->in == folder &&
            (same_name(entry->name, name) ||
             (entry->alias[0] != '\0' && same_name(entry->alias, name)))) {
            return at;
        }
    }

    return MODEL_NONE;
}

bool model_lies_in(const Model *model, int entry, int folder)
{
    for (; entry >= 0; entry = model->entries[entry].in) {
        if (entry == folder) {
            return true;
        }
    }

    return folder == MODEL_ROOT;
}

int model_children(const Model *model, int folder)
{
    int count = 0;

    for (int at = 0; at < model->count; at++) {
        count += model->entries[at].there && model->entries[at].in == folder;
    }

    return count;
}

int model_any(const Model *model, bool files, bool folders)
{
    int found = MODEL_NONE;
    uint32_t seen = 0;

    for (int at = 0; at < model->count; at++) {
        const ModelEntry *entry = &model->entries[at];

        if (entry->there && (entry->folder ? folders : files) && bench_any(++seen) == 0) {
            found = at;
        }
    }

    return found;
}

int model_add(Model *model, int folder, const char *name, bool is_folder)
{
    int at = 0;

    while (at < model->count && model->entries[at].there) {
        at++;
    }
    if (at == MODEL_ENTRIES) {
        return MODEL_NONE;
    }
    model->count = at == model->count ? at + 1 : model->count;

    ModelEntry *entry = &model->entries[at];

    memset(entry, 0, sizeof(*entry));
    entry->there = true;
    entry->folder = is_folder;
    entry->in = folder;
    snprintf(entry->name, sizeof(entry->name), "%s", name);

    return at;
}

void model_take(Model *model, int entry)
{
    /* All that lies in it is found before it goes, for who lies in whom is read on the way. */
    bool goes[MODEL_ENTRIES];

    for (int at = 0; at < model->count; at++) {
        goes[at] = model->entries[at].there && model_lies_in(model, at, entry);
    }
    for (int at = 0; at < model->count; at++) {
        model->entries[at].there = model->entries[at].there && !goes[at];
    }
}

/* The way from the root to an entry, the entry last; how many it is. */
static int way_to(const Model *model, int entry, int way[MODEL_ENTRIES])
{
    int length = 0;

    for (int at = entry; at >= 0; at = model->entries[at].in) {
        length++;
    }
    for (int at = entry, place = length; at >= 0; at = model->entries[at].in) {
        way[--place] = at;
    }

    return length;
}

void model_path(const Model *model, int entry, char out[MODEL_PATH])
{
    int way[MODEL_ENTRIES];
    int length = way_to(model, entry, way);
    size_t at = 0;

    for (int place = 0; place < length; place++) {
        at += (size_t) snprintf(out + at, MODEL_PATH - at, "\\%s", model->entries[way[place]].name);
    }
    if (length == 0) {
        snprintf(out, MODEL_PATH, "\\");
    }
}

/* Names that get in one another's way: beginnings of others, one letter, long and short, dots. */
static const char *const file_names[] = {
    "A",
    "AB",
    "FILE.TXT",
    "file two.txt",
    "Long name of a file.txt",
    "Long name of a folder.txt",
    "x.y.z",
    "NOEXT",
    "FO.TXT",
    "Mixed.Txt",
    "SUB.TXT",
    "one more.and.more",
    /* What the server calls a file that another takes the place of, until that is done. */
    "~REP000.TMP",
    /* In code page 1252; in UTF-8 their short names take more than twelve bytes. */
    "\xDC"
    "berstunden 2026.txt",
    "\xC4\xD6\xDC\xC4\xD6\xDC\xC4\xD6.\xC4\xD6\xDC",
};
static const char *const folder_names[] = {
    "FO",
    "FOLD",
    "SUB",
    "B",
    "Long name of a folder",
    "Long name of another",
    "low",
    "DEEP.DIR",
    "\xDC\xD6\xC4\xDC\xD6\xC4",
};

void model_new_name(const Model *model, int folder, bool is_folder, char out[MODEL_NAME])
{
    do {
        const char *from =
            is_folder ? folder_names[bench_any(sizeof(folder_names) / sizeof(folder_names[0]))]
                      : file_names[bench_any(sizeof(file_names) / sizeof(file_names[0]))];

        if (bench_chance(50)) {
            snprintf(out, MODEL_NAME, "%s", from);
        } else {
            snprintf(out, MODEL_NAME, "%u%s", bench_any(1000), from);
        }
    } while (model_in(model, folder, out) != MODEL_NONE);
}

typedef struct
{
    const char *name;
    char *alias;
} Learning;

static void learn_one(const FsFindEntry *entry, void *context)
{
    Learning *learning = context;

    if (strcmp(entry->name, learning->name) == 0) {
        snprintf(learning->alias, 16, "%s", entry->alias);
    }
}

void model_learn(Model *model, int entry)
{
    Learning learning = {model->entries[entry].name, model->entries[entry].alias};
    char folder[MODEL_PATH];

    learning.alias[0] = '\0';
    model_path(model, model->entries[entry].in, folder);
    (void) bench_list(folder, learn_one, &learning);
}

static uint32_t any_size(void)
{
    switch (bench_any(5)) {
    case 0:
        return 0;
    case 1:
        return bench_any(20);
    case 2:
        return 512U * bench_any(6);
    case 3:
        return bench_any(3000);
    default:
        return bench_any(9000);
    }
}

bool model_grow(Model *model, int files, int folders)
{
    static uint8_t bytes[FS_DATA_SIZE];

    while (files > 0 || folders > 0) {
        bool is_folder = (int) bench_any((uint32_t) (files + folders)) < folders;
        int in = bench_chance(25) ? MODEL_ROOT : model_any(model, false, true);
        char name[MODEL_NAME];
        char path[MODEL_PATH];

        in = in == MODEL_NONE ? MODEL_ROOT : in;
        model_new_name(model, in, is_folder, name);

        int added = model_add(model, in, name, is_folder);

        if (added == MODEL_NONE) {
            return true;
        }

        ModelEntry *entry = &model->entries[added];

        model_path(model, added, path);
        /* Every path fits a request, with room for other ways to write it. */
        if (strlen(path) > 120) {
            entry->there = false;
            continue;
        }
        if (is_folder) {
            folders--;
            if (bench_name(FS_OP_MAKE_DIRECTORY, path, 0) != 0) {
                printf("the disk would not take the folder %s\n", path);
                return false;
            }
        } else {
            files--;
            entry->size = any_size();
            entry->made_of = bench_any(0x10000);
            for (uint32_t at = 0; at < entry->size; at++) {
                bytes[at] = model_byte(entry, at);
            }
            if (bench_store(path, bytes, entry->size) != 0) {
                printf("the disk would not take the file %s\n", path);
                return false;
            }
        }
        model_learn(model, added);
    }

    return true;
}

typedef struct
{
    const Model *model;
    int folder;
    int seen;
    bool differs;
} Comparing;

/* Whether what is found has to have a short name too. */
static bool is_long(const char *name)
{
    return strlen(name) > 12 || strchr(name, ' ') != NULL;
}

/* What a folder's listing gave, held to the model; a folder's own is listed then. */
static void compare_one(const FsFindEntry *found, void *context)
{
    static uint8_t bytes[FS_DATA_SIZE];
    Comparing *comparing = context;
    const Model *model = comparing->model;
    char path[MODEL_PATH];
    int at = MODEL_NONE;

    if (comparing->differs) {
        return;
    }
    for (int other = 0; other < model->count; other++) {
        if (model->entries[other].there && model->entries[other].in == comparing->folder &&
            strcmp(model->entries[other].name, found->name) == 0) {
            at = other;
        }
    }
    comparing->seen++;
    comparing->differs = true;
    model_path(model, comparing->folder, path);
    if (at == MODEL_NONE) {
        printf("in %s there is %s, which is not to be there\n", path, found->name);
        return;
    }

    const ModelEntry *entry = &model->entries[at];

    model_path(model, at, path);
    if (((found->attributes & 0x10U) != 0) != entry->folder ||
        ((found->attributes & 0x01U) != 0) != entry->read_only || found->size != entry->size) {
        printf("%s is not what it is to be: attributes %X, %u bytes for %u\n", path,
               (unsigned int) found->attributes, (unsigned int) found->size,
               (unsigned int) entry->size);
        return;
    }
    if (is_long(found->name) && found->alias[0] == '\0') {
        printf("%s has no short name\n", path);
        return;
    }
    if (entry->folder) {
        Comparing below = {model, at, 0, false};

        if (!bench_list(path, compare_one, &below)) {
            printf("%s cannot be listed\n", path);
            return;
        }
        comparing->seen += below.seen;
        comparing->differs = below.differs;
        return;
    }

    if (entry->any_bytes) {
        comparing->differs = false;
        return;
    }

    uint32_t size = 0;
    uint32_t error = bench_load(path, bytes, &size);

    if (error != 0 || size != entry->size) {
        printf("%s cannot be read: %u\n", path, (unsigned int) error);
        return;
    }
    for (uint32_t byte = 0; byte < size; byte++) {
        if (bytes[byte] != model_byte(entry, byte)) {
            printf("%s has another byte at %u of %u\n", path, (unsigned int) byte,
                   (unsigned int) size);
            return;
        }
    }
    comparing->differs = false;
}

bool model_differs(const Model *model)
{
    Comparing comparing = {model, MODEL_ROOT, 0, false};
    int wanted = 0;

    for (int at = 0; at < model->count; at++) {
        wanted += model->entries[at].there;
    }
    if (!bench_list("\\", compare_one, &comparing)) {
        printf("the root cannot be listed\n");
        return true;
    }
    if (!comparing.differs && comparing.seen != wanted) {
        printf("%d files and folders are there, for %d:", comparing.seen, wanted);
        for (int at = 0; at < model->count; at++) {
            char path[MODEL_PATH];

            model_path(model, at, path);
            if (model->entries[at].there && bench_name(FS_OP_ATTRIBUTES, path, 0) != 0) {
                printf(" %s is gone;", path);
            }
        }
        printf("\n");
        comparing.differs = true;
    }

    return comparing.differs;
}

static void put(char *out, size_t *at, char letter)
{
    if (*at + 1 < MODEL_PATH) {
        out[(*at)++] = letter;
    }
    out[*at] = '\0';
}

/* One name of a way, by itself or by its short one, in any case, with an end that is left out. */
static void put_name(const ModelEntry *entry, model_spell_t how, char *out, size_t *at)
{
    const char *name = entry->alias[0] != '\0' && bench_chance(30) ? entry->alias : entry->name;
    uint32_t cases = bench_any(4);

    for (; *name != '\0'; name++) {
        bool other = cases == 1 || (cases == 2 && bench_chance(50));
        char letter = *name;

        if (other && is_small(letter)) {
            letter = upper(letter);
        } else if (other && is_small((char) ((uint8_t) letter + ('a' - 'A')))) {
            letter = (char) ((uint8_t) letter + ('a' - 'A'));
        }
        put(out, at, letter);
    }
    if (bench_chance(5)) {
        put(out, at, '.');
        if (how == ModelSpellProgram && bench_chance(50)) {
            put(out, at, '.');
        }
    } else if (bench_chance(5)) {
        put(out, at, ' ');
    }
}

static void put_separator(model_spell_t how, bool doubles, char *out, size_t *at)
{
    bool slash = how == ModelSpellProgram && bench_chance(15);

    put(out, at, slash ? '/' : '\\');
    while (doubles && bench_chance(8)) {
        put(out, at, slash ? '/' : '\\');
    }
}

/* A way that comes back to where it was: "." or a name and "..", before the next name. */
static void put_detour(char *out, size_t *at)
{
    static const char *const detours[] = {".\\",    "NONE\\..\\", "A\\..\\",
                                          "FO/../", "./",         "B\\.\\..\\"};

    for (const char *letter = detours[bench_any(6)]; *letter != '\0'; letter++) {
        put(out, at, *letter);
    }
}

void model_spell(const Model *model, int entry, model_spell_t how, int here, char out[MODEL_PATH])
{
    int way[MODEL_ENTRIES];
    int length = way_to(model, entry, way);
    int from = 0;
    size_t at = 0;

    out[0] = '\0';
    if (how == ModelSpellServed) {
        put(out, &at, '\\');
    } else if (bench_chance(40)) {
        /* From the folder the program is in: up from it as far as the two ways part, then down. */
        int current[MODEL_ENTRIES];
        int depth = way_to(model, here, current);

        while (from < depth && from < length && current[from] == way[from]) {
            from++;
        }
        if (bench_chance(30)) {
            put(out, &at, bench_chance(50) ? 'C' : 'c');
            put(out, &at, ':');
        }
        for (int up = from; up < depth; up++) {
            put(out, &at, '.');
            put(out, &at, '.');
            if (up + 1 < depth || from < length) {
                put_separator(how, false, out, &at);
            }
        }
        if (from == depth && from == length) {
            /* Where the program is. */
            put(out, &at, '.');
            return;
        }
    } else {
        if (bench_chance(70)) {
            put(out, &at, bench_chance(50) ? 'C' : 'c');
            put(out, &at, ':');
        }
        put(out, &at, how == ModelSpellProgram && bench_chance(20) ? '/' : '\\');
    }
    for (int place = from; place < length; place++) {
        if (how == ModelSpellProgram && bench_chance(10)) {
            put_detour(out, &at);
        }
        put_name(&model->entries[way[place]], how, out, &at);
        if (place + 1 < length) {
            put_separator(how, true, out, &at);
        }
    }
    if (how == ModelSpellProgram && length != 0 && from < length && bench_chance(8)) {
        put(out, &at, '\\');
        put(out, &at, '.');
    }
}

int model_read(const Model *model, const char *full)
{
    int at = MODEL_ROOT;

    full += full[0] != '\0' && full[1] == ':' ? 2 : 0;
    while (*full != '\0') {
        char name[MODEL_PATH];
        size_t length = 0;

        while (*full == '\\') {
            full++;
        }
        while (*full != '\0' && *full != '\\' && length + 1 < sizeof(name)) {
            name[length++] = *full++;
        }
        if (length == 0) {
            break;
        }
        while (length != 0 && (name[length - 1] == ' ' || name[length - 1] == '.')) {
            length--;
        }
        name[length] = '\0';
        if (length == 0 || (at >= 0 && !model->entries[at].folder)) {
            return MODEL_NONE;
        }
        at = model_in(model, at, name);
        if (at == MODEL_NONE) {
            return MODEL_NONE;
        }
    }

    return at;
}
