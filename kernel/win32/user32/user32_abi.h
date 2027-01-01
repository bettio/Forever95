/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _USER32_ABI_H_
#define _USER32_ABI_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>

/*
 * The structures USER32 and GDI32 exchange with a program, as the Win32 i386
 * ABI lays them out, with Windows spelling (boundary.md). Every pointer or
 * handle in them is a 32-bit value in the program's address space, never a
 * kernel pointer, so they are spelt uint32_t: the same header serves the
 * kernel and the host tests, where pointers are 64 bits.
 */

typedef struct
{
    int32_t x;
    int32_t y;
} POINT;

typedef struct
{
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} RECT;

typedef struct
{
    uint32_t hwnd;
    uint32_t message;
    uint32_t wParam;
    uint32_t lParam;
    uint32_t time;
    POINT pt;
} MSG;

typedef struct
{
    uint32_t length;
    uint32_t flags;
    uint32_t showCmd;
    POINT ptMinPosition;
    POINT ptMaxPosition;
    RECT rcNormalPosition;
} WINDOWPLACEMENT;

typedef struct
{
    uint32_t cbSize;
    uint32_t fMask;
    uint32_t fType;
    uint32_t fState;
    uint32_t wID;
    uint32_t hSubMenu;
    uint32_t hbmpChecked;
    uint32_t hbmpUnchecked;
    uint32_t dwItemData;
    uint32_t dwTypeData;
    uint32_t cch;
} MENUITEMINFOA;

typedef struct
{
    uint32_t style;
    uint32_t lpfnWndProc;
    int32_t cbClsExtra;
    int32_t cbWndExtra;
    uint32_t hInstance;
    uint32_t hIcon;
    uint32_t hCursor;
    uint32_t hbrBackground;
    uint32_t lpszMenuName;
    uint32_t lpszClassName;
} WNDCLASSA;

/* GetIconInfo's and CreateIconIndirect's description of an icon or a cursor. */
typedef struct
{
    uint32_t fIcon;
    uint32_t xHotspot;
    uint32_t yHotspot;
    uint32_t hbmMask;
    uint32_t hbmColor;
} ICONINFO;

/* What MessageBoxIndirectA is given. */
typedef struct
{
    uint32_t cbSize;
    uint32_t hwndOwner;
    uint32_t hInstance;
    uint32_t lpszText;
    uint32_t lpszCaption;
    uint32_t dwStyle;
    uint32_t lpszIcon;
    uint32_t dwContextHelpId;
    uint32_t lpfnMsgBoxCallback;
    uint32_t dwLanguageId;
} MSGBOXPARAMSA;

/* What help is asked about: the program's callback or WM_HELP is given it. */
typedef struct
{
    uint32_t cbSize;
    int32_t iContextType;
    int32_t iCtrlId;
    uint32_t hItemHandle;
    uint32_t dwContextId;
    POINT MousePos;
} HELPINFO;

typedef struct
{
    uint32_t cbSize;
    uint32_t style;
    uint32_t lpfnWndProc;
    int32_t cbClsExtra;
    int32_t cbWndExtra;
    uint32_t hInstance;
    uint32_t hIcon;
    uint32_t hCursor;
    uint32_t hbrBackground;
    uint32_t lpszMenuName;
    uint32_t lpszClassName;
    uint32_t hIconSm;
} WNDCLASSEXA;

typedef struct
{
    uint32_t lpCreateParams;
    uint32_t hInstance;
    uint32_t hMenu;
    uint32_t hwndParent;
    int32_t cy;
    int32_t cx;
    int32_t y;
    int32_t x;
    uint32_t style;
    uint32_t lpszName;
    uint32_t lpszClass;
    uint32_t dwExStyle;
} CREATESTRUCTA;

/* What WM_MDICREATE's lParam points at, and the lpCreateParams of the child it makes. */
typedef struct
{
    uint32_t szClass;
    uint32_t szTitle;
    uint32_t hOwner;
    int32_t x;
    int32_t y;
    int32_t cx;
    int32_t cy;
    uint32_t style;
    uint32_t lParam;
} MDICREATESTRUCTA;

/* What an MDI client window's lpCreateParams points at. */
typedef struct
{
    uint32_t hWindowMenu;
    uint32_t idFirstChild;
} CLIENTCREATESTRUCT;

