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
 * A choice is a bit for each group, in the order [Groups] has them. No Windows
 * call, so the host tests hold it.
 */

#ifndef _PACKAGES_H_
#define _PACKAGES_H_

#include <stdbool.h>
#include <stdint.h>

#define SETUP_PACKAGE_NAME 9U
#define SETUP_GROUP_NAME 48U
#define SETUP_COMMAND_PROGRAM 64U
/* The group of the packages that are no choice. */
#define SETUP_GROUP_ALWAYS 0xFFFFFFFFU

/* What files take: their bytes, and how many they are, folders with them. */
typedef struct SetupPackageSize
{
    uint32_t bytes;
    uint32_t count;
} SetupPackageSize;

typedef struct SetupPackage
{
    char name[SETUP_PACKAGE_NAME];
    uint32_t group;
    SetupPackageSize files;
    SetupPackageSize sources;
} SetupPackage;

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
    /* A line that is no package, or one of a group [Groups] does not have. */
    SetupPackagesBad
} setup_packages_result_t;

/**
 * @brief The name [Groups] gives its group @p index into @p name, of
 *        SETUP_GROUP_NAME bytes; false past the last one
 */
bool setup_packages_group(const char *text, uint32_t length, uint32_t index, char *name);

/**
 * @brief The next package of [Packages]
 * @param cursor Where the search goes on from: 0 the first time
 */
setup_packages_result_t setup_packages_next(const char *text, uint32_t length, uint32_t *cursor,
                                            SetupPackage *package);

/**
 * @brief The next command [Commands] has for the package called @p package
 * @param cursor Where the search goes on from: 0 the first time
 */
setup_packages_result_t setup_packages_command(const char *text, uint32_t length,
                                               const char *package, uint32_t *cursor,
                                               SetupCommand *command);

/**
 * @brief Whether a choice of @p groups installs a package
 */
bool setup_packages_chosen(const SetupPackage *package, uint32_t groups);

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
 * @brief What the packages of group @p group take, SETUP_GROUP_ALWAYS for
 *        those that are no choice, with their sources when @p sources
 */
SetupPackageSize setup_packages_size(const char *text, uint32_t length, uint32_t group,
                                     bool sources);

/**
 * @brief The most room, in KB, @p size takes in clusters of @p cluster_bytes
 */
uint32_t setup_packages_room(SetupPackageSize size, uint32_t cluster_bytes);

#endif
