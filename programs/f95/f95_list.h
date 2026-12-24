/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * BOOT.TXT, the list of what F95 starts: the kernel and the boot modules, as
 * a GRUB menu entry names them for a boot from an ISO. Each line is one of
 *
 *   kernel FILE [WORD...]   the kernel, and the words its command line
 *                           carries after its own path
 *   module FILE [LINE...]   a boot module, and what its line says after its
 *                           own path: its names and its arguments
 *
 * Blank lines and lines starting with '#' are left alone. FILE is a name in
 * the folder that holds BOOT.TXT. Real-mode DOS has no long names, so it is a
 * short one, and there is no path to give.
 */

#ifndef _F95_LIST_H_
#define _F95_LIST_H_

#include <stdbool.h>
#include <stdint.h>

/* An 8.3 name and its terminator. */
#define F95_LIST_FILE_SIZE 13
/* The kernel keeps 127 bytes of its command line and 255 of a module's (ADR-355). */
#define F95_LIST_COMMAND_SIZE 128
#define F95_LIST_LINE_SIZE 256
#define F95_LIST_MODULES_MAX 32

typedef struct F95Module
{
    char file[F95_LIST_FILE_SIZE];
    char line[F95_LIST_LINE_SIZE];
} F95Module;

typedef struct F95List
{
    char kernel[F95_LIST_FILE_SIZE];
    char words[F95_LIST_COMMAND_SIZE];
    F95Module modules[F95_LIST_MODULES_MAX];
    uint32_t modules_len;
} F95List;

typedef enum
{
    F95ListOk,
    F95ListNoKernel,
    F95ListSecondKernel,
    F95ListUnknownLine,
    F95ListNoFile,
    F95ListBadFile,
    F95ListTooLong,
    F95ListTooManyModules
} f95_list_result_t;

/**
 * @brief Read BOOT.TXT's text
 *
 * @param text The file's bytes, not terminated
 * @param size How many bytes it has
 * @param out The kernel, its words and the modules, in the file's order
 * @param line_number The line a failure is about, counted from 1; 0 for one
 *        that is about the whole file
 * @return F95ListOk, or what is wrong with the file
 */
f95_list_result_t f95_list_read(const char *text, uint32_t size, F95List *out,
                                uint32_t *line_number);

/**
 * @brief Whether F95's own command line asks for Forever95's messages
 *
 * @param tail What follows F95's name there, not terminated
 * @param length How many characters it has
 * @return true when one of its words is /messages, in capitals or not
 */
bool f95_list_messages_asked(const char *tail, uint32_t length);

/**
 * @brief The kernel's command line: its path, the word "dos", then its words
 *
 * The path comes first because GRUB puts it there. The word "dos" tells the
 * kernel that a DOS it can go back to started it, and comes before the
 * list's words, since a test kernel takes the last word as its suite.
 *
 * @param folder The folder BOOT.TXT is in, ending in a backslash
 * @param messages Whether the word "messages" goes before the list's words,
 *        for init to show Forever95's messages as it starts (ADR-800)
 * @return false when it would be longer than the kernel keeps
 */
bool f95_list_command_line(const char *folder, const F95List *list, bool messages, char *out,
                           uint32_t out_size);

/**
 * @brief A module's line: its path, then what BOOT.TXT gives after its name
 *
 * @param folder The folder BOOT.TXT is in, ending in a backslash
 * @return false when it would be longer than the kernel keeps
 */
bool f95_list_module_line(const char *folder, const F95Module *module, char *out,
                          uint32_t out_size);

#endif
