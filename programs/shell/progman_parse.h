/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Program Manager's DDE commands as its server reads them (ADR-230): an
 * execute string of bracketed commands, "[CreateGroup(Name)][AddItem(...)]",
 * each a name and up to ten arguments separated by commas, an argument in
 * quotes keeping its commas and spaces. A pure reader, held on the host.
 */

#ifndef PROGMAN_PARSE_H
#define PROGMAN_PARSE_H

#include <stdbool.h>
#include <stdint.h>

#define PROGMAN_NAME_SIZE 32
#define PROGMAN_ARGUMENT_SIZE 260
/* One more than AddItem takes, so that a tenth is seen and refused (98P2:25-27). */
#define PROGMAN_ARGUMENTS_MAX 10

typedef struct
{
    char name[PROGMAN_NAME_SIZE];
    uint32_t count;
    char arguments[PROGMAN_ARGUMENTS_MAX][PROGMAN_ARGUMENT_SIZE];
    /* Whether each argument was given at all: "AddItem(a,,b)" has an empty second one. */
    bool given[PROGMAN_ARGUMENTS_MAX];
    /* Whether each was in quotes, which AddItem's command line keeps whole (98P2:145-162). */
    bool quoted[PROGMAN_ARGUMENTS_MAX];
} ProgmanCommand;

/**
 * @brief The command at @p *at in @p text, read into @p command, and @p *at moved past it
 * @return false at the end of the text or when what is there is not a command
 */
bool progman_parse_next(const char *text, uint32_t *at, ProgmanCommand *command);

/** @brief Whether @p command is called @p name, without regard to case */
bool progman_is(const ProgmanCommand *command, const char *name);

/** @brief An argument as a number, @p fallback when it is not one or not given */
int32_t progman_number(const ProgmanCommand *command, uint32_t index, int32_t fallback);

#endif /* PROGMAN_PARSE_H */
