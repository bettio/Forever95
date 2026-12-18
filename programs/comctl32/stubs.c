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
 * COMCTL32's exports not built (ADR-251, ADR-407): each says once per
 * process that it was reached and answers as the call fails, NULL, FALSE, 0
 * or -1 where a count or an index is answered, so a program that imports
 * them loads and finds them unavailable. The image list, the status bar, the
 * toolbar and the drag list are Windows 95's own on images that carry its
 * COMCTL32.
 */

#include "win32.h"

#include "dll_stub.h"

static unsigned char said_MenuHelp;

void WINAPI MenuHelp(DLL_STUB_PARAMETERS_7)
{
    dll_stub_said("COMCTL32!MenuHelp", &said_MenuHelp);
}

static unsigned char said_ShowHideMenuCtl;

DWORD WINAPI ShowHideMenuCtl(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!ShowHideMenuCtl", &said_ShowHideMenuCtl);
    return FALSE;
}

static unsigned char said_GetEffectiveClientRect;

void WINAPI GetEffectiveClientRect(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!GetEffectiveClientRect", &said_GetEffectiveClientRect);
}

static unsigned char said_DrawStatusTextA;

void WINAPI DrawStatusTextA(DLL_STUB_PARAMETERS_4)
{
    dll_stub_said("COMCTL32!DrawStatusTextA", &said_DrawStatusTextA);
}

static unsigned char said_CreateStatusWindowA;

DWORD WINAPI CreateStatusWindowA(DLL_STUB_PARAMETERS_4)
{
    dll_stub_said("COMCTL32!CreateStatusWindowA", &said_CreateStatusWindowA);
    return 0;
}

static unsigned char said_CreateToolbar;

DWORD WINAPI CreateToolbar(DLL_STUB_PARAMETERS_8)
{
    dll_stub_said("COMCTL32!CreateToolbar", &said_CreateToolbar);
    return 0;
}

static unsigned char said_CreateMappedBitmap;

DWORD WINAPI CreateMappedBitmap(DLL_STUB_PARAMETERS_5)
{
    dll_stub_said("COMCTL32!CreateMappedBitmap", &said_CreateMappedBitmap);
    return 0;
}

static unsigned char said_CreatePropertySheetPageW;

DWORD WINAPI CreatePropertySheetPageW(DLL_STUB_PARAMETERS_1)
{
    dll_stub_said("COMCTL32!CreatePropertySheetPageW", &said_CreatePropertySheetPageW);
    return 0;
}

static unsigned char said_MakeDragList;

DWORD WINAPI MakeDragList(DLL_STUB_PARAMETERS_1)
{
    dll_stub_said("COMCTL32!MakeDragList", &said_MakeDragList);
    return FALSE;
}

static unsigned char said_LBItemFromPt;

DWORD WINAPI LBItemFromPt(DLL_STUB_PARAMETERS_4)
{
    dll_stub_said("COMCTL32!LBItemFromPt", &said_LBItemFromPt);
    return (DWORD) -1;
}

static unsigned char said_DrawInsert;

void WINAPI DrawInsert(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!DrawInsert", &said_DrawInsert);
}

static unsigned char said_CreateStatusWindow;

DWORD WINAPI CreateStatusWindow(DLL_STUB_PARAMETERS_4)
{
    dll_stub_said("COMCTL32!CreateStatusWindow", &said_CreateStatusWindow);
    return 0;
}

static unsigned char said_CreateStatusWindowW;

DWORD WINAPI CreateStatusWindowW(DLL_STUB_PARAMETERS_4)
{
    dll_stub_said("COMCTL32!CreateStatusWindowW", &said_CreateStatusWindowW);
    return 0;
}

static unsigned char said_CreateToolbarEx;

DWORD WINAPI CreateToolbarEx(DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7,
                             DWORD a8, DWORD a9, DWORD a10, DWORD a11, DWORD a12, DWORD a13)
{
    dll_stub_said("COMCTL32!CreateToolbarEx", &said_CreateToolbarEx);
    return 0;
}

static unsigned char said_DllGetVersion;

DWORD WINAPI DllGetVersion(DLL_STUB_PARAMETERS_1)
{
    dll_stub_said("COMCTL32!DllGetVersion", &said_DllGetVersion);
    return 0x80004001UL;
}

static unsigned char said_DrawStatusText;

void WINAPI DrawStatusText(DLL_STUB_PARAMETERS_4)
{
    dll_stub_said("COMCTL32!DrawStatusText", &said_DrawStatusText);
}

static unsigned char said_DrawStatusTextW;

void WINAPI DrawStatusTextW(DLL_STUB_PARAMETERS_4)
{
    dll_stub_said("COMCTL32!DrawStatusTextW", &said_DrawStatusTextW);
}

static unsigned char said_ImageList_Add;

DWORD WINAPI ImageList_Add(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!ImageList_Add", &said_ImageList_Add);
    return (DWORD) -1;
}

