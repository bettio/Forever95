/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#ifndef W95T_W95X_H
#define W95T_W95X_H

#include "PROBE.H"

/**
 * @file
 * @brief Windows 95's own USER32 and GDI32 names, which the Visual C++ 2.0
 * headers (1994) do not declare, for the probes from Q34 on.
 *
 * VC2's import libraries already hold these functions (checked against its
 * USER32.LIB), so they link statically. SetWindowRgn and GetWindowRgn are not
 * in them, and are taken with GetProcAddress where a probe needs them.
 * Constants are guarded, in case a header ever has them.
 */

/* ---- window styles and messages -------------------------------------------- */

#ifndef WS_EX_MDICHILD
#define WS_EX_MDICHILD 0x00000040L
#endif
#ifndef WS_EX_TOOLWINDOW
#define WS_EX_TOOLWINDOW 0x00000080L
#endif
#ifndef WS_EX_WINDOWEDGE
#define WS_EX_WINDOWEDGE 0x00000100L
#endif
#ifndef WS_EX_CLIENTEDGE
#define WS_EX_CLIENTEDGE 0x00000200L
#endif
#ifndef WS_EX_STATICEDGE
#define WS_EX_STATICEDGE 0x00020000L
#endif
#ifndef WS_EX_OVERLAPPEDWINDOW
#define WS_EX_OVERLAPPEDWINDOW (WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE)
#endif
#ifndef WS_EX_PALETTEWINDOW
#define WS_EX_PALETTEWINDOW (WS_EX_WINDOWEDGE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST)
#endif

#ifndef WM_NOTIFY
#define WM_NOTIFY 0x004E
#endif
#ifndef WM_CONTEXTMENU
#define WM_CONTEXTMENU 0x007B
#endif
#ifndef WM_GETICON
#define WM_GETICON 0x007F
#endif
#ifndef WM_SETICON
#define WM_SETICON 0x0080
#endif
#ifndef ICON_SMALL
#define ICON_SMALL 0
#endif
#ifndef ICON_BIG
#define ICON_BIG 1
#endif

/* ---- class and system metrics ---------------------------------------------- */

#ifndef GCL_HICONSM
#define GCL_HICONSM (-34)
#endif
#ifndef SM_CXSMICON
#define SM_CXSMICON 49
#endif
#ifndef SM_CYSMICON
#define SM_CYSMICON 50
#endif
#ifndef SM_CYSMCAPTION
#define SM_CYSMCAPTION 51
#endif
#ifndef SM_ARRANGE
#define SM_ARRANGE 56
#endif
#ifndef SM_CXMINIMIZED
#define SM_CXMINIMIZED 57
#endif
#ifndef SM_CYMINIMIZED
#define SM_CYMINIMIZED 58
#endif
#ifndef SM_CXMINSPACING
#define SM_CXMINSPACING 47
#endif
#ifndef SM_CYMINSPACING
#define SM_CYMINSPACING 48
#endif
#ifndef SPI_GETWORKAREA
#define SPI_GETWORKAREA 0x0030
#endif
#ifndef SPI_GETMINIMIZEDMETRICS
#define SPI_GETMINIMIZEDMETRICS 0x002B
#endif

typedef struct tagWNDCLASSEXA
{
    UINT cbSize;
    UINT style;
    WNDPROC lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    HINSTANCE hInstance;
    HICON hIcon;
    HCURSOR hCursor;
    HBRUSH hbrBackground;
    LPCSTR lpszMenuName;
    LPCSTR lpszClassName;
    HICON hIconSm;
} WNDCLASSEXA;

typedef struct tagMINIMIZEDMETRICS
{
    UINT cbSize;
    int iWidth;
    int iHorzGap;
    int iVertGap;
    int iArrange;
} MINIMIZEDMETRICS;

__declspec(dllimport) ATOM WINAPI RegisterClassExA(CONST WNDCLASSEXA *wc);

/* ---- images, icons and cursors --------------------------------------------- */

#ifndef IMAGE_BITMAP
#define IMAGE_BITMAP 0
#define IMAGE_ICON 1
#define IMAGE_CURSOR 2
#endif
#ifndef LR_DEFAULTCOLOR
#define LR_DEFAULTCOLOR 0x0000
#define LR_MONOCHROME 0x0001
#define LR_COLOR 0x0002
#define LR_COPYRETURNORG 0x0004
#define LR_COPYDELETEORG 0x0008
#define LR_LOADFROMFILE 0x0010
#define LR_LOADTRANSPARENT 0x0020
#define LR_DEFAULTSIZE 0x0040
#define LR_LOADMAP3DCOLORS 0x1000
#define LR_CREATEDIBSECTION 0x2000
#define LR_SHARED 0x8000
#endif
#ifndef DI_MASK
#define DI_MASK 0x0001
#define DI_IMAGE 0x0002
#define DI_NORMAL 0x0003
#define DI_COMPAT 0x0004
#define DI_DEFAULTSIZE 0x0008
#endif

__declspec(dllimport) HANDLE WINAPI LoadImageA(HINSTANCE instance, LPCSTR name, UINT type,
                                               int cx, int cy, UINT flags);
__declspec(dllimport) HANDLE WINAPI CopyImage(HANDLE image, UINT type, int cx, int cy,
                                              UINT flags);
