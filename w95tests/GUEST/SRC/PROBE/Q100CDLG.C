/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * The common dialogs' rules our COMDLG32 still marks PROVISIONAL, measured
 * after Q86CDLG and Q99CDLG2, and three that run 11 read wrongly. SHOTS read
 * the Open box's File name edit from another process with GetWindowTextA,
 * which answers such a control with the text it was made with, so "a typed
 * path empties the edit", "Notepad's *.txt leaves it empty" and "a mouse pick
 * never reaches it" were the reading, not Windows 95. Here every box runs in
 * this process and its edit is read with GetWindowTextA and WM_GETTEXT both.
 *
 * Ten entries share this program, each with its own trace:
 *   Q100CDLG (/dpoints, or no word) NOTEPAD.EXE 4.00.950's own OPENFILENAME
 *            (its filter, its custom filter, "*.txt", 0x1004, no hook): the
 *            edit and the list at the start, a file picked by a mouse click,
 *            a folder path typed and entered, lpstrFile after Cancel; a
 *            mixed-case, an all-capitals, an unregistered type's and a moved
 *            lpstrFile cancelled (WM_INITDIALOG edits the caller's buffer); a
 *            pattern other than the filter's in lpstrFile, then typed;
 *   Q100TYPE (/types) Files of type by Home, End, Alt+Down, Enter, Esc, Alt+T
 *            Down Down Enter and a click in the dropped list: what the combo
 *            box tells the box (read by a subclass before COMDLG32 sees it),
 *            each CDN_TYPECHANGE and LBSELCHSTRING, nFilterIndex at each and
 *            at OK; then Look In and Files of type pictured dropped (Q100LKDR,
 *            Q100TYDR), their dropped state read first;
 *   Q100CBOX (/rules) CDM_GETFOLDERIDLIST into buffers one short and long
 *            enough, CDM_GETFILEPATH past 254 characters, CDM_HIDECONTROL,
 *            Create New Folder's place; a template whose stc32 is not at its
 *            corner and one without WS_CHILD; names the Open box completes
 *            or looks for again (no default extension, an unknown one, a
 *            missing name, a missing name in a subfolder); the prompts' path
 *            in capitals, in mixed case and in a mixed-case folder; Save As
 *            over a file with OFN_NOTESTFILECREATE, watched by a change
 *            notification;
 *   Q100CNAM (/badnames) Save As with "A", one printable punctuation mark or
 *            a space, and "B" put in as the name (CDM_SETCONTROLTEXT, which
 *            the plain edit takes as it takes keys), mark by mark, then
 *            reserved device names and blanks: which the box refuses and how;
 *   Q100COLD (/oldbox) the old-style box: lst1's order and drawing for
 *            punctuation, all-capitals long names and a hidden folder, a
 *            click on an all-capitals long name, A.TXT and B.DAT picked with
 *            OFN_ALLOWMULTISELECT and OKed, the last error after a Cancel in
 *            three folders, and the old-style Save As;
 *   Q100CCOL (/colorfont) in children: the Color box opened full with a
 *            basic colour, another colour, none and a custom one (the edits'
 *            notices before its WM_INITDIALOG); three custom colours added in
 *            one box; the Font box's DELETEITEMs, sizes and descriptions for a
 *            TrueType, a vector and a raster face; the Font box from a
 *            template in a font smaller than its row pictures;
 *   Q100CFND (/findprint) the Find box with a hook answering FALSE and TRUE;
 *            plain dialogs that show themselves in WM_INITDIALOG or not,
 *            modal and modeless; PrintDlgA's and PageSetupDlgA's sizes; in
 *            children, FR_ENABLETEMPLATE alone and with
 *            FR_ENABLETEMPLATEHANDLE, PrintDlgA's error box with no owner,
 *            with an untitled and a titled one, and GetFileTitleA with no
 *            buffer;
 *   Q100CRSK (/titlerisk) GetFileTitleA with a NULL path and with one that
 *            cannot be read, each in a child: a bad path may stop the machine,
 *            so this entry is copy T2's, with the other bad input;
 *   Q100PULL (/pullpm) and Q100PULT (/pulltb) templates and boxes that end
 *            past the screen's bottom right, or below the work area: a plain
 *            modal and modeless dialog, one under an owner, one ending just
 *            above the screen's bottom, the Open, Find and Color boxes under
 *            an owner near the corner; Q100PULT is copy B's, under the
 *            taskbar, and says "absent" without one.
 *
 * No box waits for a person. As in Q99CDLG2, a timer on this program's window
 * "ow" (a TIMERPROC, which every modal loop of this thread dispatches) runs a
 * case's steps, one a tick; a hook, where the case has one, traces what the
 * box tells it and keeps a timer of its own that takes over should the
 * TIMERPROC never fire; a guard thread posts IDCANCEL, then IDNO, never IDOK
 * or IDYES, to any box of this process still up past the case's deadline. A
 * box no step expected is read and answered before the next step. A key or a
 * click goes out only while one of this process's windows is in front
 * (PROBEIN), and what it left is read at the next tick. Every name typed is
 * typed into a box with no OVERWRITEPROMPT answered Yes, and every OK that
 * could make a file is refused by the hook or lands on a file of an
 * unregistered type.
 *
 * A child is this program with the entry's word and "/q100kid N" (N in
 * hexadecimal): it writes its own lines, never a verdict, and its parent waits
 * for it. The fixtures C:\W95T\Q100D (Explorer boxes) and C:\W95T\Q100O (the
 * old box) are made at an entry's start and removed at its end; any shortcut
 * new in C:\WINDOWS\Recent is deleted and the RecentDocs key put back after
 * every case, as Q99CDLG2 does. Every entry ends with a "restore" line. Names
 * this project's kernel lacks are taken with GetProcAddress, every COMDLG32
 * call among them, so the program starts there too and says what it missed.
 *
 * Lines, besides Q99CDLG2's (dlg dlgc dlgo dlgk dlgf ctl cts tx cbn cbi lbn
 * lbi lvn lvi hki hkn hkx hky hkr hk own owner name act st stf ans nobox stray
 * noready endcancel ret ofn ofn2 ofn3 cust cwd cdm cbs set cmd key tkey now
 * nowf nowt esc kid kidgo kidend kret bind reg missing phase time late recent
 * rec docs fix fixgone leftover keys restore): edt edtw edtf (the file name
 * read in this process, and the folder), click dpick mclick (mouse picks), cbx
 * cbxd (what cmb1 or cmb2 told the box, and whether that changed the type),
 * drop noshot (a list's dropped state before its picture), poke (nFilterIndex
 * set by hand), ofnb (lpstrFile's bytes), idl spec1 lspec hide okt (CDM_
 * answers), lvt (the label edit), nm nmb (each name tried and the box it
 * raised), chg (the change notification), ocb ocb2 (the old box's edit, folder
 * and combo boxes), ink inkc (how lst1 drew a name), hkd (a DELETEITEM), desc
 * kfont kih (the Font box's words, font and item heights), tpl (a template
 * made here), pv (the version Windows 95 holds this program to), dv dvn dm dmr
 * (a plain dialog's or the Find box's messages, its state and its end), fnd
 * (FindTextA's answer), psz (the print calls' sizes), prw pr (the work area,
 * and a box's place), kcc kcu kcf kcf2 kfd kpe kgt kft (the children's cases
 * and results), absent.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include "W95X.H"

/* ---- entries, limits and paths ----------------------------------------------------------- */

#define Q100_DPOINTS_ID "Q100CDLG"
#define Q100_TYPES_ID "Q100TYPE"
#define Q100_RULES_ID "Q100CBOX"
#define Q100_NAMES_ID "Q100CNAM"
#define Q100_OLD_ID "Q100COLD"
#define Q100_COLOR_ID "Q100CCOL"
#define Q100_FIND_ID "Q100CFND"
#define Q100_PULL_ID "Q100PULL"
#define Q100_PULLT_ID "Q100PULT"
#define Q100_TITLE_ID "Q100CRSK"

/* probe_has_argument matches substrings: no word below is part of another. */
#define Q100_DPOINTS_WORD "/dpoints"
#define Q100_TYPES_WORD "/types"
#define Q100_RULES_WORD "/rules"
#define Q100_NAMES_WORD "/badnames"
#define Q100_OLD_WORD "/oldbox"
#define Q100_COLOR_WORD "/colorfont"
#define Q100_FIND_WORD "/findprint"
#define Q100_PULL_WORD "/pullpm"
#define Q100_PULLT_WORD "/pulltb"
#define Q100_TITLE_WORD "/titlerisk"
#define Q100_KID_WORD "/q100kid"

#define Q100_MODE_DPOINTS 0
#define Q100_MODE_TYPES 1
#define Q100_MODE_RULES 2
#define Q100_MODE_NAMES 3
#define Q100_MODE_OLD 4
#define Q100_MODE_COLOR 5
#define Q100_MODE_FIND 6
#define Q100_MODE_PULL 7
#define Q100_MODE_PULLT 8
#define Q100_MODE_TITLE 9

#define Q100_KID_CODE 0x10000000UL
#define Q100_SENTINEL 0x1010
#define Q100_CUSTOM 0x100D0000UL
/* nFilterIndex written by hand just before OK, to see whether OK writes it again. */
#define Q100_POKE 77

#define Q100_TICK_MS 200
#define Q100_NAMES_TICK_MS 150
#define Q100_KID_TICK_MS 300
#define Q100_HOOK_TICK_MS 300
#define Q100_READY_TICKS 30
#define Q100_INIT_TICKS 10
#define Q100_BOX_TICKS 15
#define Q100_DROP_TICKS 5
#define Q100_MENU_TICKS 5
#define Q100_END_TICKS 10
#define Q100_KID_IDLE_TICKS 12
#define Q100_KID_REREAD_TICKS 4
#define Q100_KID_CAPTURES 4
#define Q100_GUARD_MS 14000
#define Q100_NAMES_GUARD_MS 26000
#define Q100_KEYS_GUARD_MS 20000
#define Q100_WATCH_MS 19000
#define Q100_KID_GUARD_MS 8000
#define Q100_KID_WAIT_MS 12000
#define Q100_LATE_MS 30000
#define Q100_MODELESS_MS 3000
#define Q100_TIMER 0x64
#define Q100_HOOK_TIMER 0x65
#define Q100_PLAIN_TIMER 0x66

#define Q100_OWNER_CLASS "W95T_Q100"
#define Q100_OWNER_X 20
#define Q100_OWNER_Y 20
/* Where an owner goes for the boxes meant to end past the screen's bottom right. */
#define Q100_CORNER_X 380
#define Q100_CORNER_Y 300

#define Q100_DIR "C:\\W95T\\Q100D"
#define Q100_SUB_DIR "C:\\W95T\\Q100D\\SUB"
#define Q100_MIXED_DIR "C:\\W95T\\Q100D\\Mixed Dir"
#define Q100_NEW_DIR "C:\\W95T\\Q100D\\New Folder"
#define Q100_A_FILE "C:\\W95T\\Q100D\\A.TXT"
#define Q100_OLD_DIR "C:\\W95T\\Q100O"
#define Q100_EMPTY_DIR "C:\\W95T\\Q100O\\EMPTY"
#define Q100_HIDDEN_DIR "C:\\W95T\\Q100O\\HIDDIR"
/* Not made: only its case and its extension matter, Cancel writes it back. */
#define Q100_MIXED_FILE "C:\\W95T\\Q100D\\Mixed.Txt"
#define Q100_UPPER_FILE "C:\\W95T\\Q100D\\UPPER.TXT"
/* DATA.Q85 in the fixture, spelled in mixed case, of a type nothing registers. */
#define Q100_UNKNOWN_FILE "C:\\W95T\\Q100D\\Data.Q85"
#define Q100_W95T_DIR "C:\\W95T"

#define Q100_DOCS_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RecentDocs"

/* ---- COMDLG32's names, as Windows 95's own headers spell them ---------------------------- */

#define Q100_OFN_SIZE 76
#define Q100_OFN_READONLY 0x00000001UL
#define Q100_OFN_OVERWRITEPROMPT 0x00000002UL
#define Q100_OFN_HIDEREADONLY 0x00000004UL
#define Q100_OFN_ENABLEHOOK 0x00000020UL
#define Q100_OFN_ENABLETEMPLATE 0x00000040UL
#define Q100_OFN_ENABLETEMPLATEHANDLE 0x00000080UL
#define Q100_OFN_ALLOWMULTISELECT 0x00000200UL
#define Q100_OFN_PATHMUSTEXIST 0x00000800UL
#define Q100_OFN_FILEMUSTEXIST 0x00001000UL
#define Q100_OFN_NOTESTFILECREATE 0x00010000UL
#define Q100_OFN_EXPLORER 0x00080000UL

/* CDN_FIRST is (0U-601U); each notification counts down from it. */
#define Q100_CDN_INITDONE (0U - 601U)
#define Q100_CDN_SELCHANGE (0U - 602U)
#define Q100_CDN_FOLDERCHANGE (0U - 603U)
#define Q100_CDN_SHAREVIOLATION (0U - 604U)
#define Q100_CDN_HELP (0U - 605U)
#define Q100_CDN_FILEOK (0U - 606U)
#define Q100_CDN_TYPECHANGE (0U - 607U)

#define Q100_CDM_GETSPEC (WM_USER + 100)
#define Q100_CDM_GETFILEPATH (WM_USER + 101)
#define Q100_CDM_GETFOLDERPATH (WM_USER + 102)
#define Q100_CDM_GETFOLDERIDLIST (WM_USER + 103)
#define Q100_CDM_SETCONTROLTEXT (WM_USER + 104)
#define Q100_CDM_HIDECONTROL (WM_USER + 105)

/* The boxes' controls, as DLGS.H numbers them. */
#define Q100_PSH_HELP 0x040E
#define Q100_CHX1 0x0410
#define Q100_STC1 0x0440
#define Q100_STC3 0x0442
#define Q100_STC32 0x045F
#define Q100_LST1 0x0460
#define Q100_LST2 0x0461
#define Q100_CMB1 0x0470
#define Q100_CMB2 0x0471
#define Q100_EDT1 0x0480
#define Q100_EDT2 0x0481

/* The Explorer box's toolbar commands. */
#define Q100_TB_NEWFOLDER 40962

/* The Color box's Define Custom Colors, Add to Custom Colors and its RGB edits. */
#define Q100_CC_DEFINE 719
#define Q100_CC_ADD 712
#define Q100_CC_RED 706
#define Q100_CC_GREEN 707
#define Q100_CC_BLUE 708

/* The Font box's face, style, size and description (its stc6). */
#define Q100_CF_FACE 1136
#define Q100_CF_STYLE 1137
#define Q100_CF_SIZE 1138
#define Q100_CF_DESCRIPTION 1093

#define Q100_CC_RGBINIT 0x00000001UL
#define Q100_CC_FULLOPEN 0x00000002UL
#define Q100_CC_ENABLEHOOK 0x00000010UL

#define Q100_CF_SCREENFONTS 0x00000001UL
#define Q100_CF_ENABLEHOOK 0x00000008UL
#define Q100_CF_ENABLETEMPLATEHANDLE 0x00000020UL
#define Q100_CF_INITTOLOGFONTSTRUCT 0x00000040UL
#define Q100_CF_EFFECTS 0x00000100UL

#define Q100_FR_DOWN 0x00000001UL
#define Q100_FR_ENABLEHOOK 0x00000100UL
#define Q100_FR_ENABLETEMPLATE 0x00000200UL
#define Q100_FR_ENABLETEMPLATEHANDLE 0x00002000UL
/* COMDLG32's own Find and Replace templates, as dlgs.h numbers them. */
#define Q100_FIND_TEMPLATE 1540
#define Q100_REPLACE_TEMPLATE 1541

#define Q100_PD_RETURNDEFAULT 0x00000400UL
#define Q100_PD_ENABLEPRINTTEMPLATE 0x00004000UL
#define Q100_PSD_RETURNDEFAULT 0x00000400UL
#define Q100_PRINT_SIZE 66
#define Q100_SETUP_SIZE 84

/* Messages and codes VC2's headers may lack. */
#define Q100_CBN_SELCHANGE 1
#define Q100_CBN_DROPDOWN 7
#define Q100_CBN_CLOSEUP 8
#define Q100_CBN_SELENDOK 9
#define Q100_CBN_SELENDCANCEL 10
#define Q100_EN_SETFOCUS 0x0100

/* COMCTL32's list view, for the shell's view inside the Open box. */
#define Q100_LVM_GETITEMCOUNT 0x1004
#define Q100_LVM_GETNEXTITEM 0x100C
#define Q100_LVM_GETITEMRECT 0x100E
#define Q100_LVM_ENSUREVISIBLE 0x1013
#define Q100_LVM_SETITEMSTATE 0x102B
#define Q100_LVM_GETITEMSTATE 0x102C
#define Q100_LVM_GETITEMTEXTA 0x102D
#define Q100_LVNI_FOCUSED 0x0001
#define Q100_LVNI_SELECTED 0x0002
#define Q100_LVIS_FOCUSED 0x0001
#define Q100_LVIS_SELECTED 0x0002
#define Q100_LVIR_LABEL 2

/* FindFirstChangeNotificationA's filter for names made and removed. */
#define Q100_CHANGE_FILE_NAME 0x00000001UL

/* Dialog styles VC2's headers may lack. */
#define Q100_DS_3DLOOK 0x0004UL
#define Q100_DS_CONTROL 0x0400UL
/* WS_POPUP, WS_CAPTION, WS_SYSMENU, DS_MODALFRAME and DS_SETFONT. */
#define Q100_PLAIN_STYLE 0x80C800C0UL
/* WS_CHILD, WS_VISIBLE, WS_CLIPSIBLINGS, DS_CONTROL, DS_SETFONT and DS_3DLOOK. */
#define Q100_CHILD_STYLE 0x54000444UL

/* The dialog item classes by atom. */
#define Q100_ATOM_BUTTON 0x0080
#define Q100_ATOM_EDIT 0x0081
#define Q100_ATOM_STATIC 0x0082
#define Q100_ATOM_COMBOBOX 0x0085

#define Q100_SHIFT 0x0100
#define Q100_ALT 0x0200
#define Q100_CTRL 0x0400

/* ---- structures -------------------------------------------------------------------------- */

typedef UINT(CALLBACK *Q100Hook)(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam);

typedef struct Q100OpenFileName
{
    DWORD lStructSize;
    HWND hwndOwner;
    HINSTANCE hInstance;
    LPCSTR lpstrFilter;
    LPSTR lpstrCustomFilter;
    DWORD nMaxCustFilter;
    DWORD nFilterIndex;
    LPSTR lpstrFile;
    DWORD nMaxFile;
    LPSTR lpstrFileTitle;
    DWORD nMaxFileTitle;
    LPCSTR lpstrInitialDir;
    LPCSTR lpstrTitle;
    DWORD Flags;
    WORD nFileOffset;
    WORD nFileExtension;
    LPCSTR lpstrDefExt;
    LPARAM lCustData;
    Q100Hook lpfnHook;
    LPCSTR lpTemplateName;
} Q100OpenFileName;

typedef struct Q100Nmhdr
{
    HWND hwndFrom;
    UINT idFrom;
    UINT code;
} Q100Nmhdr;

typedef struct Q100OfNotify
{
    Q100Nmhdr hdr;
    Q100OpenFileName *lpOFN;
    LPSTR pszFile;
} Q100OfNotify;

typedef struct Q100FindReplace
{
    DWORD lStructSize;
    HWND hwndOwner;
    HINSTANCE hInstance;
    DWORD Flags;
    LPSTR lpstrFindWhat;
    LPSTR lpstrReplaceWith;
    WORD wFindWhatLen;
    WORD wReplaceWithLen;
    LPARAM lCustData;
    Q100Hook lpfnHook;
    LPCSTR lpTemplateName;
} Q100FindReplace;

typedef struct Q100ChooseColor
{
    DWORD lStructSize;
    HWND hwndOwner;
    HWND hInstance;
    COLORREF rgbResult;
    COLORREF *lpCustColors;
    DWORD Flags;
    LPARAM lCustData;
    Q100Hook lpfnHook;
    LPCSTR lpTemplateName;
} Q100ChooseColor;

typedef struct Q100ChooseFont
{
    DWORD lStructSize;
    HWND hwndOwner;
    HDC hDC;
    void *lpLogFont;
    INT iPointSize;
    DWORD Flags;
    COLORREF rgbColors;
    LPARAM lCustData;
    Q100Hook lpfnHook;
    LPCSTR lpTemplateName;
    HINSTANCE hInstance;
    LPSTR lpszStyle;
    WORD nFontType;
    WORD wPad;
    INT nSizeMin;
    INT nSizeMax;
} Q100ChooseFont;

/* Byte-packed, as Windows 95's COMMDLG.H packs it: 66 bytes. */
#pragma pack(1)
typedef struct Q100PrintDlg
{
    DWORD lStructSize;
    HWND hwndOwner;
    HGLOBAL hDevMode;
    HGLOBAL hDevNames;
    HDC hDC;
    DWORD Flags;
    WORD nFromPage;
    WORD nToPage;
    WORD nMinPage;
    WORD nMaxPage;
    WORD nCopies;
    HINSTANCE hInstance;
    LPARAM lCustData;
    Q100Hook lpfnPrintHook;
    Q100Hook lpfnSetupHook;
    LPCSTR lpPrintTemplateName;
    LPCSTR lpSetupTemplateName;
    HGLOBAL hPrintTemplate;
    HGLOBAL hSetupTemplate;
} Q100PrintDlg;
#pragma pack()

/* 84 bytes; a few more follow it, so that a size past 84 still names memory of ours. */
typedef struct Q100PageSetup
{
    DWORD lStructSize;
    HWND hwndOwner;
    HGLOBAL hDevMode;
    HGLOBAL hDevNames;
    DWORD Flags;
    POINT ptPaperSize;
    RECT rtMinMargin;
    RECT rtMargin;
    HINSTANCE hInstance;
    LPARAM lCustData;
    Q100Hook lpfnPageSetupHook;
    Q100Hook lpfnPagePaintHook;
    LPCSTR lpPageSetupTemplateName;
    HGLOBAL hPageSetupTemplate;
    DWORD spare[4];
} Q100PageSetup;

typedef struct Q100LvItem
{
    UINT mask;
    int iItem;
    int iSubItem;
    UINT state;
    UINT stateMask;
    LPSTR pszText;
    int cchTextMax;
    int iImage;
    LPARAM lParam;
    int iIndent;
} Q100LvItem;

typedef struct Q100Seek
{
    HWND found;
    HWND skip;
    DWORD pid;
    const char *class_name;
} Q100Seek;

#define Q100_KEEP_MAX 40
#define Q100_KEEP_NAME 32
#define Q100_KEEP_DATA 600

typedef struct Q100Value
{
    char name[Q100_KEEP_NAME];
    DWORD type;
    DWORD size;
    BYTE data[Q100_KEEP_DATA];
} Q100Value;

/* A registry key's values as they were found, to be put back exactly. */
typedef struct Q100Keep
{
    HKEY root;
    const char *path;
    const char *tag;
    Q100Value *values;
    DWORD capacity;
    DWORD count;
    int had;
    int over;
} Q100Keep;

/* A name's ink: the box of the pixels that differ from the background, their count and a CRC. */
typedef struct Q100Ink
{
    long w;
    long h;
    DWORD n;
    DWORD crc;
} Q100Ink;

/* One control of a DLGTEMPLATE written here, in dialog units. */
typedef struct Q100Item
{
    DWORD style;
    short x;
    short y;
    short cx;
    short cy;
    WORD id;
    WORD atom;
    const char *text;
} Q100Item;

typedef BOOL(WINAPI *Q100FileFn)(Q100OpenFileName *ofn);
typedef HWND(WINAPI *Q100FindFn)(Q100FindReplace *find);
typedef BOOL(WINAPI *Q100ColorFn)(Q100ChooseColor *color);
typedef BOOL(WINAPI *Q100FontFn)(Q100ChooseFont *font);
typedef BOOL(WINAPI *Q100PrintFn)(Q100PrintDlg *print);
typedef BOOL(WINAPI *Q100SetupFn)(Q100PageSetup *setup);
typedef short(WINAPI *Q100TitleFn)(LPCSTR file, LPSTR title, WORD size);
typedef DWORD(WINAPI *Q100ErrorFn)(void);
typedef BOOL(WINAPI *Q100PidlFn)(const void *pidl, LPSTR path);
typedef HANDLE(WINAPI *Q100ChangeFn)(LPCSTR path, BOOL subtree, DWORD filter);
typedef BOOL(WINAPI *Q100ChangeNextFn)(HANDLE handle);
typedef BOOL(WINAPI *Q100CloseChangeFn)(HANDLE handle);
typedef DWORD(WINAPI *Q100VersionFn)(DWORD process);

/* ---- steps and cases --------------------------------------------------------------------- */

#define Q100_OP_END 0
#define Q100_OP_READY 1      /* the box up: read it (arg 1: its head alone), picture it */
#define Q100_OP_CDM 2        /* every CDM_ question */
#define Q100_OP_NAME 3       /* text into the file name by CDM_SETCONTROLTEXT */
#define Q100_OP_OK 4
#define Q100_OP_CANCEL 5
#define Q100_OP_BOX 6        /* a box raised: read, picture (text), answer arg */
#define Q100_OP_SHOT 7
#define Q100_OP_STATE 8
#define Q100_OP_WAIT 9
#define Q100_OP_KEY 10       /* arg: the key, a modifier above it; text: its name */
#define Q100_OP_TYPE 11      /* text typed into the file name, emptied first */
#define Q100_OP_ESCEDIT 12   /* Esc when a label is being edited */
#define Q100_OP_ESCDROP 13   /* Esc when a combo box is dropped */
#define Q100_OP_EDIT 14      /* the file name read in this process; text: when */
#define Q100_OP_CLICK 15     /* a click on the shell's list item named text */
#define Q100_OP_DROPPED 16   /* combo box arg dropped? then pictured (text) */
#define Q100_OP_DPICK 17     /* a click on item arg of the dropped list */
#define Q100_OP_POKE 18      /* nFilterIndex set to Q100_POKE */
#define Q100_OP_CDMX 19      /* CDM_ answers at their edges */
#define Q100_OP_NEWFOLDER 20 /* the toolbar's Create New Folder */
#define Q100_OP_LIST 21      /* the shell's list and any label edit */
#define Q100_OP_NAMES 22     /* the punctuation names, one at a time */
#define Q100_OP_CHG 23       /* the change notification; text: when */
#define Q100_OP_OLDREAD 24   /* the old box's lists, edit and combo boxes */
#define Q100_OP_INK 25       /* how lst1 drew some names */
#define Q100_OP_LBCLICK 26   /* a click on lst1's item named text */
#define Q100_OP_MCLICK 27    /* a click on text, then Ctrl and a click on text2, in lst1 */
#define Q100_OP_COMMAND 28   /* WM_COMMAND arg posted to the box */
#define Q100_OP_SETTEXT 29   /* text into control arg */
#define Q100_OP_CBSEL 30     /* text chosen in combo box arg, then CBN_SELCHANGE */
#define Q100_OP_COMBO 31     /* combo box arg's items */
#define Q100_OP_DESC 32      /* the Font box's styles, sizes and description; text: label */
#define Q100_OP_ITEMH 33     /* the Font box's lists' item heights and its font */