static unsigned char said_ImageList_AddIcon;

DWORD WINAPI ImageList_AddIcon(DLL_STUB_PARAMETERS_2)
{
    dll_stub_said("COMCTL32!ImageList_AddIcon", &said_ImageList_AddIcon);
    return (DWORD) -1;
}

static unsigned char said_ImageList_AddMasked;

DWORD WINAPI ImageList_AddMasked(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!ImageList_AddMasked", &said_ImageList_AddMasked);
    return (DWORD) -1;
}

static unsigned char said_ImageList_BeginDrag;

DWORD WINAPI ImageList_BeginDrag(DLL_STUB_PARAMETERS_4)
{
    dll_stub_said("COMCTL32!ImageList_BeginDrag", &said_ImageList_BeginDrag);
    return FALSE;
}

static unsigned char said_ImageList_Copy;

DWORD WINAPI ImageList_Copy(DLL_STUB_PARAMETERS_5)
{
    dll_stub_said("COMCTL32!ImageList_Copy", &said_ImageList_Copy);
    return FALSE;
}

static unsigned char said_ImageList_Create;

DWORD WINAPI ImageList_Create(DLL_STUB_PARAMETERS_5)
{
    dll_stub_said("COMCTL32!ImageList_Create", &said_ImageList_Create);
    return 0;
}

static unsigned char said_ImageList_Destroy;

DWORD WINAPI ImageList_Destroy(DLL_STUB_PARAMETERS_1)
{
    dll_stub_said("COMCTL32!ImageList_Destroy", &said_ImageList_Destroy);
    return FALSE;
}

static unsigned char said_ImageList_DragEnter;

DWORD WINAPI ImageList_DragEnter(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!ImageList_DragEnter", &said_ImageList_DragEnter);
    return FALSE;
}

static unsigned char said_ImageList_DragLeave;

DWORD WINAPI ImageList_DragLeave(DLL_STUB_PARAMETERS_1)
{
    dll_stub_said("COMCTL32!ImageList_DragLeave", &said_ImageList_DragLeave);
    return FALSE;
}

static unsigned char said_ImageList_DragMove;

DWORD WINAPI ImageList_DragMove(DLL_STUB_PARAMETERS_2)
{
    dll_stub_said("COMCTL32!ImageList_DragMove", &said_ImageList_DragMove);
    return FALSE;
}

static unsigned char said_ImageList_DragShowNolock;

DWORD WINAPI ImageList_DragShowNolock(DLL_STUB_PARAMETERS_1)
{
    dll_stub_said("COMCTL32!ImageList_DragShowNolock", &said_ImageList_DragShowNolock);
    return FALSE;
}

static unsigned char said_ImageList_Draw;

DWORD WINAPI ImageList_Draw(DLL_STUB_PARAMETERS_6)
{
    dll_stub_said("COMCTL32!ImageList_Draw", &said_ImageList_Draw);
    return FALSE;
}

static unsigned char said_ImageList_DrawEx;

DWORD WINAPI ImageList_DrawEx(DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5, DWORD a6, DWORD a7,
                              DWORD a8, DWORD a9, DWORD a10)
{
    dll_stub_said("COMCTL32!ImageList_DrawEx", &said_ImageList_DrawEx);
    return FALSE;
}

static unsigned char said_ImageList_EndDrag;

void WINAPI ImageList_EndDrag(DLL_STUB_PARAMETERS_0)
{
    dll_stub_said("COMCTL32!ImageList_EndDrag", &said_ImageList_EndDrag);
}

static unsigned char said_ImageList_GetBkColor;

DWORD WINAPI ImageList_GetBkColor(DLL_STUB_PARAMETERS_1)
{
    dll_stub_said("COMCTL32!ImageList_GetBkColor", &said_ImageList_GetBkColor);
    return 0xFFFFFFFFUL;
}

static unsigned char said_ImageList_GetDragImage;

DWORD WINAPI ImageList_GetDragImage(DLL_STUB_PARAMETERS_2)
{
    dll_stub_said("COMCTL32!ImageList_GetDragImage", &said_ImageList_GetDragImage);
    return 0;
}

static unsigned char said_ImageList_GetIcon;

DWORD WINAPI ImageList_GetIcon(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!ImageList_GetIcon", &said_ImageList_GetIcon);
    return 0;
}

static unsigned char said_ImageList_GetIconSize;

DWORD WINAPI ImageList_GetIconSize(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!ImageList_GetIconSize", &said_ImageList_GetIconSize);
    return FALSE;
}

static unsigned char said_ImageList_GetImageCount;

DWORD WINAPI ImageList_GetImageCount(DLL_STUB_PARAMETERS_1)
{
    dll_stub_said("COMCTL32!ImageList_GetImageCount", &said_ImageList_GetImageCount);
    return 0;
}

static unsigned char said_ImageList_GetImageInfo;

