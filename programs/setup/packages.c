/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "packages.h"

#include "dos/setup_ini.h"
#include "dos/setup_paths.h"

#define LINE_SIZE 128U
#define ALWAYS "ALWAYS"
#define IN_ITS_FOLDER "FOLDER"
#define WHERE_ONE_IS "HERE"

/*
 * The folders of a package that are no part of FreeDOS's own, and where they
 * go on its drive, by FDNPKG.CFG: so FDNPKG can go on with what Setup installs.
 */
static const struct
{
    const char *from;
    const char *to;
} places[] = {
    {"GAMES/", "GAMES\\"}, {"APPS/", "APPS\\"}, {"EDIT/", "APPS\\"},
    {"SOUND/", "APPS\\"},  {"UTIL/", "UTIL\\"},
};

static bool same(const char *text, uint32_t length, const char *word)
{
    for (uint32_t i = 0; i < length; i++) {
        if (word[i] == '\0' || word[i] != text[i]) {
            return false;
        }
    }

    return word[length] == '\0';
}

static bool equal(const char *text, const char *word)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return same(text, length, word);
}

/* Where "KEY=" ends in a line, its key's length in @p key; 0 for a line without one. */
static uint32_t after_key(const char *line, uint32_t *key)
{
    uint32_t at = 0;

    while (line[at] != '\0' && line[at] != '=') {
        at++;
    }
    *key = at;

    return line[at] == '=' && at != 0 ? at + 1 : 0;
}

/* The @p index-th line of [Groups]; its name starts at the returned place, 0 for none. */
static uint32_t group_line(const char *text, uint32_t length, uint32_t index, char *line,
                           uint32_t *key)
{
    uint32_t cursor = 0;

    for (uint32_t at = 0;
         setup_ini_line(text, length, "Groups", &cursor, line, LINE_SIZE) == SetupIniOk; at++) {
        if (at == index) {
            return after_key(line, key);
        }
    }

    return 0;
}

/* @p from up to its end, or as much of it as @p size leaves room for. */
static void copy_text(const char *from, char *to, uint32_t size)
{
    uint32_t at = 0;

    while (from[at] != '\0' && at + 1 < size) {
        to[at] = from[at];
        at++;
    }
    to[at] = '\0';
}

bool setup_packages_group(const char *text, uint32_t length, uint32_t index, SetupGroup *group)
{
    char line[LINE_SIZE];
    uint32_t key;
    uint32_t from = group_line(text, length, index, line, &key);

    if (from == 0) {
        return false;
    }
    copy_text(line + from, group->name, sizeof(group->name));
    line[key] = '\0';
    copy_text(line, group->key, sizeof(group->key));

    return true;
}

/* The word at @p at, and the place of the next one. */
static uint32_t word_end(const char *line, uint32_t at)
{
    while (line[at] != '\0' && line[at] != ' ') {
        at++;
    }

    return at;
}

static uint32_t skip_blanks(const char *line, uint32_t at)
{
    while (line[at] == ' ') {
        at++;
    }

    return at;
}

static bool read_number(const char *line, uint32_t *at, uint32_t *number)
{
    uint32_t from = skip_blanks(line, *at);
    uint32_t value = 0;

    *at = from;
    while (line[*at] >= '0' && line[*at] <= '9') {
        value = value * 10 + (uint32_t) (line[*at] - '0');
        (*at)++;
    }
    *number = value;

    return *at != from;
}

static bool find_group(const char *text, uint32_t length, const char *word, uint32_t word_length,
                       uint32_t *group)
{
    char line[LINE_SIZE];
    uint32_t key;

    if (same(word, word_length, ALWAYS)) {
        *group = SETUP_GROUP_ALWAYS;
        return true;
    }
    for (uint32_t index = 0; group_line(text, length, index, line, &key) != 0; index++) {
        line[key] = '\0';
        if (same(word, word_length, line)) {
            *group = index;
            return true;
        }
    }

    return false;
}

