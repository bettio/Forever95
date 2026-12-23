/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_LONGNAMES_H_
#define _VMHOST_LONGNAMES_H_

/*
 * DOS's long-name calls, INT 21h 71xxh, as Windows 95's DOS box answers
 * them (D1LFN; ADR-314), over the shared file table and the system's
 * names, times and searches. Pure: guest memory only through the CPU
 * interface.
 */

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "dos.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A file's creation, last access and last write, in DosLongFound's and 7143h's order. */
#define DOS_LONG_CREATED 0U
#define DOS_LONG_ACCESSED 1U
#define DOS_LONG_WRITTEN 2U

/* A name a long-name search found, both times kept: the program's SI picks one. */
typedef struct
{
    uint32_t attributes;
    /* Each time as a local FILETIME, low then high. */
    uint32_t file_times[3][2];
    /* Each time as DOS's, the date in the high word. */
    uint32_t dos_times[3];
    uint32_t size;
    char name[260];
    /* The short name, empty when the long one is already one. */
    char short_name[14];
} DosLongFound;

/* A time as 7143h has it: DOS's date and time, and hundredths past the time's two seconds. */
typedef struct
{
    uint16_t date;
    uint16_t time;
    uint16_t hundredths;
} DosStamp;

typedef enum
{
    /* 7160h CL=0: the full path, its folders in capitals. */
    DosNameFull,
    /* CL=1: each part's short name. */
    DosNameShort,
    /* CL=2: each part's long name. */
    DosNameLong
} dos_name_form_t;

/* What the system gives the long-name calls beside DosOs. */
typedef struct
{
    /* A search's first name and its handle (0 is none), its next names, and its end. */
    bool (*find_first)(void *context, const char *pattern, DosLongFound *found_out,
                       uint32_t *search_out, uint16_t *error_out);
    bool (*find_next)(void *context, uint32_t search, DosLongFound *found_out, uint16_t *error_out);
    void (*find_close)(void *context, uint32_t search);
    /* One of a file's three times (DOS_LONG_*), read or (@p set) written. */
    bool (*path_time)(void *context, const char *path, uint8_t which, bool set, DosStamp *stamp,
                      uint16_t *error_out);
    /* The bytes a file takes on its drive: its size in whole clusters. */
    bool (*path_allocated)(void *context, const char *path, uint32_t *bytes_out,
                           uint16_t *error_out);
    bool (*path_name)(void *context, const char *path, dos_name_form_t form, char *out,
                      uint32_t size, uint16_t *error_out);
    /* The file system's name of the drive whose root is @p root. */
    bool (*volume_name)(void *context, const char *root, char *out, uint32_t size,
                        uint16_t *error_out);
    /*
     * A FILETIME, its low and high words, as DOS's date and time and the
     * hundredths past the time's even second; and back.
     */
    bool (*time_to_dos)(void *context, const uint32_t file_time[2], uint16_t *date_out,
                        uint16_t *time_out, uint8_t *hundredths_out);
    bool (*time_from_dos)(void *context, uint16_t date, uint16_t time, uint8_t hundredths,
                          uint32_t file_time_out[2]);
    /* What the system knows of the open @p file, in the order of 71A6h's answer. */
    bool (*file_information)(void *context, uint32_t file, uint32_t *information_out,
                             uint16_t *error_out);
} DosLongOs;

/*
 * 71A6h's answer in double words, as GetFileInformationByHandle's: the
 * attributes, three FILETIMEs, the volume's serial number, the size (high
 * word first), the links and the file's index (high word first).
 */
#define DOS_LONG_INFORMATION 13U

/* The searches 714Eh hands out at once. */
#define DOS_LONG_SEARCHES 8U

typedef struct
{
    const DosLongOs *os;
    void *os_context;
    /* Each search's system handle and the handle the program holds; 0 for a free slot. */
    uint32_t searches[DOS_LONG_SEARCHES];
    uint16_t handles[DOS_LONG_SEARCHES];
    /* What each search's names must and may have: 714Eh's CH and CL. */
    uint8_t required[DOS_LONG_SEARCHES];
    uint8_t allowed[DOS_LONG_SEARCHES];
    uint16_t next_handle;
} DosLongNames;

/** @brief No search open, served by @p os */
void long_names_start(DosLongNames *names, const DosLongOs *os, void *os_context);

/**
 * @brief INT 21h 71A0h, 7139h-713Bh, 7141h, 7143h, 714Eh, 714Fh, 7156h,
 * 7160h, 716Ch, 71A1h, 71A6h and 71A7h for @p dos's program: false for any
 * other call
 */
bool long_names_call(DosLongNames *names, Vm *vm, Dos *dos, GuestRegs *regs);

/* DosOs's volume_info for DOSHOST, through GetVolumeInformationA (W16HOST has none). */
bool long_os_volume_info(void *context, uint8_t drive, DosVolume *volume_out, uint16_t *error_out);
/* A drive's space as the volume has it, for 7303h (DosOs's exact_space). */
bool long_os_exact_space(void *context, uint8_t drive, DosSpace *space_out);

/** @brief Every search still open closed, as the program ends */
void long_names_end(DosLongNames *names);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_LONGNAMES_H_ */
