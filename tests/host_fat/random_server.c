/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What is asked of the FAT server by chance: files and folders made, written,
 * moved, copied and taken away by any way to write their names, each answer held
 * to the model's, and then the whole disk: what was not asked for is there, byte
 * for byte, and the volume is sound.
 */

#include "random_tests.h"

#include <stdio.h>
#include <string.h>

#include "bench.h"
#include "model.h"

/* The steps of a round, and after how many of them the whole disk is looked at. */
#define STEPS 48U
#define LOOK_EVERY 12U

static Model model;

/* The disk is nearly full in this round: what needs room may fail, and leaves all as it was. */
static bool tight;

/* A file held open, or MODEL_NONE: it is not to move or to go; and whether it goes after. */
static int held = MODEL_NONE;
static uint32_t held_open;
static bool held_goes;

static const uint8_t *bytes_of(const ModelEntry *entry)
{
    static uint8_t bytes[FS_DATA_SIZE];

    for (uint32_t at = 0; at < entry->size; at++) {
        bytes[at] = model_byte(entry, at);
    }

    return bytes;
}

static void any_disk(void)
{
    BenchDisk shape = {.bits = 16, .cluster_sectors = 1, .clusters = 4200, .root_entries = 512};

    switch (bench_any(10)) {
    case 0:
        /* Every FAT32 is a large one. */
        shape = (BenchDisk) {.bits = 32, .cluster_sectors = 1, .clusters = 65600};
        break;
    case 1:
    case 2:
    case 3:
        shape = (BenchDisk) {.bits = 12,
                             .cluster_sectors = 1U << bench_any(3),
                             .clusters = 2500,
                             .root_entries = 512};
        break;
    case 4:
        shape.cluster_sectors = 4;
        break;
    default:
        break;
    }
    bench_start(&shape);
}

static void held_back(void)
{
    if (held != MODEL_NONE) {
        (void) bench_ask(&(BenchAsk) {.op = FS_OP_CLOSE, .arguments = {held_open}});
        if (held_goes) {
            model_take(&model, held);
        }
        held = MODEL_NONE;
    }
}

static void hold_one(void)
{
    char path[MODEL_PATH];
    int file = model_any(&model, true, false);

    held_back();
    if (file == MODEL_NONE) {
        return;
    }
    model_spell(&model, file, ModelSpellServed, MODEL_ROOT, path);
    held_goes = !model.entries[file].read_only && bench_chance(40);

    const FsSlot *slot =
        bench_ask(&(BenchAsk) {.op = FS_OP_OPEN,
                               .name = path,
                               .arguments = {FS_ACCESS_READ, FS_SHARE_READ | FS_SHARE_WRITE, 3, 0,
                                             held_goes ? FS_OPEN_DELETE_ON_CLOSE : 0}});

    if (slot->error == 0) {
        held = file;
        held_open = slot->results[0];
    }
}

static int any_folder(void)
{
    int folder = bench_chance(30) ? MODEL_ROOT : model_any(&model, false, true);

    return folder == MODEL_NONE ? MODEL_ROOT : folder;
}

/* A name in a folder, the folder's own written in any way. */
static void name_in(int folder, const char *name, char out[MODEL_PATH])
{
    char way[MODEL_PATH];

    model_spell(&model, folder, ModelSpellServed, MODEL_ROOT, way);
    snprintf(out, MODEL_PATH, "%.300s%s%s", way, folder == MODEL_ROOT ? "" : "\\", name);
}

/* Where something is to get: a new name somewhere, or the place of what is there. */
typedef struct
{
    int folder;
    int there;
    char name[MODEL_NAME];
    char path[MODEL_PATH];
} Goal;

/* The last name of a path as it is stored: without the blanks and dots at its end. */
static void last_of(const char *path, char out[MODEL_NAME])
{
    size_t length = strlen(path);
    size_t from;

    while (length != 0 && (path[length - 1] == ' ' || path[length - 1] == '.')) {
        length--;
    }
    from = length;
    while (from != 0 && path[from - 1] != '\\') {
        from--;
    }
    snprintf(out, MODEL_NAME, "%.*s", (int) (length - from), path + from);
}