/* The next package of [Packages], the search going on from @p cursor. */
static setup_packages_result_t next_package(const char *text, uint32_t length, uint32_t *cursor,
                                            SetupPackage *package)
{
    char line[LINE_SIZE];
    uint32_t key;
    uint32_t at;
    uint32_t end;

    switch (setup_ini_line(text, length, "Packages", cursor, line, LINE_SIZE)) {
    case SetupIniOk:
        break;
    case SetupIniEnd:
        return SetupPackagesEnd;
    default:
        return SetupPackagesBad;
    }
    at = after_key(line, &key);
    if (at == 0 || key >= SETUP_PACKAGE_NAME) {
        return SetupPackagesBad;
    }
    for (uint32_t i = 0; i < key; i++) {
        package->name[i] = line[i];
    }
    package->name[key] = '\0';
    package->chosen = true;
    end = word_end(line, at);
    if (!find_group(text, length, line + at, end - at, &package->group) ||
        !read_number(line, &end, &package->files.bytes) ||
        !read_number(line, &end, &package->files.count) ||
        !read_number(line, &end, &package->sources.bytes) ||
        !read_number(line, &end, &package->sources.count) ||
        (line[end] != '\0' && line[end] != ' ')) {
        return SetupPackagesBad;
    }
    /* What is left of the line; one that is no choice has no need of a title. */
    copy_text(line + skip_blanks(line, end), package->title, sizeof(package->title));

    return SetupPackagesOk;
}

static uint32_t find_package(const SetupPackageList *list, const char *name)
{
    for (uint32_t i = 0; i < list->count; i++) {
        if (equal(list->packages[i].name, name)) {
            return i;
        }
    }

    return SETUP_PACKAGE_NONE;
}

uint32_t setup_packages_count(const char *text, uint32_t length)
{
    char line[LINE_SIZE];
    uint32_t cursor = 0;
    uint32_t count = 0;

    while (setup_ini_line(text, length, "Packages", &cursor, line, LINE_SIZE) != SetupIniEnd) {
        count++;
    }

    return count;
}

bool setup_packages_read(const char *text, uint32_t length, SetupPackageList *list)
{
    uint32_t cursor = 0;

    for (uint32_t i = 0; i < list->count; i++) {
        if (next_package(text, length, &cursor, &list->packages[i]) != SetupPackagesOk) {
            return false;
        }
    }
    for (uint32_t i = 0; i < list->count; i++) {
        char needed[SETUP_PACKAGE_NAME];

        list->packages[i].needs = SETUP_PACKAGE_NONE;
        if (setup_ini_get(text, length, "Needs", list->packages[i].name, needed, sizeof(needed))) {
            list->packages[i].needs = find_package(list, needed);
            if (list->packages[i].needs == SETUP_PACKAGE_NONE) {
                return false;
            }
        }
    }

    return true;
}

/* The word of @p line from @p at, whole, into @p out of @p size bytes. */
static bool read_word(const char *line, uint32_t *at, char *out, uint32_t size)
{
    uint32_t from = skip_blanks(line, *at);

    *at = word_end(line, from);
    if (*at == from || *at - from >= size) {
        return false;
    }
    for (uint32_t i = 0; i < *at - from; i++) {
        out[i] = line[from + i];
    }
    out[*at - from] = '\0';

    return true;
}

setup_packages_result_t setup_packages_command(const char *text, uint32_t length,
                                               const char *package, uint32_t *cursor,
                                               SetupCommand *command)
{
    char line[LINE_SIZE];
    char where[sizeof(IN_ITS_FOLDER)];
    uint32_t key;
    uint32_t at;

    for (;;) {
        switch (setup_ini_line(text, length, "Commands", cursor, line, LINE_SIZE)) {
        case SetupIniOk:
            break;
        case SetupIniEnd:
            return SetupPackagesEnd;
        default:
            return SetupPackagesBad;
        }
        at = after_key(line, &key);
        if (at != 0 && same(line, key, package)) {
            break;
        }
    }
    if (!read_word(line, &at, command->name, sizeof(command->name)) ||
        !read_word(line, &at, where, sizeof(where)) ||
        !read_word(line, &at, command->program, sizeof(command->program)) || line[at] != '\0') {
        return SetupPackagesBad;
    }
    command->in_its_folder = equal(where, IN_ITS_FOLDER);

    return command->in_its_folder || equal(where, WHERE_ONE_IS) ? SetupPackagesOk
                                                                : SetupPackagesBad;
}

bool setup_packages_installs(const SetupPackageList *list, uint32_t index)
{
    const SetupPackage *package = &list->packages[index];

    return package->group == SETUP_GROUP_ALWAYS ||
           (package->group != SETUP_GROUP_ABSENT &&
            (package->chosen || setup_packages_needed_by(list, index) != SETUP_PACKAGE_NONE));
}

/* One that is needed needs nothing itself: freedos_set.py sees to it. */
uint32_t setup_packages_needed_by(const SetupPackageList *list, uint32_t index)
{
    for (uint32_t i = 0; i < list->count; i++) {
        if (list->packages[i].needs == index && list->packages[i].chosen) {
            return i;
        }
    }

    return SETUP_PACKAGE_NONE;
}

