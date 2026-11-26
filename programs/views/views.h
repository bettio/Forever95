/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's code, not kernel code. It is
 * built by a different compiler for a different target and keeps the Windows
 * spelling of the API it calls.
 */

/*
 * Our own common controls, compiled into the programs that show them
 * (ADR-219): SysListView32's large icons, a hidden SysHeader32 beside it,
 * SysTabControl32's buttons and tabs, and tooltips_class32. Each window
 * class is the program's own, so it answers COMCTL32's messages a probe
 * reads with (SHOTS: LVM_GETITEMCOUNT, LVM_GETITEMRECT, TCM_GETITEMRECT
 * and their kin) while the program fills it through the calls below.
 */

#ifndef VIEWS_H
#define VIEWS_H

#include "win32.h"

/** @brief Register the classes for @p instance; FALSE when one could not be */
BOOL views_register(HINSTANCE instance);

/* Each part's classes, which views_register registers. */
BOOL views_register_lists(HINSTANCE instance);
BOOL views_register_tabs(HINSTANCE instance);
BOOL views_register_tips(HINSTANCE instance);

/* SysListView32: what COMCTL32 4.00 numbers them. */
#define LVS_ICON 0x0000UL
#define LVS_REPORT 0x0001UL
#define LVS_SMALLICON 0x0002UL
#define LVS_LIST 0x0003UL
#define LVS_TYPEMASK 0x0003UL
#define LVS_SHAREIMAGELISTS 0x0040UL
#define LVS_EDITLABELS 0x0200UL
#define LVS_ALIGNLEFT 0x0800UL
#define LVS_NOSCROLL 0x2000UL

#define LVM_GETITEMCOUNT 0x1004U
#define LVM_GETNEXTITEM 0x100CU
#define LVM_GETITEMRECT 0x100EU
#define LVM_GETITEMPOSITION 0x1010U
#define LVM_ENSUREVISIBLE 0x1013U
#define LVM_SETITEMSTATE 0x102BU
#define LVM_GETITEMSTATE 0x102CU
#define LVM_GETITEMTEXTA 0x102DU

#define LVNI_ALL 0x0000U
#define LVNI_FOCUSED 0x0001U
#define LVNI_SELECTED 0x0002U

#define LVIS_FOCUSED 0x0001U
#define LVIS_SELECTED 0x0002U

#define LVIR_BOUNDS 0
#define LVIR_ICON 1
#define LVIR_LABEL 2

/* The list's own notices to its parent, as WM_NOTIFY (NM_ codes and these). */
#define LVN_ITEMCHANGED ((UINT) - 101)
#define LVN_KEYDOWN ((UINT) - 155)

/* What LVN_KEYDOWN's lParam points at. */
typedef struct
{
    NMHDR hdr;
    WORD wVKey;
    UINT flags;
} LV_KEYDOWN;

/* SysTabControl32: what COMCTL32 4.00 numbers them. */
#define TCS_BUTTONS 0x0100UL
#define TCS_MULTILINE 0x0200UL
#define TCS_FIXEDWIDTH 0x0400UL
#define TCS_OWNERDRAWFIXED 0x2000UL
#define TCS_FOCUSNEVER 0x8000UL

#define TCM_GETITEMCOUNT 0x1304U
#define TCM_GETITEMA 0x1305U
#define TCM_SETITEMA 0x1306U
#define TCM_INSERTITEMA 0x1307U
#define TCM_DELETEITEM 0x1308U
#define TCM_DELETEALLITEMS 0x1309U
#define TCM_GETITEMRECT 0x130AU
#define TCM_GETCURSEL 0x130BU
#define TCM_SETCURSEL 0x130CU
#define TCM_HITTEST 0x130DU

#define TCN_SELCHANGE ((UINT) - 551)

/* TC_ITEM, as TCM_INSERTITEMA and TCM_GETITEMA take it. */
typedef struct
{
    UINT mask;
    UINT lpReserved1;
    UINT lpReserved2;
    char *pszText;
    int cchTextMax;
    int iImage;
    LPARAM lParam;
} TC_ITEM;

#define TCIF_TEXT 0x0001U
#define TCIF_PARAM 0x0008U

/** @brief A tab's text, copied into @p text; its length */
int tabs_item_text(HWND tabs, int item, char *text, int size);

/** @brief Add an item at the end: its label, its 32x32 icon and a value of the program's */
int listview_add(HWND list, const char *text, HICON icon, LPARAM data);

/** @brief The value an item was added with, 0 for none */
LPARAM listview_data(HWND list, int item);

/** @brief The focused item, -1 for none */
int listview_focused(HWND list);

/** @brief The item under a point in the list's client, -1 for none */
int listview_hit(HWND list, int x, int y);

/** @brief Focus and select one item alone, the others cleared */
void listview_choose(HWND list, int item);

/** @brief An item's label replaced, laid out and drawn again */
void listview_set_text(HWND list, int item, const char *text);

/** @brief An item's label box, in the list's client, for an edit put over it */
BOOL listview_label_rect(HWND list, int item, RECT *rect);

/** @brief A hidden tooltip window, owned by nobody */
HWND tips_make(HINSTANCE instance);

/** @brief @p text shown with its left at @p x and its bottom at @p tool_top */
void tips_show(HWND tip, const char *text, int x, int tool_top);

void tips_hide(HWND tip);

#endif