/* What a WH_CBT hook is handed with HCBT_CREATEWND, the CREATESTRUCTA after it here. */
typedef struct
{
    uint32_t lpcs;
    uint32_t hwndInsertAfter;
} CBT_CREATEWNDA;

/* What a WH_CBT hook is handed with HCBT_ACTIVATE. */
typedef struct
{
    int32_t fMouse;
    uint32_t hWndActive;
} CBTACTIVATESTRUCT;

typedef struct
{
    uint32_t hdc;
    int32_t fErase;
    RECT rcPaint;
    int32_t fRestore;
    int32_t fIncUpdate;
    uint8_t rgbReserved[32];
} PAINTSTRUCT;

typedef struct
{
    POINT ptReserved;
    POINT ptMaxSize;
    POINT ptMaxPosition;
    POINT ptMinTrackSize;
    POINT ptMaxTrackSize;
} MINMAXINFO;

typedef struct
{
    uint32_t hwnd;
    uint32_t hwndInsertAfter;
    int32_t x;
    int32_t y;
    int32_t cx;
    int32_t cy;
    uint32_t flags;
} WINDOWPOS;

/*
 * WM_NCCALCSIZE's lParam when wParam is TRUE: the proposed window rectangle
 * first, which becomes the client, then the old window and client.
 */
typedef struct
{
    RECT rgrc[3];
    uint32_t lppos;
} NCCALCSIZE_PARAMS;

/* WM_STYLECHANGING's and WM_STYLECHANGED's lParam: the style before and after. */
typedef struct
{
    uint32_t styleOld;
    uint32_t styleNew;
} STYLESTRUCT;

/* What an owner-drawn control, or a menu item, asks its owner (WM_MEASUREITEM, WM_DRAWITEM,
 * WM_COMPAREITEM, WM_DELETEITEM). */
#define ODT_MENU 1U
#define ODT_LISTBOX 2U
#define ODT_COMBOBOX 3U
#define ODT_BUTTON 4U
#define ODT_STATIC 5U

#define ODA_DRAWENTIRE 0x0001U
#define ODA_SELECT 0x0002U
#define ODA_FOCUS 0x0004U

#define ODS_SELECTED 0x0001U
#define ODS_GRAYED 0x0002U
#define ODS_DISABLED 0x0004U
#define ODS_CHECKED 0x0008U
#define ODS_FOCUS 0x0010U
#define ODS_COMBOBOXEDIT 0x1000U

typedef struct
{
    uint32_t CtlType;
    uint32_t CtlID;
    uint32_t itemID;
    uint32_t itemWidth;
    uint32_t itemHeight;
    uint32_t itemData;
} MEASUREITEMSTRUCT;

typedef struct
{
    uint32_t CtlType;
    uint32_t CtlID;
    uint32_t itemID;
    uint32_t itemAction;
    uint32_t itemState;
    uint32_t hwndItem;
    uint32_t hDC;
    RECT rcItem;
    uint32_t itemData;
} DRAWITEMSTRUCT;

typedef struct
{
    uint32_t CtlType;
    uint32_t CtlID;
    uint32_t hwndItem;
    uint32_t itemID1;
    uint32_t itemData1;
    uint32_t itemID2;
    uint32_t itemData2;
    uint32_t dwLocaleId;
} COMPAREITEMSTRUCT;

typedef struct
{
    uint32_t CtlType;
    uint32_t CtlID;
    uint32_t itemID;
    uint32_t hwndItem;
    uint32_t itemData;
} DELETEITEMSTRUCT;

typedef struct
{
    uint32_t cbSize;
    uint32_t fMask;
    int32_t nMin;
    int32_t nMax;
    uint32_t nPage;
    int32_t nPos;
    int32_t nTrackPos;
} SCROLLINFO;

typedef struct
{
    uint32_t cbSize;
    int32_t iTabLength;
    int32_t iLeftMargin;
    int32_t iRightMargin;
    uint32_t uiLengthDrawn;
} DRAWTEXTPARAMS;