void setup_packages_keep(SetupPackageList *list)
{
    for (uint32_t i = 0; i < list->count; i++) {
        list->packages[i].kept = list->packages[i].chosen;
    }
}

void setup_packages_put_back(SetupPackageList *list)
{
    for (uint32_t i = 0; i < list->count; i++) {
        list->packages[i].chosen = list->packages[i].kept;
    }
}

void setup_packages_choose(SetupPackageList *list, uint32_t group, bool chosen)
{
    for (uint32_t i = 0; i < list->count; i++) {
        if (list->packages[i].group == group) {
            list->packages[i].chosen = chosen;
        }
    }
}

uint32_t setup_packages_installed(const SetupPackageList *list, uint32_t group, uint32_t *all)
{
    uint32_t installed = 0;

    *all = 0;
    for (uint32_t i = 0; i < list->count; i++) {
        if (list->packages[i].group == group) {
            (*all)++;
            installed += setup_packages_installs(list, i) ? 1U : 0U;
        }
    }

    return installed;
}

setup_choice_t setup_packages_choice(const SetupPackageList *list, uint32_t group)
{
    uint32_t all;
    uint32_t installed = setup_packages_installed(list, group, &all);

    return installed == 0 ? SetupChoiceNone : installed == all ? SetupChoiceAll : SetupChoicePart;
}

static char capital(char c)
{
    return c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
}

static bool is_in(const char *name, uint32_t name_length, const char *folder)
{
    for (uint32_t i = 0; folder[i] != '\0'; i++) {
        if (i >= name_length || capital(name[i]) != folder[i]) {
            return false;
        }
    }

    return true;
}

bool setup_packages_is_source(const char *name, uint32_t name_length)
{
    return is_in(name, name_length, "SOURCE/");
}

bool setup_packages_is_link(const char *name, uint32_t name_length)
{
    return is_in(name, name_length, "LINKS/") || is_in(name, name_length, "BATLINKS/");
}

/* @p text added at @p at, when it leaves room for the end of @p out. */
static bool append(char *out, uint32_t size, uint32_t *at, const char *text)
{
    for (; *text != '\0'; text++) {
        if (*at + 1 >= size) {
            return false;
        }
        out[(*at)++] = *text;
    }

    return true;
}

bool setup_packages_target(const char *name, uint32_t name_length, const char *dos_dir, char *out,
                           uint32_t size)
{
    const char drive[] = {dos_dir[0], ':', '\\', '\0'};
    const char *folder = 0;
    uint32_t at = 0;
    uint32_t from = 0;
    uint32_t entry;

    for (uint32_t i = 0; i < sizeof(places) / sizeof(places[0]); i++) {
        if (is_in(name, name_length, places[i].from)) {
            folder = places[i].to;
            while (name[from] != '/') {
                from++;
            }
            from++;
        }
    }
    if (folder != 0 ? !append(out, size, &at, drive)
                    : !append(out, size, &at, dos_dir) || !append(out, size, &at, "\\")) {
        return false;
    }
    entry = at;
    if (folder != 0 && !append(out, size, &at, folder)) {
        return false;
    }
    if (name_length - from >= size - at) {
        return false;
    }
    for (uint32_t i = from; i < name_length; i++) {
        out[at++] = name[i] == '/' ? '\\' : capital(name[i]);
    }
    out[at] = '\0';

    return setup_paths_entry(out + entry);
}

static void add_size(SetupPackageSize *size, const SetupPackageSize *more)
{
    size->bytes += more->bytes;
    size->count += more->count;
}

SetupPackageSize setup_packages_group_size(const SetupPackageList *list, uint32_t group)
{
    bool none = setup_packages_choice(list, group) == SetupChoiceNone;
    SetupPackageSize size = {0, 0};

    for (uint32_t i = 0; i < list->count; i++) {
        if (list->packages[i].group == group && (none || setup_packages_installs(list, i))) {
            add_size(&size, &list->packages[i].files);
        }
    }

    return size;
}

SetupPackageSize setup_packages_installed_size(const SetupPackageList *list, bool sources)
{
    SetupPackageSize size = {0, 0};

    for (uint32_t i = 0; i < list->count; i++) {
        if (setup_packages_installs(list, i)) {
            add_size(&size, &list->packages[i].files);
            if (sources) {
                add_size(&size, &list->packages[i].sources);
            }
        }
    }

    return size;
}

uint32_t setup_packages_room(SetupPackageSize size, uint32_t cluster_bytes)
{
    /* Each file ends inside a cluster, at worst with all but a byte of it unused. */
    return size.bytes / 1024U + 1U + size.count * (cluster_bytes / 512U) / 2U;
}