static void any_goal(bool is_folder, int not_in, Goal *goal)
{
    goal->there = bench_chance(35) ? model_any(&model, true, true) : MODEL_NONE;
    if (goal->there != MODEL_NONE) {
        goal->folder = model.entries[goal->there].in;
        model_spell(&model, goal->there, ModelSpellServed, MODEL_ROOT, goal->path);
        last_of(goal->path, goal->name);
        return;
    }
    /* Into what is to move, now and then: a folder into itself. */
    goal->folder = any_folder();
    for (int tries = 0; not_in >= 0 && tries < 20 && !model_lies_in(&model, goal->folder, not_in);
         tries++) {
        goal->folder = any_folder();
    }
    model_new_name(&model, goal->folder, is_folder, goal->name);
    name_in(goal->folder, goal->name, goal->path);
}

/* Whether a file's bytes and a new name of it are sure to find room. */
static bool has_room(uint32_t size)
{
    uint32_t bytes;

    return !tight || bench_free(&bytes) >= size / bytes + 2;
}

static bool same_answer(const char *what, const char *name, const char *name2, uint32_t error,
                        bool wanted, bool room)
{
    if ((error == 0) == wanted || (wanted && !room)) {
        return true;
    }
    printf("%s \"%s\"%s%s%s: %u, which is to %s\n", what, name, name2 != NULL ? " to \"" : "",
           name2 != NULL ? name2 : "", name2 != NULL ? "\"" : "", (unsigned int) error,
           wanted ? "work" : "fail");

    return false;
}

static bool make_one(void)
{
    Goal goal;
    uint32_t error;

    any_goal(true, MODEL_NONE, &goal);

    bool room = has_room(1);

    error = bench_name(FS_OP_MAKE_DIRECTORY, goal.path, 0);
    if (error == 0 && goal.there == MODEL_NONE) {
        int added = model_add(&model, goal.folder, goal.name, true);

        if (added == MODEL_NONE) {
            return bench_name(FS_OP_REMOVE_DIRECTORY, goal.path, 0) == 0;
        }
        model_learn(&model, added);
    }

    return same_answer("make", goal.path, NULL, error, goal.there == MODEL_NONE, room);
}

static bool store_one(void)
{
    ModelEntry fresh = {.size = bench_any(5000), .made_of = bench_any(0x10000)};
    Goal goal;

    any_goal(false, MODEL_NONE, &goal);

    ModelEntry *there = goal.there != MODEL_NONE ? &model.entries[goal.there] : NULL;
    bool wanted = there == NULL || (!there->folder && !there->read_only);
    bool room = has_room(fresh.size);
    uint32_t error;

    /* One that is written over is emptied first: that is what was asked for, room or not. */
    if ((goal.there == held && held != MODEL_NONE) || (tight && there != NULL)) {
        return true;
    }
    error = bench_store(goal.path, bytes_of(&fresh), fresh.size);
    if (error != 0 && wanted && !room) {
        (void) bench_name(FS_OP_DELETE, goal.path, 0);
    }
    if (error == 0 && wanted) {
        int added = there == NULL ? model_add(&model, goal.folder, goal.name, false) : goal.there;

        if (added == MODEL_NONE) {
            return bench_name(FS_OP_DELETE, goal.path, 0) == 0;
        }
        model.entries[added].size = fresh.size;
        model.entries[added].made_of = fresh.made_of;
        model.entries[added].any_bytes = false;
        if (there == NULL) {
            model_learn(&model, added);
        }
    }

    return same_answer("store", goal.path, NULL, error, wanted, room);
}

static bool delete_one(void)
{
    int target = model_any(&model, true, true);
    char name[MODEL_PATH];

    if (target == MODEL_NONE) {
        return true;
    }
    model_spell(&model, target, ModelSpellServed, MODEL_ROOT, name);

    const ModelEntry *entry = &model.entries[target];
    bool wanted = !entry->folder && !entry->read_only && target != held;
    uint32_t error = bench_name(FS_OP_DELETE, name, 0);

    if (error == 0) {
        model_take(&model, target);
    }

    return same_answer("delete", name, NULL, error, wanted, true);
}

static bool remove_one(void)
{
    int target = model_any(&model, bench_chance(20), true);
    char name[MODEL_PATH];

    if (target == MODEL_NONE) {
        return true;
    }
    model_spell(&model, target, ModelSpellServed, MODEL_ROOT, name);

    bool wanted = model.entries[target].folder && model_children(&model, target) == 0;
    uint32_t error = bench_name(FS_OP_REMOVE_DIRECTORY, name, 0);

    if (error == 0) {
        model_take(&model, target);
    }

    return same_answer("remove", name, NULL, error, wanted, true);
}