typedef struct Q100Step
{
    BYTE op;
    WORD arg;
    const char *text;
    const char *text2;
} Q100Step;

#define Q100_FILTER_TEXT 0
#define Q100_FILTER_NONE 1
#define Q100_FILTER_ALL 2
#define Q100_FILTER_FOUR 3
#define Q100_FILTER_NOTEPAD 4
#define Q100_FILTER_OLD 5

#define Q100_TPL_NONE 0
#define Q100_TPL_STC32 1
#define Q100_TPL_POPUP 2

/* Where a case's box starts: lpstrInitialDir, or the current folder for NULL. */
#define Q100_AT_FIXTURE 0
#define Q100_AT_NULL 1
#define Q100_AT_W95T 2
#define Q100_AT_OLD 3
#define Q100_AT_EMPTY 4

typedef struct Q100FileCase
{
    const char *tag;
    const char *shot;
    BYTE save;
    BYTE hook;
    BYTE full;
    BYTE filter;
    BYTE index;
    BYTE at;
    BYTE templ;
    BYTE refuse;
    BYTE watch;
    BYTE keys;
    BYTE subclass;
    BYTE notepad;
    DWORD flags;
    const char *defext;
    const char *file;
    const Q100Step *steps;
} Q100FileCase;

/* A plain dialog: modal or not, shown inside its WM_INITDIALOG or not, and its answer. */
typedef struct Q100Plain
{
    const char *tag;
    BYTE modal;
    BYTE show;
    BYTE answer;
} Q100Plain;

#define Q100_PULL_MODAL 0
#define Q100_PULL_MODELESS 1
#define Q100_PULL_OPEN 2
#define Q100_PULL_FIND 3
#define Q100_PULL_COLOR 4

/* A box meant to end past the screen's bottom right, or below the work area. */
typedef struct Q100Pull
{
    const char *tag;
    BYTE kind;
    BYTE corner;
    short x;
    short y;
    short cx;
    short cy;
} Q100Pull;

/* ---- the steps of each case -------------------------------------------------------------- */

/*
 * NOTEPAD.EXE's own Open box (Q100CDLG): the edit and the list as it opens, B
 * picked by a click inside its label, then a folder's path typed and entered.
 */
