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
BOOL views_register_headers(HINSTANCE instance);
BOOL views_register_tabs(HINSTANCE instance);
BOOL views_register_tips(HINSTANCE instance);
BOOL views_register_status(HINSTANCE instance);
BOOL views_register_toolbar(HINSTANCE instance);

/* ToolbarWindow32: COMCTL32 4.00's numbers and its TBBUTTON. */
#define TBSTYLE_BUTTON 0x00U
#define TBSTYLE_SEP 0x01U
#define TBSTYLE_CHECK 0x02U
#define TBSTYLE_GROUP 0x04U
#define TBSTYLE_TOOLTIPS 0x0100UL
#define TBSTATE_CHECKED 0x01U
#define TBSTATE_PRESSED 0x02U
#define TBSTATE_ENABLED 0x04U
#define TBSTATE_HIDDEN 0x08U
#define TB_ENABLEBUTTON 0x0401U
#define TB_CHECKBUTTON 0x0402U
#define TB_ISBUTTONENABLED 0x0409U
#define TB_ISBUTTONCHECKED 0x040AU
#define TB_SETSTATE 0x0411U
#define TB_GETSTATE 0x0412U
#define TB_ADDBUTTONSA 0x0414U
#define TB_GETBUTTON 0x0417U
#define TB_BUTTONCOUNT 0x0418U
#define TB_COMMANDTOINDEX 0x0419U
#define TB_GETITEMRECT 0x041DU
#define TB_AUTOSIZE 0x0421U
#define TB_GETTOOLTIPS 0x0423U

typedef struct
{
    int iBitmap;
    int idCommand;
    BYTE fsState;
    BYTE fsStyle;
    BYTE bReserved[2];
    DWORD dwData;
    int iString;
} TBBUTTON;

/* A tip's text asked of a tool's owner (TTN_NEEDTEXTA, COMCTL32 4.00's TOOLTIPTEXTA). */
#define TTN_NEEDTEXTA ((UINT) 0xFFFFFDF8UL)
/* The tool asked about is a window, its handle the notice's idFrom. */
#define TTF_IDISHWND 0x0001U

typedef struct
{
    NMHDR hdr;
    char *lpszText;
    char szText[80];
    HINSTANCE hinst;
    UINT uFlags;
} NMTTDISPINFOA;

/* msctls_statusbar32: COMCTL32 4.00's numbers. */
#define SBARS_SIZEGRIP 0x0100UL
#define SB_SETTEXTA 0x0401U
#define SB_GETTEXTA 0x0402U
#define SB_GETTEXTLENGTHA 0x0403U
#define SB_SETPARTS 0x0404U
#define SB_GETPARTS 0x0406U
#define SB_SIMPLE 0x0409U
#define SB_GETRECT 0x040AU
#define SBT_NOBORDERS 0x0100U

/* SysListView32: what COMCTL32 4.00 numbers them. */
#define LVS_ICON 0x0000UL
#define LVS_REPORT 0x0001UL
#define LVS_SMALLICON 0x0002UL
#define LVS_LIST 0x0003UL
#define LVS_TYPEMASK 0x0003UL
#define LVS_SHAREIMAGELISTS 0x0040UL
#define LVS_AUTOARRANGE 0x0100UL
#define LVS_EDITLABELS 0x0200UL
#define LVS_ALIGNLEFT 0x0800UL
#define LVS_NOSCROLL 0x2000UL

#define LVM_GETITEMCOUNT 0x1004U
#define LVM_DELETEITEM 0x1008U
#define LVM_DELETEALLITEMS 0x1009U
#define LVM_GETNEXTITEM 0x100CU
#define LVM_GETITEMRECT 0x100EU
#define LVM_SETITEMPOSITION 0x100FU
#define LVM_GETITEMPOSITION 0x1010U
#define LVM_ENSUREVISIBLE 0x1013U
#define LVM_ARRANGE 0x1016U
#define LVM_EDITLABELA 0x1017U

