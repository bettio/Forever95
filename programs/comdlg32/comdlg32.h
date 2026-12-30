/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: COMDLG32.DLL is a Windows DLL, not kernel code, and keeps
 * the Windows spelling of the structures and names its callers see.
 */

#ifndef _COMDLG32_H_
#define _COMDLG32_H_

#include <stddef.h>

#include "win32.h"

typedef UINT(WINAPI *LPOFNHOOKPROC)(HWND, UINT, WPARAM, LPARAM);

typedef struct
{
    DWORD lStructSize;
    HWND hwndOwner;
    HINSTANCE hInstance;
    const char *lpstrFilter;
    char *lpstrCustomFilter;
    DWORD nMaxCustFilter;
    DWORD nFilterIndex;
    char *lpstrFile;
    DWORD nMaxFile;
    char *lpstrFileTitle;
    DWORD nMaxFileTitle;
    const char *lpstrInitialDir;
    const char *lpstrTitle;
    DWORD Flags;
    WORD nFileOffset;
    WORD nFileExtension;
    const char *lpstrDefExt;
    LPARAM lCustData;
    LPOFNHOOKPROC lpfnHook;
    const char *lpTemplateName;
} OPENFILENAMEA;

#define OFN_OVERWRITEPROMPT 0x00000002UL
#define OFN_READONLY 0x00000001UL
#define OFN_HIDEREADONLY 0x00000004UL
#define OFN_NOCHANGEDIR 0x00000008UL
#define OFN_SHOWHELP 0x00000010UL
#define OFN_ENABLEHOOK 0x00000020UL
#define OFN_ENABLETEMPLATE 0x00000040UL
#define OFN_ENABLETEMPLATEHANDLE 0x00000080UL
#define OFN_NOVALIDATE 0x00000100UL
#define OFN_ALLOWMULTISELECT 0x00000200UL
#define OFN_EXTENSIONDIFFERENT 0x00000400UL
#define OFN_PATHMUSTEXIST 0x00000800UL
#define OFN_FILEMUSTEXIST 0x00001000UL
#define OFN_CREATEPROMPT 0x00002000UL
#define OFN_NOLONGNAMES 0x00040000UL
#define OFN_EXPLORER 0x00080000UL
#define OFN_LONGNAMES 0x00200000UL

/* The standard controls' ids (dlgs.h), which a caller's template keeps. */
#define CHX1 0x0410
#define PSH15 0x040E
#define STC1 0x0440
#define STC2 0x0441
#define LST1 0x0460
#define LST2 0x0461
#define CMB1 0x0470
#define CMB2 0x0471
#define EDT1 0x0480

/* The boxes' own templates and pictures in this DLL's resources. */
#define FILEOPENORD 1536
#define FINDDLGORD 1540
#define REPLACEDLGORD 1541
#define COMDLG32_ICON_FOLDER_OPEN 1
#define COMDLG32_ICON_FOLDER 2
#define COMDLG32_ICON_DRIVE 3
#define COMDLG32_ICON_COMPUTER 4

/* The Open box's toolbar pictures, COMCTL32's view strip's. */
#define COMDLG32_BITMAP_VIEW 1

/* The DLL's sentences (strings.txt). */
#define COMDLG32_STRING_REPLACE 257
#define COMDLG32_STRING_NO_FILE 391
#define COMDLG32_STRING_NO_PATH 392
#define COMDLG32_STRING_BAD_NAME 393
#define COMDLG32_STRING_IN_USE 394
#define COMDLG32_STRING_CREATE 402
#define COMDLG32_STRING_NO_PRINTER 1111
#define COMDLG32_STRING_FONT_SIZE 1099
#define COMDLG32_STRING_TRUETYPE 1093

#define CDERR_STRUCTSIZE 0x0001UL
#define CDERR_INITIALIZATION 0x0002UL
#define CDERR_NOHINSTANCE 0x0004UL
#define CDERR_FINDRESFAILURE 0x0006UL
#define CDERR_MEMALLOCFAILURE 0x0009UL
#define CDERR_LOADRESFAILURE 0x0007UL
#define CDERR_NOHOOK 0x000BUL
#define CDERR_DIALOGFAILURE 0xFFFFUL
#define FNERR_BUFFERTOOSMALL 0x3003UL
#define PDERR_NODEFAULTPRN 0x1008UL

#define CD_LBSELCHANGE 0

/* The DLL's own handle, which its templates and pictures are found in. */
extern HINSTANCE comdlg32_instance;

/* What CommDlgExtendedError answers: the last box's outcome in this process. */
extern DWORD comdlg32_error;

void open_box_start(void);

void find_start(void);

void explorer_box_start(void);

/** @brief The Explorer-style box for a call the old-style box does not take */
BOOL explorer_box_run(OPENFILENAMEA *ofn, BOOL save);

BOOL open_box_wanted(const OPENFILENAMEA *ofn);

/** @brief The old-style box, Open or Save As, for a call open_box_wanted() takes */
BOOL open_box_run(OPENFILENAMEA *ofn, BOOL save);

#endif /* _COMDLG32_H_ */