static bool move_one(void)
{
    int from = model_any(&model, true, true);
    char name[MODEL_PATH];
    Goal goal;

    if (from == MODEL_NONE) {
        return true;
    }

    ModelEntry *entry = &model.entries[from];

    any_goal(entry->folder, entry->folder && bench_chance(25) ? from : MODEL_NONE, &goal);
    model_spell(&model, from, ModelSpellServed, MODEL_ROOT, name);

    bool itself = goal.there == from;
    /* A file that is open stays; a folder takes it along, and does not go into itself. */
    bool wanted =
        from != held && (itself || (goal.there == MODEL_NONE &&
                                    !(entry->folder && model_lies_in(&model, goal.folder, from))));
    bool room = has_room(1);
    uint32_t error = bench_names(FS_OP_MOVE, name, goal.path, 0);

    if (error == 0 && wanted) {
        entry->in = goal.folder;
        snprintf(entry->name, sizeof(entry->name), "%s", goal.name);
        model_learn(&model, from);
    }

    return same_answer("move", name, goal.path, error, wanted, room);
}

static bool copy_one(void)
{
    int from = model_any(&model, true, bench_chance(20));
    uint32_t refuses = bench_chance(33) ? 1 : 0;
    char name[MODEL_PATH];
    Goal goal;

    if (from == MODEL_NONE) {
        return true;
    }
    any_goal(false, MODEL_NONE, &goal);
    model_spell(&model, from, ModelSpellServed, MODEL_ROOT, name);

    const ModelEntry *there = goal.there != MODEL_NONE ? &model.entries[goal.there] : NULL;
    bool wanted = !model.entries[from].folder &&
                  (there == NULL || (refuses == 0 && !there->folder && goal.there != from &&
                                     goal.there != held && !there->read_only));
    bool room = has_room(model.entries[from].size);

    /* One that is written over is emptied before it is known whether the other has room. */
    if (tight && there != NULL) {
        return true;
    }

    uint32_t error = bench_names(FS_OP_COPY, name, goal.path, refuses);

    /* What did not fit is left half. */
    if (error != 0 && wanted && !room) {
        (void) bench_name(FS_OP_DELETE, goal.path, 0);
    }
    if (error == 0 && wanted) {
        int added = there == NULL ? model_add(&model, goal.folder, goal.name, false) : goal.there;

        if (added == MODEL_NONE) {
            (void) bench_name(FS_OP_SET_ATTRIBUTES, goal.path, 0x20);
            return bench_name(FS_OP_DELETE, goal.path, 0) == 0;
        }
        model.entries[added].size = model.entries[from].size;
        model.entries[added].made_of = model.entries[from].made_of;
        model.entries[added].any_bytes = model.entries[from].any_bytes;
        model.entries[added].read_only = model.entries[from].read_only;
        if (there == NULL) {
            model_learn(&model, added);
        }
    }

    return same_answer("copy", name, goal.path, error, wanted, room);
}

static bool mark_one(void)
{
    int target = model_any(&model, true, bench_chance(30));
    bool read_only = bench_chance(50);
    char name[MODEL_PATH];

    if (target == MODEL_NONE || (target == held && held_goes)) {
        return true;
    }
    model_spell(&model, target, ModelSpellServed, MODEL_ROOT, name);

    uint32_t error = bench_name(FS_OP_SET_ATTRIBUTES, name, read_only ? 0x21 : 0x20);

    model.entries[target].read_only = error == 0 ? read_only : model.entries[target].read_only;

    return same_answer("mark", name, NULL, error, true, true);
}

