/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VMHOST_PIF_H_
#define _VMHOST_PIF_H_

/*
 * A program information file, as Windows keeps a DOS program's settings.
 * Its first 171h bytes are the fields every version has: the title, the
 * program, the directory it runs in, its parameters, its flags. Sections
 * follow from 171h, each a header of a name, the next header's place, and
 * its data's place and size; the last header's next is FFFFh. Windows 3.x
 * wrote "WINDOWS 386 3.0", with parameters of its own that count before the
 * first ones, and Windows 95 adds "WINDOWS VMM 4.0", where the window's and
 * the font's settings are (D2, W9). Pure: no Windows call, no C runtime.
 */

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The fields' sizes in the file, and a byte for the end each may lack there. */
#define PIF_TITLE_SIZE 31U
#define PIF_PROGRAM_SIZE 64U
#define PIF_DIRECTORY_SIZE 65U
#define PIF_PARAMS_SIZE 65U
#define PIF_FILE_SIZE 81U
#define PIF_FACE_SIZE 33U

/* A memory limit's -1: as much as there is. */
#define PIF_NO_LIMIT 0xFFFFU

/* The font flags' bits (the DDK's flFnt). */
#define PIF_FONT_RASTER 0x0004U
#define PIF_FONT_TRUETYPE 0x0008U
#define PIF_FONT_AUTO 0x0010U
#define PIF_FONT_IS_RASTER 0x0400U
#define PIF_FONT_IS_TRUETYPE 0x0800U

typedef struct
{
    /* The window's title, its blanks at the end dropped; empty where the file gives none. */
    char title[PIF_TITLE_SIZE];
    char program[PIF_PROGRAM_SIZE];
    /* The directory the program runs in; empty, the one it was started in. */
    char directory[PIF_DIRECTORY_SIZE];
    /* The 386 section's parameters where the file has that section, else the first ones. */
    char params[PIF_PARAMS_SIZE];
    /* The window goes when the program ends, whatever it left on its screen. */
    bool close_on_exit;
    /* The 386 section's most kilobytes of extended memory; PIF_NO_LIMIT, and with no such section. */
    uint16_t xms_kilobytes;
    /* The same of a DPMI client's memory, which Windows 95's section has, 0 there for none. */
    uint16_t dpmi_kilobytes;
    /* Whether the file has Windows 95's section; what follows is from it. */
    bool has_window;
    /* A running program is asked about before its window's close ends it. */
    bool warns;
    /* A file that has to be beside the program, as APPS.INF's line named it. */
    char other_file[PIF_FILE_SIZE];
    char icon_file[PIF_FILE_SIZE];
    uint16_t icon_index;
    uint16_t font_flags;
    /* The cell asked for, and the one the window last drew with. */
    uint16_t font_wanted_width;
    uint16_t font_wanted_height;
    uint16_t font_width;
    uint16_t font_height;
    char raster_face[PIF_FACE_SIZE];
    char truetype_face[PIF_FACE_SIZE];
    /* Whether the window shows its toolbar. */
    bool toolbar;
    /* The window's rectangle as it was last left: left, top, right, bottom. */
    int16_t window[4];
} PifFile;

/**
 * @brief Read a program information file's settings
 *
 * @p bytes is the file, @p size of them. A section whose header or data
 * lies outside the file ends the chain, and what came before it counts.
 *
 * @return false for a file too short to hold the first fields; @p pif_out
 *         is whole otherwise, a file without Windows 95's section warning
 *         and showing its toolbar as a new one does
 */
bool pif_read(const uint8_t *bytes, uint32_t size, PifFile *pif_out);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_PIF_H_ */