DWORD WINAPI ImageList_GetImageInfo(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!ImageList_GetImageInfo", &said_ImageList_GetImageInfo);
    return FALSE;
}

static unsigned char said_ImageList_GetImageRect;

DWORD WINAPI ImageList_GetImageRect(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!ImageList_GetImageRect", &said_ImageList_GetImageRect);
    return FALSE;
}

static unsigned char said_ImageList_LoadImage;

DWORD WINAPI ImageList_LoadImage(DLL_STUB_PARAMETERS_7)
{
    dll_stub_said("COMCTL32!ImageList_LoadImage", &said_ImageList_LoadImage);
    return 0;
}

static unsigned char said_ImageList_LoadImageA;

DWORD WINAPI ImageList_LoadImageA(DLL_STUB_PARAMETERS_7)
{
    dll_stub_said("COMCTL32!ImageList_LoadImageA", &said_ImageList_LoadImageA);
    return 0;
}

static unsigned char said_ImageList_LoadImageW;

DWORD WINAPI ImageList_LoadImageW(DLL_STUB_PARAMETERS_7)
{
    dll_stub_said("COMCTL32!ImageList_LoadImageW", &said_ImageList_LoadImageW);
    return 0;
}

static unsigned char said_ImageList_Merge;

DWORD WINAPI ImageList_Merge(DLL_STUB_PARAMETERS_6)
{
    dll_stub_said("COMCTL32!ImageList_Merge", &said_ImageList_Merge);
    return 0;
}

static unsigned char said_ImageList_Read;

DWORD WINAPI ImageList_Read(DLL_STUB_PARAMETERS_1)
{
    dll_stub_said("COMCTL32!ImageList_Read", &said_ImageList_Read);
    return 0;
}

static unsigned char said_ImageList_Remove;

DWORD WINAPI ImageList_Remove(DLL_STUB_PARAMETERS_2)
{
    dll_stub_said("COMCTL32!ImageList_Remove", &said_ImageList_Remove);
    return FALSE;
}

static unsigned char said_ImageList_Replace;

DWORD WINAPI ImageList_Replace(DLL_STUB_PARAMETERS_4)
{
    dll_stub_said("COMCTL32!ImageList_Replace", &said_ImageList_Replace);
    return FALSE;
}

static unsigned char said_ImageList_ReplaceIcon;

DWORD WINAPI ImageList_ReplaceIcon(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!ImageList_ReplaceIcon", &said_ImageList_ReplaceIcon);
    return (DWORD) -1;
}

static unsigned char said_ImageList_SetBkColor;

DWORD WINAPI ImageList_SetBkColor(DLL_STUB_PARAMETERS_2)
{
    dll_stub_said("COMCTL32!ImageList_SetBkColor", &said_ImageList_SetBkColor);
    return 0xFFFFFFFFUL;
}

static unsigned char said_ImageList_SetDragCursorImage;

DWORD WINAPI ImageList_SetDragCursorImage(DLL_STUB_PARAMETERS_4)
{
    dll_stub_said("COMCTL32!ImageList_SetDragCursorImage", &said_ImageList_SetDragCursorImage);
    return FALSE;
}

static unsigned char said_ImageList_SetFilter;

DWORD WINAPI ImageList_SetFilter(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!ImageList_SetFilter", &said_ImageList_SetFilter);
    return FALSE;
}

static unsigned char said_ImageList_SetIconSize;

DWORD WINAPI ImageList_SetIconSize(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!ImageList_SetIconSize", &said_ImageList_SetIconSize);
    return FALSE;
}

static unsigned char said_ImageList_SetImageCount;

DWORD WINAPI ImageList_SetImageCount(DLL_STUB_PARAMETERS_2)
{
    dll_stub_said("COMCTL32!ImageList_SetImageCount", &said_ImageList_SetImageCount);
    return FALSE;
}

static unsigned char said_ImageList_SetOverlayImage;

DWORD WINAPI ImageList_SetOverlayImage(DLL_STUB_PARAMETERS_3)
{
    dll_stub_said("COMCTL32!ImageList_SetOverlayImage", &said_ImageList_SetOverlayImage);
    return FALSE;
}

static unsigned char said_ImageList_Write;

DWORD WINAPI ImageList_Write(DLL_STUB_PARAMETERS_2)
{
    dll_stub_said("COMCTL32!ImageList_Write", &said_ImageList_Write);
    return FALSE;
}

static unsigned char said_PropertySheetW;

DWORD WINAPI PropertySheetW(DLL_STUB_PARAMETERS_1)
{
    dll_stub_said("COMCTL32!PropertySheetW", &said_PropertySheetW);
    return (DWORD) -1;
}

static unsigned char said__TrackMouseEvent;

DWORD WINAPI _TrackMouseEvent(DLL_STUB_PARAMETERS_1)
{
    dll_stub_said("COMCTL32!_TrackMouseEvent", &said__TrackMouseEvent);
    return FALSE;
}