/* A name that something has, and a character after it that no name has: it names nothing. */
static bool cut_one(void)
{
    static const uint32_t ops[] = {FS_OP_DELETE,
                                   FS_OP_REMOVE_DIRECTORY,
                                   FS_OP_MAKE_DIRECTORY,
                                   FS_OP_SET_ATTRIBUTES,
                                   FS_OP_ATTRIBUTES,
                                   FS_OP_MOVE,
                                   FS_OP_COPY};
    static const char *const ends[] = {"\t", "\n", "\x01X", "\r\n", "\n\\X", "\x1F\\FILE.TXT"};
    uint32_t op = ops[bench_any(sizeof(ops) / sizeof(ops[0]))];
    int target = model_any(&model, true, true);
    char name[MODEL_PATH];
    char other[MODEL_PATH];
    bool second = (op == FS_OP_MOVE || op == FS_OP_COPY) && bench_chance(50);

    if (target == MODEL_NONE) {
        return true;
    }
    model_path(&model, target, name);
    name_in(MODEL_ROOT, "NEW.TXT", other);
    strcat(second ? other : name, ends[bench_any(sizeof(ends) / sizeof(ends[0]))]);

    return same_answer("a cut name", name, other, bench_names(op, name, other, 0), false, true);
}

/*
 * A '\\' at the end of a name: a folder's may have one where no file can be
 * meant, a file's never, and two are none's (Q138ODD).
 */
static bool separator_one(void)
{
    static const uint32_t ops[] = {FS_OP_ATTRIBUTES, FS_OP_SET_ATTRIBUTES, FS_OP_DELETE,
                                   FS_OP_MOVE,       FS_OP_COPY,           FS_OP_OPEN};
    uint32_t op = ops[bench_any(sizeof(ops) / sizeof(ops[0]))];
    int target = model_any(&model, true, true);
    bool two = bench_chance(30);
    bool second = (op == FS_OP_MOVE || op == FS_OP_COPY) && bench_chance(50);
    char name[MODEL_PATH];
    char other[MODEL_PATH];

    if (target == MODEL_NONE) {
        return true;
    }
    model_spell(&model, target, ModelSpellServed, MODEL_ROOT, name);
    name_in(MODEL_ROOT, "NEW.TXT", other);
    strcat(second ? other : name, two ? "\\\\" : "\\");

    bool wanted = (op == FS_OP_ATTRIBUTES || op == FS_OP_SET_ATTRIBUTES) && !two &&
                  model.entries[target].folder;
    uint32_t argument = op == FS_OP_SET_ATTRIBUTES
                            ? (model.entries[target].read_only ? 0x21U : 0x20U)
                        : op == FS_OP_OPEN ? FS_ACCESS_READ
                                           : 0U;
    uint32_t error =
        op == FS_OP_OPEN
            ? bench_ask(&(BenchAsk) {.op = op, .name = name, .arguments = {argument, 3, 3}})->error
            : bench_names(op, name, other, argument);

    return same_answer("a name that ends", name, other, error, wanted, true);
}

/* The volume's sectors read and written back as they were, past its files. */
static bool raw_one(void)
{
    static uint8_t bytes[8 * FS_SECTOR_SIZE];
    uint32_t count = 1 + bench_any(8);
    uint32_t first = bench_any(600);
    const FsSlot *slot = bench_ask(&(BenchAsk) {
        .op = FS_OP_READ_SECTORS, .arguments = {FS_SECTORS_VOLUME, first, count, count}});

    if (slot->error != 0) {
        return same_answer("read sectors", "", NULL, slot->error, true, true);
    }
    memcpy(bytes, slot->data, count * FS_SECTOR_SIZE);

    return same_answer("write sectors", "", NULL,
                       bench_ask(&(BenchAsk) {.op = FS_OP_WRITE_SECTORS,
                                              .arguments = {FS_SECTORS_VOLUME, first, count, count},
                                              .data = bytes,
                                              .length = count * FS_SECTOR_SIZE})
                           ->error,
                       true, true);
}

static bool mount_again(void)
{
    held_back();

    return same_answer("mount again", "", NULL, bench_name(FS_OP_REMOUNT, NULL, 0), true, true);
}

static bool step(void)
{
    switch (bench_any(21)) {
    case 0:
    case 1:
    case 2:
        return make_one();
    case 3:
    case 4:
    case 5:
    case 6:
        return store_one();
    case 7:
    case 8:
        return delete_one();
    case 9:
    case 10:
        return remove_one();
    case 11:
    case 12:
    case 13:
    case 14:
        return move_one();
    case 15:
    case 16:
        return copy_one();
    case 17:
        return mark_one();
    case 18:
        return cut_one();
    case 19:
        return separator_one();
    default:
        break;
    }
    switch (bench_any(4)) {
    case 0:
        hold_one();
        return true;
    case 1:
        held_back();
        return true;
    case 2:
        return raw_one();
    default:
        return mount_again();
    }
}