_Static_assert(sizeof(MSG) == 28, "MSG is 28 bytes");
_Static_assert(sizeof(DRAWTEXTPARAMS) == 20, "DRAWTEXTPARAMS is 20 bytes");
_Static_assert(offsetof(MSG, time) == 16, "the time follows lParam");
_Static_assert(sizeof(WNDCLASSA) == 40, "WNDCLASSA is 40 bytes");
_Static_assert(sizeof(WINDOWPLACEMENT) == 44, "WINDOWPLACEMENT is 44 bytes");
_Static_assert(sizeof(MENUITEMINFOA) == 44, "MENUITEMINFOA is 44 bytes");
_Static_assert(sizeof(MEASUREITEMSTRUCT) == 24, "MEASUREITEMSTRUCT is 24 bytes");
_Static_assert(sizeof(DRAWITEMSTRUCT) == 48, "DRAWITEMSTRUCT is 48 bytes");
_Static_assert(sizeof(COMPAREITEMSTRUCT) == 32, "COMPAREITEMSTRUCT is 32 bytes");
_Static_assert(sizeof(DELETEITEMSTRUCT) == 20, "DELETEITEMSTRUCT is 20 bytes");
_Static_assert(offsetof(WNDCLASSA, lpszClassName) == 36, "the class name is last");
_Static_assert(sizeof(WNDCLASSEXA) == 48, "WNDCLASSEXA is 48 bytes");
_Static_assert(sizeof(MSGBOXPARAMSA) == 40, "MSGBOXPARAMSA is 40 bytes");
_Static_assert(sizeof(HELPINFO) == 28, "HELPINFO is 28 bytes");
_Static_assert(sizeof(CREATESTRUCTA) == 48, "CREATESTRUCTA is 48 bytes");
_Static_assert(sizeof(CBT_CREATEWNDA) == 8, "CBT_CREATEWNDA is 8 bytes");
_Static_assert(offsetof(CREATESTRUCTA, cy) == 16, "the size comes before the position");
_Static_assert(offsetof(CREATESTRUCTA, dwExStyle) == 44, "the extended style is last");
_Static_assert(sizeof(MDICREATESTRUCTA) == 36, "MDICREATESTRUCTA is 36 bytes");
_Static_assert(sizeof(CLIENTCREATESTRUCT) == 8, "CLIENTCREATESTRUCT is 8 bytes");
_Static_assert(sizeof(PAINTSTRUCT) == 64, "PAINTSTRUCT is 64 bytes");
_Static_assert(offsetof(PAINTSTRUCT, rcPaint) == 8, "rcPaint follows fErase");
_Static_assert(sizeof(MINMAXINFO) == 40, "MINMAXINFO is 40 bytes");
_Static_assert(sizeof(WINDOWPOS) == 28, "WINDOWPOS is 28 bytes");
_Static_assert(sizeof(NCCALCSIZE_PARAMS) == 52, "NCCALCSIZE_PARAMS is 52 bytes");
_Static_assert(sizeof(STYLESTRUCT) == 8, "STYLESTRUCT is 8 bytes");
_Static_assert(sizeof(SCROLLINFO) == 28, "SCROLLINFO is 28 bytes");

/* Which bar a scroll call names. */
#define SB_HORZ 0U
#define SB_VERT 1U
#define SB_CTL 2U
#define SB_BOTH 3U

/* The messages the window system sends or synthesizes. */
#define WM_CREATE 0x0001U
#define WM_DESTROY 0x0002U
#define WM_MOVE 0x0003U
#define WM_SIZE 0x0005U
#define WM_ACTIVATE 0x0006U
#define WM_SETFOCUS 0x0007U
#define WM_KILLFOCUS 0x0008U
#define WM_GETTEXT 0x000DU

