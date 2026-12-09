/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_COMMAND_H_
#define _VMHOST_COMMAND_H_

/*
 * What a DOS host reads from the command line its starter gave: the program
 * as the command spells it, the name its window is titled with, and the
 * tail DOS hands the program (ADR-273). Pure: no Windows call, no C runtime.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The longest tail a PSP holds: its count byte and CR take the other two of 128. */
#define COMMAND_TAIL_MAX 126U

/* The command line's first word, quotes taken off, and what follows it. */
typedef struct
{
    const char *program;
    uint32_t length;
    const char *rest;
} CommandSplit;

/**
 * @brief Find the program a command line starts with, quoted or not
 *
 * @return Whether there is one
 */
bool command_split(const char *line, CommandSplit *split_out);

/**
 * @brief The tail DOS gives the program: the rest, its leading space kept
 *
 * At most COMMAND_TAIL_MAX characters (PROVISIONAL: B8 measures a longer
 * one), and @p tail_out has room for them and a terminator.
 *
 * @return Its length
 */
uint32_t command_tail(const CommandSplit *split, char *tail_out);

/**
 * @brief The program's name as the command spells it, without directory or extension
 *
 * Windows 95 titles a DOS program's window so (W1 §8).
 *
 * @return Its length, cut to @p size - 1
 */
uint32_t command_name(const CommandSplit *split, char *name_out, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_COMMAND_H_ */
