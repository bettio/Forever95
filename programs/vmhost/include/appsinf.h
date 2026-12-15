/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_APPSINF_H_
#define _VMHOST_APPSINF_H_

/*
 * What APPS.INF says of a DOS program Windows 95 knows by its file's name
 * (D2, W6). Its [PIF95] section has a line a program,
 *
 *     NAME=title,icon file,icon index,directory,section,other file,PIF
 *
 * and several for a name that programs share: a line that names another
 * file counts only where that file is beside the program, and the first
 * line that counts is the program's. The title is a %key% of [Strings]. The
 * section named holds the rest, a key a line: Params, BatchFile, LowMem,
 * EMSMem, XMSMem, DPMIMem, and Enable and Disable with their three-letter
 * words. Pure: no Windows call, no C runtime.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* A title as a PIF holds one, 30 characters; Windows 95's own file has none past 29. */
#define APPS_INF_TITLE_SIZE 31U
/* A file's name, eight and three. */
#define APPS_INF_FILE_SIZE 13U
/* Parameters, and a batch file's command, as a PIF holds them: 63 characters. */
#define APPS_INF_PARAMS_SIZE 64U
/* Windows 95's own file has eight words in a line at most. */
#define APPS_INF_WORDS 16U
#define APPS_INF_WORD_SIZE 4U

/* What Params holds where the user is to be asked for the parameters. */
#define APPS_INF_PARAMS_ASK "?"
/* A memory key's -1: as much as there is. */
#define APPS_INF_MEMORY_ALL (-1)

/* A memory key: whether the section has it, and its kilobytes, 0 for None. */
typedef struct
{
    bool given;
    int32_t kilobytes;
} AppsInfMemory;

typedef struct
{
    /* The window's title; empty where the line gives none, and the program's name titles it. */
    char title[APPS_INF_TITLE_SIZE];
    /* The icon's file, empty for the system's own, and the icon's place in it. */
    char icon_file[APPS_INF_FILE_SIZE];
    uint32_t icon_index;
    /* The fourth field, 1: the program runs where it was started. Empty, in its own directory. */
    bool starts_in_place;
    /* The seventh field, 1: Windows 95 is to write the program no PIF. */
    bool no_pif;
    /* Params: the tail of a start that gives none. */
    bool has_params;
    char params[APPS_INF_PARAMS_SIZE];
    /* BatchFile: a command to run before the program. */
    char batch_file[APPS_INF_PARAMS_SIZE];
    AppsInfMemory low_memory;
    AppsInfMemory ems_memory;
    AppsInfMemory xms_memory;
    AppsInfMemory dpmi_memory;
    /* Enable's and Disable's words as the lines have them, each cut to three letters. */
    char enabled[APPS_INF_WORDS][APPS_INF_WORD_SIZE];
    uint32_t enabled_count;
    char disabled[APPS_INF_WORDS][APPS_INF_WORD_SIZE];
    uint32_t disabled_count;
} AppsInfEntry;

/** @brief Whether a file named @p file is beside the program */
typedef bool (*apps_inf_beside_t)(void *context, const char *file);

/**
 * @brief Find what an APPS.INF says of the program whose file is named @p name
 *
 * @p text is the file's bytes, @p size of them. @p name has its extension
 * and no directory, in any case. @p beside is asked about a line's other
 * file, with @p context.
 *
 * @return Whether a line counts for the program; @p entry_out is whole then
 */
bool apps_inf_find(const char *text, uint32_t size, const char *name, apps_inf_beside_t beside,
                   void *context, AppsInfEntry *entry_out);

/** @brief Whether the entry's Enable line has @p word, three letters in any case */
bool apps_inf_enables(const AppsInfEntry *entry, const char *word);

/** @brief Whether the entry's Disable line has @p word, three letters in any case */
bool apps_inf_disables(const AppsInfEntry *entry, const char *word);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_APPSINF_H_ */