static bool all_is_there(void)
{
    const char *fault;

    if (model_differs(&model)) {
        return false;
    }
    fault = bench_fault();
    if (fault != NULL) {
        printf("the volume: %s\n", fault);
    }

    return fault == NULL;
}

/* All of the disk but a few clusters taken by a file that is as long as it has to be. */
static bool fill_up(uint32_t few)
{
    int filler = model_add(&model, MODEL_ROOT, "FILLER.BIN", false);
    uint32_t bytes;

    /* Its entry is there first: a FAT32's root may grow for it. */
    if (filler == MODEL_NONE || bench_store("\\FILLER.BIN", NULL, 0) != 0) {
        return false;
    }

    uint32_t clusters = bench_free(&bytes);

    few = few < clusters ? few : clusters;
    model.entries[filler].size = (clusters - few) * bytes;
    model.entries[filler].any_bytes = true;

    return bench_stretch("\\FILLER.BIN", model.entries[filler].size) == 0;
}

static bool operations_round(uint32_t seed)
{
    bench_seed(seed);
    any_disk();
    if (!model_grow(&model, 12, 8)) {
        return false;
    }
    tight = bench_chance(30);
    if (tight && !fill_up(bench_any(12))) {
        printf("the disk was not filled in round %u\n", (unsigned int) seed);
        return false;
    }
    for (uint32_t number = 1; number <= STEPS; number++) {
        bool looks = random_explains || number % LOOK_EVERY == 0 || number == STEPS;

        if (!step() || (looks && !all_is_there())) {
            printf("at step %u of round %u\n", (unsigned int) number, (unsigned int) seed);
            return false;
        }
    }

    return true;
}

bool random_operations(uint32_t seed)
{
    return bench_apart(operations_round, seed);
}

/* A folder with no room for another name, on a disk with so many clusters for it to grow. */
static bool full_folder(uint32_t few, uint32_t *names_out)
{
    char name[MODEL_PATH];
    int folder = model_add(&model, MODEL_ROOT, "FO", true);
    uint32_t bytes;

    if (bench_name(FS_OP_MAKE_DIRECTORY, "\\FO", 0) != 0) {
        return false;
    }
    (void) bench_free(&bytes);
    /* As many names as its first cluster holds beside "." and "..". */
    for (uint32_t number = 2; number < bytes / 32U; number++) {
        snprintf(name, sizeof(name), "N%u", (unsigned int) number);
        if (model_add(&model, folder, name, false) == MODEL_NONE) {
            return false;
        }
        snprintf(name, sizeof(name), "\\FO\\N%u", (unsigned int) number);
        if (bench_store(name, NULL, 0) != 0) {
            return false;
        }
    }
    *names_out = bytes / 32U - 2;

    return fill_up(few);
}

/*
 * A file whose name is to have other letters, which takes an entry more than
 * it has, keeps the name.
 */
static bool full_letters(void)
{
    char name[MODEL_PATH];
    char other[MODEL_PATH];
    uint32_t names;

    if (!full_folder(0, &names)) {
        return false;
    }
    snprintf(name, sizeof(name), "\\FO\\N%u", (unsigned int) (2 + bench_any(names)));
    snprintf(other, sizeof(other), "\\FO\\n%s", name + 5);

    return bench_names(FS_OP_MOVE, name, other, 0) != 0 && all_is_there();
}

/*
 * One more folder is not made in it: the cluster that one had got by then is
 * free again, on the disk as well, as a disk shows that is read and written
 * past its files, or mounted again.
 */
static bool full_make(bool mounts)
{
    uint32_t names;
    uint32_t bytes;

    return full_folder(1, &names) && bench_name(FS_OP_MAKE_DIRECTORY, "\\FO\\NEW", 0) != 0 &&
           (mounts ? mount_again() : raw_one()) && all_is_there() && bench_free(&bytes) == 1;
}

static bool full_round(uint32_t seed)
{
    bench_seed(seed);
    any_disk();

    bool right = seed % 3 == 0 ? full_letters() : full_make(seed % 3 == 1);

    if (!right) {
        printf("with a full folder, round %u\n", (unsigned int) seed);
    }

    return right;
}

bool random_full(uint32_t seed)
{
    return bench_apart(full_round, seed);
}
