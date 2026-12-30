/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#ifndef _VMHOST_SETTINGS_H_
#define _VMHOST_SETTINGS_H_

/*
 * What Windows 95 knows of a DOS program before it starts it in a window of
 * its own. A program's PIF comes first: the file of the program's name and
 * .PIF, from the first of five places that has one (D2, W8). For a program
 * with none, it is the settings APPS.INF, in the Windows directory's INF,
 * keeps for a program it knows by its file's name (D2, W6).
 *
 * And what the user has set for all of them, in SYSTEM.INI (ADR-719).
 */

#include "win32.h"

#include "appsinf.h"
#include "dpmi.h"
#include "pif.h"
#include "xms.h"

#define SETTINGS_PATH_SIZE 260

typedef struct
{
    /* The window's title; empty, the program's own name titles it. */
    char title[APPS_INF_TITLE_SIZE];
    /* The directory the program runs in; empty, the one it was started in. */
    char directory[SETTINGS_PATH_SIZE];
    /* The tail of a start that gives none. */
    BOOL has_params;
    char params[PIF_PARAMS_SIZE];
    /* The window goes when the program ends, whatever it left on its screen. */
    BOOL close_on_exit;
    /* The window asks before its close ends the program while it runs. */
    BOOL warns;
    /* The program finds nothing that says that Windows runs it (ADR-373). */
    BOOL hides_windows;
    /* The kilobytes of extended memory the program may have, or XMS_NO_LIMIT. */
    DWORD xms_kilobytes;
    /* The same of a DPMI client's, or DPMI_NO_LIMIT. */
    DWORD dpmi_kilobytes;
} DosSettings;

/**
 * @brief The settings of the program whose full path is @p path
 *
 * Every one is empty for a program nothing knows, but the warning, which
 * only a PIF takes away.
 */
void settings_read(const char *path, DosSettings *settings_out);

/**
 * @brief Whether a POPF gives a DPMI client its interrupts back, as programs
 *        for plain DOS expect, and as it does not on Windows 95
 *
 * It does but for PopfRestoresInterrupts=0 in SYSTEM.INI's section
 * [Forever95], where each option of our own has its name. The file is read
 * anew at each call.
 */
BOOL settings_popf_restores(void);

/** @brief The settings @p pif keeps, all of them: a PIF is all of a program's settings */
void settings_from_pif(const PifFile *pif, DosSettings *settings_out);

#endif /* _VMHOST_SETTINGS_H_ */