/* SendMessageTimeoutA's flags. */
#define SMTO_NORMAL 0x0000U
#define SMTO_BLOCK 0x0001U
#define SMTO_ABORTIFHUNG 0x0002U
#define WM_GETTEXTLENGTH 0x000EU
#define WM_PAINT 0x000FU
#define WM_CLOSE 0x0010U
#define WM_QUERYENDSESSION 0x0011U
#define WM_QUIT 0x0012U
#define WM_QUERYOPEN 0x0013U
#define WM_ERASEBKGND 0x0014U
#define WM_ENDSESSION 0x0016U
#define WM_SHOWWINDOW 0x0018U
#define WM_ACTIVATEAPP 0x001CU
#define WM_GETMINMAXINFO 0x0024U
#define WM_WINDOWPOSCHANGING 0x0046U
#define WM_WINDOWPOSCHANGED 0x0047U
#define WM_NCCREATE 0x0081U
#define WM_NCDESTROY 0x0082U
#define WM_NCCALCSIZE 0x0083U
#define WM_NCPAINT 0x0085U
#define WM_NCACTIVATE 0x0086U
#define WM_SETTEXT 0x000CU
#define WM_PARENTNOTIFY 0x0210U
#define WM_COMMAND 0x0111U
#define WM_CTLCOLORMSGBOX 0x0132U
#define WM_CTLCOLOREDIT 0x0133U
#define WM_CTLCOLORLISTBOX 0x0134U
#define WM_CTLCOLORBTN 0x0135U
#define WM_CTLCOLORDLG 0x0136U
#define WM_CTLCOLORSCROLLBAR 0x0137U
#define WM_CTLCOLORSTATIC 0x0138U
#define WM_DRAWITEM 0x002BU
#define WM_MEASUREITEM 0x002CU
#define WM_DELETEITEM 0x002DU
#define WM_VKEYTOITEM 0x002EU
#define WM_CHARTOITEM 0x002FU
#define WM_COMPAREITEM 0x0039U
#define WM_SETCURSOR 0x0020U
#define WM_MOUSEACTIVATE 0x0021U
#define WM_NCHITTEST 0x0084U
#define WM_NCMOUSEMOVE 0x00A0U
#define WM_NCLBUTTONDOWN 0x00A1U
#define WM_NCLBUTTONUP 0x00A2U
#define WM_NCLBUTTONDBLCLK 0x00A3U
#define WM_NCRBUTTONDOWN 0x00A4U
#define WM_NCRBUTTONUP 0x00A5U
#define WM_NCRBUTTONDBLCLK 0x00A6U
#define WM_NCMBUTTONDOWN 0x00A7U
#define WM_NCMBUTTONUP 0x00A8U
#define WM_NCMBUTTONDBLCLK 0x00A9U
#define WM_MOUSEMOVE 0x0200U
#define WM_LBUTTONDOWN 0x0201U
#define WM_LBUTTONUP 0x0202U
#define WM_LBUTTONDBLCLK 0x0203U
#define WM_RBUTTONDOWN 0x0204U
#define WM_RBUTTONUP 0x0205U
#define WM_RBUTTONDBLCLK 0x0206U
#define WM_MBUTTONDOWN 0x0207U
#define WM_MBUTTONUP 0x0208U
#define WM_MBUTTONDBLCLK 0x0209U
/* The wheel's turn, 120 a notch. Introduced in Windows NT 4.0; not in Windows 95. */
#define WM_MOUSEWHEEL 0x020AU
#define WM_CONTEXTMENU 0x007BU
#define WM_HELP 0x0053U
#define WM_STYLECHANGING 0x007CU
#define WM_STYLECHANGED 0x007DU
/* What a common control tells its parent, an NMHDR first. */
#define WM_NOTIFY 0x004EU
/* What a 4.70 common control asks its parent at creation, and the answer of an ANSI window. */
#define WM_NOTIFYFORMAT 0x0055U
#define NF_QUERY 3U
#define NF_REQUERY 4U
#define NFR_ANSI 1U
#define WM_GETICON 0x007FU
#define WM_SETICON 0x0080U
#define ICON_SMALL 0U
#define ICON_BIG 1U
/* WM_CONTEXTMENU's point when the keyboard asked: -1, -1. */
#define CONTEXT_FROM_KEYBOARD 0xFFFFFFFFU
#define WM_CAPTURECHANGED 0x0215U
#define WM_HSCROLL 0x0114U
#define WM_VSCROLL 0x0115U
#define WM_KEYDOWN 0x0100U
#define WM_KEYUP 0x0101U
#define WM_CHAR 0x0102U
#define WM_SYSKEYDOWN 0x0104U
#define WM_SYSKEYUP 0x0105U
#define WM_SYSCHAR 0x0106U
#define WM_KEYLAST 0x0108U
#define WM_SYSCOMMAND 0x0112U
#define WM_TIMER 0x0113U
#define WM_USER 0x0400U

/* GetDesktopWindow's answer, Windows 95's (Q07HANDL). */
#define USER32_DESKTOP_WINDOW 0x00000080U

/* PeekMessageA's options. */
#define PM_NOREMOVE 0x0000U
#define PM_REMOVE 0x0001U
#define PM_NOYIELD 0x0002U