#define LVA_DEFAULT 0x0000U
#define LVA_SNAPTOGRID 0x0005U
#define LVM_GETEDITCONTROL 0x1018U
#define LVM_INSERTCOLUMNA 0x101BU
#define LVM_GETCOLUMNWIDTH 0x101DU
#define LVM_SETCOLUMNWIDTH 0x101EU
#define LVM_SETITEMSTATE 0x102BU
#define LVM_GETITEMSTATE 0x102CU
#define LVM_GETITEMTEXTA 0x102DU
#define LVM_SETITEMTEXTA 0x102EU
#define LVM_SORTITEMS 0x1030U

#define LVCF_FMT 0x0001U
#define LVCF_WIDTH 0x0002U
#define LVCF_TEXT 0x0004U
#define LVCF_SUBITEM 0x0008U
#define LVCFMT_LEFT 0
#define LVCFMT_RIGHT 1

/* LV_COLUMN, as LVM_INSERTCOLUMNA takes it. */
typedef struct
{
    UINT mask;
    int fmt;
    int cx;
    char *pszText;
    int cchTextMax;
    int iSubItem;
} LV_COLUMN;

/* LVM_SORTITEMS' comparison: below 0, 0 or above 0 for two items' values. */
typedef int(WINAPI *PFNLVCOMPARE)(LPARAM lParam1, LPARAM lParam2, LPARAM lParamSort);

#define LVN_COLUMNCLICK ((UINT) -108)
#define LVN_BEGINLABELEDITA ((UINT) -105)
#define LVN_ENDLABELEDITA ((UINT) -106)

/* LV_ITEM, as the label edit's notices carry it. */
typedef struct
{
    UINT mask;
    int iItem;
    int iSubItem;
    UINT state;
    UINT stateMask;
    char *pszText;
    int cchTextMax;
    int iImage;
    LPARAM lParam;
} LV_ITEM;

#define LVIF_TEXT 0x0001U
#define LVIF_PARAM 0x0004U

/* What LVN_BEGINLABELEDITA's and LVN_ENDLABELEDITA's lParam points at. */
typedef struct
{
    NMHDR hdr;
    LV_ITEM item;
} LV_DISPINFO;

/* What LVN_COLUMNCLICK's lParam points at. */
typedef struct
{
    NMHDR hdr;
    int iItem;
    int iSubItem;
    UINT uNewState;
    UINT uOldState;
    UINT uChanged;
    POINT ptAction;
    LPARAM lParam;
} NM_LISTVIEW;

#define LVNI_ALL 0x0000U
#define LVNI_FOCUSED 0x0001U
#define LVNI_SELECTED 0x0002U

#define LVIS_FOCUSED 0x0001U
#define LVIS_SELECTED 0x0002U

#define LVIR_BOUNDS 0
#define LVIR_ICON 1
#define LVIR_LABEL 2

/* The list's own notices to its parent, as WM_NOTIFY (NM_ codes and these). */
#define LVN_ITEMCHANGED ((UINT) -101)
#define LVIF_STATE 0x0008U
#define LVM_GETSELECTEDCOUNT 0x1032U
#define LVN_KEYDOWN ((UINT) -155)

/* What LVN_KEYDOWN's lParam points at. */
typedef struct
{
    NMHDR hdr;
    WORD wVKey;
    UINT flags;
} LV_KEYDOWN;

/* SysHeader32: what COMCTL32 4.00 numbers them. */
#define HDM_GETITEMCOUNT 0x1200U
#define HDM_INSERTITEMA 0x1201U
#define HDM_DELETEITEM 0x1202U
#define HDM_GETITEMA 0x1203U
#define HDM_SETITEMA 0x1204U
#define HDM_LAYOUT 0x1205U

#define HDI_WIDTH 0x0001U
#define HDI_TEXT 0x0002U
#define HDI_FORMAT 0x0004U
#define HDI_LPARAM 0x0008U

#define HDF_LEFT 0
#define HDF_RIGHT 1
#define HDF_CENTER 2
#define HDF_JUSTIFYMASK 0x0003
#define HDF_STRING 0x4000

