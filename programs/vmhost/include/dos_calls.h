/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* What INT 21h's calls share: their answers, and paths read from the program's memory. */
#ifndef _VMHOST_DOS_CALLS_H_
#define _VMHOST_DOS_CALLS_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "dos.h"

#define DOS_OFFSET_MASK 0xFFFFU
#define DOS_HIGH_WORDS 0xFFFF0000U
#define DOS_CARRY 0x0001U

static inline void dos_set_word(uint32_t *reg, uint16_t value)
{
    *reg = (*reg & DOS_HIGH_WORDS) | value;
}

static inline cpu_next_t dos_succeed(GuestRegs *regs)
{
    regs->eflags &= ~(uint32_t) DOS_CARRY;

    return CpuGoOn;
}

/* DOS's failure: the error in AX, the carry set. */
static inline cpu_next_t dos_fail(GuestRegs *regs, uint16_t error)
{
    dos_set_word(&regs->eax, error);
    regs->eflags |= DOS_CARRY;

    return CpuGoOn;
}

/* The NUL-ended text at @p segment : @p offset, at most @p size bytes with its NUL. */
static inline bool dos_text_at(Vm *vm, uint16_t segment, uint32_t offset, char *text,
                               uint32_t size)
{
    for (uint32_t at = 0; at < size; at++) {
        char c;

        if (!cpu_read(vm, segment, cpu_offset(vm, offset + at), &c, 1)) {
            return false;
        }
        text[at] = c;
        if (c == '\0') {
            return true;
        }
    }

    return false;
}

/* The NUL-ended path at @p segment : @p offset, at most DOS_PATH_SIZE bytes with its NUL. */
static inline bool dos_path_at(Vm *vm, uint16_t segment, uint32_t offset, char *path)
{
    for (uint32_t at = 0; at < DOS_PATH_SIZE; at++) {
        uint8_t c = 0;

        if (!cpu_read(vm, segment, cpu_offset(vm, offset + at), &c, 1)) {
            return false;
        }
        path[at] = (char) c;
        if (c == 0) {
            return true;
        }
    }

    return false;
}

/* What a call does with a name, which decides its error for one that is none. */
typedef enum
{
    /* 3Ch, 3Dh, 4Bh, 5Bh, 6Ch. */
    DosNameOpened,
    DosNameDeleted,
    /* 43h. */
    DosNameMarked,
    /* 56h, the old name and the new one. */
    DosNameRenamed,
    /* A folder made or removed. */
    DosNameFolder,
    DosNameEntered,
    /* 4Eh. */
    DosNameSearched,
    /* 60h. */
    DosNameWhole,
    DOS_NAME_USES
} dos_name_use_t;

/**
 * @brief DOS's error for a name as it is written, before anything is looked
 *        for; 0 for one that can be looked for (Q138ODD)
 *
 * @param long_names For the calls with long names, which take letters that the
 *        others do not
 */
uint16_t dos_name_error(const char *path, dos_name_use_t use, bool long_names);

/**
 * @brief dos_path_at's path as the calls from before long names take it: each
 *        part in capitals, cut to eight characters and three after its dot
 *
 * @return false with the error, for a name that dos_name_error refuses
 */
bool dos_name_at(Vm *vm, uint16_t segment, uint32_t offset, dos_name_use_t use, char *path,
                 uint16_t *error_out);

/** @brief The same for the calls with long names, which cut nothing: @p size bytes at @p path */
bool dos_long_name_at(Vm *vm, uint16_t segment, uint32_t offset, dos_name_use_t use, char *path,
                      uint32_t size, uint16_t *error_out);

/**
 * @brief A path's part as a DOS from before long names knows it, put after
 *        @p length bytes of @p result, which may be the part's own path
 *
 * @param whole For 60h, which writes a '*' as the '?'s it stands for; else it
 *        stays, and stands for the rest of its half
 * @return The new length, @p limit at most
 */
uint32_t dos_name_cut(char *result, uint32_t length, uint32_t limit, const char *part,
                      uint32_t size, bool whole);

/** @brief A path's drive, 0 for A:, from its letter or else the current one */
uint8_t dos_drive_of(const Dos *dos, const char *path);

/** @brief Whether a path has '*' or '?' in it */
bool dos_wildcards(const char *path);

/*
 * DOS's record of a search, which the program's memory holds: the DTA's first
 * bytes, or those of the FCB that 11h was given. MS-DOS has the folder's
 * first cluster where its number is here, and the last four for itself.
 */
#define DOS_SEARCH_DRIVE 0x00U
#define DOS_SEARCH_TEMPLATE 0x01U
#define DOS_SEARCH_ATTRIBUTES 0x0CU
#define DOS_SEARCH_ENTRY 0x0DU
#define DOS_SEARCH_FOLDER 0x0FU
#define DOS_SEARCH_LENT 0x11U
#define DOS_SEARCH_MARK 0x13U
#define DOS_SEARCH_BYTES 0x15U
#define DOS_TEMPLATE_SIZE 11U

/** @brief A path's last part as DOS's eleven characters: blanks padding, '*' as '?'s */
void dos_template_of(const char *path, uint8_t *template);

/**
 * @brief A search begun: the first name @p pattern fits, and @p record, but
 *        for its drive, as the program is to keep it
 */
bool dos_search_first(Dos *dos, const char *pattern, uint8_t attributes, uint8_t *record,
                      DosFound *found_out, uint16_t *error_out);

/** @brief The next name of the search that @p record holds, which then stands there */
bool dos_search_next(Dos *dos, uint8_t *record, DosFound *found_out, uint16_t *error_out);

#endif /* _VMHOST_DOS_CALLS_H_ */