/* ShowWindow's commands and WM_ACTIVATE's states. */
#define SW_HIDE 0U
#define SW_SHOWNORMAL 1U
#define SW_SHOWMINIMIZED 2U
#define SW_SHOWMAXIMIZED 3U
#define SW_SHOWNOACTIVATE 4U
#define SW_SHOW 5U
#define SW_MINIMIZE 6U
#define SW_SHOWMINNOACTIVE 7U
#define SW_SHOWNA 8U
#define SW_RESTORE 9U
/* WM_SHOWWINDOW's lParam when an owner is minimized and restored. */
#define SW_PARENTCLOSING 1U
#define SW_PARENTOPENING 3U
#define WA_INACTIVE 0U
#define WA_ACTIVE 1U
#define WA_CLICKACTIVE 2U

/* The buttons and keys held, as a mouse message's wParam gives them. */
#define MK_LBUTTON 0x0001U
#define MK_RBUTTON 0x0002U
#define MK_SHIFT 0x0004U
#define MK_CONTROL 0x0008U
#define MK_MBUTTON 0x0010U

/* The mouse's buttons, as GetKeyState knows them. */
#define VK_LBUTTON 0x01U
#define VK_RBUTTON 0x02U
#define VK_MBUTTON 0x04U

/* The virtual keys the keyboard makes on a US layout. */
#define VK_CANCEL 0x03U
#define VK_BACK 0x08U
#define VK_TAB 0x09U
#define VK_CLEAR 0x0CU
#define VK_RETURN 0x0DU
#define VK_SHIFT 0x10U
#define VK_CONTROL 0x11U
#define VK_MENU 0x12U
#define VK_PAUSE 0x13U
#define VK_CAPITAL 0x14U
#define VK_ESCAPE 0x1BU
#define VK_SPACE 0x20U
#define VK_PRIOR 0x21U
#define VK_NEXT 0x22U
#define VK_END 0x23U
#define VK_HOME 0x24U
#define VK_LEFT 0x25U
#define VK_UP 0x26U
#define VK_RIGHT 0x27U
#define VK_DOWN 0x28U
#define VK_SNAPSHOT 0x2CU
#define VK_INSERT 0x2DU
#define VK_DELETE 0x2EU
#define VK_LWIN 0x5BU
#define VK_RWIN 0x5CU
#define VK_APPS 0x5DU
#define VK_NUMPAD0 0x60U
#define VK_MULTIPLY 0x6AU
#define VK_ADD 0x6BU
#define VK_SUBTRACT 0x6DU
#define VK_DECIMAL 0x6EU
#define VK_DIVIDE 0x6FU
#define VK_F1 0x70U
#define VK_F4 0x73U
#define VK_F6 0x75U
#define VK_F10 0x79U
#define VK_NUMLOCK 0x90U
#define VK_SCROLL 0x91U
#define VK_OEM_1 0xBAU
#define VK_OEM_PLUS 0xBBU
#define VK_OEM_COMMA 0xBCU
#define VK_OEM_MINUS 0xBDU
#define VK_OEM_PERIOD 0xBEU
#define VK_OEM_2 0xBFU
#define VK_OEM_3 0xC0U
#define VK_OEM_4 0xDBU
#define VK_OEM_5 0xDCU
#define VK_OEM_6 0xDDU
#define VK_OEM_7 0xDEU
/* Not OEM_5: the key beside the left Shift of a keyboard with 102 keys. */
#define VK_OEM_102 0xE2U

/*
 * What WM_SYSCOMMAND asks for. The low four bits carry where the request
 * came from: the hit test for SC_MOVE, the edge (WMSZ_*) for SC_SIZE.
 */
#define SC_SIZE 0xF000U
#define SC_MOVE 0xF010U
#define SC_MINIMIZE 0xF020U
#define SC_MAXIMIZE 0xF030U
#define SC_NEXTWINDOW 0xF040U
#define SC_PREVWINDOW 0xF050U
#define SC_CLOSE 0xF060U
#define SC_VSCROLL 0xF070U
#define SC_HSCROLL 0xF080U
#define SC_KEYMENU 0xF100U
#define SC_MOUSEMENU 0xF090U
#define SC_RESTORE 0xF120U
#define SC_COMMAND_MASK 0xFFF0U

/* WM_SIZING's wParam and SC_SIZE's low bits: which edge is dragged. */
#define WMSZ_LEFT 1U
#define WMSZ_RIGHT 2U
#define WMSZ_TOP 3U
#define WMSZ_TOPLEFT 4U
#define WMSZ_TOPRIGHT 5U
#define WMSZ_BOTTOM 6U
#define WMSZ_BOTTOMLEFT 7U
#define WMSZ_BOTTOMRIGHT 8U