#define HDN_ITEMCHANGINGA ((UINT) -300)
#define HDN_ITEMCHANGEDA ((UINT) -301)
#define HDN_ITEMCLICKA ((UINT) -302)
#define HDN_DIVIDERDBLCLICKA ((UINT) -305)
#define HDN_BEGINTRACKA ((UINT) -306)
#define HDN_ENDTRACKA ((UINT) -307)
#define HDN_TRACKA ((UINT) -308)

/* HD_ITEM, as HDM_INSERTITEMA, HDM_GETITEMA and HDM_SETITEMA take it. */
typedef struct
{
    UINT mask;
    int cxy;
    char *pszText;
    HANDLE hbm;
    int cchTextMax;
    int fmt;
    LPARAM lParam;
} HD_ITEM;

typedef struct
{
    HWND hwnd;
    HWND hwndInsertAfter;
    int x;
    int y;
    int cx;
    int cy;
    UINT flags;
} HEADER_WINDOWPOS;

typedef struct
{
    RECT *prc;
    HEADER_WINDOWPOS *pwpos;
} HD_LAYOUT;

/* What a header's notices point at. */
typedef struct
{
    NMHDR hdr;
    int iItem;
    int iButton;
    HD_ITEM *pitem;
} NMHEADER;

/** @brief A column's new width, told to the owner as a drag's end would be */
void header_set_width(HWND header, int item, int width);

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

#define TCN_SELCHANGE ((UINT) -551)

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

/** @brief An item's icon replaced and drawn again, as the desktop's bin turns full or empty */
void listview_set_icon(HWND list, int item, HICON icon);

/**
 * @brief List view's columns made at least @p width wide, as the Open box's
 *        are (86:58-63: 112 for names a narrower column would hold)
 */
void listview_set_list_minimum(HWND list, int width);

/** @brief An item's label box, in the list's client, for an edit put over it */
BOOL listview_label_rect(HWND list, int item, RECT *rect);

/** @brief The label's edit opened again on @p text, on the label box that text would have */
HWND listview_edit_with(HWND list, int item, const char *text);

/**
 * @brief A hidden tooltip window: owned by @p owner and under its topmost
 *        peers, as a folder window's toolbar tip is (SHOTSW14 W29), or, with
 *        no owner, topmost, as the taskbar's are (SHOTSA2)
 */
HWND tips_make(HINSTANCE instance, HWND owner);

/** @brief @p text shown with its left at @p x and its bottom at @p tool_top */
void tips_show(HWND tip, const char *text, int x, int tool_top);

void tips_hide(HWND tip);

/** @brief A tip with its top left at a point, as a toolbar's goes below the pointer */
void tips_show_below(HWND tip, const char *text, int x, int top);

/** @brief A tip centred on @p centre with its top at @p top, as one under a window tool goes */
void tips_show_centred(HWND tip, const char *text, int centre, int top);

/**
 * @brief @p child, a window of @p toolbar's own, made a tool its tip is asked for with
 *        TTF_IDISHWND, shown centred under it (Explorer's address box)
 */
void toolbar_tip_child(HWND toolbar, HWND child);

/**
 * @brief A toolbar across @p parent's top, hidden until shown, its pictures the 16x16 ones of the
 *        program's BITMAP @p strip (0 for none); buttons go in with TB_ADDBUTTONSA
 */
HWND toolbar_make(HWND parent, UINT id, HINSTANCE instance, UINT strip);

/** @brief How high a toolbar is */
int toolbar_height(void);

/**
 * @brief A toolbar made by its owner, as COMDLG32 makes the Open box's with
 *        COMCTL32's styles, given its pictures: the 16x16 ones of BITMAP @p strip
 */
void toolbar_take_pictures(HWND toolbar, HINSTANCE instance, UINT strip);

/** @brief A status bar along @p parent's bottom, with its size grip; its parent sends it WM_SIZE */
HWND status_make(HWND parent, UINT id, HINSTANCE instance);

/** @brief How high a status bar is */
int status_height(void);

#endif