__declspec(dllimport) BOOL WINAPI DrawIconEx(HDC dc, int x, int y, HICON icon, int cx, int cy,
                                             UINT step, HBRUSH flicker, UINT flags);

/* ---- statics, buttons and owner draw ---------------------------------------- */

#ifndef SS_BITMAP
#define SS_BITMAP 0x0000000EL
#endif
#ifndef SS_ENHMETAFILE
#define SS_ENHMETAFILE 0x0000000FL
#endif
#ifndef SS_ETCHEDHORZ
#define SS_ETCHEDHORZ 0x00000010L
#define SS_ETCHEDVERT 0x00000011L
#define SS_ETCHEDFRAME 0x00000012L
#endif
#ifndef SS_OWNERDRAW
#define SS_OWNERDRAW 0x0000000DL
#endif
#ifndef SS_CENTERIMAGE
#define SS_CENTERIMAGE 0x00000200L
#endif
#ifndef SS_REALSIZEIMAGE
#define SS_REALSIZEIMAGE 0x00000800L
#endif
#ifndef SS_SUNKEN
#define SS_SUNKEN 0x00001000L
#endif
#ifndef STM_SETIMAGE
#define STM_SETIMAGE 0x0172
#define STM_GETIMAGE 0x0173
#endif
#ifndef BM_SETIMAGE
#define BM_GETIMAGE 0x00F6
#define BM_SETIMAGE 0x00F7
#endif
#ifndef ODS_COMBOBOXEDIT
#define ODS_COMBOBOXEDIT 0x1000
#endif
#ifndef ODT_STATIC
#define ODT_STATIC 5
#endif

/* ---- menus ----------------------------------------------------------------- */

#ifndef MIIM_STATE
#define MIIM_STATE 0x00000001
#define MIIM_ID 0x00000002
#define MIIM_SUBMENU 0x00000004
#define MIIM_CHECKMARKS 0x00000008
#define MIIM_TYPE 0x00000010
#define MIIM_DATA 0x00000020
#endif
#ifndef TPM_RETURNCMD
#define TPM_VERTICAL 0x0040L
#define TPM_NONOTIFY 0x0080L
#define TPM_RETURNCMD 0x0100L
#endif
#ifndef TPM_TOPALIGN
#define TPM_TOPALIGN 0x0000L
#define TPM_VCENTERALIGN 0x0010L
#define TPM_BOTTOMALIGN 0x0020L
#endif

typedef struct tagMENUITEMINFOA
{
    UINT cbSize;
    UINT fMask;
    UINT fType;
    UINT fState;
    UINT wID;
    HMENU hSubMenu;
    HBITMAP hbmpChecked;
    HBITMAP hbmpUnchecked;
    DWORD dwItemData;
    LPSTR dwTypeData;
    UINT cch;
} MENUITEMINFOA;

typedef struct tagTPMPARAMS
{
    UINT cbSize;
    RECT rcExclude;
} TPMPARAMS;

__declspec(dllimport) BOOL WINAPI GetMenuItemInfoA(HMENU menu, UINT item, BOOL by_position,
                                                   MENUITEMINFOA *info);
__declspec(dllimport) BOOL WINAPI SetMenuItemInfoA(HMENU menu, UINT item, BOOL by_position,
                                                   CONST MENUITEMINFOA *info);
__declspec(dllimport) BOOL WINAPI InsertMenuItemA(HMENU menu, UINT item, BOOL by_position,
                                                  CONST MENUITEMINFOA *info);
__declspec(dllimport) BOOL WINAPI GetMenuItemRect(HWND window, HMENU menu, UINT item, RECT *rect);
__declspec(dllimport) BOOL WINAPI TrackPopupMenuEx(HMENU menu, UINT flags, int x, int y,
                                                   HWND window, TPMPARAMS *params);

/* ---- MDI and arranging ------------------------------------------------------ */

#ifndef MDITILE_VERTICAL
#define MDITILE_VERTICAL 0x0000
#define MDITILE_HORIZONTAL 0x0001
#endif
#ifndef MDITILE_ZORDER
#define MDITILE_ZORDER 0x0004
#endif

__declspec(dllimport) WORD WINAPI TileWindows(HWND parent, UINT how, CONST RECT *rect, UINT count,
                                              CONST HWND *windows);
__declspec(dllimport) WORD WINAPI CascadeWindows(HWND parent, UINT how, CONST RECT *rect,
                                                 UINT count, CONST HWND *windows);

/* ---- text and keyboards ----------------------------------------------------- */

typedef struct tagDRAWTEXTPARAMS
{
    UINT cbSize;
    int iTabLength;
    int iLeftMargin;
    int iRightMargin;
    UINT uiLengthDrawn;
} DRAWTEXTPARAMS;

__declspec(dllimport) int WINAPI DrawTextExA(HDC dc, LPSTR text, int count, RECT *rect,
                                             UINT format, DRAWTEXTPARAMS *params);
__declspec(dllimport) HKL WINAPI GetKeyboardLayout(DWORD thread);

/* ---- edges, frame controls and system brushes -------------------------------- */

__declspec(dllimport) BOOL WINAPI DrawEdge(HDC dc, RECT *rect, UINT edge, UINT flags);
__declspec(dllimport) BOOL WINAPI DrawFrameControl(HDC dc, RECT *rect, UINT type, UINT state);
__declspec(dllimport) HBRUSH WINAPI GetSysColorBrush(int index);

#endif /* W95T_W95X_H */