/* SetWindowPos's flags that say what is to stay as it is, or that the frame changed. */
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_FRAMECHANGED 0x0020U
/* What WM_WINDOWPOSCHANGED adds when the client did not move or change size. */
#define SWP_NOCLIENTSIZE 0x0800U
#define SWP_NOCLIENTMOVE 0x1000U
#define SWP_NOZORDER 0x0004U
#define SWP_NOREDRAW 0x0008U
#define SWP_NOACTIVATE 0x0010U
#define SWP_SHOWWINDOW 0x0040U
#define SWP_HIDEWINDOW 0x0080U
#define SWP_NOCOPYBITS 0x0100U
#define SWP_NOOWNERZORDER 0x0200U
#define HWND_TOP 0U
#define HWND_BROADCAST 0xFFFFU
#define HWND_TOPMOST 0xFFFFFFFFU
#define HWND_NOTOPMOST 0xFFFFFFFEU
/* RedrawWindow's flags: what is made owed, what is taken away, which windows, and when. */
#define RDW_INVALIDATE 0x0001U
#define RDW_INTERNALPAINT 0x0002U
#define RDW_ERASE 0x0004U
#define RDW_VALIDATE 0x0008U
#define RDW_NOINTERNALPAINT 0x0010U
#define RDW_NOERASE 0x0020U
#define RDW_NOCHILDREN 0x0040U
#define RDW_ALLCHILDREN 0x0080U
#define RDW_UPDATENOW 0x0100U
#define RDW_ERASENOW 0x0200U
#define RDW_FRAME 0x0400U
#define RDW_NOFRAME 0x0800U
#define WM_ENABLE 0x000AU
#define WM_CANCELMODE 0x001FU
#define WM_CHILDACTIVATE 0x0022U
/* What an MDI client window takes, and WM_MDIACTIVATE, which it sends its children too. */
#define WM_MDICREATE 0x0220U
#define WM_MDIDESTROY 0x0221U
#define WM_MDIACTIVATE 0x0222U
#define WM_MDIRESTORE 0x0223U
#define WM_MDINEXT 0x0224U
#define WM_MDIMAXIMIZE 0x0225U
#define WM_MDITILE 0x0226U
#define WM_MDICASCADE 0x0227U
#define WM_MDIICONARRANGE 0x0228U
#define WM_MDIGETACTIVE 0x0229U
#define WM_MDISETMENU 0x0230U
#define WM_MDIREFRESHMENU 0x0234U
/* A client window's style: its children have the styles they ask for, and no others. */
#define MDIS_ALLCHILDSTYLES 0x0001U

/* A menu's loop asks its window about a letter no item answers. */
#define WM_MENUCHAR 0x0120U
#define WM_ENTERIDLE 0x0121U

/* A dialog with its middle at the pointer. */
#define DS_CENTERMOUSE 0x1000U
#define WS_DISABLED 0x08000000U
#define WS_EX_NOPARENTNOTIFY 0x00000004U
#define HTERROR (-2)

/* WM_SIZE's wParam. */
#define SIZE_RESTORED 0U
#define SIZE_MINIMIZED 1U
#define SIZE_MAXIMIZED 2U

/* What WM_NCHITTEST answers. */
#define HTTRANSPARENT ((uint32_t) (-1))
#define HTNOWHERE 0U
#define HTCLIENT 1U
#define HTCAPTION 2U
#define HTGROWBOX 4U
#define HTMENU 5U
#define HTHSCROLL 6U
#define HTVSCROLL 7U
#define HTSYSMENU 3U
#define HTMINBUTTON 8U
#define HTMAXBUTTON 9U
#define HTLEFT 10U
#define HTRIGHT 11U
#define HTTOP 12U
#define HTTOPLEFT 13U
#define HTTOPRIGHT 14U
#define HTBOTTOM 15U
#define HTBOTTOMLEFT 16U
#define HTBOTTOMRIGHT 17U
#define HTBORDER 18U
#define HTCLOSE 20U
#define HTHELP 21U

/* What WM_MOUSEACTIVATE answers. */
#define MA_ACTIVATE 1U
#define MA_ACTIVATEANDEAT 2U
#define MA_NOACTIVATE 3U
#define MA_NOACTIVATEANDEAT 4U

