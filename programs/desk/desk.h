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
 * DESK.CPL (ADR-408): what its pages share, the preview that draws a
 * monitor with the desktop in it, and the resources' numbers.
 */

#ifndef DESK_H
#define DESK_H

#include "win32.h"

extern HINSTANCE desk_instance;

/* The pages, in Windows 95's order, and their templates' resources (desk.rc). */
#define DESK_PAGE_BACKGROUND 101
#define DESK_PAGE_SAVER 102
#define DESK_PAGE_APPEARANCE 103
#define DESK_PAGE_SETTINGS 104
#define DESK_BOX_KEEP 110

/* Strings (desk.rc). */
#define DESK_STRING_NAME 1
#define DESK_STRING_INFO 2
#define DESK_STRING_ADJUST 3
#define DESK_STRING_RESTORED 4
#define DESK_STRING_FAILED 5
#define DESK_STRING_PIXELS 6
#define DESK_STRING_COLOURS 7
#define DESK_STRING_BROWSE 8
#define DESK_STRING_BITMAPS 9
/* The second part of DESK_STRING_ADJUST. */
#define DESK_STRING_ADJUST_MORE 10
#define DESK_ICON 1
/* Windows 95's monitor, its screen where ours is, in a build with Windows 95's assets. */
#define DESK_MONITOR 1250

/* The controls V1 traced (SHOTSDP). */
#define ID_PATTERNS 1100
#define ID_WALLPAPERS 1101
#define ID_EDIT_PATTERN 1102
#define ID_BROWSE 1103
#define ID_CENTER 1104
#define ID_TILE 1105
#define ID_PREVIEW 1108
#define ID_COLOURS 1200
#define ID_STRIP 1204
#define ID_AREA 1202
#define ID_SETTINGS_MONITOR 1203
#define ID_AREA_TEXT 1206
#define ID_KEEP_TEXT 1301

/* The sheet's messages and notices a page uses. */
#define WM_USER_DESK 0x0400U
#define PSM_CHANGED (WM_USER_DESK + 104)
#define PSM_UNCHANGED (WM_USER_DESK + 109)
#define PSN_APPLY ((UINT) - 202)
#define PSNRET_NOERROR 0
#define PSNRET_INVALID_NOCHANGEPAGE 2
#define DWL_MSGRESULT 0

/* What a preview shows: the desktop's pattern and wallpaper as the page has them chosen. */
typedef struct
{
    BOOL patterned;
    BYTE pattern[8];
    char wallpaper[MAX_PATH];
    BOOL tiled;
} DeskLook;

/* A preview of the class "BackgroundPreview" told what to show (lParam a DeskLook). */
#define DESK_PREVIEW_SHOW (WM_USER_DESK + 1)

BOOL desk_register_preview(void);
BOOL desk_register_look(void);

/* "b1 b2 ... b8" into a pattern; FALSE for anything else. */
BOOL desk_parse_pattern(const char *text, BYTE pattern[8]);

/* The look the desktop has now: WIN.INI's pattern and the kept wallpaper. */
void desk_current_look(DeskLook *look);

BOOL WINAPI desk_background_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam);
BOOL WINAPI desk_settings_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam);
BOOL WINAPI desk_grayed_page(HWND page, UINT message, WPARAM wparam, LPARAM lparam);

#endif