static const Q100Step q100_steps_notepad[] = {
    {Q100_OP_READY, 0, NULL, NULL},
    {Q100_OP_EDIT, 0, "start", NULL},
    {Q100_OP_CLICK, 0, "B", NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_EDIT, 0, "click", NULL},
    {Q100_OP_CDM, 0, NULL, NULL},
    {Q100_OP_SHOT, 0, "Q100NP01", NULL},
    {Q100_OP_KEY, Q100_ALT | 'N', "alt-n", NULL},
    {Q100_OP_TYPE, 0, "c:\\w95t\\q100d\\sub", NULL},
    {Q100_OP_KEY, VK_RETURN, "enter-path", NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_EDIT, 0, "path", NULL},
    {Q100_OP_STATE, 0, NULL, NULL},
    {Q100_OP_SHOT, 0, "Q100NP02", NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

static const Q100Step q100_steps_cancel_read[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_EDIT, 0, "start", NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

/* A pattern other than the filter's in lpstrFile, then the same pattern typed. */
static const Q100Step q100_steps_pattern[] = {
    {Q100_OP_READY, 0, NULL, NULL},
    {Q100_OP_EDIT, 0, "start", NULL},
    {Q100_OP_KEY, Q100_ALT | 'N', "alt-n", NULL},
    {Q100_OP_TYPE, 0, "*.dat", NULL},
    {Q100_OP_KEY, VK_RETURN, "enter-dat", NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_EDIT, 0, "typed", NULL},
    {Q100_OP_LIST, 0, NULL, NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

/*
 * Files of type (Q100TYPE), starting on its second item: Home, End and Home on
 * the shut list; dropped, one down and Enter; dropped and Esc; Alt+T, Down,
 * Down and Enter (D's keys); dropped and its first item clicked; then
 * nFilterIndex written by hand and a file OKed, to see whether OK writes it.
 */
static const Q100Step q100_steps_types[] = {
    {Q100_OP_READY, 0, NULL, NULL},
    {Q100_OP_KEY, Q100_ALT | 'T', "alt-t", NULL},
    {Q100_OP_KEY, VK_HOME, "home", NULL},
    {Q100_OP_KEY, VK_END, "end", NULL},
    {Q100_OP_KEY, VK_HOME, "home2", NULL},
    {Q100_OP_KEY, Q100_ALT | VK_DOWN, "alt-dn", NULL},
    {Q100_OP_KEY, VK_DOWN, "dn-drop", NULL},
    {Q100_OP_KEY, VK_RETURN, "enter", NULL},
    {Q100_OP_KEY, Q100_ALT | VK_DOWN, "alt-dn2", NULL},
    {Q100_OP_ESCDROP, 0, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_KEY, Q100_ALT | 'T', "alt-t2", NULL},
    {Q100_OP_KEY, VK_DOWN, "dn1", NULL},
    {Q100_OP_KEY, VK_DOWN, "dn2", NULL},
    {Q100_OP_KEY, VK_RETURN, "enter2", NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_KEY, Q100_ALT | VK_DOWN, "alt-dn3", NULL},
    {Q100_OP_DROPPED, Q100_CMB1, NULL, NULL},
    {Q100_OP_DPICK, 0, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_STATE, 0, NULL, NULL},
    {Q100_OP_POKE, 0, NULL, NULL},
    {Q100_OP_NAME, 0, "C.DAT", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

/* Run 11's Q99L01 and Q99L02 again: each list dropped from shut, its state read, pictured. */
static const Q100Step q100_steps_dropped[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_KEY, Q100_ALT | 'I', "alt-i", NULL},
    {Q100_OP_KEY, VK_F4, "f4-look", NULL},
    {Q100_OP_DROPPED, Q100_CMB2, "Q100LKDR", NULL},
    {Q100_OP_ESCDROP, 0, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_KEY, Q100_ALT | 'T', "alt-t", NULL},
    {Q100_OP_KEY, Q100_ALT | VK_DOWN, "alt-dn", NULL},
    {Q100_OP_DROPPED, Q100_CMB1, "Q100TYDR", NULL},
    {Q100_OP_ESCDROP, 0, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

/* Q100CBOX: the CDM_ edges, then Create New Folder and where the new folder is listed. */
static const Q100Step q100_steps_cdm[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_CDMX, 0, NULL, NULL},
    {Q100_OP_NEWFOLDER, 0, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_LIST, 0, NULL, NULL},
    {Q100_OP_SHOT, 0, "Q100NF01", NULL},
    {Q100_OP_ESCEDIT, 0, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

static const Q100Step q100_steps_look[] = {
    {Q100_OP_READY, 0, NULL, NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

static const Q100Step q100_steps_head[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

/* No default extension: a name without one, one of an unknown type, one the filter leaves out. */
static const Q100Step q100_steps_fallback[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_NAME, 0, "NOEXT", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_EDIT, 0, "noext", NULL},
    {Q100_OP_NAME, 0, "DATA.Q85", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_EDIT, 0, "q85", NULL},
    {Q100_OP_NAME, 0, "C.DAT", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_EDIT, 0, "dat", NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

/*
 * With "TXT" for the default extension: a missing name, a missing name in a
 * subfolder, then NOSUCH.TXT and NoSuch.Txt in C:\W95T\Q100D and NOSUCH.TXT in
 * its "Mixed Dir": what each prompt's path says.
 */
static const Q100Step q100_steps_prompts[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_NAME, 0, "MISSING", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_BOX, IDOK, NULL, NULL},
    {Q100_OP_EDIT, 0, "missing", NULL},
    {Q100_OP_NAME, 0, "sub\\DX", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_BOX, IDOK, NULL, NULL},
    {Q100_OP_EDIT, 0, "subdx", NULL},
    {Q100_OP_NAME, 0, Q100_DIR, NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_NAME, 0, "NOSUCH.TXT", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_BOX, IDOK, NULL, NULL},
    {Q100_OP_NAME, 0, "NoSuch.Txt", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_BOX, IDOK, NULL, NULL},
    {Q100_OP_NAME, 0, "Mixed Dir", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_EDIT, 0, "mixed", NULL},
    {Q100_OP_NAME, 0, "NOSUCH.TXT", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_BOX, IDOK, NULL, NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

/* Save As onto A.TXT with OFN_NOTESTFILECREATE: the replace prompt answered No. */
static const Q100Step q100_steps_overwrite[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_CHG, 0, "before", NULL},
    {Q100_OP_NAME, 0, "A.TXT", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_BOX, IDNO, NULL, NULL},
    {Q100_OP_CHG, 0, "after", NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

static const Q100Step q100_steps_names[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_NAMES, 0, NULL, NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

/* The old box over C:\W95T\Q100O: its lists, how lst1 drew four names, a click on one. */
static const Q100Step q100_steps_old_read[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_OLDREAD, 0, NULL, NULL},
    {Q100_OP_INK, 0, NULL, NULL},
    {Q100_OP_SHOT, 0, "Q100OL01", NULL},
    {Q100_OP_LBCLICK, 0, "UPPER NAME.TXT", NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_EDIT, 0, "pick", NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

static const Q100Step q100_steps_old_multi[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_OLDREAD, 0, NULL, NULL},
    {Q100_OP_MCLICK, 0, "A.TXT", "B.DAT"},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_EDIT, 0, "picked", NULL},
    {Q100_OP_SHOT, 0, "Q100OL02", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

static const Q100Step q100_steps_old_cancel[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_OLDREAD, 0, NULL, NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

/* Three colours added in one box, so that the slots each Add fills show. */
static const Q100Step q100_steps_color_adds[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_COMMAND, Q100_CC_DEFINE, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_SETTEXT, Q100_CC_RED, "10", NULL},
    {Q100_OP_SETTEXT, Q100_CC_GREEN, "20", NULL},
    {Q100_OP_SETTEXT, Q100_CC_BLUE, "30", NULL},
    {Q100_OP_COMMAND, Q100_CC_ADD, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_SETTEXT, Q100_CC_RED, "40", NULL},
    {Q100_OP_SETTEXT, Q100_CC_GREEN, "50", NULL},
    {Q100_OP_SETTEXT, Q100_CC_BLUE, "60", NULL},
    {Q100_OP_COMMAND, Q100_CC_ADD, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_SETTEXT, Q100_CC_RED, "70", NULL},
    {Q100_OP_SETTEXT, Q100_CC_GREEN, "80", NULL},
    {Q100_OP_SETTEXT, Q100_CC_BLUE, "90", NULL},
    {Q100_OP_COMMAND, Q100_CC_ADD, NULL, NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_SHOT, 0, "Q100CC01", NULL},
    {Q100_OP_OK, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

/* A TrueType, a vector, a raster and a small raster face, each with its sizes and words. */
static const Q100Step q100_steps_font_faces[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_COMBO, Q100_CF_FACE, NULL, NULL},
    {Q100_OP_CBSEL, Q100_CF_FACE, "Arial", NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_DESC, 0, "arial", NULL},
    {Q100_OP_CBSEL, Q100_CF_FACE, "Roman", NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_DESC, 0, "roman", NULL},
    {Q100_OP_CBSEL, Q100_CF_FACE, "Courier", NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_DESC, 0, "courier", NULL},
    {Q100_OP_CBSEL, Q100_CF_FACE, "Small Fonts", NULL},
    {Q100_OP_WAIT, 0, NULL, NULL},
    {Q100_OP_DESC, 0, "small", NULL},
    {Q100_OP_SHOT, 0, "Q100CF01", NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

static const Q100Step q100_steps_font_rows[] = {
    {Q100_OP_READY, 1, NULL, NULL},
    {Q100_OP_ITEMH, 0, NULL, NULL},
    {Q100_OP_SHOT, 0, "Q100CF02", NULL},
    {Q100_OP_CANCEL, 0, NULL, NULL},
    {Q100_OP_END, 0, NULL, NULL},
};

/* ---- the cases --------------------------------------------------------------------------- */

#define Q100_EH (Q100_OFN_EXPLORER | Q100_OFN_ENABLEHOOK)
#define Q100_OPEN_FLAGS (Q100_EH | Q100_OFN_HIDEREADONLY | Q100_OFN_FILEMUSTEXIST)
/* NOTEPAD.EXE 4.00.950's Open: OFN_HIDEREADONLY and OFN_FILEMUSTEXIST, no hook. */
#define Q100_NOTEPAD_FLAGS 0x00001004UL

/*
 * tag, shot, save, hook, full, filter, index, at, templ, refuse, watch, keys, subclass,
 * notepad, flags, defext, file, steps
 */
static const Q100FileCase q100_dpoints_cases[] = {
    {"n1", NULL, 0, 0, 1, Q100_FILTER_NOTEPAD, 1, Q100_AT_NULL, Q100_TPL_NONE, 0, 0, 1, 0, 1,
     Q100_NOTEPAD_FLAGS, "txt", "*.txt", q100_steps_notepad},
    {"m1", NULL, 0, 0, 0, Q100_FILTER_NOTEPAD, 1, Q100_AT_NULL, Q100_TPL_NONE, 0, 0, 0, 0, 0,
     Q100_NOTEPAD_FLAGS, "txt", Q100_MIXED_FILE, q100_steps_cancel_read},
    {"m2", NULL, 0, 0, 0, Q100_FILTER_NOTEPAD, 1, Q100_AT_W95T, Q100_TPL_NONE, 0, 0, 0, 0, 0,
     Q100_NOTEPAD_FLAGS, "txt", Q100_MIXED_FILE, q100_steps_cancel_read},
    {"m3", NULL, 0, 0, 0, Q100_FILTER_NOTEPAD, 1, Q100_AT_NULL, Q100_TPL_NONE, 0, 0, 0, 0, 0,
     Q100_NOTEPAD_FLAGS, "txt", Q100_UPPER_FILE, q100_steps_cancel_read},
    {"m4", NULL, 0, 0, 0, Q100_FILTER_NOTEPAD, 1, Q100_AT_NULL, Q100_TPL_NONE, 0, 0, 0, 0, 0,
     Q100_NOTEPAD_FLAGS, "txt", Q100_UNKNOWN_FILE, q100_steps_cancel_read},
    {"p1", NULL, 0, 1, 1, Q100_FILTER_NOTEPAD, 1, Q100_AT_FIXTURE, Q100_TPL_NONE, 0, 0, 1, 0, 0,
     Q100_OPEN_FLAGS, NULL, "*.dat", q100_steps_pattern},
};

static const Q100FileCase q100_types_cases[] = {
    {"t1", NULL, 0, 1, 1, Q100_FILTER_FOUR, 2, Q100_AT_FIXTURE, Q100_TPL_NONE, 0, 0, 1, 1, 0,
     Q100_OPEN_FLAGS, NULL, NULL, q100_steps_types},
    {"t2", NULL, 0, 1, 0, Q100_FILTER_TEXT, 1, Q100_AT_FIXTURE, Q100_TPL_NONE, 0, 0, 1, 0, 0,
     Q100_OPEN_FLAGS, NULL, NULL, q100_steps_dropped},
};

static const Q100FileCase q100_rules_cases[] = {
    {"r1", NULL, 0, 1, 0, Q100_FILTER_TEXT, 1, Q100_AT_FIXTURE, Q100_TPL_NONE, 0, 0, 0, 0, 0,
     Q100_OPEN_FLAGS, NULL, NULL, q100_steps_cdm},
    {"r2", "Q100ST32", 0, 1, 0, Q100_FILTER_TEXT, 1, Q100_AT_FIXTURE, Q100_TPL_STC32, 0, 0, 0, 0,
     0, Q100_OPEN_FLAGS | Q100_OFN_ENABLETEMPLATEHANDLE, NULL, NULL, q100_steps_look},
    {"f1", NULL, 0, 1, 0, Q100_FILTER_TEXT, 1, Q100_AT_FIXTURE, Q100_TPL_NONE, 1, 0, 0, 0, 0,
     Q100_OPEN_FLAGS, NULL, NULL, q100_steps_fallback},
    {"f2", NULL, 0, 1, 0, Q100_FILTER_TEXT, 1, Q100_AT_FIXTURE, Q100_TPL_NONE, 1, 0, 0, 0, 0,
     Q100_OPEN_FLAGS, "TXT", NULL, q100_steps_prompts},
    {"w1", NULL, 1, 1, 0, Q100_FILTER_TEXT, 1, Q100_AT_FIXTURE, Q100_TPL_NONE, 1, 1, 0, 0, 0,
     Q100_EH | Q100_OFN_HIDEREADONLY | Q100_OFN_PATHMUSTEXIST | Q100_OFN_OVERWRITEPROMPT |
         Q100_OFN_NOTESTFILECREATE,
     "TXT", NULL, q100_steps_overwrite},
    /* Last: the template COMDLG32 refuses, a box that may fail where its template is taken. */
    {"r3", NULL, 0, 1, 0, Q100_FILTER_TEXT, 1, Q100_AT_FIXTURE, Q100_TPL_POPUP, 0, 0, 0, 0, 0,
     Q100_OPEN_FLAGS | Q100_OFN_ENABLETEMPLATEHANDLE, NULL, NULL, q100_steps_head},
};

static const Q100FileCase q100_names_cases[] = {
    {"s1", NULL, 1, 1, 0, Q100_FILTER_ALL, 1, Q100_AT_FIXTURE, Q100_TPL_NONE, 1, 0, 0, 0, 0,
     Q100_EH | Q100_OFN_HIDEREADONLY | Q100_OFN_PATHMUSTEXIST | Q100_OFN_NOTESTFILECREATE, NULL,
     NULL, q100_steps_names},
};

/*
 * The old box is what a hook without OFN_EXPLORER gets, and OFN_ALLOWMULTISELECT
 * alone (99O3:438-450); its Save As the same with GetSaveFileNameA.
 */
static const Q100FileCase q100_old_cases[] = {
    {"o1", NULL, 0, 1, 0, Q100_FILTER_OLD, 1, Q100_AT_OLD, Q100_TPL_NONE, 0, 0, 1, 0, 0,
     Q100_OFN_ENABLEHOOK | Q100_OFN_HIDEREADONLY, NULL, NULL, q100_steps_old_read},
    {"o2", NULL, 0, 0, 0, Q100_FILTER_OLD, 1, Q100_AT_OLD, Q100_TPL_NONE, 0, 0, 1, 0, 0,
     Q100_OFN_ALLOWMULTISELECT, NULL, NULL, q100_steps_old_multi},
    {"o3", NULL, 0, 1, 0, Q100_FILTER_OLD, 1, Q100_AT_EMPTY, Q100_TPL_NONE, 0, 0, 0, 0, 0,
     Q100_OFN_ENABLEHOOK | Q100_OFN_HIDEREADONLY, NULL, NULL, q100_steps_old_cancel},
    {"o4", NULL, 0, 1, 0, Q100_FILTER_NONE, 0, Q100_AT_OLD, Q100_TPL_NONE, 0, 0, 0, 0, 0,
     Q100_OFN_ENABLEHOOK | Q100_OFN_HIDEREADONLY, NULL, NULL, q100_steps_old_cancel},
    {"o5", "Q100OL03", 1, 1, 1, Q100_FILTER_OLD, 1, Q100_AT_OLD, Q100_TPL_NONE, 0, 0, 0, 0, 0,
     Q100_OFN_ENABLEHOOK | Q100_OFN_HIDEREADONLY | Q100_OFN_OVERWRITEPROMPT, NULL, NULL,
     q100_steps_look},
};

/* tag, modal, show, answer */
static const Q100Plain q100_plains[] = {
    {"dm1", 1, 1, 1}, {"dm2", 1, 1, 0}, {"dm3", 1, 0, 1}, {"dm4", 1, 0, 0},
    {"dl1", 0, 1, 1}, {"dl2", 0, 1, 0}, {"dl3", 0, 0, 1}, {"dl4", 0, 0, 0},
};

/*
 * tag, kind, corner, x, y, cx, cy (dialog units of 6x13 pixels: x 1.5, y 1.625 a unit).
 * u1 and u2 end at about 750,590; u3 under its owner near the corner; u4 fits the screen but
 * ends about 14 pixels above its bottom, below a taskbar's work area.
 */
static const Q100Pull q100_pulls[] = {
    {"u1", Q100_PULL_MODAL, 0, 300, 250, 200, 100},
    {"u2", Q100_PULL_MODELESS, 0, 300, 250, 200, 100},
    {"u3", Q100_PULL_MODAL, 1, 10, 10, 200, 100},
    {"u4", Q100_PULL_MODAL, 0, 100, 222, 100, 50},
    {"u5", Q100_PULL_OPEN, 1, 0, 0, 0, 0},
    {"u6", Q100_PULL_FIND, 1, 0, 0, 0, 0},
    {"u7", Q100_PULL_COLOR, 1, 0, 0, 0, 0},
};

/* C:\W95T\Q100D: what the Explorer boxes list (SUB and "Mixed Dir" are made as folders). */
static const char *const q100_fixture_files[] = {
    "C:\\W95T\\Q100D\\A.TXT",    "C:\\W95T\\Q100D\\B.TXT",
    "C:\\W95T\\Q100D\\C.DAT",    "C:\\W95T\\Q100D\\E.DATX",
    "C:\\W95T\\Q100D\\NOEXT",    "C:\\W95T\\Q100D\\DATA.Q85",
    "C:\\W95T\\Q100D\\PIC.BMP",  "C:\\W95T\\Q100D\\Long File Name.txt",
    "C:\\W95T\\Q100D\\SUB\\D.TXT",
};

/*
 * C:\W95T\Q100O, for the old box's order: names in capitals with each
 * punctuation mark a FAT name may hold, three past what a short name holds, a
 * space, all-capitals long names (short enough for lst1's width drawn as
 * stored, so that their ink compares whole) and a mixed-case one.
 */
static const char *const q100_old_files[] = {
    "C:\\W95T\\Q100O\\A.TXT",
    "C:\\W95T\\Q100O\\B.DAT",
    "C:\\W95T\\Q100O\\AB.TXT",
    "C:\\W95T\\Q100O\\AZ.TXT",
    "C:\\W95T\\Q100O\\A1.TXT",
    "C:\\W95T\\Q100O\\A-B.TXT",
    "C:\\W95T\\Q100O\\A_B.TXT",
    "C:\\W95T\\Q100O\\A~B.TXT",
    "C:\\W95T\\Q100O\\A'B.TXT",
    "C:\\W95T\\Q100O\\A!B.TXT",
    "C:\\W95T\\Q100O\\A#B.TXT",
    "C:\\W95T\\Q100O\\A$B.TXT",
    "C:\\W95T\\Q100O\\A%B.TXT",
    "C:\\W95T\\Q100O\\A&B.TXT",
    "C:\\W95T\\Q100O\\A(B.TXT",
    "C:\\W95T\\Q100O\\A@B.TXT",
    "C:\\W95T\\Q100O\\A^B.TXT",
    "C:\\W95T\\Q100O\\A{B.TXT",
    "C:\\W95T\\Q100O\\A`B.TXT",
    "C:\\W95T\\Q100O\\A+B.TXT",
    "C:\\W95T\\Q100O\\A[B.TXT",
    "C:\\W95T\\Q100O\\A B.TXT",
    "C:\\W95T\\Q100O\\UPPER NAME.TXT",
    "C:\\W95T\\Q100O\\LONGCAPS1.TXT",
    "C:\\W95T\\Q100O\\Mixed Name.txt",
};

static const char *const q100_old_folders[] = {
    "C:\\W95T\\Q100O\\SUB",       "C:\\W95T\\Q100O\\_UNDER",   "C:\\W95T\\Q100O\\~TILDE",
    "C:\\W95T\\Q100O\\A-FOLD",    "C:\\W95T\\Q100O\\AFOLD",    "C:\\W95T\\Q100O\\Long Folder",
    "C:\\W95T\\Q100O\\HIDDIR",    "C:\\W95T\\Q100O\\EMPTY",
};

/* lst1's names whose drawing is compared with three candidates (open_box.c:115). */
static const char *const q100_ink_names[] = {
    "A.TXT",
    "UPPER NAME.TXT",
    "LONGCAPS1.TXT",
    "Mixed Name.txt",
};

/* What a case may leave, removed after it so that the next lists stay alike. */
static const char *const q100_leftover_files[] = {
    "C:\\W95T\\Q100D\\New Folder", "C:\\W95T\\Q100D\\NEW.TXT",
};

/* Literals end in one NUL of their own, so each list ends in two. */
static const char q100_filter_text[] = "Text Documents (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
static const char q100_filter_all[] = "All Files (*.*)\0*.*\0";
static const char q100_filter_four[] =
    "Text (*.txt)\0*.txt\0Data (*.dat)\0*.dat\0Pictures (*.bmp)\0*.bmp\0All (*.*)\0*.*\0";
/* NOTEPAD.EXE 4.00.950's filter. */
static const char q100_filter_notepad[] = "Text Documents\0*.txt\0All Files (*.*)\0*.*\0";
static const char q100_filter_old[] = "All (*.*)\0*.*\0Text (*.txt)\0*.txt\0";
/* And its custom filter: an empty name and "*.txt", 64 bytes. */
static const char q100_custom_notepad[] = "\0*.txt\0";

/*
 * Q100CNAM's names: "A", a printable punctuation mark or a space, "B"; then
 * reserved devices' names and blanks.
 */
static const char q100_name_marks[] = " !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~";
static const char *const q100_name_extras[] = {
    "con", "lpt1.txt", "clock$", "com5", "nul.txt", "A ", " A", "A..B",
};

/* ---- state ------------------------------------------------------------------------------- */

static const char *q100_id = Q100_DPOINTS_ID;
static DWORD q100_mode;
static const char *q100_mode_word = Q100_DPOINTS_WORD;
static char q100_mode_letter = 'd';
static HINSTANCE q100_instance;
static DWORD q100_started;
static HWND q100_owner;
static char q100_base[MAX_PATH];

static HMODULE q100_comdlg;
static HMODULE q100_shell;
static Q100FileFn q100_open_fn;
static Q100FileFn q100_save_fn;
static Q100FindFn q100_find_fn;
static Q100ColorFn q100_color_fn;
static Q100FontFn q100_font_fn;
static Q100PrintFn q100_print_fn;
static Q100SetupFn q100_setup_fn;
static Q100TitleFn q100_title_fn;
static Q100ErrorFn q100_error_fn;
static Q100PidlFn q100_pidl_fn;
static Q100ChangeFn q100_change_fn;
static Q100ChangeNextFn q100_change_next_fn;
static Q100CloseChangeFn q100_close_change_fn;
static Q100VersionFn q100_version_fn;

static UINT q100_msg_fileok;
static UINT q100_msg_share;
static UINT q100_msg_help;
static UINT q100_msg_lbsel;
static UINT q100_msg_colorok;
static UINT q100_msg_setrgb;
static UINT q100_msg_find;

static const char *q100_phase_name;
static DWORD q100_phase_start;

/* The case under way: its steps, the box, what the hook was told. */
static const char *q100_tag = "-";
static const char *q100_shot_name;
static int q100_full;
static int q100_explorer;
static const Q100Step *q100_steps;
static DWORD q100_step;
static DWORD q100_wait;
static DWORD q100_ticks;
static DWORD q100_proc_ticks;
static DWORD q100_hook_ticks;
static int q100_in_tick;
static int q100_done;
static HWND q100_dlg;
static HWND q100_top;
static int q100_expect_init;
static int q100_initdone;
static DWORD q100_hook_index;
static DWORD q100_noise;
static const void *q100_struct;
static DWORD q100_stray;
static const char *q100_after_key;
static int q100_refuse;
static int q100_subclass_wanted;
static int q100_quiet_commands;
static DWORD q100_fileok_seen;
static DWORD q100_typechanges;
static DWORD q100_lbsels;
static HANDLE q100_change;

/* The box subclassed for what its combo boxes tell it (Q100TYPE). */
static HWND q100_sub_box;
static WNDPROC q100_sub_old;
static DWORD q100_cbx_index;

/* The names tried one at a time (Q100CNAM): which, and where in its round. */
static DWORD q100_name_at;
static DWORD q100_name_round;
static DWORD q100_name_waits;
static char q100_name_text[16];

/* A child's reader: the boxes it answered. */
static DWORD q100_kid_role;
static char q100_kid_tag[8];
static HWND q100_last;
static DWORD q100_last_tick;
static DWORD q100_captures;
static DWORD q100_idle;

static volatile LONG q100_guard_stop;
static volatile DWORD q100_guard_until;
static volatile LONG q100_guard_posts;
static volatile LONG q100_guard_round;

static Q100OpenFileName q100_ofn;
static char q100_file[264];
static char q100_title[64];
static char q100_custom[64];
static char q100_name_buffer[300];

static char q100_recent_dir[MAX_PATH];
static char q100_recent_names[64][64];
static DWORD q100_recent_count;
static int q100_recent_over;
static WIN32_FIND_DATAA q100_found;

static Q100Value q100_docs_values[Q100_KEEP_MAX];
static Q100Keep q100_docs = {NULL, Q100_DOCS_KEY, "docs", q100_docs_values, Q100_KEEP_MAX, 0, 0, 0};

static WORD q100_template_store[1024];
static DWORD q100_template_used;

#define Q100_INK_W 256
#define Q100_INK_H 32
static BYTE q100_pixels[Q100_INK_W * 3 * Q100_INK_H];

/* A plain dialog's messages, kept by its procedure and written once it has ended. */
#define Q100_PLAIN_LOG 48
static UINT q100_plain_msgs[Q100_PLAIN_LOG];
static DWORD q100_plain_args[Q100_PLAIN_LOG];
static long q100_plain_focus[Q100_PLAIN_LOG];
static BYTE q100_plain_shown[Q100_PLAIN_LOG];
static DWORD q100_plain_count;
static const Q100Plain *q100_plain;
static BYTE q100_plain_answer;
static HWND q100_plain_window;
static int q100_plain_ended;

/* ---- small helpers ----------------------------------------------------------------------- */

static void q100_arm(void)
{
    SetLastError(Q100_SENTINEL);
}

static void q100_error_value(DWORD error)
{
    if (error == Q100_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static DWORD q100_extended(void)
{
    return q100_error_fn != NULL ? q100_error_fn() : 0xFFFFFFFFUL;
}

/* A number that may be a pointer: its value when small, "big" otherwise. */
static void q100_small(const char *key, DWORD value)
{
    if (value < 0x10000UL) {
        probe_hex(key, value);
    } else {
        probe_str(key, "big");
    }
}

static void q100_missing(const char *tag, const char *name)
{
    probe_start("missing");
    probe_str("f", tag);
    probe_str("name", name);
    probe_end();
}

static void q100_phase_end(void)
{
    if (q100_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", q100_phase_name);
    probe_u32("ms", GetTickCount() - q100_phase_start);
    probe_end();
    q100_phase_name = NULL;
}

static void q100_phase(const char *name)
{
    q100_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    q100_phase_name = name;
    q100_phase_start = GetTickCount();
}

static int q100_late(const char *tag)
{
    if (GetTickCount() - q100_started < Q100_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", tag);
    probe_end();
    return 1;
}

static void q100_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(20);
    }
}

static DWORD q100_pid_of(HWND window)
{
    DWORD pid = 0;

    if (window != NULL) {
        GetWindowThreadProcessId(window, &pid);
    }
    return pid;
}

static int q100_ours(HWND window)
{
    return window != NULL && q100_pid_of(window) == GetCurrentProcessId();
}

static int q100_class_is(HWND window, const char *class_name)
{
    char name[32];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpiA(name, class_name) == 0;
}

static BOOL CALLBACK q100_seek_one(HWND window, LPARAM parameter)
{
    Q100Seek *seek = (Q100Seek *) parameter;

    if (window != seek->skip && IsWindowVisible(window) && q100_pid_of(window) == seek->pid &&
        q100_class_is(window, seek->class_name)) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

/* The frontmost visible top-level window of this process, of a class, other than @p skip. */
static HWND q100_find_top(const char *class_name, HWND skip)
{
    Q100Seek seek;

    seek.found = NULL;
    seek.skip = skip;
    seek.pid = GetCurrentProcessId();
    seek.class_name = class_name;
    EnumWindows((WNDENUMPROC) q100_seek_one, (LPARAM) &seek);
    return seek.found;
}

/* The frontmost visible box of this process other than @p skip. */
static HWND q100_find_dialog(HWND skip)
{
    return q100_find_top("#32770", skip);
}

static HWND q100_child_of_class(HWND parent, const char *class_name)
{
    HWND child;

    if (parent == NULL) {
        return NULL;
    }
    for (child = GetWindow(parent, GW_CHILD); child != NULL;
         child = GetWindow(child, GW_HWNDNEXT)) {
        if (q100_class_is(child, class_name)) {
            return child;
        }
    }
    return NULL;
}

/* The shell's list inside an Explorer-style box. */
static HWND q100_list_view(void)
{
    return q100_child_of_class(q100_child_of_class(q100_dlg, "SHELLDLL_DefView"),
                               "SysListView32");
}

static void q100_copy(char *to, const char *from, DWORD capacity)
{
    DWORD index;

    for (index = 0; index + 1 < capacity && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static void q100_copy_block(char *to, const char *from, DWORD size)
{
    DWORD index;

    for (index = 0; index < size; index++) {
        to[index] = from[index];
    }
}

/* A case's tag with one more letter, for the lines of a box it raised. */
static const char *q100_sub(const char *tag, char suffix)
{
    static char text[12];
    DWORD index;

    for (index = 0; index < 9 && tag[index] != '\0'; index++) {
        text[index] = tag[index];
    }
    text[index] = suffix;
    text[index + 1] = '\0';
    return text;
}

/* "|n=<length>|t0=<first 24>", and "|t1=" for the next 24 when @p two. */
static void q100_text_fields(const char *text, int two)
{
    DWORD length = (DWORD) lstrlenA(text);

    probe_u32("n", length);
    probe_str("t0", text);
    if (two && length > 24) {
        probe_str("t1", text + 24);
    }
}

/* What lies past a text's first 24 characters, 72 to a line. */
static void q100_text_rest(const char *tag, DWORD depth, DWORD index, const char *text)
{
    DWORD length = (DWORD) lstrlenA(text);
    DWORD at = 24;
    DWORD part = 1;

    while (at < length && part < 12) {
        probe_start("tx");
        probe_str("f", tag);
        probe_u32("d", depth);
        probe_u32("i", index);
        probe_u32("p", part);
        probe_str("t1", text + at);
        if (at + 24 < length) {
            probe_str("t2", text + at + 24);
        }
        if (at + 48 < length) {
            probe_str("t3", text + at + 48);
        }
        probe_end();
        at += 72;
        part++;
    }
}

static void q100_post_command(HWND window, WORD id)
{
    HWND control = GetDlgItem(window, id);

    PostMessageA(window, WM_COMMAND, (WPARAM) MAKELONG(id, BN_CLICKED), (LPARAM) control);
}

/* Cancel where there is a Cancel, No where there is a No, else OK; never Yes. */
static WORD q100_safe_answer(HWND box)
{
    if (GetDlgItem(box, IDCANCEL) != NULL) {
        return IDCANCEL;
    }
    if (GetDlgItem(box, IDNO) != NULL) {
        return IDNO;
    }
    return IDOK;
}

static const char *q100_registered(UINT message)
{
    if (message < 0xC000) {
        return NULL;
    }
    if (message == q100_msg_fileok) {
        return "FILEOK";
    }
    if (message == q100_msg_share) {
        return "SHAREVI";
    }
    if (message == q100_msg_help) {
        return "HELP";
    }
    if (message == q100_msg_lbsel) {
        return "LBSELCH";
    }
    if (message == q100_msg_colorok) {
        return "COLOROK";
    }
    if (message == q100_msg_setrgb) {
        return "SETRGB";
    }
    if (message == q100_msg_find) {
        return "FINDMSG";
    }
    return NULL;
}

static const char *q100_cdn_name(UINT code)
{
    if (code == Q100_CDN_INITDONE) {
        return "INITDONE";
    }
    if (code == Q100_CDN_SELCHANGE) {
        return "SELCHANGE";
    }
    if (code == Q100_CDN_FOLDERCHANGE) {
        return "FOLDERCHANGE";
    }
    if (code == Q100_CDN_SHAREVIOLATION) {
        return "SHAREVIOLATION";
    }
    if (code == Q100_CDN_HELP) {
        return "HELP";
    }
    if (code == Q100_CDN_FILEOK) {
        return "FILEOK";
    }
    if (code == Q100_CDN_TYPECHANGE) {
        return "TYPECHANGE";
    }
    return NULL;
}

static int q100_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

/* A screen rectangle's centre. */
static POINT q100_centre(const RECT *rect)
{
    POINT point;

    point.x = (rect->left + rect->right) / 2;
    point.y = (rect->top + rect->bottom) / 2;
    return point;
}

/* The pointer back where no window of a case is, as at the start. */
static void q100_park(void)
{
    probe_in_move(639, 240);
}

/* ---- binding ----------------------------------------------------------------------------- */

static FARPROC q100_proc(HMODULE module, LPCSTR name)
{
    return module != NULL ? GetProcAddress(module, name) : NULL;
}

static void q100_bind(void)
{
    HMODULE kernel = GetModuleHandleA("KERNEL32.DLL");

    q100_comdlg = LoadLibraryA("COMDLG32.DLL");
    q100_shell = LoadLibraryA("SHELL32.DLL");
    q100_open_fn = (Q100FileFn) q100_proc(q100_comdlg, "GetOpenFileNameA");
    q100_save_fn = (Q100FileFn) q100_proc(q100_comdlg, "GetSaveFileNameA");
    q100_find_fn = (Q100FindFn) q100_proc(q100_comdlg, "FindTextA");
    q100_color_fn = (Q100ColorFn) q100_proc(q100_comdlg, "ChooseColorA");
    q100_font_fn = (Q100FontFn) q100_proc(q100_comdlg, "ChooseFontA");
    q100_print_fn = (Q100PrintFn) q100_proc(q100_comdlg, "PrintDlgA");
    q100_setup_fn = (Q100SetupFn) q100_proc(q100_comdlg, "PageSetupDlgA");
    q100_title_fn = (Q100TitleFn) q100_proc(q100_comdlg, "GetFileTitleA");
    q100_error_fn = (Q100ErrorFn) q100_proc(q100_comdlg, "CommDlgExtendedError");
    q100_pidl_fn = (Q100PidlFn) q100_proc(q100_shell, "SHGetPathFromIDListA");
    q100_change_fn = (Q100ChangeFn) q100_proc(kernel, "FindFirstChangeNotificationA");
    q100_change_next_fn = (Q100ChangeNextFn) q100_proc(kernel, "FindNextChangeNotification");
    q100_close_change_fn = (Q100CloseChangeFn) q100_proc(kernel, "FindCloseChangeNotification");
    q100_version_fn = (Q100VersionFn) q100_proc(kernel, "GetProcessVersion");
    q100_msg_fileok = RegisterWindowMessageA("commdlg_FileNameOK");
    q100_msg_share = RegisterWindowMessageA("commdlg_ShareViolation");
    q100_msg_help = RegisterWindowMessageA("commdlg_help");
    q100_msg_lbsel = RegisterWindowMessageA("commdlg_LBSelChangedNotify");
    q100_msg_colorok = RegisterWindowMessageA("commdlg_ColorOK");
    q100_msg_setrgb = RegisterWindowMessageA("commdlg_SetRGBColor");
    q100_msg_find = RegisterWindowMessageA("commdlg_FindReplace");
}

/*
 * What was found, and the version Windows 95 holds this program to: a 4.0
 * program may get a box for more print errors than an older one, and another
 * title from GetFileTitleA.
 */
static void q100_bind_lines(void)
{
    probe_start("bind");
    probe_set("cd", q100_comdlg);
    probe_set("sh", q100_shell);
    probe_u32("open", q100_open_fn != NULL);
    probe_u32("save", q100_save_fn != NULL);
    probe_u32("find", q100_find_fn != NULL);
    probe_u32("color", q100_color_fn != NULL);
    probe_u32("font", q100_font_fn != NULL);
    probe_u32("print", q100_print_fn != NULL && q100_setup_fn != NULL);
    probe_u32("title", q100_title_fn != NULL);
    probe_u32("ext", q100_error_fn != NULL);
    probe_u32("pidl", q100_pidl_fn != NULL);
    probe_u32("chg", q100_change_fn != NULL && q100_close_change_fn != NULL);
    probe_end();
    probe_start("reg");
    probe_u32("ok", q100_msg_fileok != 0 && q100_msg_share != 0 && q100_msg_help != 0 &&
                        q100_msg_lbsel != 0 && q100_msg_colorok != 0 && q100_msg_find != 0);
    probe_u32("apart", q100_msg_fileok != q100_msg_share && q100_msg_help != q100_msg_lbsel);
    probe_end();
    probe_start("pv");
    if (q100_version_fn != NULL) {
        probe_hex("v", q100_version_fn(0));
    } else {
        probe_str("v", "none");
    }
    probe_end();
}

/* ---- reading a box ----------------------------------------------------------------------- */

static void q100_dialog_head(const char *tag, HWND dialog)
{
    static char title[64];
    char focus_class[32];
    char owner_class[32];
    RECT rect;
    RECT client;
    RECT owner_rect;
    RECT units;
    LOGFONTA font;
    HWND owner = GetWindow(dialog, GW_OWNER);
    HWND focus = GetFocus();
    HWND front = GetForegroundWindow();
    HWND active = GetActiveWindow();
    LRESULT defid = SendMessageA(dialog, DM_GETDEFID, 0, 0);
    HFONT handle = (HFONT) SendMessageA(dialog, WM_GETFONT, 0, 0);
    int have_font;

    title[0] = '\0';
    GetWindowTextA(dialog, title, sizeof(title));
    GetWindowRect(dialog, &rect);
    GetClientRect(dialog, &client);
    probe_zero(&owner_rect, sizeof(owner_rect));
    owner_class[0] = '\0';
    if (owner != NULL) {
        GetWindowRect(owner, &owner_rect);
        GetClassNameA(owner, owner_class, sizeof(owner_class));
    }
    focus_class[0] = '\0';
    if (focus != NULL) {
        GetClassNameA(focus, focus_class, sizeof(focus_class));
    }
    units.left = 0;
    units.top = 0;
    units.right = 4;
    units.bottom = 8;
    MapDialogRect(dialog, &units);
    probe_zero(&font, sizeof(font));
    have_font = handle != NULL && GetObjectA(handle, sizeof(font), &font) != 0;

    probe_start("dlg");
    probe_str("f", tag);
    probe_str("t", title);
    probe_rect("rc", &rect);
    probe_hex("st", (DWORD) GetWindowLongA(dialog, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(dialog, GWL_EXSTYLE));
    probe_end();
    probe_start("dlgc");
    probe_str("f", tag);
    probe_rect("cl", &client);
    if (owner != NULL) {
        probe_point("off", rect.left - owner_rect.left, rect.top - owner_rect.top);
    } else {
        probe_str("off", "-");
    }
    probe_point("u", units.right, units.bottom);
    probe_end();
    probe_start("dlgo");
    probe_str("f", tag);
    probe_window("own", owner);
    probe_str("oc", owner != NULL ? owner_class : "-");
    probe_str("fg", front == dialog   ? "dlg"
                    : front == NULL ? "null"
                    : q100_ours(front) ? "ours"
                                       : "other");
    probe_str("act", active == dialog ? "dlg" : active == NULL ? "null" : "else");
    probe_end();
    probe_start("dlgk");
    probe_str("f", tag);
    probe_s32("foc", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
    probe_str("fc", focus != NULL ? focus_class : "-");
    probe_hex("def", (DWORD) defid);
    probe_end();
    probe_start("dlgf");
    probe_str("f", tag);
    probe_set("font", handle);
    if (have_font) {
        probe_str("face", font.lfFaceName);
        probe_s32("h", font.lfHeight);
        probe_s32("w", font.lfWeight);
    }
    probe_end();
}

/* A combo box and up to @p most of its items, each with its item data. */
static void q100_combo_items(const char *tag, HWND combo, long most)
{
    static char text[264];
    DWORD style = (DWORD) GetWindowLongA(combo, GWL_STYLE);
    long id = (long) GetDlgCtrlID(combo);
    LRESULT count = SendMessageA(combo, CB_GETCOUNT, 0, 0);
    LRESULT selected = SendMessageA(combo, CB_GETCURSEL, 0, 0);
    LRESULT item_height = SendMessageA(combo, CB_GETITEMHEIGHT, 0, 0);
    LRESULT field_height = SendMessageA(combo, CB_GETITEMHEIGHT, (WPARAM) -1, 0);
    int strings = (style & CBS_HASSTRINGS) != 0 ||
                  (style & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE)) == 0;
    long index;

    probe_start("cbn");
    probe_str("f", tag);
    probe_s32("id", id);
    probe_s32("n", (long) count);
    probe_s32("sel", (long) selected);
    probe_s32("ih", (long) item_height);
    probe_s32("eh", (long) field_height);
    probe_u32("s", (DWORD) strings);
    probe_end();
    for (index = 0; index < (long) count && index < most; index++) {
        LRESULT length = SendMessageA(combo, CB_GETLBTEXTLEN, (WPARAM) index, 0);
        LRESULT data = SendMessageA(combo, CB_GETITEMDATA, (WPARAM) index, 0);

        text[0] = '\0';
        if (strings && length >= 0 && length < (LRESULT) sizeof(text)) {
            SendMessageA(combo, CB_GETLBTEXT, (WPARAM) index, (LPARAM) text);
        }
        probe_start("cbi");
        probe_str("f", tag);
        probe_s32("id", id);
        probe_s32("i", index);
        q100_small("d", (DWORD) data);
        probe_s32("len", (long) length);
        q100_text_fields(text, 1);
        probe_end();
    }
}

static void q100_listbox(const char *tag, HWND list, long most)
{
    static char text[264];
    DWORD style = (DWORD) GetWindowLongA(list, GWL_STYLE);
    long id = (long) GetDlgCtrlID(list);
    LRESULT count = SendMessageA(list, LB_GETCOUNT, 0, 0);
    LRESULT selected = SendMessageA(list, LB_GETCURSEL, 0, 0);
    LRESULT item_height = SendMessageA(list, LB_GETITEMHEIGHT, 0, 0);
    int strings = (style & LBS_HASSTRINGS) != 0 ||
                  (style & (LBS_OWNERDRAWFIXED | LBS_OWNERDRAWVARIABLE)) == 0;
    long index;

    probe_start("lbn");
    probe_str("f", tag);
    probe_s32("id", id);
    probe_s32("n", (long) count);
    probe_s32("sel", (long) selected);
    probe_s32("ih", (long) item_height);
    probe_u32("s", (DWORD) strings);
    probe_end();
    for (index = 0; index < (long) count && index < most; index++) {
        LRESULT length = SendMessageA(list, LB_GETTEXTLEN, (WPARAM) index, 0);
        LRESULT state = SendMessageA(list, LB_GETSEL, (WPARAM) index, 0);

        text[0] = '\0';
        if (strings && length >= 0 && length < (LRESULT) sizeof(text)) {
            SendMessageA(list, LB_GETTEXT, (WPARAM) index, (LPARAM) text);
        }
        probe_start("lbi");
        probe_str("f", tag);
        probe_s32("id", id);
        probe_s32("i", index);
        probe_s32("s", (long) state);
        q100_text_fields(text, 1);
        probe_end();
    }
}

static void q100_listview(const char *tag, HWND list)
{
    static char text[264];
    Q100LvItem item;
    RECT rect;
    DWORD style = (DWORD) GetWindowLongA(list, GWL_STYLE);
    LRESULT count = SendMessageA(list, Q100_LVM_GETITEMCOUNT, 0, 0);
    long index;

    probe_start("lvn");
    probe_str("f", tag);
    probe_s32("n", (long) count);
    probe_u32("view", style & 3);
    probe_hex("st", style);
    probe_end();
    for (index = 0; index < (long) count && index < 16; index++) {
        LRESULT state;

        probe_zero(&item, sizeof(item));
        text[0] = '\0';
        item.iSubItem = 0;
        item.pszText = text;
        item.cchTextMax = sizeof(text);
        SendMessageA(list, Q100_LVM_GETITEMTEXTA, (WPARAM) index, (LPARAM) &item);
        state = SendMessageA(list, Q100_LVM_GETITEMSTATE, (WPARAM) index,
                             Q100_LVIS_SELECTED | Q100_LVIS_FOCUSED);
        probe_zero(&rect, sizeof(rect));
        SendMessageA(list, Q100_LVM_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
        probe_start("lvi");
        probe_str("f", tag);
        probe_s32("i", index);
        probe_hex("s", (DWORD) state);
        probe_rect("rc", &rect);
        q100_text_fields(text, 0);
        probe_end();
    }
}

static void q100_children(const char *tag, HWND parent, DWORD depth, int full);

static void q100_control(const char *tag, HWND child, DWORD depth, DWORD index, int full)
{
    static char text[264];
    char name[32];
    RECT rect;
    DWORD style = (DWORD) GetWindowLongA(child, GWL_STYLE);
    DWORD ex = (DWORD) GetWindowLongA(child, GWL_EXSTYLE);
    long id = (long) GetDlgCtrlID(child);
    DWORD visible = (DWORD) (IsWindowVisible(child) != 0);
    DWORD enabled = (DWORD) (IsWindowEnabled(child) != 0);
    long check = -1;

    name[0] = '\0';
    GetClassNameA(child, name, sizeof(name));
    text[0] = '\0';
    GetWindowTextA(child, text, sizeof(text));
    GetWindowRect(child, &rect);
    MapWindowPoints(NULL, q100_top, (POINT *) &rect, 2);
    if (lstrcmpiA(name, "Button") == 0) {
        check = (long) SendMessageA(child, BM_GETCHECK, 0, 0);
    }
    probe_start("ctl");
    probe_str("f", tag);
    probe_u32("d", depth);
    probe_u32("i", index);
    probe_str("c", name);
    probe_s32("id", id);
    probe_hex("st", style);
    probe_rect("rc", &rect);
    probe_end();
    probe_start("cts");
    probe_str("f", tag);
    probe_u32("d", depth);
    probe_u32("i", index);
    probe_hex("ex", ex);
    probe_u32("v", visible);
    probe_u32("e", enabled);
    if (check >= 0) {
        probe_s32("k", check);
    }
    q100_text_fields(text, 0);
    probe_end();
    q100_text_rest(tag, depth, index, text);
    if (full) {
        if (lstrcmpiA(name, "ComboBox") == 0) {
            q100_combo_items(tag, child, 24);
        } else if (lstrcmpiA(name, "ListBox") == 0) {
            q100_listbox(tag, child, 16);
        } else if (lstrcmpiA(name, "SysListView32") == 0) {
            q100_listview(tag, child);
        }
    }
    if (depth == 0 &&
        (lstrcmpiA(name, "#32770") == 0 || lstrcmpiA(name, "SHELLDLL_DefView") == 0)) {
        q100_children(tag, child, depth + 1, full);
    }
}

static void q100_children(const char *tag, HWND parent, DWORD depth, int full)
{
    HWND child;
    DWORD index = 0;

    for (child = GetWindow(parent, GW_CHILD); child != NULL && index < 40;
         child = GetWindow(child, GW_HWNDNEXT)) {
        q100_control(tag, child, depth, index, full);
        index++;
    }
}

/* Every control of a box, in the box's client; @p full adds the lists' items. */
static void q100_capture(const char *tag, HWND dialog, int full)
{
    q100_top = dialog;
    q100_dialog_head(tag, dialog);
    q100_children(tag, dialog, 0, full);
}

/* ---- the hook ---------------------------------------------------------------------------- */

static void q100_hook_head(const char *line)
{
    probe_start(line);
    probe_str("c", q100_tag);
    probe_u32("i", q100_hook_index);
    q100_hook_index++;
}

static int q100_hook_noise(UINT message)
{
    return message == WM_PAINT || message == WM_ERASEBKGND || message == WM_NCPAINT ||
           (message >= 0x0132 && message <= 0x0138) || message == 0x0019 ||
           message == WM_NCHITTEST || message == WM_SETCURSOR || message == WM_TIMER ||
           message == WM_ENTERIDLE || message == WM_GETDLGCODE || message == 0x0118 ||
           (message >= WM_MOUSEFIRST && message <= 0x020A) ||
           (message >= WM_NCMOUSEMOVE && message <= 0x00A9);
}

static void q100_hook_generic(UINT message, WPARAM wparam, LPARAM lparam)
{
    const char *name = probe_message_name(message);

    q100_hook_head("hk");
    if (name != NULL) {
        probe_str("m", name);
    } else {
        probe_hex("m", message);
    }
    switch (message) {
        case WM_COMMAND:
            probe_u32("id", (DWORD) LOWORD(wparam));
            probe_u32("code", (DWORD) HIWORD(wparam));
            probe_window("l", (HWND) lparam);
            break;

        case WM_DESTROY:
        case WM_NCDESTROY:
            break;

        default:
            q100_small("w", (DWORD) wparam);
            q100_small("l", (DWORD) lparam);
            break;
    }
    probe_end();
}

/* A Font box's item going: which list, which item, its data (one family's, 86R:343). */
static void q100_hook_delete(const DELETEITEMSTRUCT *item)
{
    q100_hook_head("hkd");
    probe_u32("ct", item->CtlType);
    probe_u32("id", item->CtlID);
    probe_s32("it", (long) item->itemID);
    q100_small("d", (DWORD) item->itemData);
    probe_end();
}

/*
 * What a combo box of the Explorer box tells it, read before COMDLG32's own
 * procedure sees it, then again after: whether that notice changed the type.
 */
static LRESULT CALLBACK q100_sub_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    WNDPROC old = q100_sub_old;
    WORD id = LOWORD(wparam);
    int combo = message == WM_COMMAND && (id == Q100_CMB1 || id == Q100_CMB2);
    DWORD before = q100_typechanges;
    DWORD index = q100_cbx_index;
    LRESULT result;

    if (combo) {
        HWND control = (HWND) lparam;
        LRESULT selected = SendMessageA(control, CB_GETCURSEL, 0, 0);
        LRESULT dropped = SendMessageA(control, CB_GETDROPPEDSTATE, 0, 0);

        q100_cbx_index++;
        probe_start("cbx");
        probe_str("f", q100_tag);
        probe_u32("i", index);
        probe_u32("id", id);
        probe_u32("code", (DWORD) HIWORD(wparam));
        probe_s32("sel", (long) selected);
        probe_s32("dr", (long) dropped);
        probe_u32("fi", q100_ofn.nFilterIndex);
        probe_end();
    }
    if (message == WM_NCDESTROY) {
        SetWindowLongA(window, GWL_WNDPROC, (LONG) old);
        q100_sub_box = NULL;
    }
    result = CallWindowProcA((FARPROC) old, window, message, wparam, lparam);
    if (combo && q100_typechanges != before) {
        probe_start("cbxd");
        probe_str("f", q100_tag);
        probe_u32("i", index);
        probe_u32("tc", q100_typechanges - before);
        probe_u32("fi", q100_ofn.nFilterIndex);
        probe_end();
    }
    return result;
}

static void q100_hook_init(HWND dialog, LPARAM lparam)
{
    RECT rect;
    RECT top_rect;
    DWORD style = (DWORD) GetWindowLongA(dialog, GWL_STYLE);
    DWORD child = (style & WS_CHILD) != 0;
    HWND top = child ? GetParent(dialog) : dialog;
    DWORD visible = top != NULL && IsWindowVisible(top);

    if (child || q100_dlg == NULL) {
        q100_dlg = top;
    }
    if (top != NULL) {
        probe_name_window(top, "dlg");
    }
    if (child) {
        probe_name_window(dialog, "hk");
    }
    GetWindowRect(dialog, &rect);
    if (child && top != NULL) {
        MapWindowPoints(NULL, top, (POINT *) &rect, 2);
    }
    probe_zero(&top_rect, sizeof(top_rect));
    if (top != NULL) {
        GetWindowRect(top, &top_rect);
    }
    SetTimer(dialog, Q100_HOOK_TIMER, Q100_HOOK_TICK_MS, NULL);
    q100_hook_head("hki");
    probe_str("l", lparam == 0                               ? "null"
                   : (const void *) lparam == q100_struct ? "same"
                                                          : "other");
    probe_u32("ch", child);
    probe_hex("st", style);
    probe_rect("rc", &rect);
    probe_u32("pv", visible);
    probe_rect("pr", &top_rect);
    probe_end();
    if (child && q100_subclass_wanted && q100_sub_box == NULL && top != NULL) {
        q100_sub_box = top;
        q100_sub_old = (WNDPROC) SetWindowLongA(top, GWL_WNDPROC, (LONG) q100_sub_proc);
        probe_start("act");
        probe_str("f", q100_tag);
        probe_str("a", "subclass");
        probe_s32("r", q100_sub_old != NULL);
        probe_end();
    }
}

static long q100_cdm(UINT message, char *buffer, DWORD size)
{
    buffer[0] = '\0';
    return (long) SendMessageA(q100_dlg, message, (WPARAM) size, (LPARAM) buffer);
}

static UINT q100_hook_notify(HWND dialog, const Q100OfNotify *notify)
{
    static char spec[264];
    static char folder[264];
    UINT code = notify->hdr.code;
    const char *name = q100_cdn_name(code);
    const Q100OpenFileName *ofn;
    long spec_size = 0;
    long folder_size = 0;
    int ask_folder = code == Q100_CDN_INITDONE || code == Q100_CDN_FOLDERCHANGE;
    DWORD index = 0xFFFFFFFFUL;
    DWORD result = 0;
    UINT answer = 0;

    spec[0] = '\0';
    folder[0] = '\0';
    if (name == NULL) {
        /* Not COMDLG32's: only the header is sure to be there. */
        q100_hook_head("hkn");
        probe_s32("cd", (long) code);
        probe_u32("id", notify->hdr.idFrom);
        probe_window("fr", notify->hdr.hwndFrom);
        probe_end();
        return 0;
    }
    ofn = notify->lpOFN;
    if (code == Q100_CDN_FILEOK) {
        q100_fileok_seen++;
        if (q100_refuse) {
            result = 1;
            answer = 1;
        }
    } else if (code == Q100_CDN_TYPECHANGE) {
        q100_typechanges++;
    }
    if (q100_dlg != NULL) {
        spec_size = q100_cdm(Q100_CDM_GETSPEC, spec, sizeof(spec));
        if (ask_folder || code == Q100_CDN_FILEOK) {
            folder_size = q100_cdm(code == Q100_CDN_FILEOK ? Q100_CDM_GETFILEPATH
                                                           : Q100_CDM_GETFOLDERPATH,
                                   folder, sizeof(folder));
        }
    }
    if (ofn != NULL && !IsBadReadPtr(ofn, sizeof(*ofn))) {
        index = ofn->nFilterIndex;
    }
    q100_hook_head("hkn");
    probe_str("cd", name);
    probe_u32("id", notify->hdr.idFrom);
    probe_window("fr", notify->hdr.hwndFrom);
    probe_str("ofn", ofn == NULL ? "null" : ofn == &q100_ofn ? "same" : "other");
    probe_u32("ans", result);
    probe_end();
    q100_hook_head("hkx");
    probe_s32("fi", (long) index);
    probe_s32("sp", spec_size);
    probe_str("t0", spec);
    probe_end();
    if (ask_folder || code == Q100_CDN_FILEOK) {
        q100_hook_head("hky");
        probe_s32("fo", folder_size);
        probe_str("t0", folder);
        if (lstrlenA(folder) > 24) {
            probe_str("t1", folder + 24);
        }
        probe_end();
    }
    if (code == Q100_CDN_INITDONE) {
        q100_initdone = 1;
    }
    if (answer) {
        SetWindowLongA(dialog, DWL_MSGRESULT, (LONG) result);
    }
    return answer;
}

static void q100_hook_registered(const char *name, WPARAM wparam, LPARAM lparam)
{
    if (lstrcmpA(name, "LBSELCH") == 0) {
        q100_lbsels++;
    }
    q100_hook_head("hkr");
    probe_str("m", name);
    q100_small("w", (DWORD) wparam);
    if (lparam != 0 && (const void *) lparam == q100_struct) {
        probe_str("l", "same");
    } else {
        probe_hex("l", (DWORD) lparam);
    }
    probe_end();
}

static void q100_kid_tick(void);
static void q100_tick(void);

/* One hook for every box: it traces, refuses CDN_FILEOK when the case says so. */
static UINT CALLBACK q100_hook(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    const char *registered;

    if (message == WM_INITDIALOG) {
        q100_hook_init(dialog, lparam);
        return TRUE;
    }
    if (message == WM_TIMER && wparam == Q100_HOOK_TIMER) {
        q100_hook_ticks++;
        if (q100_proc_ticks == 0 && q100_hook_ticks >= 3) {
            if (q100_steps == NULL && q100_kid_role != 0) {
                q100_kid_tick();
            } else {
                q100_tick();
            }
        }
        return TRUE;
    }
    if (message == WM_NOTIFY && lparam != 0) {
        return q100_hook_notify(dialog, (const Q100OfNotify *) lparam);
    }
    if (message == WM_DELETEITEM && lparam != 0) {
        q100_hook_delete((const DELETEITEMSTRUCT *) lparam);
        return 0;
    }
    registered = q100_registered(message);
    if (registered != NULL) {
        q100_hook_registered(registered, wparam, lparam);
        return 0;
    }
    if (q100_hook_noise(message)) {
        q100_noise++;
        return 0;
    }
    if ((message == WM_COMMAND && !q100_quiet_commands) || message == WM_DESTROY) {
        q100_hook_generic(message, wparam, lparam);
    }
    return 0;
}

/* ---- the owner window -------------------------------------------------------------------- */

static LRESULT CALLBACK q100_owner_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    const char *registered = q100_registered(message);

    if (registered != NULL) {
        q100_hook_head("own");
        probe_str("m", registered);
        probe_window("w", (HWND) wparam);
        probe_str("l", lparam == 0                               ? "null"
                       : (const void *) lparam == q100_struct ? "same"
                                                              : "other");
        probe_end();
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q100_owner_make(void)
{
    WNDCLASSA window_class;

    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = q100_owner_proc;
    window_class.hInstance = q100_instance;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszClassName = Q100_OWNER_CLASS;
    RegisterClassA(&window_class);
    q100_owner = CreateWindowExA(0, Q100_OWNER_CLASS, "Q100 owner",
                                 WS_OVERLAPPEDWINDOW | WS_VISIBLE, Q100_OWNER_X, Q100_OWNER_Y,
                                 200, 120, NULL, NULL, q100_instance, NULL);
    probe_name_window(q100_owner, "ow");
    probe_start("owner");
    probe_set("w", q100_owner);
    probe_end();
    q100_pump(100);
}

/* The owner at its place, or near the screen's bottom right for the boxes meant to pass it. */
static void q100_owner_at(int corner)
{
    SetWindowPos(q100_owner, NULL, corner ? Q100_CORNER_X : Q100_OWNER_X,
                 corner ? Q100_CORNER_Y : Q100_OWNER_Y, 0, 0,
                 SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

/* ---- guard ------------------------------------------------------------------------------- */

static BOOL CALLBACK q100_guard_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (IsWindowVisible(window) && q100_ours(window) && q100_class_is(window, "#32770")) {
        PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
        if ((q100_guard_round & 1) != 0) {
            PostMessageA(window, WM_COMMAND, IDNO, 0);
        }
        q100_guard_posts++;
    }
    return TRUE;
}

/* Past its deadline, IDCANCEL (and every other round IDNO) to each box of this process. */
static DWORD WINAPI q100_guard(LPVOID parameter)
{
    (void) parameter;
    while (!q100_guard_stop) {
        Sleep(250);
        if (!q100_guard_stop && (long) (GetTickCount() - q100_guard_until) >= 0) {
            EnumWindows((WNDENUMPROC) q100_guard_one, 0);
            q100_guard_round++;
            Sleep(500);
        }
    }
    return 0;
}

static HANDLE q100_guard_start(DWORD ms)
{
    DWORD id;

    q100_guard_stop = 0;
    q100_guard_posts = 0;
    q100_guard_round = 0;
    q100_guard_until = GetTickCount() + ms;
    return CreateThread(NULL, 0, q100_guard, NULL, 0, &id);
}

static void q100_guard_end(HANDLE thread)
{
    q100_guard_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
}

/* ---- keys -------------------------------------------------------------------------------- */

/* A key, alone or with a modifier held round it; PROBEIN drops it unless we are in front. */
static int q100_key(WORD key)
{
    BYTE vk = (BYTE) (key & 0xFF);

    if ((key & Q100_SHIFT) != 0) {
        return probe_in_chord(VK_SHIFT, vk);
    }
    if ((key & Q100_ALT) != 0) {
        return probe_in_chord(VK_MENU, vk);
    }
    if ((key & Q100_CTRL) != 0) {
        return probe_in_chord(VK_CONTROL, vk);
    }
    return probe_in_key(vk);
}

/* Small letters, digits and the few signs a path or a pattern needs, as a US keyboard has them. */
static void q100_type_keys(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        char value = text[index];

        if (value >= 'a' && value <= 'z') {
            probe_in_key((BYTE) (value - 'a' + 'A'));
        } else if (value >= '0' && value <= '9') {
            probe_in_key((BYTE) value);
        } else if (value == '.') {
            probe_in_key(0xBE);
        } else if (value == '\\') {
            probe_in_key(0xDC);
        } else if (value == ':') {
            probe_in_chord(VK_SHIFT, 0xBA);
        } else if (value == '*') {
            probe_in_chord(VK_SHIFT, '8');
        } else if (value == ' ') {
            probe_in_key(VK_SPACE);
        }
    }
}

/* The state a key left: the focus, the lists and both combo boxes, the file name, the folder. */
static void q100_now_lines(const char *label)
{
    static char edit[264];
    static char folder[264];
    /* Sixteen characters hold every class the boxes have, and keep the line within 120. */
    char focus_class[17];
    HWND focus = GetFocus();
    HWND parent = focus != NULL ? GetParent(focus) : NULL;
    HWND list;
    HWND types;
    HWND look;
    LRESULT count = -1;
    LRESULT selected = -1;
    LRESULT focused = -1;
    LRESULT defid;
    LRESULT type_index;
    LRESULT look_index;
    DWORD dropped;

    focus_class[0] = '\0';
    if (focus != NULL) {
        GetClassNameA(focus, focus_class, sizeof(focus_class));
    }
    if (q100_dlg == NULL || !IsWindow(q100_dlg)) {
        probe_start("nowf");
        probe_str("f", q100_tag);
        probe_str("k", label);
        probe_str("box", "gone");
        probe_s32("foc", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
        probe_str("fc", focus != NULL ? focus_class : "-");
        probe_end();
        return;
    }
    defid = SendMessageA(q100_dlg, DM_GETDEFID, 0, 0);
    if (!q100_explorer) {
        probe_start("nowf");
        probe_str("f", q100_tag);
        probe_str("k", label);
        probe_s32("foc", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
        probe_str("fc", focus != NULL ? focus_class : "-");
        probe_s32("pid", parent != NULL ? (long) GetDlgCtrlID(parent) : -1);
        probe_u32("df", (DWORD) LOWORD(defid));
        probe_end();
        return;
    }
    list = q100_list_view();
    types = GetDlgItem(q100_dlg, Q100_CMB1);
    look = GetDlgItem(q100_dlg, Q100_CMB2);
    if (list != NULL) {
        count = SendMessageA(list, Q100_LVM_GETITEMCOUNT, 0, 0);
        selected = SendMessageA(list, Q100_LVM_GETNEXTITEM, (WPARAM) -1, Q100_LVNI_SELECTED);
        focused = SendMessageA(list, Q100_LVM_GETNEXTITEM, (WPARAM) -1, Q100_LVNI_FOCUSED);
    }
    dropped = (SendMessageA(types, CB_GETDROPPEDSTATE, 0, 0) != 0 ? 1UL : 0UL) |
              (SendMessageA(look, CB_GETDROPPEDSTATE, 0, 0) != 0 ? 2UL : 0UL);
    type_index = SendMessageA(types, CB_GETCURSEL, 0, 0);
    look_index = SendMessageA(look, CB_GETCURSEL, 0, 0);
    edit[0] = '\0';
    GetDlgItemTextA(q100_dlg, Q100_EDT1, edit, sizeof(edit));
    q100_cdm(Q100_CDM_GETFOLDERPATH, folder, sizeof(folder));
    probe_start("now");
    probe_str("f", q100_tag);
    probe_str("k", label);
    probe_s32("foc", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
    probe_str("fc", focus != NULL ? focus_class : "-");
    probe_s32("pid", parent != NULL ? (long) GetDlgCtrlID(parent) : -1);
    probe_u32("df", (DWORD) LOWORD(defid));
    probe_s32("lv", (long) count);
    probe_s32("ls", (long) selected);
    probe_s32("lf", (long) focused);
    probe_u32("fi", q100_ofn.nFilterIndex);
    probe_s32("c1", (long) type_index);
    probe_s32("c2", (long) look_index);
    probe_u32("dr", dropped);
    probe_end();
    probe_start("nowt");
    probe_str("f", q100_tag);
    probe_str("k", label);
    probe_u32("tc", q100_typechanges);
    probe_u32("lb", q100_lbsels);
    probe_str("ed", edit);
    probe_str("fo", folder);
    probe_end();
}

/* ---- the steps --------------------------------------------------------------------------- */

static void q100_reset(const char *tag, const char *shot, int full)
{
    q100_tag = tag;
    q100_shot_name = shot;
    q100_full = full;
    q100_explorer = 0;
    q100_steps = NULL;
    q100_step = 0;
    q100_wait = 0;
    q100_ticks = 0;
    q100_proc_ticks = 0;
    q100_hook_ticks = 0;
    q100_in_tick = 0;
    q100_done = 0;
    q100_dlg = NULL;
    q100_expect_init = 0;
    q100_initdone = 0;
    q100_hook_index = 0;
    q100_noise = 0;
    q100_struct = NULL;
    q100_stray = 0;
    q100_after_key = NULL;
    q100_refuse = 0;
    q100_subclass_wanted = 0;
    q100_quiet_commands = 0;
    q100_fileok_seen = 0;
    q100_typechanges = 0;
    q100_lbsels = 0;
    q100_sub_box = NULL;
    q100_sub_old = NULL;
    q100_cbx_index = 0;
    q100_name_at = 0;
    q100_name_round = 0;
    q100_name_waits = 0;
    q100_last = NULL;
    q100_last_tick = 0;
    q100_captures = 0;
    q100_idle = 0;
    probe_forget_windows(1);
}

static void q100_act(const char *what, long result)
{
    probe_start("act");
    probe_str("f", q100_tag);
    probe_str("a", what);
    probe_s32("r", result);
    probe_end();
}

/* A box no step expected: read it and answer it, so that the steps can go on. */
static int q100_stray_box(void)
{
    HWND box = q100_find_dialog(q100_dlg);
    WORD answer;

    if (box == NULL || q100_dlg == NULL) {
        return 0;
    }
    answer = q100_safe_answer(box);
    q100_capture(q100_sub(q100_tag, 'u'), box, 0);
    probe_start("stray");
    probe_str("f", q100_tag);
    probe_u32("step", q100_step);
    probe_u32("ans", answer);
    probe_end();
    q100_post_command(box, answer);
    q100_stray++;
    return 1;
}

static void q100_cdm_lines(void)
{
    static char spec[264];
    static char path[264];
    static char folder[264];
    long spec_size = q100_cdm(Q100_CDM_GETSPEC, spec, sizeof(spec));
    long path_size = q100_cdm(Q100_CDM_GETFILEPATH, path, sizeof(path));
    long folder_size = q100_cdm(Q100_CDM_GETFOLDERPATH, folder, sizeof(folder));

    probe_start("cdm");
    probe_str("f", q100_tag);
    probe_str("m", "spec");
    probe_s32("r", spec_size);
    q100_text_fields(spec, 1);
    probe_end();
    probe_start("cdm");
    probe_str("f", q100_tag);
    probe_str("m", "path");
    probe_s32("r", path_size);
    q100_text_fields(path, 1);
    probe_end();
    probe_start("cdm");
    probe_str("f", q100_tag);
    probe_str("m", "folder");
    probe_s32("r", folder_size);
    q100_text_fields(folder, 1);
    probe_end();
}

/* Whether @p text holds @p part, letters compared without case. */
static int q100_holds(const char *text, const char *part)
{
    DWORD at;
    DWORD index;

    for (at = 0; text[at] != '\0'; at++) {
        for (index = 0; part[index] != '\0'; index++) {
            if (CharUpperA((LPSTR) (DWORD) (BYTE) text[at + index]) !=
                CharUpperA((LPSTR) (DWORD) (BYTE) part[index])) {
                break;
            }
        }
        if (part[index] == '\0') {
            return 1;
        }
    }
    return 0;
}

/*
 * A shown name against the one asked: equal, or equal up to its extension, the
 * spaces Windows 95 puts before an unlabelled drive's "(C:)" left out.
 */
static int q100_same_name(const char *text, const char *name)
{
    char head[64];
    DWORD index;

    while (*text == ' ') {
        text++;
    }
    if (lstrcmpiA(text, name) == 0) {
        return 1;
    }
    if (name[0] == '(' && q100_holds(text, name)) {
        return 1;
    }
    for (index = 0; index + 1 < sizeof(head) && text[index] != '\0' && text[index] != '.';
         index++) {
        head[index] = text[index];
    }
    head[index] = '\0';
    return lstrcmpiA(head, name) == 0;
}

/* The folder and the file name, the list, and Look In's items (they follow the folder). */
static void q100_state(void)
{
    static char edit[264];
    static char folder[264];
    long folder_size;
    HWND list = q100_list_view();
    HWND look = GetDlgItem(q100_dlg, Q100_CMB2);

    folder_size = q100_cdm(Q100_CDM_GETFOLDERPATH, folder, sizeof(folder));
    edit[0] = '\0';
    GetDlgItemTextA(q100_dlg, Q100_EDT1, edit, sizeof(edit));
    probe_start("st");
    probe_str("f", q100_tag);
    probe_u32("fi", q100_ofn.nFilterIndex);
    q100_text_fields(edit, 1);
    probe_end();
    probe_start("stf");
    probe_str("f", q100_tag);
    probe_s32("r", folder_size);
    q100_text_fields(folder, 1);
    probe_end();
    if (list != NULL) {
        q100_listview(q100_tag, list);
    }
    if (look != NULL) {
        q100_combo_items(q100_tag, look, 12);
    }
}

static int q100_box_step(const Q100Step *step)
{
    HWND box = q100_find_dialog(q100_dlg);
    WORD answer = step->arg;

    if (box == NULL) {
        q100_wait++;
        if (q100_wait > Q100_BOX_TICKS) {
            probe_start("nobox");
            probe_str("f", q100_tag);
            probe_u32("step", q100_step);
            probe_end();
            return 1;
        }
        return 0;
    }
    probe_name_window(box, "box");
    q100_capture(q100_sub(q100_tag, 'b'), box, 0);
    if (step->text != NULL) {
        probe_shot(step->text, 0);
    }
    if (GetDlgItem(box, answer) == NULL) {
        answer = q100_safe_answer(box);
    }
    probe_start("ans");
    probe_str("f", q100_tag);
    probe_u32("want", step->arg);
    probe_u32("id", answer);
    probe_end();
    q100_post_command(box, answer);
    return 1;
}

/* Esc for a label being edited; any other focus would take Esc as Cancel. */
static void q100_escape_edit(void)
{
    static char text[64];
    char focus_class[16];
    char parent_class[24];
    HWND focus = GetFocus();
    HWND parent = focus != NULL ? GetParent(focus) : NULL;
    int label;

    focus_class[0] = '\0';
    parent_class[0] = '\0';
    text[0] = '\0';
    if (focus != NULL) {
        GetClassNameA(focus, focus_class, sizeof(focus_class));
    }
    if (parent != NULL) {
        GetClassNameA(parent, parent_class, sizeof(parent_class));
    }
    label = lstrcmpiA(focus_class, "Edit") == 0 && lstrcmpiA(parent_class, "SysListView32") == 0;
    if (label) {
        GetWindowTextA(focus, text, sizeof(text));
    }
    probe_start("esc");
    probe_str("f", q100_tag);
    probe_str("w", "label");
    probe_u32("on", (DWORD) label);
    probe_str("fc", focus != NULL ? focus_class : "-");
    probe_str("t0", text);
    probe_end();
    if (label) {
        probe_in_key(VK_ESCAPE);
    }
}

static void q100_escape_drop(void)
{
    HWND types = GetDlgItem(q100_dlg, Q100_CMB1);
    HWND look = GetDlgItem(q100_dlg, Q100_CMB2);
    LRESULT type_drop = SendMessageA(types, CB_GETDROPPEDSTATE, 0, 0);
    LRESULT look_drop = SendMessageA(look, CB_GETDROPPEDSTATE, 0, 0);

    probe_start("esc");
    probe_str("f", q100_tag);
    probe_str("w", "drop");
    probe_u32("on", (DWORD) (type_drop != 0 || look_drop != 0));
    probe_s32("d1", (long) type_drop);
    probe_s32("d2", (long) look_drop);
    probe_end();
    if (type_drop != 0 || look_drop != 0) {
        probe_in_key(VK_ESCAPE);
        q100_after_key = "esc";
    }
}

/* Typed into the file name, emptied first; nothing typed unless the name has the focus. */
static void q100_type_step(const char *text)
{
    HWND edit = GetDlgItem(q100_dlg, Q100_EDT1);
    int on = edit != NULL && GetFocus() == edit;

    if (on) {
        SetWindowTextA(edit, "");
        q100_type_keys(text);
    }
    probe_start("tkey");
    probe_str("f", q100_tag);
    probe_str("t", text);
    probe_u32("on", (DWORD) on);
    probe_end();
    /* A path typed is longer than any key's name: the "now" line after it says "typed". */
    q100_after_key = "typed";
}

static void q100_key_step(const Q100Step *step)
{
    int sent = q100_key(step->arg);

    probe_start("key");
    probe_str("f", q100_tag);
    probe_str("k", step->text);
    probe_u32("sent", (DWORD) (sent != 0));
    probe_end();
    q100_after_key = step->text;
}

/*
 * The file name as this process reads its own edit, both ways: GetWindowTextA
 * (which sends WM_GETTEXT to a control of the caller's own) and WM_GETTEXT,
 * with the selection and whether it holds the focus.
 */
static void q100_edit_step(const char *label)
{
    static char got[300];
    static char sent[300];
    static char folder[264];
    HWND edit = q100_dlg != NULL ? GetDlgItem(q100_dlg, Q100_EDT1) : NULL;
    HWND focus = GetFocus();
    DWORD start = 0;
    DWORD end = 0;
    long length = -1;
    long copied = -1;
    long folder_size = -2;
    int same;

    got[0] = '\0';
    sent[0] = '\0';
    folder[0] = '\0';
    if (edit != NULL) {
        GetWindowTextA(edit, got, sizeof(got));
        length = (long) SendMessageA(edit, WM_GETTEXTLENGTH, 0, 0);
        copied = (long) SendMessageA(edit, WM_GETTEXT, sizeof(sent), (LPARAM) sent);
        SendMessageA(edit, EM_GETSEL, (WPARAM) &start, (LPARAM) &end);
    }
    if (q100_explorer && q100_dlg != NULL) {
        folder_size = q100_cdm(Q100_CDM_GETFOLDERPATH, folder, sizeof(folder));
    }
    same = lstrcmpA(got, sent) == 0;
    probe_start("edt");
    probe_str("f", q100_tag);
    probe_str("k", label);
    probe_u32("ok", (DWORD) (edit != NULL));
    probe_s32("len", length);
    probe_s32("got", copied);
    probe_point("sel", (long) start, (long) end);
    probe_u32("foc", (DWORD) (edit != NULL && focus == edit));
    probe_u32("same", (DWORD) same);
    q100_text_fields(sent, 0);
    probe_end();
    if (lstrlenA(sent) > 24) {
        q100_text_rest(q100_tag, 9, 0, sent);
    }
    if (!same) {
        probe_start("edtw");
        probe_str("f", q100_tag);
        q100_text_fields(got, 1);
        probe_end();
    }
    if (folder_size != -2) {
        probe_start("edtf");
        probe_str("f", q100_tag);
        probe_s32("r", folder_size);
        q100_text_fields(folder, 1);
        probe_end();
    }
}

/*
 * A pick as a person makes it: a left click in the middle of the item's label
 * (LVIR_LABEL), which must be the list view's at that point.
 */
static void q100_click_item(const char *name)
{
    static char text[264];
    Q100LvItem item;
    RECT label;
    POINT point;
    HWND list = q100_list_view();
    HWND under = NULL;
    LRESULT count = list != NULL ? SendMessageA(list, Q100_LVM_GETITEMCOUNT, 0, 0) : 0;
    long found = -1;
    long index;
    int sent = 0;

    for (index = 0; index < (long) count && found < 0; index++) {
        probe_zero(&item, sizeof(item));
        text[0] = '\0';
        item.pszText = text;
        item.cchTextMax = sizeof(text);
        SendMessageA(list, Q100_LVM_GETITEMTEXTA, (WPARAM) index, (LPARAM) &item);
        if (q100_same_name(text, name)) {
            found = index;
        }
    }
    probe_zero(&label, sizeof(label));
    point.x = -1;
    point.y = -1;
    if (found >= 0) {
        SendMessageA(list, Q100_LVM_ENSUREVISIBLE, (WPARAM) found, FALSE);
        label.left = Q100_LVIR_LABEL;
        if (SendMessageA(list, Q100_LVM_GETITEMRECT, (WPARAM) found, (LPARAM) &label) != 0) {
            MapWindowPoints(list, NULL, (POINT *) &label, 2);
            point = q100_centre(&label);
            under = WindowFromPoint(point);
            sent = probe_in_click(point.x, point.y);
            q100_park();
        }
    }
    probe_start("click");
    probe_str("f", q100_tag);
    probe_str("nm", name);
    probe_s32("i", found);
    probe_rect("lbl", &label);
    probe_point("pt", point.x, point.y);
    probe_u32("hit", (DWORD) (under != NULL && under == list));
    probe_u32("sent", (DWORD) sent);
    probe_end();
    q100_after_key = "click";
}

/* A list's dropped state first, waited for a few ticks; its picture only once it is down. */
static int q100_dropped_step(const Q100Step *step)
{
    HWND combo = q100_dlg != NULL ? GetDlgItem(q100_dlg, step->arg) : NULL;
    LRESULT dropped = combo != NULL ? SendMessageA(combo, CB_GETDROPPEDSTATE, 0, 0) : -1;
    LRESULT selected;
    HWND popup;
    RECT rect;

    if (dropped == 0 && q100_wait < Q100_DROP_TICKS) {
        q100_wait++;
        return 0;
    }
    popup = q100_find_top("ComboLBox", NULL);
    probe_zero(&rect, sizeof(rect));
    if (popup != NULL) {
        GetWindowRect(popup, &rect);
    }
    selected = combo != NULL ? SendMessageA(combo, CB_GETCURSEL, 0, 0) : -2;
    probe_start("drop");
    probe_str("f", q100_tag);
    probe_u32("id", step->arg);
    probe_s32("dr", (long) dropped);
    probe_u32("waited", q100_wait);
    probe_s32("sel", (long) selected);
    probe_rect("lb", &rect);
    probe_end();
    if (step->text != NULL) {
        if (dropped > 0) {
            probe_shot(step->text, 0);
        } else {
            probe_start("noshot");
            probe_str("f", q100_tag);
            probe_str("s", step->text);
            probe_end();
        }
    }
    return 1;
}

/* A click on an item of the dropped list, in the middle of its rectangle. */
static void q100_drop_pick(const Q100Step *step)
{
    HWND popup = q100_find_top("ComboLBox", NULL);
    HWND under = NULL;
    RECT rect;
    POINT point;
    LRESULT got = LB_ERR;
    int sent = 0;

    probe_zero(&rect, sizeof(rect));
    point.x = -1;
    point.y = -1;
    if (popup != NULL) {
        got = SendMessageA(popup, LB_GETITEMRECT, (WPARAM) step->arg, (LPARAM) &rect);
        if (got != LB_ERR) {
            MapWindowPoints(popup, NULL, (POINT *) &rect, 2);
            point = q100_centre(&rect);
            under = WindowFromPoint(point);
            sent = probe_in_click(point.x, point.y);
            q100_park();
        }
    }
    probe_start("dpick");
    probe_str("f", q100_tag);
    probe_u32("i", step->arg);
    probe_u32("lb", (DWORD) (popup != NULL));
    probe_rect("rc", &rect);
    probe_point("pt", point.x, point.y);
    probe_u32("hit", (DWORD) (under != NULL && under == popup));
    probe_u32("sent", (DWORD) sent);
    probe_end();
    q100_after_key = "dpick";
}

static void q100_poke(void)
{
    DWORD before = q100_ofn.nFilterIndex;

    q100_ofn.nFilterIndex = Q100_POKE;
    probe_start("poke");
    probe_str("f", q100_tag);
    probe_u32("was", before);
    probe_u32("now", q100_ofn.nFilterIndex);
    probe_end();
}

/*
 * CDM_ answers at their edges: the item ID list into no buffer, one a byte
 * short, one exactly and one a byte long; the spec into one byte; the file
 * path for names of 254 and 255 characters; a control hidden; the OK button's
 * text set in an Open box.
 */
static void q100_cdm_extra(void)
{
    static BYTE idl[512];
    static char path[600];
    static char spec[600];
    static const DWORD lengths[2] = {254, 255};
    LRESULT size = SendMessageA(q100_dlg, Q100_CDM_GETFOLDERIDLIST, 0, 0);
    LRESULT answer;
    long pass;
    DWORD index;
    DWORD changed;
    HWND label;
    HWND ok;

    probe_start("idl");
    probe_str("f", q100_tag);
    probe_s32("w", 0);
    probe_s32("r", (long) size);
    probe_end();
    for (pass = -1; pass <= 1 && size > 1 && size < (LRESULT) sizeof(idl); pass++) {
        for (index = 0; index < sizeof(idl); index++) {
            idl[index] = 0xA5;
        }
        answer = SendMessageA(q100_dlg, Q100_CDM_GETFOLDERIDLIST, (WPARAM) (size + pass),
                              (LPARAM) idl);
        changed = 0;
        for (index = 0; index < sizeof(idl); index++) {
            changed += idl[index] != 0xA5;
        }
        probe_start("idl");
        probe_str("f", q100_tag);
        probe_s32("w", (long) (size + pass));
        probe_s32("r", (long) answer);
        probe_u32("ch", changed);
        probe_end();
    }
    SendMessageA(q100_dlg, Q100_CDM_SETCONTROLTEXT, Q100_EDT1, (LPARAM) "A.TXT");
    spec[0] = 'Z';
    spec[1] = 'Z';
    answer = SendMessageA(q100_dlg, Q100_CDM_GETSPEC, 1, (LPARAM) spec);
    probe_start("spec1");
    probe_str("f", q100_tag);
    probe_s32("r", (long) answer);
    probe_hex("b0", (DWORD) (BYTE) spec[0]);
    probe_hex("b1", (DWORD) (BYTE) spec[1]);
    probe_end();
    for (pass = 0; pass < 2; pass++) {
        LRESULT spec_size;

        for (index = 0; index < lengths[pass]; index++) {
            q100_name_buffer[index] = 'L';
        }
        q100_name_buffer[lengths[pass]] = '\0';
        SendMessageA(q100_dlg, Q100_CDM_SETCONTROLTEXT, Q100_EDT1, (LPARAM) q100_name_buffer);
        path[0] = '\0';
        answer = SendMessageA(q100_dlg, Q100_CDM_GETFILEPATH, sizeof(path), (LPARAM) path);
        spec_size = SendMessageA(q100_dlg, Q100_CDM_GETSPEC, sizeof(spec), (LPARAM) spec);
        probe_start("lspec");
        probe_str("f", q100_tag);
        probe_u32("n", lengths[pass]);
        probe_s32("rp", (long) answer);
        probe_s32("rs", (long) spec_size);
        probe_u32("pl", (DWORD) lstrlenA(path));
        probe_u32("el", (DWORD) GetWindowTextLengthA(GetDlgItem(q100_dlg, Q100_EDT1)));
        probe_end();
    }
    SendMessageA(q100_dlg, Q100_CDM_SETCONTROLTEXT, Q100_EDT1, (LPARAM) "");
    answer = SendMessageA(q100_dlg, Q100_CDM_HIDECONTROL, Q100_STC3, 0);
    label = GetDlgItem(q100_dlg, Q100_STC3);
    probe_start("hide");
    probe_str("f", q100_tag);
    probe_u32("v", (DWORD) (label != NULL && IsWindowVisible(label)));
    probe_u32("e", (DWORD) (label != NULL && IsWindowEnabled(label)));
    probe_end();
    SendMessageA(q100_dlg, Q100_CDM_SETCONTROLTEXT, IDOK, (LPARAM) "Go");
    ok = GetDlgItem(q100_dlg, IDOK);
    path[0] = '\0';
    if (ok != NULL) {
        GetWindowTextA(ok, path, 64);
    }
    probe_start("okt");
    probe_str("f", q100_tag);
    probe_str("t", path);
    probe_end();
}

/* The toolbar's Create New Folder, as its click tells the box. */
static void q100_new_folder(void)
{
    HWND bar = q100_child_of_class(q100_dlg, "ToolbarWindow32");

    PostMessageA(q100_dlg, WM_COMMAND, (WPARAM) MAKELONG(Q100_TB_NEWFOLDER, BN_CLICKED),
                 (LPARAM) bar);
    q100_act("newfolder", bar != NULL);
}

/* The shell's list, then the label edit if one has the focus: its id, text and place. */
static void q100_list_step(void)
{
    static char text[64];
    char focus_class[16];
    char parent_class[24];
    HWND list = q100_list_view();
    HWND focus = GetFocus();
    HWND parent = focus != NULL ? GetParent(focus) : NULL;
    RECT rect;
    int label;

    focus_class[0] = '\0';
    parent_class[0] = '\0';
    text[0] = '\0';
    if (focus != NULL) {
        GetClassNameA(focus, focus_class, sizeof(focus_class));
    }
    if (parent != NULL) {
        GetClassNameA(parent, parent_class, sizeof(parent_class));
    }
    label = lstrcmpiA(focus_class, "Edit") == 0 && lstrcmpiA(parent_class, "SysListView32") == 0;
    probe_zero(&rect, sizeof(rect));
    if (label) {
        GetWindowTextA(focus, text, sizeof(text));
        GetWindowRect(focus, &rect);
        MapWindowPoints(NULL, parent, (POINT *) &rect, 2);
    }
    if (list != NULL) {
        q100_listview(q100_tag, list);
    }
    probe_start("lvt");
    probe_str("f", q100_tag);
    probe_u32("on", (DWORD) label);
    probe_s32("id", label ? (long) GetDlgCtrlID(focus) : -1);
    probe_rect("rc", &rect);
    probe_u32("disk", (DWORD) q100_exists(Q100_NEW_DIR));
    probe_str("t0", text);
    probe_end();
}

/* ---- the names, one at a time (Q100CNAM) ------------------------------------------------- */

static DWORD q100_name_count(void)
{
    return (DWORD) (sizeof(q100_name_marks) - 1) +
           (DWORD) (sizeof(q100_name_extras) / sizeof(q100_name_extras[0]));
}

/* The box's own words: its caption, and the static with the longest text split at its line. */
static void q100_name_box(HWND box)
{
    static char caption[64];
    static char text[300];
    static char best[300];
    HWND child;
    DWORD at;

    caption[0] = '\0';
    best[0] = '\0';
    GetWindowTextA(box, caption, sizeof(caption));
    for (child = GetWindow(box, GW_CHILD); child != NULL; child = GetWindow(child, GW_HWNDNEXT)) {
        if (q100_class_is(child, "Static")) {
            text[0] = '\0';
            GetWindowTextA(child, text, sizeof(text));
            if (lstrlenA(text) > lstrlenA(best)) {
                q100_copy(best, text, sizeof(best));
            }
        }
    }
    for (at = 0; best[at] != '\0' && best[at] != '\n' && best[at] != '\r'; at++) {
    }
    probe_start("nmb");
    probe_str("f", q100_tag);
    probe_u32("i", q100_name_at);
    probe_str("cap", caption);
    probe_u32("n", (DWORD) lstrlenA(best));
    if (best[at] != '\0') {
        best[at] = '\0';
        probe_str("p", best);
        at++;
        while (best[at] == '\n' || best[at] == '\r') {
            at++;
        }
        probe_str("w", best + at);
    } else {
        probe_str("p", best);
    }
    probe_end();
    q100_post_command(box, q100_safe_answer(box));
}

static void q100_name_line(const char *result)
{
    static char edit[264];
    static char folder[264];
    DWORD marks = (DWORD) (sizeof(q100_name_marks) - 1);
    HWND list = q100_list_view();
    LRESULT count = list != NULL ? SendMessageA(list, Q100_LVM_GETITEMCOUNT, 0, 0) : -1;

    edit[0] = '\0';
    GetDlgItemTextA(q100_dlg, Q100_EDT1, edit, sizeof(edit));
    q100_cdm(Q100_CDM_GETFOLDERPATH, folder, sizeof(folder));
    probe_start("nm");
    probe_str("f", q100_tag);
    probe_u32("i", q100_name_at);
    if (q100_name_at < marks) {
        probe_hex("c", (DWORD) (BYTE) q100_name_marks[q100_name_at]);
    } else {
        probe_str("x", q100_name_text);
    }
    probe_str("r", result);
    probe_u32("ok", q100_fileok_seen);
    probe_s32("lv", (long) count);
    probe_str("ed", edit);
    probe_u32("fo", (DWORD) lstrlenA(folder));
    probe_end();
}

static void q100_name_next(void)
{
    q100_name_at++;
    q100_name_round = 0;
    q100_name_waits = 0;
}

/*
 * One name a round: put in the edit by CDM_SETCONTROLTEXT and OKed; at the next
 * tick a box (read, then answered), CDN_FILEOK (refused by the hook) or neither
 * (a pattern or a place) is written down. Answers 1 once every name is done.
 */
static int q100_names_step(void)
{
    DWORD marks = (DWORD) (sizeof(q100_name_marks) - 1);
    HWND box;

    if (q100_name_at >= q100_name_count()) {
        return 1;
    }
    if (q100_name_round == 0) {
        if (q100_name_at < marks) {
            q100_name_text[0] = 'A';
            q100_name_text[1] = q100_name_marks[q100_name_at];
            q100_name_text[2] = 'B';
            q100_name_text[3] = '\0';
        } else {
            q100_copy(q100_name_text, q100_name_extras[q100_name_at - marks],
                      sizeof(q100_name_text));
        }
        q100_fileok_seen = 0;
        SendMessageA(q100_dlg, Q100_CDM_SETCONTROLTEXT, Q100_EDT1, (LPARAM) q100_name_text);
        q100_post_command(q100_dlg, IDOK);
        q100_name_round = 1;
        q100_name_waits = 0;
        return 0;
    }
    box = q100_find_dialog(q100_dlg);
    if (q100_name_round == 1) {
        if (box != NULL) {
            q100_name_line("box");
            q100_name_box(box);
            q100_name_round = 2;
            q100_name_waits = 0;
            return 0;
        }
        if (q100_fileok_seen == 0 && q100_name_waits < 1) {
            q100_name_waits++;
            return 0;
        }
        q100_name_line(q100_fileok_seen != 0 ? "ok" : "none");
        q100_name_next();
        return 0;
    }
    if (box != NULL && q100_name_waits < 3) {
        q100_name_waits++;
        return 0;
    }
    q100_name_next();
    return 0;
}

/* Whether the box made or removed a name in the fixture since the last look. */
static void q100_chg_step(const char *when)
{
    DWORD signalled = 2;

    if (q100_change != NULL) {
        signalled = WaitForSingleObject(q100_change, 0) == WAIT_OBJECT_0;
        if (signalled && q100_change_next_fn != NULL) {
            q100_change_next_fn(q100_change);
        }
    }
    probe_start("chg");
    probe_str("f", q100_tag);
    probe_str("w", when);
    probe_set("h", q100_change);
    probe_u32("sig", signalled);
    probe_end();
}

/* ---- the old box ------------------------------------------------------------------------- */

/* Its edit, its folder line, both combo boxes' choices, then both lists whole. */
static void q100_old_read(void)
{
    static char edit[264];
    static char folder[264];
    static char types[128];
    static char drives[128];
    HWND list1 = GetDlgItem(q100_dlg, Q100_LST1);
    HWND list2 = GetDlgItem(q100_dlg, Q100_LST2);

    edit[0] = '\0';
    folder[0] = '\0';
    types[0] = '\0';
    drives[0] = '\0';
    GetDlgItemTextA(q100_dlg, Q100_EDT1, edit, sizeof(edit));
    GetDlgItemTextA(q100_dlg, Q100_STC1, folder, sizeof(folder));
    GetDlgItemTextA(q100_dlg, Q100_CMB1, types, sizeof(types));
    GetDlgItemTextA(q100_dlg, Q100_CMB2, drives, sizeof(drives));
    probe_start("ocb");
    probe_str("f", q100_tag);
    probe_str("ed", edit);
    probe_str("st", folder);
    probe_end();
    probe_start("ocb2");
    probe_str("f", q100_tag);
    probe_str("t1", types);
    probe_str("t2", drives);
    probe_end();
    if (list1 != NULL) {
        q100_listbox(q100_tag, list1, 40);
    }
    if (list2 != NULL) {
        q100_listbox(q100_tag, list2, 24);
    }
}

static LRESULT q100_find_item(HWND list, const char *name)
{
    static char text[264];
    LRESULT count;
    LRESULT index;
    int pass;

    if (list == NULL) {
        return -1;
    }
    count = SendMessageA(list, LB_GETCOUNT, 0, 0);
    for (pass = 0; pass < 2; pass++) {
        for (index = 0; index < count; index++) {
            text[0] = '\0';
            if (SendMessageA(list, LB_GETTEXTLEN, (WPARAM) index, 0) < (LRESULT) sizeof(text)) {
                SendMessageA(list, LB_GETTEXT, (WPARAM) index, (LPARAM) text);
            }
            if ((pass == 0 ? lstrcmpA(text, name) : lstrcmpiA(text, name)) == 0) {
                return index;
            }
        }
    }
    return -1;
}

/* A block of @p dc read into q100_pixels as a 24-bit DIB, bottom row first. */
static int q100_grab(HDC dc, long x, long y, long w, long h)
{
    HDC memory = CreateCompatibleDC(dc);
    HBITMAP bitmap = CreateCompatibleBitmap(dc, (int) w, (int) h);
    BITMAPINFO info;
    HGDIOBJ old;
    int lines = 0;

    if (memory != NULL && bitmap != NULL) {
        old = SelectObject(memory, bitmap);
        BitBlt(memory, 0, 0, (int) w, (int) h, dc, (int) x, (int) y, SRCCOPY);
        SelectObject(memory, old);
        probe_zero(&info, sizeof(info));
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = w;
        info.bmiHeader.biHeight = h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 24;
        info.bmiHeader.biCompression = BI_RGB;
        lines = GetDIBits(memory, bitmap, 0, (UINT) h, q100_pixels, &info, DIB_RGB_COLORS);
    }
    if (bitmap != NULL) {
        DeleteObject(bitmap);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    return lines == (int) h;
}

static DWORD q100_pixel(long w, long h, long x, long y)
{
    DWORD stride = ((DWORD) w * 3 + 3) & ~3UL;
    const BYTE *at = q100_pixels + (DWORD) (h - 1 - y) * stride + (DWORD) x * 3;

    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16);
}

/*
 * The pixels of a grabbed block that differ from its top right corner: their
 * box's size, their count and a CRC of their places measured from that box,
 * so that the same text drawn anywhere gives the same CRC.
 */
static void q100_ink_measure(long w, long h, Q100Ink *ink)
{
    DWORD background = q100_pixel(w, h, w - 1, 0);
    long left = w;
    long top = h;
    long right = -1;
    long bottom = -1;
    long x;
    long y;

    ink->n = 0;
    ink->crc = 0;
    for (y = 0; y < h; y++) {
        for (x = 0; x < w; x++) {
            if (q100_pixel(w, h, x, y) != background) {
                left = x < left ? x : left;
                top = y < top ? y : top;
                right = x > right ? x : right;
                bottom = y > bottom ? y : bottom;
                ink->n++;
            }
        }
    }
    ink->w = ink->n != 0 ? right - left + 1 : 0;
    ink->h = ink->n != 0 ? bottom - top + 1 : 0;
    for (y = top; ink->n != 0 && y <= bottom; y++) {
        for (x = left; x <= right; x++) {
            if (q100_pixel(w, h, x, y) != background) {
                long at[2];

                at[0] = x - left;
                at[1] = y - top;
                ink->crc = probe_crc32(ink->crc, at, sizeof(at));
            }
        }
    }
}

/* A text drawn black on white in @p font, as a candidate for what the box drew. */
static void q100_render(HFONT font, const char *text, Q100Ink *ink)
{
    HDC screen = GetDC(NULL);
    HDC memory = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, Q100_INK_W, Q100_INK_H);
    BITMAPINFO info;
    RECT rect;
    HGDIOBJ old;
    HGDIOBJ old_font = NULL;
    int lines = 0;

    if (memory != NULL && bitmap != NULL) {
        old = SelectObject(memory, bitmap);
        if (font != NULL) {
            old_font = SelectObject(memory, font);
        }
        rect.left = 0;
        rect.top = 0;
        rect.right = Q100_INK_W;
        rect.bottom = Q100_INK_H;
        FillRect(memory, &rect, (HBRUSH) GetStockObject(WHITE_BRUSH));
        SetBkMode(memory, TRANSPARENT);
        SetTextColor(memory, RGB(0, 0, 0));
        TextOutA(memory, 4, 2, text, lstrlenA(text));
        if (old_font != NULL) {
            SelectObject(memory, old_font);
        }
        SelectObject(memory, old);
        probe_zero(&info, sizeof(info));
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = Q100_INK_W;
        info.bmiHeader.biHeight = Q100_INK_H;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 24;
        info.bmiHeader.biCompression = BI_RGB;
        lines = GetDIBits(memory, bitmap, 0, Q100_INK_H, q100_pixels, &info, DIB_RGB_COLORS);
    }
    if (bitmap != NULL) {
        DeleteObject(bitmap);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    ReleaseDC(NULL, screen);
    if (lines == Q100_INK_H) {
        q100_ink_measure(Q100_INK_W, Q100_INK_H, ink);
    } else {
        probe_zero(ink, sizeof(*ink));
    }
}

static void q100_ink_candidate(LRESULT index, const char *kind, const Q100Ink *ink)
{
    probe_start("inkc");
    probe_str("f", q100_tag);
    probe_s32("i", (long) index);
    probe_str("k", kind);
    probe_s32("w", ink->w);
    probe_s32("h", ink->h);
    probe_u32("n", ink->n);
    probe_hex("crc", ink->crc);
    probe_end();
}

static int q100_ink_same(const Q100Ink *a, const Q100Ink *b)
{
    return a->n != 0 && a->n == b->n && a->w == b->w && a->h == b->h && a->crc == b->crc;
}

/*
 * How lst1 drew a name (open_box.c:115): its ink on the screen, against the
 * name drawn as stored (s) and lowered in ASCII (l), in the list's own font;
 * m names the first that matches. An all-capitals long name has an alias and
 * no byte past 0x7F, which tells those two conditions apart.
 */
static void q100_ink_item(HWND list, const char *name)
{
    char lowered[64];
    Q100Ink seen;
    Q100Ink stored;
    Q100Ink lower;
    RECT rect;
    LRESULT index = q100_find_item(list, name);
    HFONT font;
    HDC dc;
    DWORD at;

    probe_zero(&seen, sizeof(seen));
    probe_zero(&rect, sizeof(rect));
    if (index >= 0) {
        SendMessageA(list, LB_SETTOPINDEX, (WPARAM) index, 0);
        UpdateWindow(list);
        if (SendMessageA(list, LB_GETITEMRECT, (WPARAM) index, (LPARAM) &rect) != LB_ERR &&
            rect.right > rect.left && rect.bottom > rect.top) {
            long w = rect.right - rect.left < Q100_INK_W ? rect.right - rect.left : Q100_INK_W;
            long h = rect.bottom - rect.top < Q100_INK_H ? rect.bottom - rect.top : Q100_INK_H;

            dc = GetDC(list);
            if (q100_grab(dc, rect.left, rect.top, w, h)) {
                q100_ink_measure(w, h, &seen);
            }
            ReleaseDC(list, dc);
        }
    }
    font = (HFONT) SendMessageA(list, WM_GETFONT, 0, 0);
    q100_copy(lowered, name, sizeof(lowered));
    for (at = 0; lowered[at] != '\0'; at++) {
        if (lowered[at] >= 'A' && lowered[at] <= 'Z') {
            lowered[at] = (char) (lowered[at] - 'A' + 'a');
        }
    }
    q100_render(font, name, &stored);
    q100_render(font, lowered, &lower);
    probe_start("ink");
    probe_str("f", q100_tag);
    probe_s32("i", (long) index);
    probe_short_text("t", name);
    probe_s32("y", rect.top);
    probe_s32("w", seen.w);
    probe_u32("n", seen.n);
    probe_hex("crc", seen.crc);
    probe_str("m", q100_ink_same(&seen, &stored) ? "s" : q100_ink_same(&seen, &lower) ? "l" : "-");
    probe_end();
    q100_ink_candidate(index, "s", &stored);
    q100_ink_candidate(index, "l", &lower);
}

static void q100_ink(void)
{
    HWND list = GetDlgItem(q100_dlg, Q100_LST1);
    DWORD index;

    if (list == NULL) {
        q100_act("nolst1", 0);
        return;
    }
    UpdateWindow(q100_dlg);
    for (index = 0; index < sizeof(q100_ink_names) / sizeof(q100_ink_names[0]); index++) {
        q100_ink_item(list, q100_ink_names[index]);
    }
    SendMessageA(list, LB_SETTOPINDEX, 0, 0);
    UpdateWindow(list);
}

/* An item of lst1 brought into view; its rectangle on the screen, or an empty one. */
static LRESULT q100_lst1_item(const char *name, RECT *rect)
{
    HWND list = GetDlgItem(q100_dlg, Q100_LST1);
    LRESULT index = q100_find_item(list, name);

    probe_zero(rect, sizeof(*rect));
    if (index >= 0) {
        SendMessageA(list, LB_SETTOPINDEX, (WPARAM) index, 0);
        UpdateWindow(list);
        if (SendMessageA(list, LB_GETITEMRECT, (WPARAM) index, (LPARAM) rect) != LB_ERR) {
            MapWindowPoints(list, NULL, (POINT *) rect, 2);
        } else {
            probe_zero(rect, sizeof(*rect));
        }
    }
    return index;
}

static void q100_lb_click(const char *name)
{
    RECT rect;
    POINT point;
    LRESULT index = q100_lst1_item(name, &rect);
    int sent = 0;

    point = q100_centre(&rect);
    if (index >= 0 && rect.right > rect.left) {
        sent = probe_in_click(point.x, point.y);
        q100_park();
    }
    probe_start("click");
    probe_str("f", q100_tag);
    probe_short_text("nm", name);
    probe_s32("i", (long) index);
    probe_rect("lbl", &rect);
    probe_point("pt", point.x, point.y);
    probe_u32("sent", (DWORD) sent);
    probe_end();
    q100_after_key = "lbclick";
}

/* Two files of lst1 picked as a person picks them: a click, then Ctrl held and a click. */
static void q100_multi_click(const Q100Step *step)
{
    RECT first;
    RECT second;
    POINT one;
    POINT two;
    LRESULT index1 = q100_lst1_item(step->text, &first);
    LRESULT index2;
    int sent1 = 0;
    int sent2 = 0;

    one = q100_centre(&first);
    if (index1 >= 0 && first.right > first.left) {
        sent1 = probe_in_click(one.x, one.y);
    }
    index2 = q100_lst1_item(step->text2, &second);
    two = q100_centre(&second);
    if (index2 >= 0 && second.right > second.left && probe_in_key_down(VK_CONTROL)) {
        sent2 = probe_in_click(two.x, two.y);
        probe_in_key_up(VK_CONTROL);
    }
    q100_park();
    probe_start("mclick");
    probe_str("f", q100_tag);
    probe_s32("i1", (long) index1);
    probe_s32("i2", (long) index2);
    probe_point("p1", one.x, one.y);
    probe_point("p2", two.x, two.y);
    probe_u32("s1", (DWORD) sent1);
    probe_u32("s2", (DWORD) sent2);
    probe_end();
    q100_after_key = "mclick";
}

/* ---- the Color and Font boxes ------------------------------------------------------------ */

static void q100_set_text(const Q100Step *step)
{
    BOOL set = SetDlgItemTextA(q100_dlg, step->arg, step->text);

    probe_start("set");
    probe_str("f", q100_tag);
    probe_u32("id", step->arg);
    probe_str("t", step->text);
    probe_u32("r", (DWORD) (set != 0));
    probe_end();
}

/* A combo box's item by its text, then the notice a person's choice would send. */
static void q100_combo_choose(const Q100Step *step)
{
    static char text[64];
    HWND combo = GetDlgItem(q100_dlg, step->arg);
    LRESULT chosen = -2;

    if (combo != NULL) {
        chosen = SendMessageA(combo, CB_SELECTSTRING, (WPARAM) -1, (LPARAM) step->text);
        SendMessageA(q100_dlg, WM_COMMAND, (WPARAM) MAKELONG(step->arg, Q100_CBN_SELCHANGE),
                     (LPARAM) combo);
    }
    text[0] = '\0';
    GetDlgItemTextA(q100_dlg, step->arg, text, sizeof(text));
    probe_start("cbs");
    probe_str("f", q100_tag);
    probe_u32("id", step->arg);
    probe_str("t", step->text);
    probe_s32("r", (long) chosen);
    probe_str("now", text);
    probe_end();
}

/* The face chosen: its styles, its sizes and the words under the sample (stc6, font.c:17). */
static void q100_desc_step(const char *label)
{
    static char text[300];
    HWND styles = GetDlgItem(q100_dlg, Q100_CF_STYLE);
    HWND sizes = GetDlgItem(q100_dlg, Q100_CF_SIZE);

    text[0] = '\0';
    GetDlgItemTextA(q100_dlg, Q100_CF_DESCRIPTION, text, sizeof(text));
    probe_start("desc");
    probe_str("f", q100_tag);
    probe_str("k", label);
    q100_text_fields(text, 1);
    probe_end();
    q100_text_rest(q100_tag, 8, 0, text);
    if (styles != NULL) {
        q100_combo_items(q100_tag, styles, 8);
    }
    if (sizes != NULL) {
        q100_combo_items(q100_tag, sizes, 24);
    }
}

/* The Font box's lists' field and row heights against its own font's (font.c:62). */
static void q100_item_heights(void)
{
    static const WORD ids[3] = {Q100_CF_FACE, Q100_CF_STYLE, Q100_CF_SIZE};
    HFONT font = (HFONT) SendMessageA(q100_dlg, WM_GETFONT, 0, 0);
    HDC dc = GetDC(q100_dlg);
    HGDIOBJ old = NULL;
    TEXTMETRICA metrics;
    LOGFONTA logical;
    int have = 0;
    DWORD index;

    probe_zero(&metrics, sizeof(metrics));
    probe_zero(&logical, sizeof(logical));
    if (dc != NULL) {
        if (font != NULL) {
            old = SelectObject(dc, font);
        }
        have = GetTextMetricsA(dc, &metrics);
        if (old != NULL) {
            SelectObject(dc, old);
        }
        ReleaseDC(q100_dlg, dc);
    }
    if (font != NULL) {
        GetObjectA(font, sizeof(logical), &logical);
    }
    probe_start("kfont");
    probe_str("f", q100_tag);
    probe_set("font", font);
    probe_u32("ok", (DWORD) (have != 0));
    probe_s32("th", metrics.tmHeight);
    probe_s32("lh", logical.lfHeight);
    probe_str("face", logical.lfFaceName);
    probe_end();
    for (index = 0; index < 3; index++) {
        HWND combo = GetDlgItem(q100_dlg, ids[index]);

        probe_start("kih");
        probe_str("f", q100_tag);
        probe_u32("id", ids[index]);
        probe_u32("ok", (DWORD) (combo != NULL));
        if (combo != NULL) {
            probe_hex("st", (DWORD) GetWindowLongA(combo, GWL_STYLE));
            probe_s32("eh", (long) SendMessageA(combo, CB_GETITEMHEIGHT, (WPARAM) -1, 0));
            probe_s32("ih", (long) SendMessageA(combo, CB_GETITEMHEIGHT, 0, 0));
            probe_s32("n", (long) SendMessageA(combo, CB_GETCOUNT, 0, 0));
        }
        probe_end();
    }
}

/* ---- the step machine -------------------------------------------------------------------- */

static int q100_ready_step(const Q100Step *step)
{
    if (q100_dlg == NULL) {
        q100_dlg = q100_find_dialog(NULL);
    }
    if (q100_dlg != NULL && IsWindowVisible(q100_dlg) &&
        (!q100_expect_init || q100_initdone || q100_wait > Q100_INIT_TICKS)) {
        probe_name_window(q100_dlg, "dlg");
        if (step->arg != 0) {
            q100_top = q100_dlg;
            q100_dialog_head(q100_tag, q100_dlg);
        } else {
            q100_capture(q100_tag, q100_dlg, q100_full);
        }
        if (q100_shot_name != NULL) {
            probe_shot(q100_shot_name, 0);
        }
        return 1;
    }
    q100_wait++;
    if (q100_wait > Q100_READY_TICKS) {
        HWND any = q100_find_dialog(NULL);

        probe_start("noready");
        probe_str("f", q100_tag);
        probe_set("dlg", q100_dlg);
        probe_set("any", any);
        probe_end();
        if (any != NULL) {
            q100_post_command(any, IDCANCEL);
        }
        q100_done = 1;
    }
    return 0;
}

static void q100_end_step(void)
{
    if (q100_dlg == NULL || !IsWindow(q100_dlg) || !IsWindowVisible(q100_dlg)) {
        q100_done = 1;
        return;
    }
    q100_wait++;
    if (q100_wait == Q100_END_TICKS) {
        probe_start("endcancel");
        probe_str("f", q100_tag);
        probe_end();
        q100_post_command(q100_dlg, IDCANCEL);
    }
    if (q100_wait > 2 * Q100_END_TICKS) {
        q100_done = 1;
    }
}

static int q100_do_step(const Q100Step *step)
{
    long result;

    switch (step->op) {
        case Q100_OP_READY:
            return q100_ready_step(step);

        case Q100_OP_CDM:
            q100_cdm_lines();
            return 1;

        case Q100_OP_NAME:
            q100_copy(q100_name_buffer, step->text, sizeof(q100_name_buffer));
            result = (long) SendMessageA(q100_dlg, Q100_CDM_SETCONTROLTEXT, Q100_EDT1,
                                         (LPARAM) q100_name_buffer);
            probe_start("name");
            probe_str("f", q100_tag);
            probe_s32("r", result != 0);
            probe_str("t", step->text);
            probe_end();
            return 1;

        case Q100_OP_OK:
            q100_post_command(q100_dlg, IDOK);
            q100_act("ok", 0);
            return 1;

        case Q100_OP_CANCEL:
            q100_post_command(q100_dlg, IDCANCEL);
            q100_act("cancel", 0);
            return 1;

        case Q100_OP_BOX:
            return q100_box_step(step);

        case Q100_OP_SHOT:
            probe_shot(step->text, 0);
            return 1;

        case Q100_OP_STATE:
            q100_state();
            return 1;

        case Q100_OP_WAIT:
            return 1;

        case Q100_OP_KEY:
            q100_key_step(step);
            return 1;

        case Q100_OP_TYPE:
            q100_type_step(step->text);
            return 1;

        case Q100_OP_ESCEDIT:
            q100_escape_edit();
            return 1;

        case Q100_OP_ESCDROP:
            q100_escape_drop();
            return 1;

        case Q100_OP_EDIT:
            q100_edit_step(step->text);
            return 1;

        case Q100_OP_CLICK:
            q100_click_item(step->text);
            return 1;

        case Q100_OP_DROPPED:
            return q100_dropped_step(step);

        case Q100_OP_DPICK:
            q100_drop_pick(step);
            return 1;

        case Q100_OP_POKE:
            q100_poke();
            return 1;

        case Q100_OP_CDMX:
            q100_cdm_extra();
            return 1;

        case Q100_OP_NEWFOLDER:
            q100_new_folder();
            return 1;

        case Q100_OP_LIST:
            q100_list_step();
            return 1;

        case Q100_OP_NAMES:
            return q100_names_step();

        case Q100_OP_CHG:
            q100_chg_step(step->text);
            return 1;

        case Q100_OP_OLDREAD:
            q100_old_read();
            return 1;

        case Q100_OP_INK:
            q100_ink();
            return 1;

        case Q100_OP_LBCLICK:
            q100_lb_click(step->text);
            return 1;

        case Q100_OP_MCLICK:
            q100_multi_click(step);
            return 1;

        case Q100_OP_COMMAND:
            q100_post_command(q100_dlg, step->arg);
            probe_start("cmd");
            probe_str("f", q100_tag);
            probe_u32("id", step->arg);
            probe_end();
            return 1;

        case Q100_OP_SETTEXT:
            q100_set_text(step);
            return 1;

        case Q100_OP_CBSEL:
            q100_combo_choose(step);
            return 1;

        case Q100_OP_COMBO:
            if (GetDlgItem(q100_dlg, step->arg) != NULL) {
                q100_combo_items(q100_tag, GetDlgItem(q100_dlg, step->arg), 40);
            }
            return 1;

        case Q100_OP_DESC:
            q100_desc_step(step->text);
            return 1;

        case Q100_OP_ITEMH:
            q100_item_heights();
            return 1;

        default:
            return 1;
    }
}

/* Steps that wait for a box of their own: the stray reader must leave it to them. */
static int q100_waits_for_box(BYTE op)
{
    return op == Q100_OP_READY || op == Q100_OP_BOX || op == Q100_OP_WAIT ||
           op == Q100_OP_NAMES || op == Q100_OP_DROPPED;
}

static void q100_tick(void)
{
    const Q100Step *step;
    int advance;

    if (q100_in_tick || q100_done || q100_steps == NULL) {
        return;
    }
    q100_in_tick = 1;
    q100_ticks++;
    if (q100_after_key != NULL) {
        q100_now_lines(q100_after_key);
        q100_after_key = NULL;
    }
    step = &q100_steps[q100_step];
    if (!q100_waits_for_box(step->op) && q100_stray_box()) {
        /* A box raised after the last step is answered too, before the end waits on the box. */
        advance = 0;
    } else if (step->op == Q100_OP_END) {
        q100_end_step();
        advance = 0;
    } else {
        advance = q100_do_step(step);
    }
    if (advance) {
        q100_step++;
        q100_wait = 0;
    }
    q100_in_tick = 0;
}

/* It answers an int, as the 1994 headers' TIMERPROC has it; nothing reads it. */
static int CALLBACK q100_tick_proc(HWND window, UINT message, UINT id, DWORD time)
{
    (void) window;
    (void) message;
    (void) id;
    (void) time;
    q100_proc_ticks++;
    q100_tick();
    return 0;
}

static DWORD q100_step_count(const Q100Step *steps)
{
    DWORD count = 0;

    while (steps[count].op != Q100_OP_END) {
        count++;
    }
    return count;
}

/* ---- the fixtures, the Recent folder and the RecentDocs key ------------------------------ */

/*
 * Everything in a folder, one level of folders deep. The names are gathered
 * first and the search closed, so that nothing is deleted under a search.
 */
static void q100_wipe_dir(const char *directory, DWORD depth)
{
    static char names[2][48][64];
    static BYTE folders[2][48];
    char pattern[MAX_PATH];
    char path[MAX_PATH];
    HANDLE search;
    BOOL more;
    DWORD count = 0;
    DWORD index;

    if (depth > 1) {
        return;
    }
    lstrcpyA(pattern, directory);
    lstrcatA(pattern, "\\*.*");
    search = FindFirstFileA(pattern, &q100_found);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    for (more = TRUE; more && count < 48; more = FindNextFileA(search, &q100_found)) {
        if (lstrcmpA(q100_found.cFileName, ".") == 0 || lstrcmpA(q100_found.cFileName, "..") == 0 ||
            lstrlenA(q100_found.cFileName) >= 64) {
            continue;
        }
        lstrcpyA(names[depth][count], q100_found.cFileName);
        folders[depth][count] = (q100_found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        count++;
    }
    FindClose(search);
    for (index = 0; index < count; index++) {
        lstrcpyA(path, directory);
        lstrcatA(path, "\\");
        lstrcatA(path, names[depth][index]);
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        if (folders[depth][index]) {
            q100_wipe_dir(path, depth + 1);
            RemoveDirectoryA(path);
        } else {
            DeleteFileA(path);
        }
    }
}

/* A fixture folder made afresh: its folders (one hidden), then its files of six bytes each. */
static void q100_fixture_make(const char *directory, const char *const *folders,
                              DWORD folder_count, const char *const *files, DWORD count)
{
    static const char content[] = "Q100\r\n";
    DWORD index;
    DWORD made = 0;
    DWORD dirs = 0;

    q100_wipe_dir(directory, 0);
    RemoveDirectoryA(directory);
    CreateDirectoryA(directory, NULL);
    for (index = 0; index < folder_count; index++) {
        dirs += CreateDirectoryA(folders[index], NULL) != 0;
        if (lstrcmpiA(folders[index], Q100_HIDDEN_DIR) == 0) {
            SetFileAttributesA(folders[index], FILE_ATTRIBUTE_HIDDEN);
        }
    }
    for (index = 0; index < count; index++) {
        HANDLE file = CreateFileA(files[index], GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, NULL);
        DWORD written = 0;

        if (file != INVALID_HANDLE_VALUE) {
            if (WriteFile(file, content, sizeof(content) - 1, &written, NULL) &&
                written == sizeof(content) - 1) {
                made++;
            }
            CloseHandle(file);
        }
    }
    probe_start("fix");
    probe_str("d", directory);
    probe_u32("made", made);
    probe_u32("of", count);
    probe_u32("dirs", dirs);
    probe_u32("ex", (DWORD) q100_exists(directory));
    probe_end();
}

static int q100_fixture_wipe(const char *directory)
{
    BOOL gone;

    q100_wipe_dir(directory, 0);
    SetFileAttributesA(directory, FILE_ATTRIBUTE_NORMAL);
    gone = RemoveDirectoryA(directory);
    probe_start("fixgone");
    probe_str("d", directory);
    probe_u32("r", (DWORD) (gone != 0));
    probe_u32("left", (DWORD) q100_exists(directory));
    probe_end();
    return !q100_exists(directory);
}

static int q100_recent_known(const char *name)
{
    DWORD index;

    for (index = 0; index < q100_recent_count; index++) {
        if (lstrcmpiA(q100_recent_names[index], name) == 0) {
            return 1;
        }
    }
    return 0;
}

static void q100_recent_snapshot(void)
{
    char pattern[MAX_PATH];
    HANDLE search;
    BOOL more;

    q100_recent_count = 0;
    q100_recent_over = 0;
    q100_recent_dir[0] = '\0';
    GetWindowsDirectoryA(q100_recent_dir, MAX_PATH - 16);
    lstrcatA(q100_recent_dir, "\\Recent");
    lstrcpyA(pattern, q100_recent_dir);
    lstrcatA(pattern, "\\*.*");
    search = FindFirstFileA(pattern, &q100_found);
    if (search != INVALID_HANDLE_VALUE) {
        for (more = TRUE; more; more = FindNextFileA(search, &q100_found)) {
            if ((q100_found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                continue;
            }
            if (q100_recent_count < 64 && lstrlenA(q100_found.cFileName) < 64) {
                lstrcpyA(q100_recent_names[q100_recent_count], q100_found.cFileName);
                q100_recent_count++;
            } else {
                q100_recent_over = 1;
            }
        }
        FindClose(search);
    }
    probe_start("recent");
    probe_u32("n", q100_recent_count);
    probe_u32("over", (DWORD) q100_recent_over);
    probe_end();
}

/*
 * Shortcuts new in Recent since the start: listed, and deleted unless the list
 * overflowed. Answers how many new ones are left.
 */
static DWORD q100_recent_check(const char *tag)
{
    static char gone[8][64];
    char pattern[MAX_PATH];
    char path[MAX_PATH];
    HANDLE search;
    BOOL more;
    DWORD count = 0;
    DWORD left = 0;
    DWORD index;

    lstrcpyA(pattern, q100_recent_dir);
    lstrcatA(pattern, "\\*.*");
    search = FindFirstFileA(pattern, &q100_found);
    if (search != INVALID_HANDLE_VALUE) {
        for (more = TRUE; more; more = FindNextFileA(search, &q100_found)) {
            if ((q100_found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ||
                q100_recent_known(q100_found.cFileName)) {
                continue;
            }
            if (count < 8 && lstrlenA(q100_found.cFileName) < 64) {
                lstrcpyA(gone[count], q100_found.cFileName);
                count++;
            } else {
                left++;
            }
        }
        FindClose(search);
    }
    for (index = 0; index < count; index++) {
        BOOL deleted = FALSE;

        if (!q100_recent_over) {
            lstrcpyA(path, q100_recent_dir);
            lstrcatA(path, "\\");
            lstrcatA(path, gone[index]);
            SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
            deleted = DeleteFileA(path);
        }
        if (!deleted) {
            left++;
        }
        probe_start("rec");
        probe_str("f", tag);
        probe_u32("del", (DWORD) (deleted != 0));
        q100_text_fields(gone[index], 1);
        probe_end();
    }
    return left;
}

static void q100_keep_snapshot(Q100Keep *keep)
{
    HKEY key;
    DWORD index;

    keep->count = 0;
    keep->over = 0;
    keep->had = RegOpenKeyExA(keep->root, keep->path, 0, KEY_READ, &key) == ERROR_SUCCESS;
    if (keep->had) {
        for (index = 0;; index++) {
            Q100Value *value;
            DWORD name_size;
            LONG status;

            if (keep->count >= keep->capacity) {
                keep->over = 1;
                break;
            }
            value = &keep->values[keep->count];
            name_size = sizeof(value->name);
            value->size = sizeof(value->data);
            status = RegEnumValueA(key, index, value->name, &name_size, NULL, &value->type,
                                   value->data, &value->size);
            if (status == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (status != ERROR_SUCCESS) {
                keep->over = 1;
                break;
            }
            keep->count++;
        }
        RegCloseKey(key);
    }
    probe_start("docs");
    probe_str("f", "start");
    probe_str("k", keep->tag);
    probe_u32("had", (DWORD) keep->had);
    probe_u32("n", keep->count);
    probe_u32("over", (DWORD) keep->over);
    probe_end();
}

static const Q100Value *q100_keep_find(const Q100Keep *keep, const char *name)
{
    DWORD index;

    for (index = 0; index < keep->count; index++) {
        if (lstrcmpiA(keep->values[index].name, name) == 0) {
            return &keep->values[index];
        }
    }
    return NULL;
}

/*
 * The key as it was found: values added go, values changed are written back.
 * Answers 1 when nothing differed or all of it was put back.
 */
static int q100_keep_restore(Q100Keep *keep, const char *tag)
{
    static char names[16][Q100_KEEP_NAME];
    static BYTE data[Q100_KEEP_DATA];
    HKEY key;
    DWORD added = 0;
    DWORD changed = 0;
    DWORD index;

    if (keep->over) {
        return 0;
    }
    if (RegOpenKeyExA(keep->root, keep->path, 0, KEY_ALL_ACCESS, &key) != ERROR_SUCCESS) {
        return !keep->had;
    }
    if (!keep->had) {
        LONG deleted;

        RegCloseKey(key);
        deleted = RegDeleteKeyA(keep->root, keep->path);
        probe_start("docs");
        probe_str("f", tag);
        probe_str("k", keep->tag);
        probe_u32("made", 1);
        probe_u32("del", (DWORD) (deleted == ERROR_SUCCESS));
        probe_end();
        return deleted == ERROR_SUCCESS;
    }
    for (index = 0; added < 16; index++) {
        DWORD name_size = Q100_KEEP_NAME;
        DWORD type;
        DWORD size = sizeof(data);

        if (RegEnumValueA(key, index, names[added], &name_size, NULL, &type, data, &size) !=
            ERROR_SUCCESS) {
            break;
        }
        if (q100_keep_find(keep, names[added]) == NULL) {
            added++;
        }
    }
    for (index = 0; index < added; index++) {
        RegDeleteValueA(key, names[index]);
    }
    for (index = 0; index < keep->count; index++) {
        const Q100Value *value = &keep->values[index];
        DWORD type = 0;
        DWORD size = sizeof(data);
        DWORD at;
        int same;

        same = RegQueryValueExA(key, (LPSTR) value->name, NULL, &type, data, &size) ==
                   ERROR_SUCCESS &&
               type == value->type && size == value->size;
        for (at = 0; same && at < size; at++) {
            same = data[at] == value->data[at];
        }
        if (!same) {
            RegSetValueExA(key, value->name, 0, value->type, value->data, value->size);
            changed++;
        }
    }
    RegCloseKey(key);
    if (added != 0 || changed != 0) {
        probe_start("docs");
        probe_str("f", tag);
        probe_str("k", keep->tag);
        probe_u32("added", added);
        probe_u32("chg", changed);
        probe_end();
    }
    return 1;
}

/* What a case may leave (Create New Folder's folder), removed so that later lists stay alike. */
static void q100_leftovers(const char *tag)
{
    DWORD index;

    for (index = 0; index < sizeof(q100_leftover_files) / sizeof(q100_leftover_files[0]);
         index++) {
        DWORD attributes = GetFileAttributesA(q100_leftover_files[index]);

        if (attributes != 0xFFFFFFFFUL) {
            BOOL gone;

            SetFileAttributesA(q100_leftover_files[index], FILE_ATTRIBUTE_NORMAL);
            if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                gone = RemoveDirectoryA(q100_leftover_files[index]);
            } else {
                gone = DeleteFileA(q100_leftover_files[index]);
            }
            probe_start("leftover");
            probe_str("f", tag);
            probe_u32("i", index);
            probe_u32("del", (DWORD) (gone != 0));
            probe_end();
        }
    }
}

/* ---- dialog templates, made here ---------------------------------------------------------- */

static void q100_tpl_word(WORD value)
{
    if (q100_template_used < sizeof(q100_template_store) / sizeof(q100_template_store[0])) {
        q100_template_store[q100_template_used] = value;
        q100_template_used++;
    }
}

static void q100_tpl_dword(DWORD value)
{
    q100_tpl_word(LOWORD(value));
    q100_tpl_word(HIWORD(value));
}

static void q100_tpl_wide(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        q100_tpl_word((WORD) (BYTE) text[index]);
    }
    q100_tpl_word(0);
}

/* A DLGTEMPLATE in the given font, the items DWORD-aligned, in a fixed block. */
static HGLOBAL q100_template(DWORD style, short x, short y, short cx, short cy, const char *title,
                             WORD points, const char *face, const Q100Item *items, DWORD count)
{
    HGLOBAL block;
    DWORD index;

    q100_template_used = 0;
    q100_tpl_dword(style);
    q100_tpl_dword(0);
    q100_tpl_word((WORD) count);
    q100_tpl_word((WORD) x);
    q100_tpl_word((WORD) y);
    q100_tpl_word((WORD) cx);
    q100_tpl_word((WORD) cy);
    q100_tpl_word(0);
    q100_tpl_word(0);
    q100_tpl_wide(title);
    q100_tpl_word(points);
    q100_tpl_wide(face);
    for (index = 0; index < count; index++) {
        if ((q100_template_used & 1) != 0) {
            q100_tpl_word(0);
        }
        q100_tpl_dword(items[index].style);
        q100_tpl_dword(0);
        q100_tpl_word((WORD) items[index].x);
        q100_tpl_word((WORD) items[index].y);
        q100_tpl_word((WORD) items[index].cx);
        q100_tpl_word((WORD) items[index].cy);
        q100_tpl_word(items[index].id);
        q100_tpl_word(0xFFFF);
        q100_tpl_word(items[index].atom);
        q100_tpl_wide(items[index].text);
        q100_tpl_word(0);
    }
    block = GlobalAlloc(GMEM_FIXED, q100_template_used * 2 + 4);
    if (block != NULL) {
        BYTE *to = (BYTE *) block;
        const BYTE *from = (const BYTE *) q100_template_store;

        for (index = 0; index < q100_template_used * 2; index++) {
            to[index] = from[index];
        }
    }
    probe_start("tpl");
    probe_str("f", q100_tag);
    probe_u32("items", count);
    probe_u32("bytes", q100_template_used * 2);
    probe_u32("full", (DWORD) (q100_template_used >= sizeof(q100_template_store) / 2));
    probe_set("block", block);
    probe_end();
    return block;
}

/*
 * The Open box's child template with stc32 away from its corner (explorer.c:2708):
 * a control left of it, one above it, one right of it, one below it and one past
 * both, so that each of COMDLG32's moves shows.
 */
static const Q100Item q100_stc32_items[] = {
    {0x48020000UL, 20, 16, 200, 110, Q100_STC32, Q100_ATOM_STATIC, ""},
    {0x50010000UL, 226, 20, 40, 14, 3001, Q100_ATOM_BUTTON, "Right"},
    {0x50020000UL, 24, 130, 60, 8, 3002, Q100_ATOM_STATIC, "Below"},
    {0x50020000UL, 226, 130, 40, 8, 3003, Q100_ATOM_STATIC, "Both"},
    {0x50020000UL, 2, 40, 16, 8, 3004, Q100_ATOM_STATIC, "Left"},
    {0x50020000UL, 60, 2, 60, 8, 3005, Q100_ATOM_STATIC, "Above"},
};

static HGLOBAL q100_child_template(int child)
{
    /*
     * Without WS_CHILD (WS_POPUP in its place) the box must refuse it with
     * CDERR_DIALOGFAILURE.
     */
    DWORD style = child ? Q100_CHILD_STYLE : 0x94000444UL;

    return q100_template(style, 0, 0, 270, 142, "", 8, "MS Shell Dlg", q100_stc32_items,
                         sizeof(q100_stc32_items) / sizeof(q100_stc32_items[0]));
}

static const Q100Item q100_plain_items[] = {
    {0x50810080UL, 10, 10, 80, 12, 101, Q100_ATOM_EDIT, ""},
    {0x50010001UL, 100, 10, 40, 14, IDOK, Q100_ATOM_BUTTON, "OK"},
    {0x50010000UL, 100, 30, 40, 14, IDCANCEL, Q100_ATOM_BUTTON, "Cancel"},
};

static const Q100Item q100_pull_items[] = {
    {0x50010001UL, 10, 10, 40, 14, IDOK, Q100_ATOM_BUTTON, "OK"},
};

/*
 * Windows 3.1's FORMATDLGORD31 as the SDK's FONT.DLG has it, with Windows 95's
 * Script list (stc7, cmb5) beside it, in Small Fonts 6, whose rows are lower
 * than the 12 pixels of the tick and the TrueType mark beside a family.
 */
static const Q100Item q100_font_items[] = {
    {0x50020000UL, 6, 3, 40, 9, 0x0440, Q100_ATOM_STATIC, "&Font:"},
    {0x50210B51UL, 6, 13, 94, 54, 0x0470, Q100_ATOM_COMBOBOX, ""},
    {0x50020000UL, 108, 3, 44, 9, 0x0441, Q100_ATOM_STATIC, "Font St&yle:"},
    {0x50210801UL, 108, 13, 64, 54, 0x0471, Q100_ATOM_COMBOBOX, ""},
    {0x50020000UL, 179, 3, 30, 9, 0x0442, Q100_ATOM_STATIC, "&Size:"},
    {0x50210B11UL, 179, 13, 32, 54, 0x0472, Q100_ATOM_COMBOBOX, ""},
    {0x50030001UL, 218, 6, 40, 14, IDOK, Q100_ATOM_BUTTON, "OK"},
    {0x50030000UL, 218, 23, 40, 14, IDCANCEL, Q100_ATOM_BUTTON, "Cancel"},
    {0x50030000UL, 218, 40, 40, 14, 0x0402, Q100_ATOM_BUTTON, "&Apply"},
    {0x50030000UL, 218, 57, 40, 14, Q100_PSH_HELP, Q100_ATOM_BUTTON, "&Help"},
    {0x50020007UL, 6, 72, 84, 34, 0x0430, Q100_ATOM_BUTTON, "Effects"},
    {0x50010003UL, 10, 82, 49, 10, 0x0410, Q100_ATOM_BUTTON, "Stri&keout"},
    {0x50000003UL, 10, 94, 51, 10, 0x0411, Q100_ATOM_BUTTON, "&Underline"},
    {0x50020000UL, 6, 110, 30, 9, 0x0443, Q100_ATOM_STATIC, "&Color:"},
    {0x50A10253UL, 6, 120, 84, 100, 0x0473, Q100_ATOM_COMBOBOX, ""},
    {0x50020007UL, 98, 72, 160, 49, 0x0431, Q100_ATOM_BUTTON, "Sample"},
    {0x40020081UL, 104, 81, 149, 37, 0x0444, Q100_ATOM_STATIC, "AaBbYyZz"},
    {0x50020000UL, 98, 124, 40, 9, 0x0446, Q100_ATOM_STATIC, "Sc&ript:"},
    {0x50A10253UL, 98, 134, 100, 60, 0x0474, Q100_ATOM_COMBOBOX, ""},
    {0x50000081UL, 6, 150, 252, 20, 0x0445, Q100_ATOM_STATIC, ""},
};

static HGLOBAL q100_font_template(void)
{
    return q100_template(Q100_PLAIN_STYLE, 13, 54, 264, 174, "Font", 6, "Small Fonts",
                         q100_font_items, sizeof(q100_font_items) / sizeof(q100_font_items[0]));
}

/* ---- Open and Save As -------------------------------------------------------------------- */

static LPCSTR q100_filter(BYTE filter)
{
    switch (filter) {
        case Q100_FILTER_NONE:
            return NULL;
        case Q100_FILTER_ALL:
            return q100_filter_all;
        case Q100_FILTER_FOUR:
            return q100_filter_four;
        case Q100_FILTER_NOTEPAD:
            return q100_filter_notepad;
        case Q100_FILTER_OLD:
            return q100_filter_old;
        default:
            return q100_filter_text;
    }
}

static LPCSTR q100_initial_dir(BYTE at)
{
    switch (at) {
        case Q100_AT_NULL:
            return NULL;
        case Q100_AT_W95T:
            return Q100_W95T_DIR;
        case Q100_AT_OLD:
            return Q100_OLD_DIR;
        case Q100_AT_EMPTY:
            return Q100_EMPTY_DIR;
        default:
            return Q100_DIR;
    }
}

/* lpstrFile's bytes up to its two NULs (a multi-select answer's names follow its first). */
static void q100_file_bytes(const char *tag)
{
    static const char digits[] = "0123456789ABCDEF";
    char hex[28];
    DWORD end;
    DWORD at;
    DWORD index;

    for (end = 0; end + 1 < sizeof(q100_file) && end < 60; end++) {
        if (q100_file[end] == '\0' && q100_file[end + 1] == '\0') {
            break;
        }
    }
    end += 2;
    for (at = 0; at < end; at += 12) {
        for (index = 0; index < 12 && at + index < end; index++) {
            BYTE value = (BYTE) q100_file[at + index];

            hex[2 * index] = digits[value >> 4];
            hex[2 * index + 1] = digits[value & 15];
        }
        hex[2 * index] = '\0';
        probe_start("ofnb");
        probe_str("f", tag);
        probe_u32("at", at);
        probe_str("b", hex);
        probe_end();
    }
}

static void q100_file_result(const Q100FileCase *c)
{
    static char directory[MAX_PATH];
    DWORD second;

    probe_start("ofn");
    probe_str("f", c->tag);
    q100_text_fields(q100_file, 1);
    probe_end();
    q100_file_bytes(c->tag);
    probe_start("ofn2");
    probe_str("f", c->tag);
    probe_u32("off", q100_ofn.nFileOffset);
    probe_u32("ext", q100_ofn.nFileExtension);
    probe_u32("fi", q100_ofn.nFilterIndex);
    probe_hex("fl", q100_ofn.Flags);
    probe_end();
    probe_start("ofn3");
    probe_str("f", c->tag);
    probe_str("ti", q100_ofn.lpstrFileTitle != NULL ? q100_title : "null");
    probe_end();
    if (q100_ofn.lpstrCustomFilter != NULL) {
        /* The custom filter's two strings, as the box left them. */
        second = (DWORD) lstrlenA(q100_custom) + 1;
        probe_start("cust");
        probe_str("f", c->tag);
        probe_str("t0", q100_custom);
        probe_str("t1", second < sizeof(q100_custom) ? q100_custom + second : "");
        probe_end();
    }
    directory[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, directory);
    probe_start("cwd");
    probe_str("f", c->tag);
    probe_u32("same", lstrcmpiA(directory, q100_base) == 0);
    q100_text_fields(directory, 1);
    probe_end();
}

/* The guard's thread is made before the error is armed, so it cannot touch it. */
static HANDLE q100_run_start(const void *structure, const Q100Step *steps, DWORD guard_ms,
                             DWORD tick_ms)
{
    HANDLE guard;

    q100_struct = structure;
    q100_steps = steps;
    SetForegroundWindow(q100_owner);
    q100_pump(50);
    guard = q100_guard_start(guard_ms);
    SetTimer(q100_owner, Q100_TIMER, tick_ms, (TIMERPROC) q100_tick_proc);
    q100_arm();
    return guard;
}

static void q100_run_stop(HANDLE guard, DWORD answer, DWORD error, DWORD extended)
{
    DWORD left;

    KillTimer(q100_owner, Q100_TIMER);
    q100_guard_end(guard);
    left = q100_find_dialog(NULL) != NULL;
    probe_start("kret");
    probe_str("f", q100_tag);
    probe_u32("r", answer);
    q100_error_value(error);
    probe_hex("ext", extended);
    if (q100_steps != NULL) {
        probe_u32("st", q100_step);
        probe_u32("of", q100_step_count(q100_steps));
    } else {
        probe_u32("cap", q100_captures);
    }
    probe_u32("pt", q100_proc_ticks);
    probe_u32("ht", q100_hook_ticks);
    probe_u32("gd", (DWORD) q100_guard_posts);
    probe_u32("left", left);
    probe_end();
    q100_steps = NULL;
}

static void q100_file_case(const Q100FileCase *c, DWORD number)
{
    Q100FileFn call = c->save ? q100_save_fn : q100_open_fn;
    HGLOBAL block = NULL;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;
    DWORD left;
    DWORD signalled = 0xFFFFFFFFUL;

    if (q100_late(c->tag)) {
        return;
    }
    q100_phase(c->tag);
    q100_reset(c->tag, c->shot, c->full);
    /* The old box is what a hook, a template or multi-select without OFN_EXPLORER gets. */
    q100_explorer = (c->flags & Q100_OFN_EXPLORER) != 0 ||
                    (!c->hook && (c->flags & (Q100_OFN_ENABLETEMPLATE |
                                              Q100_OFN_ENABLETEMPLATEHANDLE |
                                              Q100_OFN_ALLOWMULTISELECT)) == 0);
    if (call == NULL) {
        q100_missing(c->tag, c->save ? "GetSaveFileNameA" : "GetOpenFileNameA");
        return;
    }
    probe_zero(&q100_ofn, sizeof(q100_ofn));
    probe_zero(q100_file, sizeof(q100_file));
    probe_zero(q100_custom, sizeof(q100_custom));
    q100_title[0] = '\0';
    if (c->file != NULL) {
        q100_copy(q100_file, c->file, sizeof(q100_file));
    }
    q100_ofn.lStructSize = Q100_OFN_SIZE;
    q100_ofn.hwndOwner = q100_owner;
    q100_ofn.lpstrFilter = q100_filter(c->filter);
    q100_ofn.nFilterIndex = c->index;
    q100_ofn.lpstrFile = q100_file;
    q100_ofn.nMaxFile = 260;
    q100_ofn.lpstrInitialDir = q100_initial_dir(c->at);
    q100_ofn.Flags = c->flags;
    q100_ofn.lpstrDefExt = c->defext;
    if (c->notepad) {
        /* No title buffer, and a custom one of 64 bytes. */
        q100_copy_block(q100_custom, q100_custom_notepad, sizeof(q100_custom_notepad));
        q100_ofn.lpstrCustomFilter = q100_custom;
        q100_ofn.nMaxCustFilter = sizeof(q100_custom);
    } else {
        q100_ofn.lpstrFileTitle = q100_title;
        q100_ofn.nMaxFileTitle = sizeof(q100_title);
        q100_ofn.lCustData = (LPARAM) (Q100_CUSTOM | number);
    }
    if (c->hook) {
        q100_ofn.lpfnHook = q100_hook;
        q100_expect_init = (c->flags & Q100_OFN_EXPLORER) != 0;
    }
    if (c->templ != Q100_TPL_NONE) {
        block = q100_child_template(c->templ == Q100_TPL_STC32);
        q100_ofn.hInstance = (HINSTANCE) block;
    }
    q100_refuse = c->refuse;
    q100_subclass_wanted = c->subclass;
    if (c->at == Q100_AT_NULL) {
        SetCurrentDirectoryA(Q100_DIR);
    }
    q100_change = NULL;
    if (c->watch) {
        if (q100_change_fn == NULL || q100_close_change_fn == NULL) {
            q100_missing(c->tag, "FindFirstChangeNotificationA");
        } else {
            q100_change = q100_change_fn(Q100_DIR, FALSE, Q100_CHANGE_FILE_NAME);
            if (q100_change == INVALID_HANDLE_VALUE) {
                q100_change = NULL;
            }
        }
    }
    q100_steps = c->steps;
    SetForegroundWindow(q100_owner);
    q100_pump(50);
    guard = q100_guard_start(c->steps == q100_steps_names ? Q100_NAMES_GUARD_MS
                             : c->keys                     ? Q100_KEYS_GUARD_MS
                                                           : Q100_GUARD_MS);
    if (c->keys) {
        probe_in_watch(Q100_WATCH_MS);
    }
    SetTimer(q100_owner, Q100_TIMER,
             c->steps == q100_steps_names ? Q100_NAMES_TICK_MS : Q100_TICK_MS,
             (TIMERPROC) q100_tick_proc);
    q100_struct = &q100_ofn;
    q100_arm();
    answer = call(&q100_ofn);
    error = GetLastError();
    extended = q100_extended();
    KillTimer(q100_owner, Q100_TIMER);
    if (c->keys) {
        probe_in_watch_off();
    }
    q100_guard_end(guard);
    if (q100_change != NULL) {
        signalled = WaitForSingleObject(q100_change, 300) == WAIT_OBJECT_0;
        q100_close_change_fn(q100_change);
    }
    left = q100_find_dialog(NULL) != NULL;
    probe_start("ret");
    probe_str("f", c->tag);
    probe_u32("r", (DWORD) answer);
    q100_error_value(error);
    probe_hex("ext", extended);
    probe_u32("st", q100_step);
    probe_u32("of", q100_step_count(c->steps));
    probe_u32("pt", q100_proc_ticks);
    probe_u32("ht", q100_hook_ticks);
    probe_u32("gd", (DWORD) q100_guard_posts);
    probe_u32("left", left);
    probe_end();
    probe_start("keys");
    probe_str("f", c->tag);
    probe_u32("watch", probe_in_watch_fired());
    probe_u32("stray", q100_stray);
    probe_u32("nz", q100_noise);
    probe_u32("tc", q100_typechanges);
    probe_u32("lb", q100_lbsels);
    probe_u32("fok", q100_fileok_seen);
    probe_end();
    if (c->watch) {
        probe_start("chg");
        probe_str("f", c->tag);
        probe_str("w", "end");
        probe_set("h", q100_change);
        probe_s32("sig", (long) signalled);
        probe_end();
    }
    q100_file_result(c);
    if (block != NULL) {
        GlobalFree(block);
    }
    SetCurrentDirectoryA(q100_base);
    q100_steps = NULL;
    q100_change = NULL;
    q100_pump(150);
    q100_leftovers(c->tag);
    q100_recent_check(c->tag);
    q100_keep_restore(&q100_docs, c->tag);
}

static void q100_file_cases(const Q100FileCase *cases, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        q100_file_case(&cases[index], index);
    }
}

/* ---- dialogs that show themselves, and the Find box (Q100CFND) --------------------------- */

static const char *q100_plain_name(UINT message)
{
    switch (message) {
        case WM_INITDIALOG:
            return "INIT";
        case WM_SHOWWINDOW:
            return "SHOW";
        case WM_ACTIVATE:
            return "ACT";
        case WM_NCACTIVATE:
            return "NCACT";
        case WM_SETFOCUS:
            return "SETF";
        case WM_KILLFOCUS:
            return "KILLF";
        case WM_WINDOWPOSCHANGED:
            return "WPCD";
        case WM_COMMAND:
            return "CMD";
        case DM_GETDEFID:
            return "GETDEF";
        default:
            return "-";
    }
}

/*
 * What a box is told while it shows itself and takes the focus, kept in
 * arrays and written once it has ended: the message, its wParam (a
 * WINDOWPOSCHANGED's flags), the focus then (-2 the box itself) and whether
 * the box was visible.
 */
static void q100_plain_record(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    HWND focus;
    DWORD at = q100_plain_count;

    if (at >= Q100_PLAIN_LOG) {
        return;
    }
    switch (message) {
        case WM_INITDIALOG:
        case WM_SHOWWINDOW:
        case WM_ACTIVATE:
        case WM_NCACTIVATE:
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
        case WM_COMMAND:
        case DM_GETDEFID:
            break;
        case WM_WINDOWPOSCHANGED:
            if (lparam == 0 || (((const WINDOWPOS *) lparam)->flags & SWP_SHOWWINDOW) == 0) {
                return;
            }
            break;
        default:
            return;
    }
    focus = GetFocus();
    q100_plain_msgs[at] = message;
    q100_plain_args[at] =
        message == WM_WINDOWPOSCHANGED ? ((const WINDOWPOS *) lparam)->flags : (DWORD) wparam;
    q100_plain_focus[at] = focus == NULL ? -1 : focus == dialog ? -2 : (long) GetDlgCtrlID(focus);
    q100_plain_shown[at] = (BYTE) (IsWindowVisible(dialog) != 0);
    q100_plain_count++;
}

static void q100_plain_lines(const char *tag)
{
    DWORD index;

    for (index = 0; index < q100_plain_count; index++) {
        probe_start("dv");
        probe_str("f", tag);
        probe_u32("i", index);
        probe_str("m", q100_plain_name(q100_plain_msgs[index]));
        q100_small("w", q100_plain_args[index]);
        probe_s32("foc", q100_plain_focus[index]);
        probe_u32("v", q100_plain_shown[index]);
        probe_end();
    }
    probe_start("dvn");
    probe_str("f", tag);
    probe_u32("n", q100_plain_count);
    probe_end();
}

static void q100_plain_state(HWND dialog, const char *when)
{
    HWND focus = GetFocus();
    HWND active = GetActiveWindow();
    HWND front = GetForegroundWindow();

    probe_start("dm");
    probe_str("f", q100_tag);
    probe_str("w", when);
    probe_s32("foc", focus == NULL ? -1 : focus == dialog ? -2 : (long) GetDlgCtrlID(focus));
    probe_str("act", active == dialog       ? "dlg"
                     : active == q100_owner ? "ow"
                     : active == NULL       ? "null"
                                            : "else");
    probe_str("fg", front == dialog       ? "dlg"
                    : front == q100_owner ? "ow"
                    : front == NULL       ? "null"
                    : q100_ours(front)    ? "ours"
                                          : "other");
    probe_u32("v", (DWORD) (IsWindow(dialog) && IsWindowVisible(dialog)));
    probe_end();
}

static BOOL CALLBACK q100_plain_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    q100_plain_record(dialog, message, wparam, lparam);
    if (message == WM_INITDIALOG) {
        q100_plain_window = dialog;
        if (q100_plain != NULL && q100_plain->show) {
            ShowWindow(dialog, SW_SHOWNORMAL);
        }
        if (q100_plain != NULL && q100_plain->modal) {
            SetTimer(dialog, Q100_PLAIN_TIMER, 400, NULL);
        }
        return q100_plain_answer;
    }
    if (message == WM_TIMER && wparam == Q100_PLAIN_TIMER) {
        KillTimer(dialog, Q100_PLAIN_TIMER);
        q100_plain_state(dialog, "tick");
        q100_plain_ended = 1;
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

/* A pump for a box without a modal loop of its own, its keys given to it. */
static void q100_modeless(HWND box, DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    while (GetTickCount() - start < ms) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (box != NULL && IsWindow(box) && IsDialogMessageA(box, &message)) {
                continue;
            }
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
}

/*
 * A plain dialog (no WS_VISIBLE) that shows itself inside WM_INITDIALOG or
 * not, answering TRUE or FALSE, modal or modeless: what COMDLG32's Find box
 * does (it shows itself there only when its hook answers non-zero) against
 * what the dialog manager does for the Color box.
 */
static void q100_plain_case(const Q100Plain *plain)
{
    HGLOBAL block;
    HWND box;
    long answer;

    if (q100_late(plain->tag)) {
        return;
    }
    q100_phase(plain->tag);
    q100_reset(plain->tag, NULL, 0);
    q100_plain = plain;
    q100_plain_answer = plain->answer;
    q100_plain_count = 0;
    q100_plain_window = NULL;
    q100_plain_ended = 0;
    block = q100_template(Q100_PLAIN_STYLE, 40, 40, 150, 60, "Q100 plain", 8, "MS Sans Serif",
                          q100_plain_items, sizeof(q100_plain_items) / sizeof(q100_plain_items[0]));
    SetForegroundWindow(q100_owner);
    q100_pump(100);
    if (block == NULL) {
        return;
    }
    if (plain->modal) {
        answer = (long) DialogBoxIndirectParamA(q100_instance, (LPCDLGTEMPLATEA) block, q100_owner,
                                                (DLGPROC) q100_plain_proc, 0);
        probe_start("dmr");
        probe_str("f", plain->tag);
        probe_s32("r", answer);
        probe_u32("ended", (DWORD) q100_plain_ended);
        probe_end();
    } else {
        box = CreateDialogIndirectParamA(q100_instance, (LPCDLGTEMPLATEA) block, q100_owner,
                                         (DLGPROC) q100_plain_proc, 0);
        if (box != NULL) {
            q100_plain_state(box, "made");
            q100_modeless(box, 300);
            q100_plain_state(box, "later");
            if (!IsWindowVisible(box)) {
                ShowWindow(box, SW_SHOWNORMAL);
                q100_modeless(box, 300);
                q100_plain_state(box, "shown");
            }
            DestroyWindow(box);
        }
        probe_start("dmr");
        probe_str("f", plain->tag);
        probe_set("r", box);
        probe_end();
    }
    q100_plain_lines(plain->tag);
    q100_plain = NULL;
    GlobalFree(block);
    q100_pump(100);
}

/* The Find box's hook keeps the same record and answers WM_INITDIALOG as the case says. */
static UINT CALLBACK q100_find_hook(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    q100_plain_record(dialog, message, wparam, lparam);
    if (message == WM_INITDIALOG) {
        q100_plain_window = dialog;
        return q100_plain_answer;
    }
    return 0;
}

/*
 * FindTextA with a hook answering FALSE, then TRUE, to its WM_INITDIALOG:
 * whether the box is left hidden and without the focus (find.c's run_box shows
 * it always).
 */
static void q100_find_show(DWORD answer_value, const char *tag)
{
    static char what[64];
    Q100FindReplace find;
    HANDLE guard;
    HWND box;
    DWORD error;
    DWORD extended;

    if (q100_late(tag)) {
        return;
    }
    q100_phase(tag);
    q100_reset(tag, NULL, 0);
    if (q100_find_fn == NULL) {
        q100_missing(tag, "FindTextA");
        return;
    }
    q100_plain = NULL;
    q100_plain_answer = (BYTE) answer_value;
    q100_plain_count = 0;
    q100_plain_window = NULL;
    probe_zero(&find, sizeof(find));
    q100_copy(what, "ab", sizeof(what));
    find.lStructSize = sizeof(find);
    find.hwndOwner = q100_owner;
    find.Flags = Q100_FR_DOWN | Q100_FR_ENABLEHOOK;
    find.lpstrFindWhat = what;
    find.wFindWhatLen = sizeof(what);
    find.lCustData = (LPARAM) Q100_CUSTOM;
    find.lpfnHook = q100_find_hook;
    q100_struct = &find;
    SetForegroundWindow(q100_owner);
    q100_pump(100);
    guard = q100_guard_start(Q100_MODELESS_MS + 2000);
    q100_arm();
    box = q100_find_fn(&find);
    error = GetLastError();
    extended = q100_extended();
    probe_start("fnd");
    probe_str("f", tag);
    probe_set("r", box);
    q100_error_value(error);
    probe_hex("ext", extended);
    probe_end();
    if (box != NULL) {
        q100_plain_state(box, "made");
        q100_modeless(box, 400);
        q100_plain_state(box, "later");
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        q100_modeless(box, 300);
        if (IsWindow(box)) {
            DestroyWindow(box);
        }
    }
    q100_guard_end(guard);
    q100_plain_lines(tag);
    q100_pump(100);
}

/*
 * PrintDlgA and PageSetupDlgA with a size one short, one long and further off
 * (66 and 84 are theirs), each asked for its defaults alone so that a size
 * taken by mistake shows no box either.
 */
static void q100_print_sizes(void)
{
    static const DWORD print_sizes[4] = {0, 65, 67, 70};
    static const DWORD setup_sizes[4] = {0, 83, 85, 88};
    static BYTE print_block[96];
    static Q100PageSetup setup;
    Q100PrintDlg *print = (Q100PrintDlg *) print_block;
    BOOL answer;
    DWORD error;
    DWORD extended;
    DWORD index;

    q100_phase("psz");
    q100_reset("psz", NULL, 0);
    if (q100_print_fn == NULL || q100_setup_fn == NULL) {
        q100_missing("psz", "PrintDlgA");
        return;
    }
    for (index = 0; index < 8; index++) {
        int page = index >= 4;
        DWORD size = page ? setup_sizes[index - 4] : print_sizes[index];

        if (page) {
            probe_zero(&setup, sizeof(setup));
            setup.lStructSize = size;
            setup.hwndOwner = q100_owner;
            setup.Flags = Q100_PSD_RETURNDEFAULT;
            q100_arm();
            answer = q100_setup_fn(&setup);
        } else {
            probe_zero(print_block, sizeof(print_block));
            print->lStructSize = size;
            print->hwndOwner = q100_owner;
            print->Flags = Q100_PD_RETURNDEFAULT;
            q100_arm();
            answer = q100_print_fn(print);
        }
        error = GetLastError();
        extended = q100_extended();
        probe_start("psz");
        probe_str("k", page ? "ps" : "pd");
        probe_u32("sz", size);
        probe_u32("r", (DWORD) answer);
        q100_error_value(error);
        probe_hex("ext", extended);
        probe_u32("box", (DWORD) (q100_find_dialog(NULL) != NULL));
        probe_end();
        if (page && setup.hDevMode != NULL) {
            GlobalFree(setup.hDevMode);
        }
        if (page && setup.hDevNames != NULL) {
            GlobalFree(setup.hDevNames);
        }
        if (!page && print->hDevMode != NULL) {
            GlobalFree(print->hDevMode);
        }
        if (!page && print->hDevNames != NULL) {
            GlobalFree(print->hDevNames);
        }
    }
}

/* ---- boxes that end past the screen (Q100PULL, Q100PULT) --------------------------------- */

static void q100_place_line(const char *when, HWND window)
{
    RECT rect;

    probe_zero(&rect, sizeof(rect));
    if (window != NULL && IsWindow(window)) {
        GetWindowRect(window, &rect);
    }
    probe_start("pr");
    probe_str("f", q100_tag);
    probe_str("w", when);
    probe_rect("rc", &rect);
    probe_u32("v", (DWORD) (window != NULL && IsWindow(window) && IsWindowVisible(window)));
    probe_end();
}

static BOOL CALLBACK q100_pull_proc(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    (void) lparam;
    if (message == WM_INITDIALOG) {
        q100_place_line("init", dialog);
        if (q100_plain_answer != 0) {
            SetTimer(dialog, Q100_PLAIN_TIMER, 400, NULL);
        }
        return TRUE;
    }
    if (message == WM_TIMER && wparam == Q100_PLAIN_TIMER) {
        KillTimer(dialog, Q100_PLAIN_TIMER);
        q100_place_line("shown", dialog);
        EndDialog(dialog, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

static const Q100FileCase q100_pull_open = {
    "u5b", NULL, 0, 1, 0, Q100_FILTER_TEXT, 1, Q100_AT_W95T, Q100_TPL_NONE, 0, 0, 0, 0, 0,
    Q100_OPEN_FLAGS, NULL, NULL, q100_steps_head,
};

static void q100_pull_color(void)
{
    static COLORREF custom[16];
    Q100ChooseColor color;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;
    DWORD index;

    if (q100_color_fn == NULL) {
        q100_missing(q100_tag, "ChooseColorA");
        return;
    }
    for (index = 0; index < 16; index++) {
        custom[index] = RGB(255, 255, 255);
    }
    probe_zero(&color, sizeof(color));
    color.lStructSize = sizeof(color);
    color.hwndOwner = q100_owner;
    color.rgbResult = RGB(0, 128, 0);
    color.lpCustColors = custom;
    color.Flags = Q100_CC_RGBINIT | Q100_CC_ENABLEHOOK;
    color.lCustData = (LPARAM) Q100_CUSTOM;
    color.lpfnHook = q100_hook;
    q100_quiet_commands = 1;
    guard = q100_run_start(&color, q100_steps_head, Q100_GUARD_MS, Q100_TICK_MS);
    answer = q100_color_fn(&color);
    error = GetLastError();
    extended = q100_extended();
    q100_run_stop(guard, (DWORD) answer, error, extended);
}

static void q100_pull_find(void)
{
    static char what[64];
    Q100FindReplace find;
    HWND box;

    if (q100_find_fn == NULL) {
        q100_missing(q100_tag, "FindTextA");
        return;
    }
    q100_plain_answer = 1;
    q100_plain_count = 0;
    probe_zero(&find, sizeof(find));
    q100_copy(what, "ab", sizeof(what));
    find.lStructSize = sizeof(find);
    find.hwndOwner = q100_owner;
    find.Flags = Q100_FR_DOWN | Q100_FR_ENABLEHOOK;
    find.lpstrFindWhat = what;
    find.wFindWhatLen = sizeof(what);
    find.lpfnHook = q100_find_hook;
    box = q100_find_fn(&find);
    q100_place_line("made", box);
    q100_modeless(box, 300);
    q100_place_line("later", box);
    if (box != NULL) {
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        q100_modeless(box, 300);
        if (IsWindow(box)) {
            DestroyWindow(box);
        }
    }
}

/*
 * One box meant to end past the screen's bottom right, or below a taskbar's
 * work area: where it was made, where it showed.
 */
static void q100_pull_case(const Q100Pull *pull)
{
    RECT work;
    HGLOBAL block = NULL;
    HWND box;
    HANDLE guard;

    if (q100_late(pull->tag)) {
        return;
    }
    q100_phase(pull->tag);
    q100_reset(pull->tag, NULL, 0);
    probe_zero(&work, sizeof(work));
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    q100_owner_at(pull->corner);
    q100_pump(100);
    probe_start("prw");
    probe_str("f", pull->tag);
    probe_rect("work", &work);
    probe_point("scr", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    probe_u32("corner", pull->corner);
    probe_end();
    q100_place_line("owner", q100_owner);
    if (pull->kind == Q100_PULL_MODAL || pull->kind == Q100_PULL_MODELESS) {
        block = q100_template(Q100_PLAIN_STYLE | WS_VISIBLE, pull->x, pull->y, pull->cx, pull->cy,
                              "Q100 pull", 8, "MS Sans Serif", q100_pull_items,
                              sizeof(q100_pull_items) / sizeof(q100_pull_items[0]));
    }
    SetForegroundWindow(q100_owner);
    q100_pump(50);
    guard = q100_guard_start(Q100_GUARD_MS);
    if (pull->kind == Q100_PULL_MODAL && block != NULL) {
        q100_plain_answer = 1;
        DialogBoxIndirectParamA(q100_instance, (LPCDLGTEMPLATEA) block,
                                pull->corner ? q100_owner : NULL, (DLGPROC) q100_pull_proc, 0);
    } else if (pull->kind == Q100_PULL_MODELESS && block != NULL) {
        q100_plain_answer = 0;
        box = CreateDialogIndirectParamA(q100_instance, (LPCDLGTEMPLATEA) block,
                                         pull->corner ? q100_owner : NULL,
                                         (DLGPROC) q100_pull_proc, 0);
        q100_place_line("made", box);
        q100_modeless(box, 300);
        q100_place_line("later", box);
        if (box != NULL) {
            DestroyWindow(box);
        }
    } else if (pull->kind == Q100_PULL_FIND) {
        q100_pull_find();
    } else if (pull->kind == Q100_PULL_COLOR) {
        q100_pull_color();
    }
    q100_guard_end(guard);
    if (pull->kind == Q100_PULL_OPEN) {
        q100_file_case(&q100_pull_open, 0);
    }
    if (block != NULL) {
        GlobalFree(block);
    }
    q100_owner_at(0);
    q100_pump(100);
}

/* ---- children ---------------------------------------------------------------------------- */

/* Reads each box that comes up and answers it safely: up to four. */
static void q100_kid_tick(void)
{
    HWND dialog;

    if (q100_in_tick || q100_done) {
        return;
    }
    q100_in_tick = 1;
    q100_ticks++;
    dialog = q100_find_dialog(NULL);
    if (dialog != NULL) {
        q100_idle = 0;
        if ((dialog != q100_last || q100_ticks - q100_last_tick >= Q100_KID_REREAD_TICKS) &&
            q100_captures < Q100_KID_CAPTURES) {
            WORD answer = q100_safe_answer(dialog);

            q100_capture(q100_sub(q100_tag, (char) ('0' + q100_captures)), dialog, 0);
            probe_start("ans");
            probe_str("f", q100_tag);
            probe_u32("n", q100_captures);
            probe_u32("id", answer);
            probe_end();
            q100_post_command(dialog, answer);
            q100_last = dialog;
            q100_last_tick = q100_ticks;
            q100_captures++;
        }
    } else {
        q100_idle++;
        if (q100_idle > Q100_KID_IDLE_TICKS) {
            q100_done = 1;
        }
    }
    q100_in_tick = 0;
}

static int CALLBACK q100_kid_tick_proc(HWND window, UINT message, UINT id, DWORD time)
{
    (void) window;
    (void) message;
    (void) id;
    (void) time;
    q100_proc_ticks++;
    q100_kid_tick();
    return 0;
}

/* The box's answers read before the next case in the same child: a fresh reader for each. */
static void q100_kid_reader(void)
{
    q100_done = 0;
    q100_idle = 0;
    q100_captures = 0;
    q100_last = NULL;
    q100_ticks = 0;
    q100_proc_ticks = 0;
}

/*
 * The Color box opened full (roles 1-4) with a basic colour, a colour of no
 * cell, no colour at all, and a colour one custom cell holds: the RGB and HSL
 * edits' notices before the hook's WM_INITDIALOG, told twice in 86R:218-241
 * (color.c:722). Role 5: three colours added in a folded box, the custom
 * colours marked first, to see which slot each Add fills (color.c:759).
 */
static void q100_kid_color(DWORD role)
{
    static COLORREF custom[16];
    Q100ChooseColor color;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;
    DWORD index;

    if (q100_color_fn == NULL) {
        q100_missing(q100_tag, "ChooseColorA");
        return;
    }
    for (index = 0; index < 16; index++) {
        custom[index] = role == 5 ? RGB(index + 1, index + 1, index + 1) : RGB(255, 255, 255);
    }
    if (role == 4) {
        custom[3] = RGB(10, 20, 30);
    }
    probe_zero(&color, sizeof(color));
    color.lStructSize = sizeof(color);
    color.hwndOwner = q100_owner;
    color.rgbResult = role == 1 || role == 5 ? RGB(0, 128, 0) : RGB(10, 20, 30);
    color.lpCustColors = custom;
    color.Flags = Q100_CC_ENABLEHOOK | (role != 3 ? Q100_CC_RGBINIT : 0) |
                  (role <= 4 ? Q100_CC_FULLOPEN : 0);
    color.lCustData = (LPARAM) Q100_CUSTOM;
    color.lpfnHook = q100_hook;
    q100_quiet_commands = role == 5;
    guard = q100_run_start(&color, role == 5 ? q100_steps_color_adds : q100_steps_head,
                           Q100_KID_GUARD_MS, Q100_KID_TICK_MS);
    answer = q100_color_fn(&color);
    error = GetLastError();
    extended = q100_extended();
    q100_run_stop(guard, (DWORD) answer, error, extended);
    probe_start("kcc");
    probe_str("f", q100_tag);
    probe_hex("rgb", color.rgbResult);
    probe_hex("fl", color.Flags);
    probe_end();
    for (index = 0; role == 5 && index < 8; index += 4) {
        probe_start("kcu");
        probe_str("f", q100_tag);
        probe_u32("i", index);
        probe_hex("c0", custom[index]);
        probe_hex("c1", custom[index + 1]);
        probe_hex("c2", custom[index + 2]);
        probe_hex("c3", custom[index + 3]);
        probe_end();
    }
}

/*
 * The Font box (role 6): its families with their data and DELETEITEMs as the
 * list fills (86R:343), then Arial, Roman, Courier and Small Fonts each with
 * its styles, sizes and the words under the sample (font.c:17). Role 7: a
 * template in Small Fonts 6, whose row heights show whether a row may be lower
 * than the tick's and the TrueType mark's 12 pixels (font.c:62).
 */
static void q100_kid_font(DWORD role)
{
    static LOGFONTA font;
    static char style[64];
    Q100ChooseFont choose;
    HGLOBAL block = NULL;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;

    if (q100_font_fn == NULL) {
        q100_missing(q100_tag, "ChooseFontA");
        return;
    }
    probe_zero(&font, sizeof(font));
    font.lfHeight = -11;
    font.lfWeight = FW_NORMAL;
    q100_copy(font.lfFaceName, "MS Sans Serif", sizeof(font.lfFaceName));
    style[0] = '\0';
    probe_zero(&choose, sizeof(choose));
    choose.lStructSize = sizeof(choose);
    choose.hwndOwner = q100_owner;
    choose.lpLogFont = &font;
    choose.Flags = Q100_CF_SCREENFONTS | Q100_CF_ENABLEHOOK | Q100_CF_INITTOLOGFONTSTRUCT;
    if (role == 6) {
        choose.Flags |= Q100_CF_EFFECTS;
    } else {
        block = q100_font_template();
        choose.Flags |= Q100_CF_ENABLETEMPLATEHANDLE;
        choose.hInstance = (HINSTANCE) block;
    }
    choose.rgbColors = RGB(0, 0, 0);
    choose.lCustData = (LPARAM) Q100_CUSTOM;
    choose.lpfnHook = q100_hook;
    choose.lpszStyle = style;
    q100_quiet_commands = 1;
    guard = q100_run_start(&choose, role == 6 ? q100_steps_font_faces : q100_steps_font_rows,
                           Q100_KID_GUARD_MS, Q100_KID_TICK_MS);
    answer = q100_font_fn(&choose);
    error = GetLastError();
    extended = q100_extended();
    q100_run_stop(guard, (DWORD) answer, error, extended);
    probe_start("kcf");
    probe_str("f", q100_tag);
    probe_s32("pt", (long) choose.iPointSize);
    probe_hex("fl", choose.Flags);
    probe_hex("ft", choose.nFontType);
    probe_s32("h", font.lfHeight);
    probe_end();
    probe_start("kcf2");
    probe_str("f", q100_tag);
    probe_str("face", font.lfFaceName);
    probe_str("sty", style);
    probe_end();
    if (block != NULL) {
        GlobalFree(block);
    }
}

/*
 * FindTextA from Replace's template by name in COMDLG32's own module (role 8),
 * then with FR_ENABLETEMPLATEHANDLE set as well (role 9): which of the two
 * counts first. find.c's template_of looks at the second first, and takes the
 * module handle for a template.
 */
static void q100_kid_find(DWORD role)
{
    static char what[64];
    Q100FindReplace find;
    HANDLE guard;
    HWND box;
    DWORD error;
    DWORD extended;

    if (q100_find_fn == NULL || q100_comdlg == NULL) {
        q100_missing(q100_tag, "FindTextA");
        return;
    }
    probe_zero(&find, sizeof(find));
    q100_copy(what, "ab", sizeof(what));
    find.lStructSize = sizeof(find);
    find.hwndOwner = q100_owner;
    find.hInstance = (HINSTANCE) q100_comdlg;
    find.Flags = Q100_FR_DOWN | Q100_FR_ENABLETEMPLATE |
                 (role == 9 ? Q100_FR_ENABLETEMPLATEHANDLE : 0);
    find.lpstrFindWhat = what;
    find.wFindWhatLen = sizeof(what);
    find.lpTemplateName = MAKEINTRESOURCE(Q100_REPLACE_TEMPLATE);
    q100_struct = &find;
    SetForegroundWindow(q100_owner);
    q100_pump(50);
    guard = q100_guard_start(Q100_KID_GUARD_MS);
    q100_arm();
    box = q100_find_fn(&find);
    error = GetLastError();
    extended = q100_extended();
    probe_start("kfd");
    probe_str("f", q100_tag);
    probe_set("r", box);
    q100_error_value(error);
    probe_hex("ext", extended);
    probe_hex("fl", find.Flags);
    probe_end();
    if (box != NULL) {
        probe_name_window(box, "dlg");
        q100_capture(q100_tag, box, 0);
        probe_shot(role == 9 ? "Q100FT02" : "Q100FT01", 0);
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
        q100_modeless(box, 400);
        if (IsWindow(box)) {
            DestroyWindow(box);
        }
    }
    q100_guard_end(guard);
}

/*
 * PrintDlgA failing inside its own work (a print template not in this module:
 * CDERR_FINDRESFAILURE) with no owner, an untitled owner and a titled one: the
 * error box's caption, "Printing Error" where there is no title to take.
 */
static void q100_kid_print(void)
{
    static BYTE print_block[96];
    Q100PrintDlg *print = (Q100PrintDlg *) print_block;
    HWND untitled = CreateWindowExA(0, Q100_OWNER_CLASS, "", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60,
                                    60, 200, 120, NULL, NULL, q100_instance, NULL);
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;
    DWORD round;

    if (q100_print_fn == NULL) {
        q100_missing(q100_tag, "PrintDlgA");
        return;
    }
    for (round = 0; round < 3; round++) {
        q100_kid_reader();
        probe_zero(print_block, sizeof(print_block));
        print->lStructSize = Q100_PRINT_SIZE;
        print->hwndOwner = round == 0 ? NULL : round == 1 ? untitled : q100_owner;
        print->Flags = Q100_PD_ENABLEPRINTTEMPLATE;
        print->hInstance = q100_instance;
        print->lpPrintTemplateName = "Q100NONE";
        probe_start("kpe");
        probe_str("f", q100_tag);
        probe_u32("round", round);
        probe_set("own", print->hwndOwner);
        probe_end();
        q100_struct = print;
        q100_steps = NULL;
        SetForegroundWindow(q100_owner);
        q100_pump(50);
        guard = q100_guard_start(Q100_KID_GUARD_MS / 2);
        SetTimer(q100_owner, Q100_TIMER, Q100_KID_TICK_MS, (TIMERPROC) q100_kid_tick_proc);
        q100_arm();
        answer = q100_print_fn(print);
        error = GetLastError();
        extended = q100_extended();
        q100_run_stop(guard, (DWORD) answer, error, extended);
        if (print->hDevMode != NULL) {
            GlobalFree(print->hDevMode);
        }
        if (print->hDevNames != NULL) {
            GlobalFree(print->hDevNames);
        }
        if (print->hDC != NULL) {
            DeleteDC(print->hDC);
        }
    }
    if (untitled != NULL) {
        DestroyWindow(untitled);
    }
}

/*
 * GetFileTitleA with a NULL path (role B), a path that cannot be read (C), no
 * buffer and no size (D), and no buffer with a size (E): each may fault here.
 */
static void q100_kid_title(DWORD role)
{
    static char title[64];
    LPCSTR path = Q100_A_FILE;
    LPSTR buffer = title;
    WORD size = sizeof(title);
    void *unreadable = NULL;
    short answer;
    DWORD error;
    DWORD index;

    if (q100_title_fn == NULL) {
        q100_missing(q100_tag, "GetFileTitleA");
        return;
    }
    for (index = 0; index < sizeof(title); index++) {
        title[index] = 'Z';
    }
    title[sizeof(title) - 1] = '\0';
    if (role == 0xB) {
        path = NULL;
    } else if (role == 0xC) {
        unreadable = VirtualAlloc(NULL, 4096, MEM_RESERVE, PAGE_NOACCESS);
        path = (LPCSTR) unreadable;
    } else if (role == 0xD) {
        buffer = NULL;
        size = 0;
    } else {
        buffer = NULL;
    }
    probe_start("kgt");
    probe_str("f", q100_tag);
    probe_set("p", path);
    probe_set("b", buffer);
    probe_u32("sz", size);
    probe_end();
    q100_arm();
    answer = q100_title_fn(path, buffer, size);
    error = GetLastError();
    probe_start("kft");
    probe_str("f", q100_tag);
    probe_s32("r", (long) answer);
    q100_error_value(error);
    probe_hex("ext", q100_extended());
    probe_str("t", title);
    probe_end();
    if (unreadable != NULL) {
        VirtualFree(unreadable, 0, MEM_RELEASE);
    }
}

static void q100_kid_main(DWORD role)
{
    static const char digits[] = "0123456789ABCDEF";

    q100_kid_role = role;
    q100_kid_tag[0] = q100_mode_letter;
    q100_kid_tag[1] = digits[role & 0xF];
    q100_kid_tag[2] = '\0';
    probe_in_init(q100_id);
    q100_owner_make();
    q100_reset(q100_kid_tag, NULL, 0);
    probe_start("kidgo");
    probe_str("f", q100_tag);
    probe_u32("role", role);
    probe_end();
    if (role >= 1 && role <= 5) {
        q100_kid_color(role);
    } else if (role == 6 || role == 7) {
        q100_kid_font(role);
    } else if (role == 8 || role == 9) {
        q100_kid_find(role);
    } else if (role == 0xA) {
        q100_kid_print();
    } else if (role >= 0xB && role <= 0xE) {
        q100_kid_title(role);
    } else {
        q100_missing(q100_tag, "role");
    }
    DestroyWindow(q100_owner);
    q100_pump(100);
    ExitProcess(Q100_KID_CODE | role);
}

/* Starts this program as a child for one case, and waits for it, pumping messages. */
static void q100_kid_spawn(DWORD role)
{
    static const char digits[] = "0123456789ABCDEF";
    static char tag[8];
    char arguments[40];
    PROCESS_INFORMATION process;
    DWORD length;
    DWORD start;
    DWORD code = 0xFFFFFFFFUL;
    DWORD waited = WAIT_TIMEOUT;
    int stopped = 0;

    /* The last phase's time first: its name lives in the buffer about to be rewritten. */
    q100_phase_end();
    tag[0] = q100_mode_letter;
    tag[1] = digits[role & 0xF];
    tag[2] = '\0';
    if (q100_late(tag)) {
        return;
    }
    q100_phase(tag);
    lstrcpyA(arguments, q100_mode_word);
    lstrcatA(arguments, " " Q100_KID_WORD " ");
    length = (DWORD) lstrlenA(arguments);
    arguments[length++] = digits[role & 0xF];
    arguments[length] = '\0';
    probe_start("kid");
    probe_str("f", tag);
    probe_end();
    q100_arm();
    if (!probe_spawn_self(arguments, &process)) {
        DWORD error = GetLastError();

        probe_start("kidend");
        probe_str("f", tag);
        probe_u32("spawned", 0);
        q100_error_value(error);
        probe_end();
        return;
    }
    start = GetTickCount();
    while (GetTickCount() - start < Q100_KID_WAIT_MS) {
        waited = WaitForSingleObject(process.hProcess, 50);
        if (waited == WAIT_OBJECT_0) {
            break;
        }
        q100_pump(0);
    }
    if (waited != WAIT_OBJECT_0) {
        stopped = 1;
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, 5000);
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("kidend");
    probe_str("f", tag);
    probe_u32("stopped", (DWORD) stopped);
    probe_hex("code", code);
    probe_end();
    q100_pump(200);
}

/* ---- the entries ------------------------------------------------------------------------- */

static void q100_choose_mode(void)
{
    if (probe_has_argument(Q100_TYPES_WORD)) {
        q100_mode = Q100_MODE_TYPES;
        q100_id = Q100_TYPES_ID;
        q100_mode_word = Q100_TYPES_WORD;
        q100_mode_letter = 't';
    } else if (probe_has_argument(Q100_RULES_WORD)) {
        q100_mode = Q100_MODE_RULES;
        q100_id = Q100_RULES_ID;
        q100_mode_word = Q100_RULES_WORD;
        q100_mode_letter = 'r';
    } else if (probe_has_argument(Q100_NAMES_WORD)) {
        q100_mode = Q100_MODE_NAMES;
        q100_id = Q100_NAMES_ID;
        q100_mode_word = Q100_NAMES_WORD;
        q100_mode_letter = 'n';
    } else if (probe_has_argument(Q100_OLD_WORD)) {
        q100_mode = Q100_MODE_OLD;
        q100_id = Q100_OLD_ID;
        q100_mode_word = Q100_OLD_WORD;
        q100_mode_letter = 'o';
    } else if (probe_has_argument(Q100_COLOR_WORD)) {
        q100_mode = Q100_MODE_COLOR;
        q100_id = Q100_COLOR_ID;
        q100_mode_word = Q100_COLOR_WORD;
        q100_mode_letter = 'c';
    } else if (probe_has_argument(Q100_FIND_WORD)) {
        q100_mode = Q100_MODE_FIND;
        q100_id = Q100_FIND_ID;
        q100_mode_word = Q100_FIND_WORD;
        q100_mode_letter = 'f';
    } else if (probe_has_argument(Q100_TITLE_WORD)) {
        q100_mode = Q100_MODE_TITLE;
        q100_id = Q100_TITLE_ID;
        q100_mode_word = Q100_TITLE_WORD;
        q100_mode_letter = 'x';
    } else if (probe_has_argument(Q100_PULLT_WORD)) {
        q100_mode = Q100_MODE_PULLT;
        q100_id = Q100_PULLT_ID;
        q100_mode_word = Q100_PULLT_WORD;
        q100_mode_letter = 'b';
    } else if (probe_has_argument(Q100_PULL_WORD)) {
        q100_mode = Q100_MODE_PULL;
        q100_id = Q100_PULL_ID;
        q100_mode_word = Q100_PULL_WORD;
        q100_mode_letter = 'u';
    } else {
        q100_mode = Q100_MODE_DPOINTS;
        q100_id = Q100_DPOINTS_ID;
        q100_mode_word = Q100_DPOINTS_WORD;
        q100_mode_letter = 'd';
    }
}

/* Which fixture a mode works in: the Explorer boxes', the old box's, or none. */
static const char *q100_fixture_dir(void)
{
    switch (q100_mode) {
        case Q100_MODE_DPOINTS:
        case Q100_MODE_TYPES:
        case Q100_MODE_RULES:
        case Q100_MODE_NAMES:
            return Q100_DIR;
        case Q100_MODE_OLD:
            return Q100_OLD_DIR;
        default:
            return NULL;
    }
}

static void q100_fixture_for_mode(void)
{
    static const char *const fixture_folders[2] = {Q100_SUB_DIR, Q100_MIXED_DIR};

    if (q100_mode == Q100_MODE_OLD) {
        q100_fixture_make(Q100_OLD_DIR, q100_old_folders,
                          sizeof(q100_old_folders) / sizeof(q100_old_folders[0]), q100_old_files,
                          sizeof(q100_old_files) / sizeof(q100_old_files[0]));
    } else if (q100_fixture_dir() != NULL) {
        q100_fixture_make(Q100_DIR, fixture_folders, 2, q100_fixture_files,
                          sizeof(q100_fixture_files) / sizeof(q100_fixture_files[0]));
    }
}

static void q100_run_mode(void)
{
    DWORD role;
    DWORD index;

    switch (q100_mode) {
        case Q100_MODE_TYPES:
            q100_file_cases(q100_types_cases,
                            sizeof(q100_types_cases) / sizeof(q100_types_cases[0]));
            break;
        case Q100_MODE_RULES:
            q100_file_cases(q100_rules_cases,
                            sizeof(q100_rules_cases) / sizeof(q100_rules_cases[0]));
            break;
        case Q100_MODE_NAMES:
            q100_file_cases(q100_names_cases,
                            sizeof(q100_names_cases) / sizeof(q100_names_cases[0]));
            break;
        case Q100_MODE_OLD:
            q100_file_cases(q100_old_cases, sizeof(q100_old_cases) / sizeof(q100_old_cases[0]));
            break;
        case Q100_MODE_COLOR:
            ShowWindow(q100_owner, SW_HIDE);
            for (role = 1; role <= 7; role++) {
                q100_kid_spawn(role);
            }
            break;
        case Q100_MODE_FIND:
            q100_find_show(0, "fh0");
            q100_find_show(1, "fh1");
            for (index = 0; index < sizeof(q100_plains) / sizeof(q100_plains[0]); index++) {
                q100_plain_case(&q100_plains[index]);
            }
            q100_print_sizes();
            /* The children make owners of their own where this one stands. */
            ShowWindow(q100_owner, SW_HIDE);
            for (role = 8; role <= 0xE; role++) {
                /* B and C hand on a bad path: copy T2's entry, Q100CRSK, has them. */
                if (role != 0xB && role != 0xC) {
                    q100_kid_spawn(role);
                }
            }
            break;
        case Q100_MODE_TITLE:
            ShowWindow(q100_owner, SW_HIDE);
            q100_kid_spawn(0xB);
            q100_kid_spawn(0xC);
            break;
        case Q100_MODE_PULL:
        case Q100_MODE_PULLT:
            for (index = 0; index < sizeof(q100_pulls) / sizeof(q100_pulls[0]); index++) {
                q100_pull_case(&q100_pulls[index]);
            }
            break;
        default:
            q100_file_cases(q100_dpoints_cases,
                            sizeof(q100_dpoints_cases) / sizeof(q100_dpoints_cases[0]));
            break;
    }
}

/* Every change put back, checked again: the last word on the machine's state. */
static void q100_restore_line(int fixture_gone)
{
    DWORD left = q100_recent_check("end");
    int docs = q100_keep_restore(&q100_docs, "end");
    int all = left == 0 && docs && fixture_gone;

    probe_start("restore");
    probe_str("f", "end");
    probe_u32("restored", (DWORD) all);
    probe_u32("rec", left);
    probe_u32("docs", (DWORD) docs);
    probe_u32("fix", (DWORD) fixture_gone);
    probe_end();
}

void w95t_entry(void)
{
    int fixture_gone = 1;

    probe_no_fault_box();
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q100_started = GetTickCount();
    q100_instance = GetModuleHandleA(NULL);
    q100_docs.root = HKEY_CURRENT_USER;
    q100_choose_mode();
    probe_begin(q100_id);
    q100_bind();
    if (probe_has_argument(Q100_KID_WORD)) {
        q100_kid_main(probe_argument_hex(Q100_KID_WORD));
    }
    probe_in_init(q100_id);
    probe_env("start");
    q100_park();
    q100_bind_lines();
    probe_check(q100_comdlg != NULL, "comdlg");
    if (q100_mode == Q100_MODE_PULLT && FindWindowA("Shell_TrayWnd", NULL) == NULL) {
        /* Copy B's entry: without Explorer's taskbar there is no work area to measure against. */
        probe_start("absent");
        probe_str("w", "Shell_TrayWnd");
        probe_end();
        probe_env("end");
        probe_finish();
    }
    q100_base[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, q100_base);
    q100_fixture_for_mode();
    q100_recent_snapshot();
    q100_keep_snapshot(&q100_docs);
    q100_owner_make();
    q100_run_mode();
    q100_phase("end");
    DestroyWindow(q100_owner);
    q100_pump(100);
    SetCurrentDirectoryA(q100_base);
    if (q100_fixture_dir() != NULL) {
        fixture_gone = q100_fixture_wipe(q100_fixture_dir());
    }
    q100_restore_line(fixture_gone);
    q100_phase_end();
    probe_env("end");
    probe_finish();
}