/* A button's notifications in WM_COMMAND. */
#define BN_CLICKED 0U
#define BN_DOUBLECLICKED 5U

/* A class that is sent double clicks in its windows' clients. */
#define CS_DBLCLKS 0x0008U
/* A class each of whose windows has a DC of its own for life, and one whose windows share one. */
#define CS_OWNDC 0x0020U
#define CS_CLASSDC 0x0040U
/* A class whose windows Alt+F4 does not close. */
#define CS_NOCLOSE 0x0200U
/* A class whose windows' clients start on a byte; their menu bar items are whole bytes wide. */
#define CS_BYTEALIGNCLIENT 0x1000U

/* A push button's kinds. */
#define BS_PUSHBUTTON 0x00000000U
#define BS_DEFPUSHBUTTON 0x00000001U

/* An edit control's notifications in WM_COMMAND. */
#define EN_SETFOCUS 0x0100U
#define EN_KILLFOCUS 0x0200U
#define EN_CHANGE 0x0300U
#define EN_UPDATE 0x0400U
#define EN_ERRSPACE 0x0500U
#define EN_MAXTEXT 0x0501U
#define EN_HSCROLL 0x0601U
#define EN_VSCROLL 0x0602U

/* An edit control's messages. */
#define EM_GETSEL 0x00B0U
#define EM_SETSEL 0x00B1U
#define EM_GETRECT 0x00B2U
#define EM_LINESCROLL 0x00B6U
#define EM_SCROLLCARET 0x00B7U
#define EM_GETMODIFY 0x00B8U
#define EM_SETMODIFY 0x00B9U
#define EM_GETLINECOUNT 0x00BAU
#define EM_LINEINDEX 0x00BBU
#define EM_GETHANDLE 0x00BDU
#define EM_LINELENGTH 0x00C1U
#define EM_REPLACESEL 0x00C2U
#define EM_LIMITTEXT 0x00C5U
#define EM_CANUNDO 0x00C6U
#define EM_UNDO 0x00C7U
#define EM_SETREADONLY 0x00CFU
#define EM_FMTLINES 0x00C8U
#define EM_LINEFROMCHAR 0x00C9U
#define EM_EMPTYUNDOBUFFER 0x00CDU
#define EM_GETFIRSTVISIBLELINE 0x00CEU
#define EM_GETLIMITTEXT 0x00D5U
#define EM_POSFROMCHAR 0x00D6U
#define EM_CHARFROMPOS 0x00D7U

/* An edit control's styles. */
#define ES_CENTER 0x00000001U
#define ES_RIGHT 0x00000002U
#define ES_MULTILINE 0x00000004U
#define ES_AUTOVSCROLL 0x00000040U
#define ES_AUTOHSCROLL 0x00000080U
#define ES_NOHIDESEL 0x00000100U
#define ES_READONLY 0x00000800U
/* A combo box's edit: Windows 95's own bit, named as in Wine's winuser.h (Q33COMBO, kid st=). */
#define ES_COMBO 0x00000200U

/* A window's own scroll bars, which NP3 draws; an edit reads them as styles. */
#define WS_HSCROLL 0x00100000U
#define WS_VSCROLL 0x00200000U

/* A scroll bar control's styles; the alignments share their bits. */
#define SBS_HORZ 0x0000U
#define SBS_VERT 0x0001U
#define SBS_TOPALIGN 0x0002U
#define SBS_LEFTALIGN 0x0002U
#define SBS_BOTTOMALIGN 0x0004U
#define SBS_RIGHTALIGN 0x0004U
#define SBS_SIZEBOXTOPLEFTALIGN 0x0002U
#define SBS_SIZEBOXBOTTOMRIGHTALIGN 0x0004U
#define SBS_SIZEBOX 0x0008U
#define SBS_SIZEGRIP 0x0010U

/* What a program sends a scroll bar control. */
#define SBM_SETPOS 0x00E0U
#define SBM_GETPOS 0x00E1U
#define SBM_SETRANGE 0x00E2U
#define SBM_GETRANGE 0x00E3U
#define SBM_ENABLE_ARROWS 0x00E4U
#define SBM_SETRANGEREDRAW 0x00E6U
#define SBM_SETSCROLLINFO 0x00E9U
#define SBM_GETSCROLLINFO 0x00EAU
/* SetScrollPos's own flag in the SCROLLINFO it sends: answer the old position (Q32SBAR). */
#define USER32_ANSWER_OLD 0x1000U

