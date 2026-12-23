/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The FreeDOS packages Setup's CD carries, by its FREEDOS.INI
 * (tools/freedos_set.py, ADR-603): the groups the wizard offers, by what they
 * are for, each package's group and sizes, and the commands that start its
 * programs. The packages of no group are always installed: they start FreeDOS.
 * The others are chosen one by one, and a group is as its packages are.
 * Windows' components are such a list too (components.h). No Windows call, so
 * the host tests hold it.
 */

#ifndef _PACKAGES_H_
#define _PACKAGES_H_

#include <stdbool.h>
#include <stdint.h>

#define SETUP_PACKAGE_NAME 9U
#define SETUP_PACKAGE_TITLE 40U
/* The place in the list that no package has. */
#define SETUP_PACKAGE_NONE 0xFFFFFFFFU
#define SETUP_GROUP_NAME 48U
#define SETUP_COMMAND_PROGRAM 64U
/* The group of the packages that are no choice. */
#define SETUP_GROUP_ALWAYS 0xFFFFFFFFU
/* The group of those that are not there to be installed, whatever is chosen. */
#define SETUP_GROUP_ABSENT 0xFFFFFFFEU

/* What the wizard offers: what the CD's list calls it, and its name. */
typedef struct SetupGroup
{
    char key[SETUP_PACKAGE_NAME];
    char name[SETUP_GROUP_NAME];
} SetupGroup;

/* What files take: their bytes, and how many they are, folders with them. */
typedef struct SetupPackageSize
{
    uint32_t bytes;
    uint32_t count;
} SetupPackageSize;

typedef struct SetupPackage
{
    char name[SETUP_PACKAGE_NAME];
    /* What the wizard calls it. */
    char title[SETUP_PACKAGE_TITLE];
    /* Its group's place in [Groups]. */
    uint32_t group;
    SetupPackageSize files;
    SetupPackageSize sources;
    /* The place in the list of the one it does not work without, which comes with it. */
    uint32_t needs;
    bool chosen;
    /* The choice setup_packages_put_back goes back to. */
    bool kept;
} SetupPackage;

/* The CD's packages, in [Packages]'s order. */
typedef struct SetupPackageList
{
    SetupPackage *packages;
    uint32_t count;
} SetupPackageList;

/* How much of a group is installed. */
typedef enum
{
    SetupChoiceNone,
    SetupChoicePart,
    SetupChoiceAll
} setup_choice_t;

/* What is typed at the prompt for a program that is in a folder of its own. */
typedef struct SetupCommand
{
    char name[SETUP_PACKAGE_NAME];
    /* The program, as the package's archive spells it. */
    char program[SETUP_COMMAND_PROGRAM];
    /* It looks for its other files in the folder one is in, so it starts in its own. */
    bool in_its_folder;
} SetupCommand;

typedef enum
{
    SetupPackagesOk,
    SetupPackagesEnd,
    /* A line that says no such thing. */
    SetupPackagesBad
} setup_packages_result_t;

/**
 * @brief The group at @p index in [Groups]; false past the last one
 */
bool setup_packages_group(const char *text, uint32_t length, uint32_t index, SetupGroup *group);

/**
 * @brief How many packages [Packages] has, for the room a list of them takes
 */
uint32_t setup_packages_count(const char *text, uint32_t length);

/**
 * @brief Read [Packages] and [Needs] into @p list, which has room for its
 *        count of packages, every one chosen; false when a line is no package,
 *        or names a group or a package the lists do not have
 */
bool setup_packages_read(const char *text, uint32_t length, SetupPackageList *list);

/**
 * @brief The next command [Commands] has for the package called @p package
 * @param cursor Where the search goes on from: 0 the first time
 */
setup_packages_result_t setup_packages_command(const char *text, uint32_t length,
                                               const char *package, uint32_t *cursor,
                                               SetupCommand *command);

/**
 * @brief Whether Setup installs the list's package at @p index: one chosen,
 *        one that is no choice, or one that another chosen needs; never one
 *        that is not there
 */
bool setup_packages_installs(const SetupPackageList *list, uint32_t index);

/**
 * @brief The first package chosen that needs the one at @p index;
 *        SETUP_PACKAGE_NONE when none does
 */
uint32_t setup_packages_needed_by(const SetupPackageList *list, uint32_t index);

/**
 * @brief Choose every package of @p group, or none
 */
void setup_packages_choose(SetupPackageList *list, uint32_t group, bool chosen);

/**
 * @brief Keep every choice as it is, for setup_packages_put_back
 */
void setup_packages_keep(SetupPackageList *list);

void setup_packages_put_back(SetupPackageList *list);

/**
 * @brief How many packages of @p group Setup installs, and how many it has
 */
uint32_t setup_packages_installed(const SetupPackageList *list, uint32_t group, uint32_t *all);

/**
 * @brief How much of @p group Setup installs
 */
setup_choice_t setup_packages_choice(const SetupPackageList *list, uint32_t group);

/**
 * @brief Whether a package's file @p name, as its archive spells it, is one
 *        of the package's sources
 */
bool setup_packages_is_source(const char *name, uint32_t name_length);

/**
 * @brief Whether it is one that starts the package's program from elsewhere:
 *        Setup writes its own, by [Commands]
 */
bool setup_packages_is_link(const char *name, uint32_t name_length);

/**
 * @brief Where a package's file goes, into @p out: under @p dos_dir, or for a
 *        game or a tool in the folder of @p dos_dir's drive that FreeDOS's
 *        package manager gives it; a short name in capitals, as DOS keeps it.
 *        False when it does not fit or would leave the folder
 */
bool setup_packages_target(const char *name, uint32_t name_length, const char *dos_dir, char *out,
                           uint32_t size);

/**
 * @brief What the packages of @p group take without their sources: those
 *        Setup installs of them, or all when it installs none
 */
SetupPackageSize setup_packages_group_size(const SetupPackageList *list, uint32_t group);

/**
 * @brief What everything Setup installs takes, with the sources when @p sources
 */
SetupPackageSize setup_packages_installed_size(const SetupPackageList *list, bool sources);

/**
 * @brief The most room, in KB, @p size takes in clusters of @p cluster_bytes
 */
uint32_t setup_packages_room(SetupPackageSize size, uint32_t cluster_bytes);

#endif
