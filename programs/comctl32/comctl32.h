/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/*
 * COMCTL32.DLL, ours (ADR-407): the parts a property sheet with Windows 95's
 * look needs, its tabs, the trackbar and the up-down; what is shared between
 * them.
 */

#ifndef COMCTL32_H
#define COMCTL32_H

#include "win32.h"

/* The module, which owns its classes: they serve every module of the process. */
extern HINSTANCE comctl32_instance;

BOOL comctl32_register_tabs(void);
BOOL comctl32_register_trackbar(void);
BOOL comctl32_register_updown(void);

/* A control's own state, from the process's heap, its pointer in the window's first long. */
void *comctl32_alloc(DWORD size);
void comctl32_free(void *block);

/* A rectangle's frame in two colours, its top and left in one and its bottom and right in the
 * other. */
void comctl32_frame(HDC dc, const RECT *rect, int top_left, int bottom_right);

/* A rectangle of one system colour. */
void comctl32_fill(HDC dc, int left, int top, int right, int bottom, int colour);

/* The parent told: WM_NOTIFY with a header of the control's own. */
LRESULT comctl32_notify(HWND control, UINT code);

/* The messages, styles and notices the controls share with their programs (Windows 95's values). */
#define CS_GLOBALCLASS 0x4000U
#define COLOR_3DSHADOW 16
#define COLOR_3DDKSHADOW 21
#define COLOR_3DLIGHT 22

#endif