#define WM_SETREDRAW 0x000BU
#define WM_SETFONT 0x0030U
#define WM_GETFONT 0x0031U

/* What WM_GETDLGCODE answers, and what a dialog asks its window. */
#define WM_GETDLGCODE 0x0087U
#define WM_CUT 0x0300U
#define WM_COPY 0x0301U
#define WM_PASTE 0x0302U
#define WM_CLEAR 0x0303U
#define WM_RENDERALLFORMATS 0x0306U
#define WM_DESTROYCLIPBOARD 0x0307U
#define WM_HOTKEY 0x0312U
#define WM_UNDO 0x0304U
#define DLGC_WANTARROWS 0x0001U
#define DLGC_WANTTAB 0x0002U
#define DLGC_WANTALLKEYS 0x0004U
#define DLGC_HASSETSEL 0x0008U
#define DLGC_DEFPUSHBUTTON 0x0010U
#define DLGC_UNDEFPUSHBUTTON 0x0020U
#define DLGC_RADIOBUTTON 0x0040U
#define DLGC_WANTCHARS 0x0080U
#define DLGC_STATIC 0x0100U
#define DLGC_BUTTON 0x2000U
#define DM_GETDEFID 0x0400U
#define DC_HASDEFID 0x534BU
#define IDOK 1U
#define IDCANCEL 2U

/* The window styles. */
#define WS_OVERLAPPED 0x00000000U
#define WS_POPUP 0x80000000U
#define WS_CHILD 0x40000000U
#define WS_VISIBLE 0x10000000U
#define WS_CLIPSIBLINGS 0x04000000U
#define WS_CLIPCHILDREN 0x02000000U
#define WS_CAPTION 0x00C00000U
#define WS_BORDER 0x00800000U
#define WS_SYSMENU 0x00080000U
#define WS_THICKFRAME 0x00040000U
#define WS_MINIMIZEBOX 0x00020000U
#define WS_MINIMIZE 0x20000000U
#define WS_MAXIMIZEBOX 0x00010000U
#define WS_MAXIMIZE 0x01000000U
#define WS_OVERLAPPEDWINDOW                                                                        \
    (WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX)
#define WS_EX_DLGMODALFRAME 0x00000001U
#define WS_EX_WINDOWEDGE 0x00000100U
#define WS_EX_CLIENTEDGE 0x00000200U
#define WS_EX_STATICEDGE 0x00020000U
#define WS_EX_APPWINDOW 0x00040000U
#define WS_EX_TOPMOST 0x00000008U
#define WS_EX_TRANSPARENT 0x00000020U
#define WS_EX_MDICHILD 0x00000040U
#define WS_EX_TOOLWINDOW 0x00000080U
#define WS_EX_CONTEXTHELP 0x00000400U
#define WS_EX_RIGHT 0x00001000U
#define WS_EX_APPWINDOW 0x00040000U

/* The stock cursors a program may ask for with no instance. */
#define IDC_ARROW 32512U
#define IDC_IBEAM 32513U
#define IDC_WAIT 32514U
#define IDC_CROSS 32515U
#define IDC_UPARROW 32516U
#define IDC_SIZE 32640U
#define IDC_ICON 32641U
#define IDC_SIZENWSE 32642U
#define IDC_SIZENESW 32643U
#define IDC_SIZEWE 32644U
#define IDC_SIZENS 32645U
#define IDC_SIZEALL 32646U
#define IDC_NO 32648U
#define IDC_APPSTARTING 32650U

/* GetQueueStatus's and MsgWaitForMultipleObjects's kinds of what a queue holds. */
#define QS_KEY 0x0001U
#define QS_MOUSEMOVE 0x0002U
#define QS_MOUSEBUTTON 0x0004U
#define QS_POSTMESSAGE 0x0008U
#define QS_TIMER 0x0010U
#define QS_PAINT 0x0020U
#define QS_SENDMESSAGE 0x0040U
#define QS_HOTKEY 0x0080U
#define QS_INPUT (QS_KEY | QS_MOUSEMOVE | QS_MOUSEBUTTON)
#define QS_ALLINPUT (QS_INPUT | QS_POSTMESSAGE | QS_TIMER | QS_PAINT | QS_HOTKEY | QS_SENDMESSAGE)

#ifdef __cplusplus
}
#endif

#endif /* _USER32_ABI_H_ */
