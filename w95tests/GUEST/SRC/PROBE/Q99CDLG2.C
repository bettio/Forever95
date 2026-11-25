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
 * What Q86CDLG left open about Windows 95's common dialogs, for a COMDLG32 of
 * our own: the Explorer-style Open box driven from the keyboard as a person
 * drives it, the rules that flags and filters no earlier case used decide,
 * Notepad's title after its own Open and Save As, the Unicode entry points,
 * and the Color and Font boxes with something chosen and OKed.
 *
 * Seven entries share this program, each with its own trace:
 *   Q99CDLG2 (/rules1, or no word) Look In set to (C:), the Desktop and My
 *            Computer, OK on a drive in My Computer's list, and which default
 *            extension a Save As adds under each kind of filter, after a type
 *            change, with lpstrDefExt NULL or empty, and to "NEW." and
 *            "NEW.XYZ";
 *   Q99KEYS  (/keys) the Open box by keybd_event: Tab round the box and
 *            back, Alt+I, Alt+T, Alt+N, a folder's name and Alt+O, Backspace
 *            in the edit and in the list, the arrows, Home and End, Enter on a
 *            folder, F2 left with Esc, Delete answered No, F5, letters typed
 *            in the list, Shift+F10's menu left with Esc;
 *   Q99KEYS2 (/lookkeys) Look In and Files of type by the keyboard, shut and
 *            dropped, F4 in each, a path, "*.bmp" and "d:" typed and entered;
 *   Q99FLAGS (/flags) Save As with the read-only box, a shortcut typed and
 *            chosen with and without OFN_NODEREFERENCELINKS, an invalid name
 *            with and without OFN_NOVALIDATE, OFN_NOTESTFILECREATE watched by a
 *            change notification on the folder, lpstrInitialDir NULL with and
 *            without a path in lpstrFile, lpstrFilter NULL, nFilterIndex 0 with
 *            and without a custom filter, nFilterIndex past the last type;
 *   Q99CDLG3 (/rules2) NOTEPAD.EXE's title after a file named on its command
 *            line, after each file its own Open box opened and after each
 *            name its own Save As box saved to;
 *   Q99WFORM (/wforms) the nine W forms, taken by ordinal, with valid
 *            structures and with lStructSize 0, in a child;
 *   Q99COLOR (/colors) in children, one box each: ChooseColorA with a basic
 *            colour chosen by the arrows and OKed; with Define Custom Colors,
 *            red, green and blue typed and Add to Custom Colors; ChooseFontA
 *            with a face, a style and a size chosen and OKed; with
 *            CF_LIMITSIZE and a size past the limit; with CF_TTONLY; with
 *            CF_FIXEDPITCHONLY.
 *
 * No box waits for a person. As in Q86CDLG, a timer on this program's window
 * "ow" (a TIMERPROC, which every modal loop of this thread dispatches) runs a
 * case's steps, one a tick; the hook traces what the box tells it, and keeps
 * a timer of its own that takes over should the TIMERPROC never fire; a guard
 * thread posts IDCANCEL, then IDNO, never IDOK or IDYES, to any box of this
 * process still up past the case's deadline. A box no step expected is read
 * and answered before the next step. A key goes out only while one of this
 * process's windows is in front (PROBEIN), and the state it left is read at
 * the next tick: the focus, the file name, the folder, the list's selection,
 * nFilterIndex and both combo boxes. No key is pressed that could OK a file
 * (that would add a document to the Start menu), Esc only goes out when a
 * label, a menu or a dropped list is there to take it, and Delete's prompt is
 * answered No. Notepad is driven by its own menu commands and by WM_SETTEXT,
 * both of which Windows 95 carries between processes.
 *
 * A child is this program with the entry's word and "/q99kid N": it writes
 * its own lines, never a verdict, and its parent waits for it. The fixture
 * C:\W95T\Q99 is made at the start and removed at the end. A call that
 * answers TRUE may add a document to the Start menu's Documents: as Q86CDLG
 * does, any shortcut new in C:\WINDOWS\Recent is listed and deleted and the
 * RecentDocs key put back after every case; Q99KEYS also keeps the Recycle
 * Bin's DefaultIcon key and C:\RECYCLED as they were, should Delete not ask.
 * Every entry ends with a "restore" line saying whether all of it is back.
 * Names this project's kernel lacks are taken with GetProcAddress, every
 * COMDLG32 call among them, so the program starts there too and says what it
 * missed.
 *
 * Lines, besides Q86CDLG's (dlg dlgc dlgo dlgk dlgf ctl cts tx cbn cbi cbd lbn
 * lbi lvn lvi hki hkn hkx hky hkr hk own cdm sel name act chk st stf ans nobox
 * stray noready endcancel ret ofn ofn2 ofn3 cwd kid kidgo kidend kret kcc kcf
 * kcf2 fix fixgone recent rec docs leftover regw bind reg missing phase time
 * late): key tkey now nowt nowf (a key, what it left), keys (a keyboard case's
 * watchdog and strays), esc (Esc sent or not), file bin (Delete's file and the
 * bin), look typ (Look In and the types by message), hkt (the test file at
 * CDN_FILEOK), chg (the change notification), cust (the custom filter after),
 * link (the shortcut copied), set cmd cbs cols fnts (the Color and Font boxes'
 * steps), kcu kcf3 (their results), wf wfn (the W forms), np npo npe npr nps
 * npt npf npend (Notepad), restore.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include "W95X.H"

/* ---- entries, limits and paths ----------------------------------------------------------- */

#define Q99_RULES_ID "Q99CDLG2"
#define Q99_KEYS_ID "Q99KEYS"
#define Q99_LOOK_ID "Q99KEYS2"
#define Q99_FLAGS_ID "Q99FLAGS"
#define Q99_NOTE_ID "Q99CDLG3"
#define Q99_WIDE_ID "Q99WFORM"
#define Q99_COLOR_ID "Q99COLOR"

/* probe_has_argument matches substrings: no word below is part of another. */
#define Q99_RULES_WORD "/rules1"
#define Q99_KEYS_WORD "/keys"
#define Q99_LOOK_WORD "/lookkeys"
#define Q99_FLAGS_WORD "/flags"
#define Q99_NOTE_WORD "/rules2"
#define Q99_WIDE_WORD "/wforms"
#define Q99_COLOR_WORD "/colors"
#define Q99_KID_WORD "/q99kid"

#define Q99_MODE_RULES 0
#define Q99_MODE_KEYS 1
#define Q99_MODE_LOOK 2
#define Q99_MODE_FLAGS 3
#define Q99_MODE_NOTE 4
#define Q99_MODE_WIDE 5
#define Q99_MODE_COLOR 6

#define Q99_KID_CODE 0x99000000UL
#define Q99_SENTINEL 0x9999
#define Q99_CUSTOM 0x99CD0000UL

#define Q99_TICK_MS 200
#define Q99_KID_TICK_MS 300
#define Q99_HOOK_TICK_MS 300
#define Q99_READY_TICKS 30
#define Q99_INIT_TICKS 10
#define Q99_BOX_TICKS 15
#define Q99_DEL_TICKS 10
#define Q99_MENU_TICKS 5
#define Q99_CLOSE_TICKS 15
#define Q99_END_TICKS 10
#define Q99_KID_IDLE_TICKS 25
#define Q99_KID_REREAD_TICKS 4
#define Q99_KID_CAPTURES 4
#define Q99_GUARD_MS 15000
#define Q99_KEYS_GUARD_MS 24000
#define Q99_WATCH_MS 23000
#define Q99_KID_GUARD_MS 9000
#define Q99_KID_WAIT_MS 14000
#define Q99_LATE_MS 30000
#define Q99_NP_WAIT_MS 4000
#define Q99_NP_EXIT_MS 5000
#define Q99_TIMER 0x99
#define Q99_HOOK_TIMER 0x9A

#define Q99_OWNER_CLASS "W95T_Q99"
#define Q99_DIR "C:\\W95T\\Q99"
#define Q99_SUB_DIR "C:\\W95T\\Q99\\SUB"
#define Q99_A_FILE "C:\\W95T\\Q99\\A.TXT"
#define Q99_LINK_FILE "C:\\W95T\\Q99\\LINK.LNK"
#define Q99_TEST_FILE "C:\\W95T\\Q99\\NEW9.TXT"
#define Q99_BIN_DIR "C:\\RECYCLED"
#define Q99_NOTEPAD "C:\\WINDOWS\\NOTEPAD.EXE"

#define Q99_EXPLORER_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer"
#define Q99_STREAMS_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Streams"
#define Q99_DOCS_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RecentDocs"
#define Q99_BIN_ICON_KEY "CLSID\\{645FF040-5081-101B-9F08-00AA002F954E}\\DefaultIcon"

/* NOTEPAD.EXE 4.00.950's commands: File > Open... and File > Save As... */
#define Q99_NP_OPEN 10
#define Q99_NP_SAVEAS 2

/* ---- COMDLG32's names, as Windows 95's own headers spell them ---------------------------- */

#define Q99_OFN_SIZE 76
#define Q99_OFN_READONLY 0x00000001UL
#define Q99_OFN_OVERWRITEPROMPT 0x00000002UL
#define Q99_OFN_HIDEREADONLY 0x00000004UL
#define Q99_OFN_SHOWHELP 0x00000010UL
#define Q99_OFN_ENABLEHOOK 0x00000020UL
#define Q99_OFN_NOVALIDATE 0x00000100UL
#define Q99_OFN_PATHMUSTEXIST 0x00000800UL
#define Q99_OFN_FILEMUSTEXIST 0x00001000UL
#define Q99_OFN_NOTESTFILECREATE 0x00010000UL
#define Q99_OFN_EXPLORER 0x00080000UL
#define Q99_OFN_NODEREFERENCELINKS 0x00100000UL

/* CDN_FIRST is (0U-601U); each notification counts down from it. */
#define Q99_CDN_INITDONE (0U - 601U)
#define Q99_CDN_SELCHANGE (0U - 602U)
#define Q99_CDN_FOLDERCHANGE (0U - 603U)
#define Q99_CDN_SHAREVIOLATION (0U - 604U)
#define Q99_CDN_HELP (0U - 605U)
#define Q99_CDN_FILEOK (0U - 606U)
#define Q99_CDN_TYPECHANGE (0U - 607U)

#define Q99_CDM_GETSPEC (WM_USER + 100)
#define Q99_CDM_GETFILEPATH (WM_USER + 101)
#define Q99_CDM_GETFOLDERPATH (WM_USER + 102)
#define Q99_CDM_GETFOLDERIDLIST (WM_USER + 103)
#define Q99_CDM_SETCONTROLTEXT (WM_USER + 104)

/* The boxes' controls, as DLGS.H numbers them. */
#define Q99_CHX1 0x0410
#define Q99_CMB1 0x0470
#define Q99_CMB2 0x0471
#define Q99_EDT1 0x0480

/* The Color box's: Define Custom Colors, Add to Custom Colors, the six edits. */
#define Q99_CC_DEFINE 719
#define Q99_CC_ADD 712
#define Q99_CC_HUE 703
#define Q99_CC_RED 706
#define Q99_CC_GREEN 707
#define Q99_CC_BLUE 708

/* The Font box's face, style and size. */
#define Q99_CF_FACE 1136
#define Q99_CF_STYLE 1137
#define Q99_CF_SIZE 1138

#define Q99_CC_RGBINIT 0x00000001UL
#define Q99_CC_ENABLEHOOK 0x00000010UL

#define Q99_CF_SCREENFONTS 0x00000001UL
#define Q99_CF_ENABLEHOOK 0x00000008UL
#define Q99_CF_INITTOLOGFONTSTRUCT 0x00000040UL
#define Q99_CF_EFFECTS 0x00000100UL
#define Q99_CF_LIMITSIZE 0x00002000UL
#define Q99_CF_FIXEDPITCHONLY 0x00004000UL
#define Q99_CF_TTONLY 0x00040000UL

#define Q99_FR_DOWN 0x00000001UL
#define Q99_PD_PRINTSETUP 0x00000040UL
#define Q99_PSD_INTHOUSANDTHSOFINCHES 0x00000004UL

#define Q99_WM_CHOOSEFONT_GETLOGFONT (WM_USER + 1)

/* Combo box codes VC2's headers may lack. */
#define Q99_CBN_SELCHANGE 1
#define Q99_CBN_DROPDOWN 7
#define Q99_CBN_CLOSEUP 8

/* COMCTL32's list view, for the shell's view inside the Open box. */
#define Q99_LVM_GETITEMCOUNT 0x1004
#define Q99_LVM_GETNEXTITEM 0x100C
#define Q99_LVM_GETITEMRECT 0x100E
#define Q99_LVM_SETITEMSTATE 0x102B
#define Q99_LVM_GETITEMSTATE 0x102C
#define Q99_LVM_GETITEMTEXTA 0x102D
#define Q99_LVNI_FOCUSED 0x0001
#define Q99_LVNI_SELECTED 0x0002
#define Q99_LVIS_FOCUSED 0x0001
#define Q99_LVIS_SELECTED 0x0002

/* FindFirstChangeNotificationA's filter for names made and removed. */
#define Q99_CHANGE_FILE_NAME 0x00000001UL

/* ---- structures -------------------------------------------------------------------------- */

typedef UINT(CALLBACK *Q99Hook)(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam);

typedef struct Q99OpenFileName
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
    Q99Hook lpfnHook;
    LPCSTR lpTemplateName;
} Q99OpenFileName;

typedef struct Q99Nmhdr
{
    HWND hwndFrom;
    UINT idFrom;
    UINT code;
} Q99Nmhdr;

typedef struct Q99OfNotify
{
    Q99Nmhdr hdr;
    Q99OpenFileName *lpOFN;
    LPSTR pszFile;
} Q99OfNotify;

typedef struct Q99FindReplace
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
    Q99Hook lpfnHook;
    LPCSTR lpTemplateName;
} Q99FindReplace;

typedef struct Q99ChooseColor
{
    DWORD lStructSize;
    HWND hwndOwner;
    HWND hInstance;
    COLORREF rgbResult;
    COLORREF *lpCustColors;
    DWORD Flags;
    LPARAM lCustData;
    Q99Hook lpfnHook;
    LPCSTR lpTemplateName;
} Q99ChooseColor;

typedef struct Q99ChooseFont
{
    DWORD lStructSize;
    HWND hwndOwner;
    HDC hDC;
    void *lpLogFont;
    INT iPointSize;
    DWORD Flags;
    COLORREF rgbColors;
    LPARAM lCustData;
    Q99Hook lpfnHook;
    LPCSTR lpTemplateName;
    HINSTANCE hInstance;
    LPSTR lpszStyle;
    WORD nFontType;
    WORD wPad;
    INT nSizeMin;
    INT nSizeMax;
} Q99ChooseFont;

/* Byte-packed, as Windows 95's COMMDLG.H packs it: 66 bytes. */
#pragma pack(1)
typedef struct Q99PrintDlg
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
    Q99Hook lpfnPrintHook;
    Q99Hook lpfnSetupHook;
    LPCSTR lpPrintTemplateName;
    LPCSTR lpSetupTemplateName;
    HGLOBAL hPrintTemplate;
    HGLOBAL hSetupTemplate;
} Q99PrintDlg;
#pragma pack()

typedef struct Q99PageSetup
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
    Q99Hook lpfnPageSetupHook;
    Q99Hook lpfnPagePaintHook;
    LPCSTR lpPageSetupTemplateName;
    HGLOBAL hPageSetupTemplate;
} Q99PageSetup;

/* LOGFONTW: the face name in 32 WCHARs, 92 bytes in all. */
typedef struct Q99LogFontW
{
    LONG lfHeight;
    LONG lfWidth;
    LONG lfEscapement;
    LONG lfOrientation;
    LONG lfWeight;
    BYTE lfItalic;
    BYTE lfUnderline;
    BYTE lfStrikeOut;
    BYTE lfCharSet;
    BYTE lfOutPrecision;
    BYTE lfClipPrecision;
    BYTE lfQuality;
    BYTE lfPitchAndFamily;
    WCHAR lfFaceName[32];
} Q99LogFontW;

typedef struct Q99LvItem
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
} Q99LvItem;

typedef struct Q99Seek
{
    HWND found;
    HWND skip;
    DWORD pid;
} Q99Seek;

#define Q99_KEEP_MAX 40
#define Q99_KEEP_NAME 32
#define Q99_KEEP_DATA 600

typedef struct Q99Value
{
    char name[Q99_KEEP_NAME];
    DWORD type;
    DWORD size;
    BYTE data[Q99_KEEP_DATA];
} Q99Value;

/* A registry key's values as they were found, to be put back exactly. */
typedef struct Q99Keep
{
    HKEY root;
    const char *path;
    const char *tag;
    Q99Value *values;
    DWORD capacity;
    DWORD count;
    int had;
    int over;
} Q99Keep;

typedef BOOL(WINAPI *Q99FileFn)(Q99OpenFileName *ofn);
typedef HWND(WINAPI *Q99FindFn)(Q99FindReplace *find);
typedef BOOL(WINAPI *Q99ColorFn)(Q99ChooseColor *color);
typedef BOOL(WINAPI *Q99FontFn)(Q99ChooseFont *font);
typedef DWORD(WINAPI *Q99ErrorFn)(void);
typedef BOOL(WINAPI *Q99PidlFn)(const void *pidl, LPSTR path);
/* Every W form but GetFileTitleW takes one structure and answers in EAX. */
typedef DWORD(WINAPI *Q99OneFn)(void *structure);
typedef short(WINAPI *Q99WideTitleFn)(const WCHAR *file, WCHAR *title, WORD size);
typedef HANDLE(WINAPI *Q99ChangeFn)(LPCSTR path, BOOL subtree, DWORD filter);
typedef BOOL(WINAPI *Q99CloseChangeFn)(HANDLE handle);

/* ---- steps and cases --------------------------------------------------------------------- */

#define Q99_OP_END 0
#define Q99_OP_READY 1   /* the box up: read it (arg 1: its head alone), picture it */
#define Q99_OP_CDM 2     /* every CDM_ question */
#define Q99_OP_SELECT 3  /* text: an item of the shell's list, by its name */
#define Q99_OP_NAME 4    /* text into the file name by CDM_SETCONTROLTEXT */
#define Q99_OP_OK 5
#define Q99_OP_CANCEL 6
#define Q99_OP_BOX 7     /* a box raised: read, picture (text), answer arg */
#define Q99_OP_CHECK 8   /* the read-only box set to arg */
#define Q99_OP_SHOT 9
#define Q99_OP_STATE 10
#define Q99_OP_WAIT 11
#define Q99_OP_KEY 12    /* arg: the key, a modifier above it; text: its name */
#define Q99_OP_TYPE 13   /* text typed into the file name, emptied first */
#define Q99_OP_ESCEDIT 14 /* Esc when a label is being edited */
#define Q99_OP_ESCMENU 15 /* the open menu read and pictured (text), then Esc */
#define Q99_OP_ESCDROP 16 /* Esc when a combo box is dropped */
#define Q99_OP_DELNO 17  /* the delete prompt read, pictured (text) and answered No */
#define Q99_OP_FILECHK 18
#define Q99_OP_LOOKIN 19  /* text: Look In's item chosen by messages */
#define Q99_OP_TYPEMSG 20 /* arg: Files of type's item chosen by messages */
#define Q99_OP_FOCUS 21   /* the shell's list given the focus */
#define Q99_OP_COMMAND 22 /* WM_COMMAND arg posted to the box */
#define Q99_OP_SETTEXT 23 /* text into control arg */
#define Q99_OP_CBSEL 24   /* text chosen in combo box arg, then CBN_SELCHANGE */
#define Q99_OP_COMBO 25   /* combo box arg's items */
#define Q99_OP_COLORS 26  /* the Color box's six edits */
#define Q99_OP_FONTS 27   /* the Font box's three fields and its LOGFONT */

#define Q99_SHIFT 0x0100
#define Q99_ALT 0x0200

typedef struct Q99Step
{
    BYTE op;
    WORD arg;
    const char *text;
} Q99Step;

#define Q99_FILTER_TEXT 0
#define Q99_FILTER_NONE 1
#define Q99_FILTER_DATA 2
#define Q99_FILTER_ALL 3
#define Q99_FILTER_BOTH 4
#define Q99_FILTER_WILD 5

#define Q99_DIR_FIXTURE 0
#define Q99_DIR_NULL 1

typedef struct Q99FileCase
{
    const char *tag;
    const char *shot;
    BYTE save;
    BYTE full;
    BYTE filter;
    BYTE index;
    BYTE custom;
    BYTE dir;
    BYTE watch;
    BYTE keys;
    DWORD flags;
    const char *defext;
    const char *file;
    const Q99Step *steps;
} Q99FileCase;

typedef struct Q99Wide
{
    WORD ordinal;
    const char *name;
    BYTE kind;
} Q99Wide;

#define Q99_W_COLOR 0
#define Q99_W_FONT 1
#define Q99_W_FIND 2
#define Q99_W_TITLE 3
#define Q99_W_OPEN 4
#define Q99_W_SETUP 5
#define Q99_W_PRINT 6

/* ---- the steps of each case -------------------------------------------------------------- */

static const Q99Step q99_steps_look[] = {
    {Q99_OP_READY, 0, NULL},
    {Q99_OP_CANCEL, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

/*
 * The Open box from the keyboard (Q99KEYS). Each key's effect is read at the
 * next tick; a folder change gets a tick of its own first. "sub" and Alt+O
 * open a folder, never a file, and the letters only select: no key OKs a
 * file. The pause before "l2" is longer than the list's typing timeout, so
 * that "l2" starts a search of its own.
 */
static const Q99Step q99_steps_keys[] = {
    {Q99_OP_READY, 0, NULL},
    {Q99_OP_KEY, VK_TAB, "tab1"},
    {Q99_OP_KEY, VK_TAB, "tab2"},
    {Q99_OP_KEY, VK_TAB, "tab3"},
    {Q99_OP_KEY, VK_TAB, "tab4"},
    {Q99_OP_KEY, VK_TAB, "tab5"},
    {Q99_OP_KEY, VK_TAB, "tab6"},
    {Q99_OP_KEY, VK_TAB, "tab7"},
    {Q99_OP_KEY, VK_TAB, "tab8"},
    {Q99_OP_KEY, VK_TAB, "tab9"},
    {Q99_OP_KEY, Q99_SHIFT | VK_TAB, "stab1"},
    {Q99_OP_KEY, Q99_SHIFT | VK_TAB, "stab2"},
    {Q99_OP_KEY, Q99_ALT | 'I', "alt-i"},
    {Q99_OP_KEY, Q99_ALT | 'T', "alt-t"},
    {Q99_OP_KEY, Q99_ALT | 'N', "alt-n"},
    {Q99_OP_TYPE, 0, "sub"},
    {Q99_OP_KEY, Q99_ALT | 'O', "alt-o"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, Q99_ALT | 'N', "alt-n2"},
    {Q99_OP_KEY, VK_BACK, "bs-edit"},
    {Q99_OP_KEY, Q99_SHIFT | VK_TAB, "to-list"},
    {Q99_OP_KEY, VK_BACK, "bs-list"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, VK_DOWN, "down1"},
    {Q99_OP_KEY, VK_DOWN, "down2"},
    {Q99_OP_KEY, VK_UP, "up"},
    {Q99_OP_KEY, VK_END, "end"},
    {Q99_OP_KEY, VK_HOME, "home"},
    {Q99_OP_KEY, VK_RIGHT, "right"},
    {Q99_OP_KEY, VK_RETURN, "enter-sub"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, VK_BACK, "bs-up"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, VK_HOME, "home2"},
    {Q99_OP_KEY, VK_DOWN, "to-a"},
    {Q99_OP_KEY, VK_F2, "f2"},
    {Q99_OP_ESCEDIT, 0, NULL},
    {Q99_OP_KEY, VK_DELETE, "del"},
    {Q99_OP_DELNO, 0, "Q99K02"},
    {Q99_OP_FILECHK, 0, NULL},
    {Q99_OP_KEY, VK_F5, "f5"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, 'L', "l"},
    {Q99_OP_KEY, 'O', "o"},
    {Q99_OP_KEY, 'N', "n"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, 'L', "l2"},
    {Q99_OP_KEY, 'L', "l3"},
    {Q99_OP_KEY, Q99_SHIFT | VK_F10, "s-f10"},
    {Q99_OP_ESCMENU, 0, "Q99K03"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_CANCEL, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

/*
 * Look In and Files of type from the keyboard (Q99KEYS2): shut, then
 * dropped, Enter and Esc, F4 with the focus in each; then typed patterns.
 * Esc only goes out to a dropped list (it would cancel the box otherwise).
 */
static const Q99Step q99_steps_combo_keys[] = {
    {Q99_OP_READY, 0, NULL},
    {Q99_OP_KEY, Q99_ALT | 'I', "alt-i"},
    {Q99_OP_KEY, VK_UP, "up-shut"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, VK_DOWN, "dn-shut"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, VK_F4, "f4-look"},
    {Q99_OP_SHOT, 0, "Q99L01"},
    {Q99_OP_KEY, VK_UP, "up-drop"},
    {Q99_OP_KEY, VK_UP, "up-drop2"},
    {Q99_OP_KEY, VK_RETURN, "enter-drop"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, Q99_ALT | VK_DOWN, "alt-down"},
    {Q99_OP_ESCDROP, 0, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, Q99_ALT | 'N', "alt-n"},
    {Q99_OP_TYPE, 0, "c:\\w95t\\q99"},
    {Q99_OP_KEY, VK_RETURN, "enter-path"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, Q99_ALT | 'T', "alt-t"},
    {Q99_OP_KEY, VK_DOWN, "dn-type"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, VK_UP, "up-type"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, Q99_ALT | VK_DOWN, "alt-dn-t"},
    {Q99_OP_SHOT, 0, "Q99L02"},
    {Q99_OP_KEY, VK_DOWN, "dn-drop-t"},
    {Q99_OP_KEY, VK_RETURN, "enter-t"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, VK_F4, "f4-type"},
    {Q99_OP_ESCDROP, 0, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_KEY, Q99_ALT | 'N', "alt-n2"},
    {Q99_OP_TYPE, 0, "*.bmp"},
    {Q99_OP_KEY, VK_RETURN, "enter-bmp"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_SHOT, 0, "Q99L03"},
    {Q99_OP_KEY, Q99_ALT | 'N', "alt-n3"},
    {Q99_OP_TYPE, 0, "d:"},
    {Q99_OP_KEY, VK_RETURN, "enter-d"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_SHOT, 0, "Q99L04"},
    {Q99_OP_CANCEL, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

/*
 * Look In by messages to (C:), My Computer and the Desktop, each from a folder
 * whose chain holds it (the shut list holds only the chain); then OK on My
 * Computer and on (C:) in the list, the list holding the focus as a click
 * would leave it.
 */
static const Q99Step q99_steps_lookin[] = {
    {Q99_OP_READY, 0, NULL},
    {Q99_OP_LOOKIN, 0, "(C:)"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_STATE, 0, NULL},
    {Q99_OP_CDM, 0, NULL},
    {Q99_OP_LOOKIN, 0, "My Computer"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_STATE, 0, NULL},
    {Q99_OP_CDM, 0, NULL},
    {Q99_OP_SHOT, 0, "Q99R02"},
    {Q99_OP_LOOKIN, 0, "Desktop"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_STATE, 0, NULL},
    {Q99_OP_CDM, 0, NULL},
    {Q99_OP_SHOT, 0, "Q99R01"},
    {Q99_OP_SELECT, 0, "My Computer"},
    {Q99_OP_FOCUS, 0, NULL},
    {Q99_OP_OK, 0, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_STATE, 0, NULL},
    {Q99_OP_CDM, 0, NULL},
    {Q99_OP_SELECT, 0, "(C:)"},
    {Q99_OP_FOCUS, 0, NULL},
    {Q99_OP_OK, 0, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_STATE, 0, NULL},
    {Q99_OP_CDM, 0, NULL},
    {Q99_OP_CANCEL, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

static const Q99Step q99_steps_new[] = {
    {Q99_OP_READY, 0, NULL}, {Q99_OP_NAME, 0, "NEW"}, {Q99_OP_OK, 0, NULL}, {Q99_OP_END, 0, NULL},
};

static const Q99Step q99_steps_new_dot[] = {
    {Q99_OP_READY, 0, NULL}, {Q99_OP_NAME, 0, "NEW."}, {Q99_OP_OK, 0, NULL}, {Q99_OP_END, 0, NULL},
};

static const Q99Step q99_steps_new_xyz[] = {
    {Q99_OP_READY, 0, NULL},
    {Q99_OP_NAME, 0, "NEW.XYZ"},
    {Q99_OP_OK, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

/* The second type chosen as Look In's handler wants it: dropped, chosen, closed. */
static const Q99Step q99_steps_type_new[] = {
    {Q99_OP_READY, 0, NULL}, {Q99_OP_TYPEMSG, 1, NULL}, {Q99_OP_NAME, 0, "NEW"},
    {Q99_OP_OK, 0, NULL},    {Q99_OP_END, 0, NULL},
};

static const Q99Step q99_steps_save_readonly[] = {
    {Q99_OP_READY, 0, NULL}, {Q99_OP_CHECK, 1, NULL}, {Q99_OP_NAME, 0, "NEW"},
    {Q99_OP_OK, 0, NULL},    {Q99_OP_END, 0, NULL},
};

static const Q99Step q99_steps_link_typed[] = {
    {Q99_OP_READY, 0, NULL},
    {Q99_OP_NAME, 0, "LINK.LNK"},
    {Q99_OP_OK, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

static const Q99Step q99_steps_link_chosen[] = {
    {Q99_OP_READY, 0, NULL}, {Q99_OP_SELECT, 0, "Link"}, {Q99_OP_FOCUS, 0, NULL},
    {Q99_OP_OK, 0, NULL},    {Q99_OP_END, 0, NULL},
};

static const Q99Step q99_steps_invalid[] = {
    {Q99_OP_READY, 0, NULL},          {Q99_OP_NAME, 0, "A<B"}, {Q99_OP_OK, 0, NULL},
    {Q99_OP_BOX, IDOK, "Q99F02"},     {Q99_OP_STATE, 0, NULL}, {Q99_OP_CANCEL, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

static const Q99Step q99_steps_invalid_ok[] = {
    {Q99_OP_READY, 0, NULL}, {Q99_OP_NAME, 0, "A<B"}, {Q99_OP_OK, 0, NULL}, {Q99_OP_END, 0, NULL},
};

static const Q99Step q99_steps_new9[] = {
    {Q99_OP_READY, 0, NULL},
    {Q99_OP_NAME, 0, "NEW9.TXT"},
    {Q99_OP_OK, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

/* The Color box: a basic colour by the arrows, from the one RGB(0,128,0) chose. */
static const Q99Step q99_steps_color_pick[] = {
    {Q99_OP_READY, 1, NULL},          {Q99_OP_KEY, VK_RIGHT, "right1"},
    {Q99_OP_KEY, VK_RIGHT, "right2"}, {Q99_OP_KEY, VK_DOWN, "down"},
    {Q99_OP_SHOT, 0, "Q99C01"},       {Q99_OP_OK, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

/* Define Custom Colors, red 10, green 20 and blue 30 typed, Add to Custom Colors. */
static const Q99Step q99_steps_color_define[] = {
    {Q99_OP_READY, 1, NULL},
    {Q99_OP_COMMAND, Q99_CC_DEFINE, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_COLORS, 0, NULL},
    {Q99_OP_SETTEXT, Q99_CC_RED, "10"},
    {Q99_OP_SETTEXT, Q99_CC_GREEN, "20"},
    {Q99_OP_SETTEXT, Q99_CC_BLUE, "30"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_COLORS, 0, NULL},
    {Q99_OP_COMMAND, Q99_CC_ADD, NULL},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_COLORS, 0, NULL},
    {Q99_OP_SHOT, 0, "Q99C02"},
    {Q99_OP_OK, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

static const Q99Step q99_steps_font_pick[] = {
    {Q99_OP_READY, 1, NULL},
    {Q99_OP_CBSEL, Q99_CF_FACE, "Arial"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_CBSEL, Q99_CF_STYLE, "Bold"},
    {Q99_OP_CBSEL, Q99_CF_SIZE, "12"},
    {Q99_OP_WAIT, 0, NULL},
    {Q99_OP_FONTS, 0, NULL},
    {Q99_OP_SHOT, 0, "Q99C03"},
    {Q99_OP_OK, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

/* A size past CF_LIMITSIZE's 8 to 12, OKed: the box that says so, then Cancel. */
static const Q99Step q99_steps_font_limit[] = {
    {Q99_OP_READY, 1, NULL},
    {Q99_OP_COMBO, Q99_CF_SIZE, NULL},
    {Q99_OP_SETTEXT, Q99_CF_SIZE, "72"},
    {Q99_OP_OK, 0, NULL},
    {Q99_OP_BOX, IDOK, "Q99C04"},
    {Q99_OP_FONTS, 0, NULL},
    {Q99_OP_CANCEL, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

static const Q99Step q99_steps_font_list[] = {
    {Q99_OP_READY, 1, NULL},
    {Q99_OP_COMBO, Q99_CF_FACE, NULL},
    {Q99_OP_CANCEL, 0, NULL},
    {Q99_OP_END, 0, NULL},
};

/* ---- the cases --------------------------------------------------------------------------- */

#define Q99_EH (Q99_OFN_EXPLORER | Q99_OFN_ENABLEHOOK)
#define Q99_OPEN_FLAGS (Q99_EH | Q99_OFN_HIDEREADONLY | Q99_OFN_FILEMUSTEXIST)
#define Q99_SAVE_FLAGS (Q99_EH | Q99_OFN_HIDEREADONLY | Q99_OFN_PATHMUSTEXIST)

/*
 * tag, shot, save, full, filter, index, custom, dir, watch, keys, flags, defext,
 * file, steps
 */
static const Q99FileCase q99_keys_cases[] = {
    /* No OFN_HIDEREADONLY, and Help shown: every control is in the Tab order. */
    {"k1", "Q99K01", 0, 0, Q99_FILTER_TEXT, 1, 0, Q99_DIR_FIXTURE, 0, 1,
     Q99_EH | Q99_OFN_SHOWHELP | Q99_OFN_FILEMUSTEXIST, NULL, NULL, q99_steps_keys},
};

static const Q99FileCase q99_look_cases[] = {
    {"k2", NULL, 0, 0, Q99_FILTER_TEXT, 1, 0, Q99_DIR_FIXTURE, 0, 1, Q99_OPEN_FLAGS, NULL, NULL,
     q99_steps_combo_keys},
};

static const Q99FileCase q99_rules_cases[] = {
    {"lk", NULL, 0, 0, Q99_FILTER_TEXT, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_OPEN_FLAGS, NULL, NULL,
     q99_steps_lookin},
    /* The default extension: each kind of filter, then a type change, NULL and "". */
    {"x1", NULL, 1, 0, Q99_FILTER_DATA, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_SAVE_FLAGS, "TXT", NULL,
     q99_steps_new},
    {"x2", NULL, 1, 0, Q99_FILTER_ALL, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_SAVE_FLAGS, "TXT", NULL,
     q99_steps_new},
    {"x3", NULL, 1, 0, Q99_FILTER_BOTH, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_SAVE_FLAGS, "TXT", NULL,
     q99_steps_new},
    {"x4", NULL, 1, 0, Q99_FILTER_DATA, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_SAVE_FLAGS, NULL, NULL,
     q99_steps_new},
    {"x5", NULL, 1, 0, Q99_FILTER_DATA, 2, 0, Q99_DIR_FIXTURE, 0, 0, Q99_SAVE_FLAGS, "TXT", NULL,
     q99_steps_new},
    {"x6", NULL, 1, 0, Q99_FILTER_DATA, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_SAVE_FLAGS, "TXT", NULL,
     q99_steps_type_new},
    {"x7", NULL, 1, 0, Q99_FILTER_WILD, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_SAVE_FLAGS, "TXT", NULL,
     q99_steps_new},
    {"x8", NULL, 1, 0, Q99_FILTER_DATA, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_SAVE_FLAGS, "", NULL,
     q99_steps_new},
    {"x9", NULL, 1, 0, Q99_FILTER_DATA, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_SAVE_FLAGS, "TXT", NULL,
     q99_steps_new_dot},
    {"xa", NULL, 1, 0, Q99_FILTER_DATA, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_SAVE_FLAGS, "TXT", NULL,
     q99_steps_new_xyz},
};

static const Q99FileCase q99_flags_cases[] = {
    /* Save As without OFN_HIDEREADONLY: the read-only box, checked, then OK. */
    {"sr", "Q99F01", 1, 0, Q99_FILTER_TEXT, 1, 0, Q99_DIR_FIXTURE, 0, 0,
     Q99_EH | Q99_OFN_PATHMUSTEXIST, "TXT", NULL, q99_steps_save_readonly},
    {"lt", NULL, 0, 0, Q99_FILTER_ALL, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_OPEN_FLAGS, NULL, NULL,
     q99_steps_link_typed},
    {"ltn", NULL, 0, 0, Q99_FILTER_ALL, 1, 0, Q99_DIR_FIXTURE, 0, 0,
     Q99_OPEN_FLAGS | Q99_OFN_NODEREFERENCELINKS, NULL, NULL, q99_steps_link_typed},
    {"ls", NULL, 0, 0, Q99_FILTER_ALL, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_OPEN_FLAGS, NULL, NULL,
     q99_steps_link_chosen},
    {"lsn", NULL, 0, 0, Q99_FILTER_ALL, 1, 0, Q99_DIR_FIXTURE, 0, 0,
     Q99_OPEN_FLAGS | Q99_OFN_NODEREFERENCELINKS, NULL, NULL, q99_steps_link_chosen},
    {"v0", NULL, 1, 0, Q99_FILTER_TEXT, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_SAVE_FLAGS, NULL, NULL,
     q99_steps_invalid},
    {"v1", NULL, 1, 0, Q99_FILTER_TEXT, 1, 0, Q99_DIR_FIXTURE, 0, 0,
     Q99_SAVE_FLAGS | Q99_OFN_NOVALIDATE, NULL, NULL, q99_steps_invalid_ok},
    {"t0", NULL, 1, 0, Q99_FILTER_TEXT, 1, 0, Q99_DIR_FIXTURE, 1, 0, Q99_SAVE_FLAGS, NULL, NULL,
     q99_steps_new9},
    {"t1", NULL, 1, 0, Q99_FILTER_TEXT, 1, 0, Q99_DIR_FIXTURE, 1, 0,
     Q99_SAVE_FLAGS | Q99_OFN_NOTESTFILECREATE, NULL, NULL, q99_steps_new9},
    {"n0", NULL, 0, 0, Q99_FILTER_TEXT, 1, 0, Q99_DIR_NULL, 0, 0, Q99_OPEN_FLAGS, NULL, NULL,
     q99_steps_look},
    {"n1", NULL, 0, 0, Q99_FILTER_TEXT, 1, 0, Q99_DIR_NULL, 0, 0, Q99_OPEN_FLAGS, NULL,
     Q99_A_FILE, q99_steps_look},
    {"nf", "Q99F03", 0, 1, Q99_FILTER_NONE, 1, 0, Q99_DIR_FIXTURE, 0, 0, Q99_OPEN_FLAGS, NULL,
     NULL, q99_steps_look},
    {"c0", "Q99F04", 0, 1, Q99_FILTER_TEXT, 0, 1, Q99_DIR_FIXTURE, 0, 0, Q99_OPEN_FLAGS, NULL,
     NULL, q99_steps_look},
    {"c1", NULL, 0, 1, Q99_FILTER_TEXT, 0, 0, Q99_DIR_FIXTURE, 0, 0, Q99_OPEN_FLAGS, NULL, NULL,
     q99_steps_look},
    {"c9", NULL, 0, 1, Q99_FILTER_TEXT, 9, 0, Q99_DIR_FIXTURE, 0, 0, Q99_OPEN_FLAGS, NULL, NULL,
     q99_steps_look},
};

/* COMDLG32 4.00's W forms, every one at its own ordinal. */
static const Q99Wide q99_wides[] = {
    {2, "ChooseColorW", Q99_W_COLOR},      {4, "ChooseFontW", Q99_W_FONT},
    {7, "FindTextW", Q99_W_FIND},          {9, "GetFileTitleW", Q99_W_TITLE},
    {11, "GetOpenFileNameW", Q99_W_OPEN},  {13, "GetSaveFileNameW", Q99_W_OPEN},
    {15, "PageSetupDlgW", Q99_W_SETUP},    {17, "PrintDlgW", Q99_W_PRINT},
    {19, "ReplaceTextW", Q99_W_FIND},
};

static const char *const q99_fixture_files[] = {
    "C:\\W95T\\Q99\\A.TXT",
    "C:\\W95T\\Q99\\B.TXT",
    "C:\\W95T\\Q99\\C.DAT",
    "C:\\W95T\\Q99\\LOCK.TXT",
    "C:\\W95T\\Q99\\Long File Name.txt",
    "C:\\W95T\\Q99\\PIC.BMP",
    "C:\\W95T\\Q99\\SUB\\D.TXT",
};

/* Notepad's files: capitals in 8.3, a long name, an unregistered type, none, small letters. */
static const char *const q99_note_files[] = {
    "C:\\W95T\\Q99\\README.TXT", "C:\\W95T\\Q99\\Long Name.txt", "C:\\W95T\\Q99\\DATA.DAT",
    "C:\\W95T\\Q99\\NOEXT",      "C:\\W95T\\Q99\\lower.txt",
};

typedef struct Q99NoteCase
{
    const char *tag;
    UINT command;
    const char *path;
} Q99NoteCase;

static const Q99NoteCase q99_note_cases[] = {
    {"o1", Q99_NP_OPEN, "C:\\W95T\\Q99\\README.TXT"},
    {"o2", Q99_NP_OPEN, "C:\\W95T\\Q99\\Long Name.txt"},
    {"o3", Q99_NP_OPEN, "C:\\W95T\\Q99\\DATA.DAT"},
    {"o4", Q99_NP_OPEN, "C:\\W95T\\Q99\\NOEXT"},
    {"o5", Q99_NP_OPEN, "C:\\W95T\\Q99\\lower.txt"},
    {"s1", Q99_NP_SAVEAS, "C:\\W95T\\Q99\\SAVED.TXT"},
    {"s2", Q99_NP_SAVEAS, "C:\\W95T\\Q99\\Saved Long.txt"},
    {"s3", Q99_NP_SAVEAS, "C:\\W95T\\Q99\\SAVEDNX"},
};

/* What a Save As may leave, removed after each case so that later lists stay alike. */
static const char *const q99_leftover_files[] = {
    "C:\\W95T\\Q99\\NEW",          "C:\\W95T\\Q99\\NEW.TXT",       "C:\\W95T\\Q99\\NEW.DAT",
    "C:\\W95T\\Q99\\NEW.XYZ",      "C:\\W95T\\Q99\\NEW9.TXT",      "C:\\W95T\\Q99\\SAVED.TXT",
    "C:\\W95T\\Q99\\Saved Long.txt", "C:\\W95T\\Q99\\SAVEDNX",     "C:\\W95T\\Q99\\SAVEDNX.TXT",
};

/* Literals end in one NUL of their own, so each list ends in two. */
static const char q99_filter_text[] = "Text Documents (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
static const char q99_filter_data[] = "Data (*.dat)\0*.dat\0Text (*.txt)\0*.txt\0";
static const char q99_filter_all[] = "All Files (*.*)\0*.*\0";
static const char q99_filter_both[] = "Both (*.dat;*.txt)\0*.dat;*.txt\0";
static const char q99_filter_wild[] = "Wild (*.d?t)\0*.d?t\0";
static const char q99_custom_filter[] = "Custom (*.dat)\0*.dat\0";

/* ---- state ------------------------------------------------------------------------------- */

static const char *q99_id = Q99_RULES_ID;
static DWORD q99_mode;
static const char *q99_mode_word = "";
static char q99_mode_letter = 'x';
static HINSTANCE q99_instance;
static DWORD q99_started;
static HWND q99_owner;
static char q99_base[MAX_PATH];

static HMODULE q99_comdlg;
static HMODULE q99_shell;
static Q99FileFn q99_open_fn;
static Q99FileFn q99_save_fn;
static Q99FindFn q99_find_fn;
static Q99ColorFn q99_color_fn;
static Q99FontFn q99_font_fn;
static Q99ErrorFn q99_error_fn;
static Q99PidlFn q99_pidl_fn;
static Q99ChangeFn q99_change_fn;
static Q99CloseChangeFn q99_close_change_fn;

static UINT q99_msg_fileok;
static UINT q99_msg_share;
static UINT q99_msg_help;
static UINT q99_msg_lbsel;
static UINT q99_msg_colorok;
static UINT q99_msg_setrgb;

static const char *q99_phase_name;
static DWORD q99_phase_start;

/* The case under way: its steps, the box, what the hook was told. */
static const char *q99_tag = "-";
static const char *q99_shot_name;
static int q99_full;
static int q99_explorer;
static const Q99Step *q99_steps;
static DWORD q99_step;
static DWORD q99_wait;
static DWORD q99_ticks;
static DWORD q99_proc_ticks;
static DWORD q99_hook_ticks;
static int q99_in_tick;
static int q99_done;
static HWND q99_dlg;
static HWND q99_top;
static int q99_expect_init;
static int q99_initdone;
static DWORD q99_hook_index;
static DWORD q99_noise;
static const void *q99_struct;
static DWORD q99_stray;
static const char *q99_after_key;
static int q99_watch_name;

/* A child's reader: the boxes it answered. */
static DWORD q99_kid_role;
static char q99_kid_tag[8];
static char q99_kid_shot[10];
static HWND q99_last;
static DWORD q99_last_tick;
static DWORD q99_captures;
static DWORD q99_idle;

static volatile LONG q99_guard_stop;
static volatile DWORD q99_guard_until;
static volatile LONG q99_guard_posts;
static volatile LONG q99_guard_round;

static Q99OpenFileName q99_ofn;
static char q99_file[264];
static char q99_title[64];
static char q99_custom[64];
static char q99_name_text[32];

static char q99_recent_dir[MAX_PATH];
static char q99_recent_names[64][64];
static DWORD q99_recent_count;
static int q99_recent_over;
static WIN32_FIND_DATAA q99_found;

static Q99Value q99_docs_values[Q99_KEEP_MAX];
static Q99Value q99_icon_values[8];
static Q99Keep q99_docs = {NULL, Q99_DOCS_KEY, "docs", q99_docs_values, Q99_KEEP_MAX, 0, 0, 0};
static Q99Keep q99_icon = {NULL, Q99_BIN_ICON_KEY, "icon", q99_icon_values, 8, 0, 0, 0};
static int q99_bin_had;
static int q99_bin_touched;
static int q99_link_made;

/* ---- small helpers ----------------------------------------------------------------------- */

static void q99_arm(void)
{
    SetLastError(Q99_SENTINEL);
}

static void q99_error_value(DWORD error)
{
    if (error == Q99_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static DWORD q99_extended(void)
{
    return q99_error_fn != NULL ? q99_error_fn() : 0xFFFFFFFFUL;
}

/* A number that may be a pointer: its value when small, "big" otherwise. */
static void q99_small(const char *key, DWORD value)
{
    if (value < 0x10000UL) {
        probe_hex(key, value);
    } else {
        probe_str(key, "big");
    }
}

static void q99_missing(const char *tag, const char *name)
{
    probe_start("missing");
    probe_str("f", tag);
    probe_str("name", name);
    probe_end();
}

static void q99_phase_end(void)
{
    if (q99_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", q99_phase_name);
    probe_u32("ms", GetTickCount() - q99_phase_start);
    probe_end();
    q99_phase_name = NULL;
}

static void q99_phase(const char *name)
{
    q99_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    q99_phase_name = name;
    q99_phase_start = GetTickCount();
}

static int q99_late(const char *tag)
{
    if (GetTickCount() - q99_started < Q99_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", tag);
    probe_end();
    return 1;
}

static void q99_pump(DWORD ms)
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

static DWORD q99_pid_of(HWND window)
{
    DWORD pid = 0;

    if (window != NULL) {
        GetWindowThreadProcessId(window, &pid);
    }
    return pid;
}

static int q99_ours(HWND window)
{
    return window != NULL && q99_pid_of(window) == GetCurrentProcessId();
}

static int q99_class_is(HWND window, const char *class_name)
{
    char name[32];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpiA(name, class_name) == 0;
}

static BOOL CALLBACK q99_seek_one(HWND window, LPARAM parameter)
{
    Q99Seek *seek = (Q99Seek *) parameter;

    if (window != seek->skip && IsWindowVisible(window) && q99_pid_of(window) == seek->pid &&
        q99_class_is(window, "#32770")) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

/* The frontmost visible box of process @p pid other than @p skip. */
static HWND q99_find_box(DWORD pid, HWND skip)
{
    Q99Seek seek;

    seek.found = NULL;
    seek.skip = skip;
    seek.pid = pid;
    EnumWindows((WNDENUMPROC) q99_seek_one, (LPARAM) &seek);
    return seek.found;
}

/* The frontmost visible box of this process other than @p skip. */
static HWND q99_find_dialog(HWND skip)
{
    return q99_find_box(GetCurrentProcessId(), skip);
}

static BOOL CALLBACK q99_seek_menu(HWND window, LPARAM parameter)
{
    Q99Seek *seek = (Q99Seek *) parameter;

    if (IsWindowVisible(window) && q99_class_is(window, "#32768")) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

/* A shown menu window, whoever's it is; the hidden #32768 every system keeps is not one. */
static HWND q99_open_menu(void)
{
    Q99Seek seek;

    seek.found = NULL;
    seek.skip = NULL;
    seek.pid = 0;
    EnumWindows((WNDENUMPROC) q99_seek_menu, (LPARAM) &seek);
    return seek.found;
}

static HWND q99_child_of_class(HWND parent, const char *class_name)
{
    HWND child;

    if (parent == NULL) {
        return NULL;
    }
    for (child = GetWindow(parent, GW_CHILD); child != NULL;
         child = GetWindow(child, GW_HWNDNEXT)) {
        if (q99_class_is(child, class_name)) {
            return child;
        }
    }
    return NULL;
}

/* The shell's list inside an Explorer-style box. */
static HWND q99_list_view(void)
{
    return q99_child_of_class(q99_child_of_class(q99_dlg, "SHELLDLL_DefView"), "SysListView32");
}

static void q99_copy(char *to, const char *from, DWORD capacity)
{
    DWORD index;

    for (index = 0; index + 1 < capacity && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

/* A narrow text as UTF-16, for the W forms: every byte of it is ASCII. */
static void q99_widen(WCHAR *to, const char *from, DWORD capacity)
{
    DWORD index;

    for (index = 0; index + 1 < capacity && from[index] != '\0'; index++) {
        to[index] = (WCHAR) (BYTE) from[index];
    }
    to[index] = 0;
}

/* A case's tag with one more letter, for the lines of a box it raised. */
static const char *q99_sub(const char *tag, char suffix)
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
static void q99_text_fields(const char *text, int two)
{
    DWORD length = (DWORD) lstrlenA(text);

    probe_u32("n", length);
    probe_str("t0", text);
    if (two && length > 24) {
        probe_str("t1", text + 24);
    }
}

/* What lies past a text's first 24 characters, 72 to a line. */
static void q99_text_rest(const char *tag, DWORD depth, DWORD index, const char *text)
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

static void q99_post_command(HWND window, WORD id)
{
    HWND control = GetDlgItem(window, id);

    PostMessageA(window, WM_COMMAND, (WPARAM) MAKELONG(id, BN_CLICKED), (LPARAM) control);
}

/* Cancel where there is a Cancel, No where there is a No, else OK; never Yes. */
static WORD q99_safe_answer(HWND box)
{
    if (GetDlgItem(box, IDCANCEL) != NULL) {
        return IDCANCEL;
    }
    if (GetDlgItem(box, IDNO) != NULL) {
        return IDNO;
    }
    return IDOK;
}

static const char *q99_registered(UINT message)
{
    if (message < 0xC000) {
        return NULL;
    }
    if (message == q99_msg_fileok) {
        return "FILEOK";
    }
    if (message == q99_msg_share) {
        return "SHAREVI";
    }
    if (message == q99_msg_help) {
        return "HELP";
    }
    if (message == q99_msg_lbsel) {
        return "LBSELCH";
    }
    if (message == q99_msg_colorok) {
        return "COLOROK";
    }
    if (message == q99_msg_setrgb) {
        return "SETRGB";
    }
    return NULL;
}

static const char *q99_cdn_name(UINT code)
{
    if (code == Q99_CDN_INITDONE) {
        return "INITDONE";
    }
    if (code == Q99_CDN_SELCHANGE) {
        return "SELCHANGE";
    }
    if (code == Q99_CDN_FOLDERCHANGE) {
        return "FOLDERCHANGE";
    }
    if (code == Q99_CDN_SHAREVIOLATION) {
        return "SHAREVIOLATION";
    }
    if (code == Q99_CDN_HELP) {
        return "HELP";
    }
    if (code == Q99_CDN_FILEOK) {
        return "FILEOK";
    }
    if (code == Q99_CDN_TYPECHANGE) {
        return "TYPECHANGE";
    }
    return NULL;
}

static int q99_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

/* ---- binding ----------------------------------------------------------------------------- */

static FARPROC q99_proc(HMODULE module, LPCSTR name)
{
    return module != NULL ? GetProcAddress(module, name) : NULL;
}

static void q99_bind(void)
{
    HMODULE kernel = GetModuleHandleA("KERNEL32.DLL");

    q99_comdlg = LoadLibraryA("COMDLG32.DLL");
    q99_shell = LoadLibraryA("SHELL32.DLL");
    q99_open_fn = (Q99FileFn) q99_proc(q99_comdlg, "GetOpenFileNameA");
    q99_save_fn = (Q99FileFn) q99_proc(q99_comdlg, "GetSaveFileNameA");
    q99_find_fn = (Q99FindFn) q99_proc(q99_comdlg, "FindTextA");
    q99_color_fn = (Q99ColorFn) q99_proc(q99_comdlg, "ChooseColorA");
    q99_font_fn = (Q99FontFn) q99_proc(q99_comdlg, "ChooseFontA");
    q99_error_fn = (Q99ErrorFn) q99_proc(q99_comdlg, "CommDlgExtendedError");
    q99_pidl_fn = (Q99PidlFn) q99_proc(q99_shell, "SHGetPathFromIDListA");
    q99_change_fn = (Q99ChangeFn) q99_proc(kernel, "FindFirstChangeNotificationA");
    q99_close_change_fn = (Q99CloseChangeFn) q99_proc(kernel, "FindCloseChangeNotification");
    q99_msg_fileok = RegisterWindowMessageA("commdlg_FileNameOK");
    q99_msg_share = RegisterWindowMessageA("commdlg_ShareViolation");
    q99_msg_help = RegisterWindowMessageA("commdlg_help");
    q99_msg_lbsel = RegisterWindowMessageA("commdlg_LBSelChangedNotify");
    q99_msg_colorok = RegisterWindowMessageA("commdlg_ColorOK");
    q99_msg_setrgb = RegisterWindowMessageA("commdlg_SetRGBColor");
}

static void q99_bind_lines(void)
{
    probe_start("bind");
    probe_set("cd", q99_comdlg);
    probe_set("sh", q99_shell);
    probe_u32("open", q99_open_fn != NULL);
    probe_u32("save", q99_save_fn != NULL);
    probe_u32("find", q99_find_fn != NULL);
    probe_u32("color", q99_color_fn != NULL);
    probe_u32("font", q99_font_fn != NULL);
    probe_u32("ext", q99_error_fn != NULL);
    probe_u32("pidl", q99_pidl_fn != NULL);
    probe_u32("chg", q99_change_fn != NULL && q99_close_change_fn != NULL);
    probe_end();
    probe_start("reg");
    probe_u32("ok", q99_msg_fileok != 0 && q99_msg_share != 0 && q99_msg_help != 0 &&
                        q99_msg_lbsel != 0 && q99_msg_colorok != 0 && q99_msg_setrgb != 0);
    probe_u32("apart", q99_msg_fileok != q99_msg_share && q99_msg_help != q99_msg_lbsel);
    probe_end();
}

/* ---- reading a box ----------------------------------------------------------------------- */

static void q99_dialog_head(const char *tag, HWND dialog)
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
                    : q99_ours(front) ? "ours"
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

static void q99_item_words(const char *tag, long id, long index, DWORD data)
{
    const DWORD *words = (const DWORD *) data;
    static const char *const keys[] = {"w0", "w1", "w2", "w3", "w4", "w5"};
    DWORD word;

    if (data < 0x10000UL || IsBadReadPtr(words, 6 * sizeof(DWORD))) {
        return;
    }
    probe_start("cbd");
    probe_str("f", tag);
    probe_s32("id", id);
    probe_s32("i", index);
    for (word = 0; word < 6; word++) {
        if (words[word] < 0x10000UL) {
            probe_u32(keys[word], words[word]);
        } else {
            probe_str(keys[word], "p");
        }
    }
    probe_end();
}

static void q99_combo(const char *tag, HWND combo)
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
    for (index = 0; index < (long) count && index < 24; index++) {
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
        q99_small("d", (DWORD) data);
        probe_s32("len", (long) length);
        q99_text_fields(text, 1);
        probe_end();
        if (id == Q99_CMB2) {
            q99_item_words(tag, id, index, (DWORD) data);
        }
    }
}

static void q99_listbox(const char *tag, HWND list)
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
    for (index = 0; index < (long) count && index < 16; index++) {
        LRESULT length = SendMessageA(list, LB_GETTEXTLEN, (WPARAM) index, 0);

        text[0] = '\0';
        if (strings && length >= 0 && length < (LRESULT) sizeof(text)) {
            SendMessageA(list, LB_GETTEXT, (WPARAM) index, (LPARAM) text);
        }
        probe_start("lbi");
        probe_str("f", tag);
        probe_s32("id", id);
        probe_s32("i", index);
        q99_text_fields(text, 1);
        probe_end();
    }
}

static void q99_listview(const char *tag, HWND list)
{
    static char text[264];
    Q99LvItem item;
    RECT rect;
    DWORD style = (DWORD) GetWindowLongA(list, GWL_STYLE);
    LRESULT count = SendMessageA(list, Q99_LVM_GETITEMCOUNT, 0, 0);
    long index;

    probe_start("lvn");
    probe_str("f", tag);
    probe_s32("n", (long) count);
    probe_u32("view", style & 3);
    probe_hex("st", style);
    probe_end();
    for (index = 0; index < (long) count && index < 12; index++) {
        LRESULT state;

        probe_zero(&item, sizeof(item));
        text[0] = '\0';
        item.iSubItem = 0;
        item.pszText = text;
        item.cchTextMax = sizeof(text);
        SendMessageA(list, Q99_LVM_GETITEMTEXTA, (WPARAM) index, (LPARAM) &item);
        state = SendMessageA(list, Q99_LVM_GETITEMSTATE, (WPARAM) index,
                             Q99_LVIS_SELECTED | Q99_LVIS_FOCUSED);
        probe_zero(&rect, sizeof(rect));
        SendMessageA(list, Q99_LVM_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
        probe_start("lvi");
        probe_str("f", tag);
        probe_s32("i", index);
        probe_hex("s", (DWORD) state);
        probe_rect("rc", &rect);
        q99_text_fields(text, 0);
        probe_end();
    }
}

static void q99_children(const char *tag, HWND parent, DWORD depth, int full);

static void q99_control(const char *tag, HWND child, DWORD depth, DWORD index, int full)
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
    MapWindowPoints(NULL, q99_top, (POINT *) &rect, 2);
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
    q99_text_fields(text, 0);
    probe_end();
    q99_text_rest(tag, depth, index, text);
    if (full) {
        if (lstrcmpiA(name, "ComboBox") == 0) {
            q99_combo(tag, child);
        } else if (lstrcmpiA(name, "ListBox") == 0) {
            q99_listbox(tag, child);
        } else if (lstrcmpiA(name, "SysListView32") == 0) {
            q99_listview(tag, child);
        }
    }
    if (depth == 0 &&
        (lstrcmpiA(name, "#32770") == 0 || lstrcmpiA(name, "SHELLDLL_DefView") == 0)) {
        q99_children(tag, child, depth + 1, full);
    }
}

static void q99_children(const char *tag, HWND parent, DWORD depth, int full)
{
    HWND child;
    DWORD index = 0;

    for (child = GetWindow(parent, GW_CHILD); child != NULL && index < 40;
         child = GetWindow(child, GW_HWNDNEXT)) {
        q99_control(tag, child, depth, index, full);
        index++;
    }
}

/* Every control of a box, in the box's client; @p full adds the lists' items. */
static void q99_capture(const char *tag, HWND dialog, int full)
{
    q99_top = dialog;
    q99_dialog_head(tag, dialog);
    q99_children(tag, dialog, 0, full);
}

/* ---- the hook ---------------------------------------------------------------------------- */

static void q99_hook_head(const char *line)
{
    probe_start(line);
    probe_str("c", q99_tag);
    probe_u32("i", q99_hook_index);
    q99_hook_index++;
}

static int q99_hook_noise(UINT message)
{
    return message == WM_PAINT || message == WM_ERASEBKGND || message == WM_NCPAINT ||
           (message >= 0x0132 && message <= 0x0138) || message == 0x0019 ||
           message == WM_NCHITTEST || message == WM_SETCURSOR || message == WM_TIMER ||
           message == WM_ENTERIDLE || message == WM_GETDLGCODE || message == 0x0118 ||
           (message >= WM_MOUSEFIRST && message <= 0x020A) ||
           (message >= WM_NCMOUSEMOVE && message <= 0x00A9);
}

static void q99_hook_generic(UINT message, WPARAM wparam, LPARAM lparam)
{
    const char *name = probe_message_name(message);

    q99_hook_head("hk");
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
            q99_small("w", (DWORD) wparam);
            q99_small("l", (DWORD) lparam);
            break;
    }
    probe_end();
}

static void q99_hook_init(HWND dialog, LPARAM lparam)
{
    RECT rect;
    RECT top_rect;
    DWORD style = (DWORD) GetWindowLongA(dialog, GWL_STYLE);
    DWORD child = (style & WS_CHILD) != 0;
    HWND top = child ? GetParent(dialog) : dialog;
    DWORD visible = top != NULL && IsWindowVisible(top);

    if (child || q99_dlg == NULL) {
        q99_dlg = top;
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
    SetTimer(dialog, Q99_HOOK_TIMER, Q99_HOOK_TICK_MS, NULL);
    q99_hook_head("hki");
    probe_str("l", lparam == 0                              ? "null"
                   : (const void *) lparam == q99_struct ? "same"
                                                         : "other");
    probe_u32("ch", child);
    probe_hex("st", style);
    probe_rect("rc", &rect);
    probe_u32("pv", visible);
    probe_rect("pr", &top_rect);
    probe_end();
}

static long q99_cdm(UINT message, char *buffer, DWORD size)
{
    buffer[0] = '\0';
    return (long) SendMessageA(q99_dlg, message, (WPARAM) size, (LPARAM) buffer);
}

static UINT q99_hook_notify(HWND dialog, const Q99OfNotify *notify)
{
    static char spec[264];
    static char folder[264];
    UINT code = notify->hdr.code;
    const char *name = q99_cdn_name(code);
    const Q99OpenFileName *ofn;
    long spec_size = 0;
    long folder_size = 0;
    int ask_folder = code == Q99_CDN_INITDONE || code == Q99_CDN_FOLDERCHANGE;
    DWORD index = 0xFFFFFFFFUL;
    UINT answer = 0;

    (void) dialog;
    spec[0] = '\0';
    folder[0] = '\0';
    if (name == NULL) {
        /* Not COMDLG32's: only the header is sure to be there. */
        q99_hook_head("hkn");
        probe_s32("cd", (long) code);
        probe_u32("id", notify->hdr.idFrom);
        probe_window("fr", notify->hdr.hwndFrom);
        probe_end();
        return 0;
    }
    ofn = notify->lpOFN;
    if (q99_dlg != NULL) {
        spec_size = q99_cdm(Q99_CDM_GETSPEC, spec, sizeof(spec));
        if (ask_folder) {
            folder_size = q99_cdm(Q99_CDM_GETFOLDERPATH, folder, sizeof(folder));
        }
    }
    if (ofn != NULL && !IsBadReadPtr(ofn, sizeof(*ofn))) {
        index = ofn->nFilterIndex;
    }
    q99_hook_head("hkn");
    probe_str("cd", name);
    probe_u32("id", notify->hdr.idFrom);
    probe_window("fr", notify->hdr.hwndFrom);
    probe_str("ofn", ofn == NULL ? "null" : ofn == &q99_ofn ? "same" : "other");
    probe_u32("ans", answer);
    probe_end();
    q99_hook_head("hkx");
    probe_s32("fi", (long) index);
    probe_s32("sp", spec_size);
    probe_str("t0", spec);
    probe_end();
    if (ask_folder) {
        q99_hook_head("hky");
        probe_s32("fo", folder_size);
        probe_str("t0", folder);
        probe_end();
    }
    if (code == Q99_CDN_FILEOK && q99_watch_name) {
        /* Whether the box made its test file before telling the hook. */
        q99_hook_head("hkt");
        probe_u32("ex", (DWORD) q99_exists(Q99_TEST_FILE));
        probe_end();
    }
    if (code == Q99_CDN_INITDONE) {
        q99_initdone = 1;
    }
    return answer;
}

static void q99_hook_registered(const char *name, WPARAM wparam, LPARAM lparam)
{
    q99_hook_head("hkr");
    probe_str("m", name);
    q99_small("w", (DWORD) wparam);
    if (lparam != 0 && (const void *) lparam == q99_struct) {
        probe_str("l", "same");
    } else {
        probe_hex("l", (DWORD) lparam);
    }
    probe_end();
}

static void q99_kid_tick(void);
static void q99_tick(void);

/* One hook for every box: it traces, accepts every CDN_FILEOK and COLOROK. */
static UINT CALLBACK q99_hook(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    const char *registered;

    if (message == WM_INITDIALOG) {
        q99_hook_init(dialog, lparam);
        return TRUE;
    }
    if (message == WM_TIMER && wparam == Q99_HOOK_TIMER) {
        q99_hook_ticks++;
        if (q99_proc_ticks == 0 && q99_hook_ticks >= 3) {
            if (q99_steps == NULL && q99_kid_role != 0) {
                q99_kid_tick();
            } else {
                q99_tick();
            }
        }
        return TRUE;
    }
    if (message == WM_NOTIFY && lparam != 0) {
        return q99_hook_notify(dialog, (const Q99OfNotify *) lparam);
    }
    registered = q99_registered(message);
    if (registered != NULL) {
        q99_hook_registered(registered, wparam, lparam);
        return 0;
    }
    if (q99_hook_noise(message)) {
        q99_noise++;
        return 0;
    }
    if (message == WM_COMMAND || message == WM_DESTROY) {
        q99_hook_generic(message, wparam, lparam);
    }
    return 0;
}

/* ---- the owner window -------------------------------------------------------------------- */

static LRESULT CALLBACK q99_owner_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    const char *registered = q99_registered(message);

    if (registered != NULL) {
        q99_hook_head("own");
        probe_str("m", registered);
        probe_window("w", (HWND) wparam);
        probe_str("l", lparam == 0                              ? "null"
                       : (const void *) lparam == q99_struct ? "same"
                                                             : "other");
        probe_end();
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q99_owner_make(void)
{
    WNDCLASSA window_class;

    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = q99_owner_proc;
    window_class.hInstance = q99_instance;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszClassName = Q99_OWNER_CLASS;
    RegisterClassA(&window_class);
    q99_owner = CreateWindowExA(0, Q99_OWNER_CLASS, "Q99 owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                20, 20, 200, 120, NULL, NULL, q99_instance, NULL);
    probe_name_window(q99_owner, "ow");
    probe_start("owner");
    probe_set("w", q99_owner);
    probe_end();
    q99_pump(100);
}

/* ---- guard ------------------------------------------------------------------------------- */

static BOOL CALLBACK q99_guard_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (IsWindowVisible(window) && q99_ours(window) && q99_class_is(window, "#32770")) {
        PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
        if ((q99_guard_round & 1) != 0) {
            PostMessageA(window, WM_COMMAND, IDNO, 0);
        }
        q99_guard_posts++;
    }
    return TRUE;
}

/* Past its deadline, IDCANCEL (and every other round IDNO) to each box of this process. */
static DWORD WINAPI q99_guard(LPVOID parameter)
{
    (void) parameter;
    while (!q99_guard_stop) {
        Sleep(250);
        if (!q99_guard_stop && (long) (GetTickCount() - q99_guard_until) >= 0) {
            EnumWindows((WNDENUMPROC) q99_guard_one, 0);
            q99_guard_round++;
            Sleep(500);
        }
    }
    return 0;
}

static HANDLE q99_guard_start(DWORD ms)
{
    DWORD id;

    q99_guard_stop = 0;
    q99_guard_posts = 0;
    q99_guard_round = 0;
    q99_guard_until = GetTickCount() + ms;
    return CreateThread(NULL, 0, q99_guard, NULL, 0, &id);
}

static void q99_guard_end(HANDLE thread)
{
    q99_guard_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
}

/* ---- keys -------------------------------------------------------------------------------- */

/* A key, alone or with Shift or Alt held round it; PROBEIN drops it unless we are in front. */
static int q99_key(WORD key)
{
    BYTE vk = (BYTE) (key & 0xFF);

    if ((key & Q99_SHIFT) != 0) {
        return probe_in_chord(VK_SHIFT, vk);
    }
    if ((key & Q99_ALT) != 0) {
        return probe_in_chord(VK_MENU, vk);
    }
    return probe_in_key(vk);
}

/* Small letters, digits and the few signs a path or a pattern needs, as a US keyboard has them. */
static void q99_type_keys(const char *text)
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
static void q99_now_lines(const char *label)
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
    if (q99_dlg == NULL || !IsWindow(q99_dlg)) {
        probe_start("nowf");
        probe_str("f", q99_tag);
        probe_str("k", label);
        probe_str("box", "gone");
        probe_s32("foc", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
        probe_str("fc", focus != NULL ? focus_class : "-");
        probe_end();
        return;
    }
    defid = SendMessageA(q99_dlg, DM_GETDEFID, 0, 0);
    if (!q99_explorer) {
        probe_start("nowf");
        probe_str("f", q99_tag);
        probe_str("k", label);
        probe_s32("foc", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
        probe_str("fc", focus != NULL ? focus_class : "-");
        probe_s32("pid", parent != NULL ? (long) GetDlgCtrlID(parent) : -1);
        probe_u32("df", (DWORD) LOWORD(defid));
        probe_end();
        return;
    }
    list = q99_list_view();
    types = GetDlgItem(q99_dlg, Q99_CMB1);
    look = GetDlgItem(q99_dlg, Q99_CMB2);
    if (list != NULL) {
        count = SendMessageA(list, Q99_LVM_GETITEMCOUNT, 0, 0);
        selected = SendMessageA(list, Q99_LVM_GETNEXTITEM, (WPARAM) -1, Q99_LVNI_SELECTED);
        focused = SendMessageA(list, Q99_LVM_GETNEXTITEM, (WPARAM) -1, Q99_LVNI_FOCUSED);
    }
    dropped = (SendMessageA(types, CB_GETDROPPEDSTATE, 0, 0) != 0 ? 1UL : 0UL) |
              (SendMessageA(look, CB_GETDROPPEDSTATE, 0, 0) != 0 ? 2UL : 0UL);
    type_index = SendMessageA(types, CB_GETCURSEL, 0, 0);
    look_index = SendMessageA(look, CB_GETCURSEL, 0, 0);
    probe_start("now");
    probe_str("f", q99_tag);
    probe_str("k", label);
    probe_s32("foc", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
    probe_str("fc", focus != NULL ? focus_class : "-");
    probe_s32("pid", parent != NULL ? (long) GetDlgCtrlID(parent) : -1);
    probe_u32("df", (DWORD) LOWORD(defid));
    probe_s32("lv", (long) count);
    probe_s32("ls", (long) selected);
    probe_s32("lf", (long) focused);
    probe_u32("fi", q99_ofn.nFilterIndex);
    probe_s32("c1", (long) type_index);
    probe_s32("c2", (long) look_index);
    probe_u32("dr", dropped);
    probe_end();
    edit[0] = '\0';
    GetDlgItemTextA(q99_dlg, Q99_EDT1, edit, sizeof(edit));
    q99_cdm(Q99_CDM_GETFOLDERPATH, folder, sizeof(folder));
    probe_start("nowt");
    probe_str("f", q99_tag);
    probe_str("k", label);
    probe_str("ed", edit);
    probe_str("fo", folder);
    probe_end();
}

/* ---- the steps --------------------------------------------------------------------------- */

static void q99_reset(const char *tag, const char *shot, int full)
{
    q99_tag = tag;
    q99_shot_name = shot;
    q99_full = full;
    q99_explorer = 0;
    q99_steps = NULL;
    q99_step = 0;
    q99_wait = 0;
    q99_ticks = 0;
    q99_proc_ticks = 0;
    q99_hook_ticks = 0;
    q99_in_tick = 0;
    q99_done = 0;
    q99_dlg = NULL;
    q99_expect_init = 0;
    q99_initdone = 0;
    q99_hook_index = 0;
    q99_noise = 0;
    q99_struct = NULL;
    q99_stray = 0;
    q99_after_key = NULL;
    q99_watch_name = 0;
    q99_last = NULL;
    q99_last_tick = 0;
    q99_captures = 0;
    q99_idle = 0;
    probe_forget_windows(1);
}

static void q99_act(const char *what, long result)
{
    probe_start("act");
    probe_str("f", q99_tag);
    probe_str("a", what);
    probe_s32("r", result);
    probe_end();
}

/* A box no step expected: read it and answer it, so that the steps can go on. */
static int q99_stray_box(void)
{
    HWND box = q99_find_dialog(q99_dlg);
    WORD answer;

    if (box == NULL || q99_dlg == NULL) {
        return 0;
    }
    answer = q99_safe_answer(box);
    q99_capture(q99_sub(q99_tag, 'u'), box, 0);
    probe_start("stray");
    probe_str("f", q99_tag);
    probe_u32("step", q99_step);
    probe_u32("ans", answer);
    probe_end();
    q99_post_command(box, answer);
    q99_stray++;
    return 1;
}

static void q99_cdm_lines(void)
{
    static char spec[264];
    static char path[264];
    static char folder[264];
    static BYTE idl[512];
    static char idl_path[264];
    long spec_size = q99_cdm(Q99_CDM_GETSPEC, spec, sizeof(spec));
    long path_size = q99_cdm(Q99_CDM_GETFILEPATH, path, sizeof(path));
    long folder_size = q99_cdm(Q99_CDM_GETFOLDERPATH, folder, sizeof(folder));
    long idl_size;
    DWORD idl_ok = 0;

    probe_zero(idl, sizeof(idl));
    idl_size = (long) SendMessageA(q99_dlg, Q99_CDM_GETFOLDERIDLIST, sizeof(idl), (LPARAM) idl);
    idl_path[0] = '\0';
    if (idl_size > 0 && idl_size <= (long) sizeof(idl) && q99_pidl_fn != NULL) {
        idl_ok = q99_pidl_fn(idl, idl_path) ? 1 : 2;
    }
    probe_start("cdm");
    probe_str("f", q99_tag);
    probe_str("m", "spec");
    probe_s32("r", spec_size);
    q99_text_fields(spec, 1);
    probe_end();
    probe_start("cdm");
    probe_str("f", q99_tag);
    probe_str("m", "path");
    probe_s32("r", path_size);
    q99_text_fields(path, 1);
    probe_end();
    probe_start("cdm");
    probe_str("f", q99_tag);
    probe_str("m", "folder");
    probe_s32("r", folder_size);
    q99_text_fields(folder, 1);
    probe_end();
    probe_start("cdm");
    probe_str("f", q99_tag);
    probe_str("m", "idl");
    probe_s32("r", idl_size);
    probe_u32("ok", idl_ok);
    q99_text_fields(idl_path, 1);
    probe_end();
}

/* Whether @p text holds @p part, letters compared without case. */
static int q99_holds(const char *text, const char *part)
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
 * spaces Windows 95 puts before an unlabelled drive's "(C:)" left out. A
 * drive asked as "(C:)" is found inside its label too ("Disk (C:)").
 */
static int q99_same_name(const char *text, const char *name)
{
    char head[64];
    DWORD index;

    while (*text == ' ') {
        text++;
    }
    if (lstrcmpiA(text, name) == 0) {
        return 1;
    }
    if (name[0] == '(' && q99_holds(text, name)) {
        return 1;
    }
    for (index = 0; index + 1 < sizeof(head) && text[index] != '\0' && text[index] != '.';
         index++) {
        head[index] = text[index];
    }
    head[index] = '\0';
    return lstrcmpiA(head, name) == 0;
}

static void q99_edit_text(char *text, DWORD size)
{
    text[0] = '\0';
    if (q99_dlg != NULL) {
        GetDlgItemTextA(q99_dlg, Q99_EDT1, text, (int) size);
    }
}

static void q99_select(const char *name)
{
    static char text[264];
    static char edit[264];
    Q99LvItem item;
    HWND list = q99_list_view();
    LRESULT count = list != NULL ? SendMessageA(list, Q99_LVM_GETITEMCOUNT, 0, 0) : 0;
    long found = -1;
    long index;

    for (index = 0; index < (long) count && found < 0; index++) {
        probe_zero(&item, sizeof(item));
        text[0] = '\0';
        item.pszText = text;
        item.cchTextMax = sizeof(text);
        SendMessageA(list, Q99_LVM_GETITEMTEXTA, (WPARAM) index, (LPARAM) &item);
        if (q99_same_name(text, name)) {
            found = index;
        }
    }
    if (list != NULL) {
        probe_zero(&item, sizeof(item));
        item.stateMask = Q99_LVIS_SELECTED | Q99_LVIS_FOCUSED;
        SendMessageA(list, Q99_LVM_SETITEMSTATE, (WPARAM) -1, (LPARAM) &item);
    }
    if (found >= 0) {
        probe_zero(&item, sizeof(item));
        item.state = Q99_LVIS_SELECTED | Q99_LVIS_FOCUSED;
        item.stateMask = Q99_LVIS_SELECTED | Q99_LVIS_FOCUSED;
        SendMessageA(list, Q99_LVM_SETITEMSTATE, (WPARAM) found, (LPARAM) &item);
    }
    q99_edit_text(edit, sizeof(edit));
    probe_start("sel");
    probe_str("f", q99_tag);
    probe_str("nm", name);
    probe_set("lv", list);
    probe_s32("i", found);
    probe_s32("cnt", (long) count);
    q99_text_fields(edit, 1);
    probe_end();
}

/* The folder and the file name, the list, and Look In's items (they follow the folder). */
static void q99_state(void)
{
    static char edit[264];
    static char folder[264];
    long folder_size = q99_cdm(Q99_CDM_GETFOLDERPATH, folder, sizeof(folder));
    HWND list = q99_list_view();
    DWORD read_only = (DWORD) IsDlgButtonChecked(q99_dlg, Q99_CHX1);
    HWND look = GetDlgItem(q99_dlg, Q99_CMB2);

    q99_edit_text(edit, sizeof(edit));
    probe_start("st");
    probe_str("f", q99_tag);
    probe_u32("ro", read_only);
    probe_u32("fi", q99_ofn.nFilterIndex);
    q99_text_fields(edit, 1);
    probe_end();
    probe_start("stf");
    probe_str("f", q99_tag);
    probe_s32("r", folder_size);
    q99_text_fields(folder, 1);
    probe_end();
    if (list != NULL) {
        q99_listview(q99_tag, list);
    }
    if (look != NULL) {
        q99_combo(q99_tag, look);
    }
}

/* Look In's item chosen as a person's click does it: selected, then the list closed. */
static void q99_look_in(const char *name)
{
    static char text[264];
    HWND combo = GetDlgItem(q99_dlg, Q99_CMB2);
    LRESULT count = combo != NULL ? SendMessageA(combo, CB_GETCOUNT, 0, 0) : 0;
    long found = -1;
    long index;
    LRESULT set = -2;

    for (index = 0; index < (long) count && found < 0; index++) {
        LRESULT length = SendMessageA(combo, CB_GETLBTEXTLEN, (WPARAM) index, 0);

        text[0] = '\0';
        if (length >= 0 && length < (LRESULT) sizeof(text)) {
            SendMessageA(combo, CB_GETLBTEXT, (WPARAM) index, (LPARAM) text);
        }
        if (q99_same_name(text, name)) {
            found = index;
        }
    }
    if (found >= 0) {
        set = SendMessageA(combo, CB_SETCURSEL, (WPARAM) found, 0);
        SendMessageA(q99_dlg, WM_COMMAND, (WPARAM) MAKELONG(Q99_CMB2, Q99_CBN_CLOSEUP),
                     (LPARAM) combo);
    }
    probe_start("look");
    probe_str("f", q99_tag);
    probe_str("nm", name);
    probe_s32("i", found);
    probe_s32("n", (long) count);
    probe_s32("r", (long) set);
    probe_end();
}

/*
 * A type chosen as the box's own handler expects one: CBN_DROPDOWN keeps the
 * selection, CBN_CLOSEUP with another one changes the type (PROVISIONAL). Run
 * 9 sent CBN_SELCHANGE alone, which the box ignores.
 */
static void q99_type_message(DWORD index)
{
    HWND combo = GetDlgItem(q99_dlg, Q99_CMB1);
    HWND list;
    LRESULT set;
    LRESULT count;
    LRESULT selected;

    SendMessageA(q99_dlg, WM_COMMAND, (WPARAM) MAKELONG(Q99_CMB1, Q99_CBN_DROPDOWN),
                 (LPARAM) combo);
    set = SendMessageA(combo, CB_SETCURSEL, (WPARAM) index, 0);
    SendMessageA(q99_dlg, WM_COMMAND, (WPARAM) MAKELONG(Q99_CMB1, Q99_CBN_CLOSEUP),
                 (LPARAM) combo);
    list = q99_list_view();
    count = list != NULL ? SendMessageA(list, Q99_LVM_GETITEMCOUNT, 0, 0) : -1;
    selected = SendMessageA(combo, CB_GETCURSEL, 0, 0);
    probe_start("typ");
    probe_str("f", q99_tag);
    probe_s32("r", (long) set);
    probe_s32("sel", (long) selected);
    probe_u32("fi", q99_ofn.nFilterIndex);
    probe_s32("lv", (long) count);
    probe_end();
}

static int q99_box_step(const Q99Step *step)
{
    HWND box = q99_find_dialog(q99_dlg);
    WORD answer = step->arg;

    if (box == NULL) {
        q99_wait++;
        if (q99_wait > Q99_BOX_TICKS) {
            probe_start("nobox");
            probe_str("f", q99_tag);
            probe_end();
            return 1;
        }
        return 0;
    }
    probe_name_window(box, "box");
    q99_capture(q99_sub(q99_tag, 'b'), box, 0);
    if (step->text != NULL) {
        probe_shot(step->text, 0);
    }
    if (GetDlgItem(box, answer) == NULL) {
        answer = q99_safe_answer(box);
    }
    probe_start("ans");
    probe_str("f", q99_tag);
    probe_u32("want", step->arg);
    probe_u32("id", answer);
    probe_end();
    q99_post_command(box, answer);
    return 1;
}

/* Delete's prompt: read, pictured, and answered No (never Yes, and not Cancel: No is the step). */
static int q99_delete_step(const Q99Step *step)
{
    HWND box = q99_find_dialog(q99_dlg);
    WORD answer;

    if (box == NULL) {
        q99_wait++;
        if (q99_wait > Q99_DEL_TICKS) {
            probe_start("nobox");
            probe_str("f", q99_tag);
            probe_str("w", "del");
            probe_end();
            return 1;
        }
        return 0;
    }
    probe_name_window(box, "box");
    q99_capture(q99_sub(q99_tag, 'd'), box, 0);
    if (step->text != NULL) {
        probe_shot(step->text, 0);
    }
    answer = GetDlgItem(box, IDNO) != NULL ? (WORD) IDNO : q99_safe_answer(box);
    probe_start("ans");
    probe_str("f", q99_tag);
    probe_u32("want", IDNO);
    probe_u32("id", answer);
    probe_end();
    q99_post_command(box, answer);
    return 1;
}

static void q99_file_check(void)
{
    int a = q99_exists(Q99_A_FILE);
    int bin = q99_exists(Q99_BIN_DIR);

    probe_start("file");
    probe_str("f", q99_tag);
    probe_u32("a", (DWORD) a);
    probe_u32("bin", (DWORD) bin);
    probe_u32("had", (DWORD) q99_bin_had);
    probe_end();
    if (!a) {
        /* Delete did not ask: the file is in the bin. Made again; the bin goes at the end. */
        HANDLE file = CreateFileA(Q99_A_FILE, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL, NULL);
        DWORD written = 0;

        if (file != INVALID_HANDLE_VALUE) {
            WriteFile(file, "Q99\r\n", 5, &written, NULL);
            CloseHandle(file);
        }
        q99_bin_touched = 1;
    }
}

/* Esc for a label being edited; any other focus would take Esc as Cancel. */
static void q99_escape_edit(void)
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
    probe_str("f", q99_tag);
    probe_str("w", "label");
    probe_u32("on", (DWORD) label);
    probe_str("fc", focus != NULL ? focus_class : "-");
    probe_str("t0", text);
    probe_end();
    if (label) {
        probe_in_key(VK_ESCAPE);
    }
}

/* The menu Shift+F10 opened, its items listed and pictured, then Esc. */
static void q99_escape_menu(const Q99Step *step)
{
    HWND menu = q99_open_menu();

    if (menu != NULL) {
        probe_shot2(step->text, 0, GetCurrentProcessId(), PROBE_SHOT_MENUS);
    }
    probe_start("esc");
    probe_str("f", q99_tag);
    probe_str("w", "menu");
    probe_u32("on", (DWORD) (menu != NULL));
    probe_u32("ours", (DWORD) q99_ours(menu));
    probe_end();
    if (menu != NULL) {
        probe_in_key(VK_ESCAPE);
    }
}

static void q99_escape_drop(void)
{
    HWND types = GetDlgItem(q99_dlg, Q99_CMB1);
    HWND look = GetDlgItem(q99_dlg, Q99_CMB2);
    LRESULT type_drop = SendMessageA(types, CB_GETDROPPEDSTATE, 0, 0);
    LRESULT look_drop = SendMessageA(look, CB_GETDROPPEDSTATE, 0, 0);

    probe_start("esc");
    probe_str("f", q99_tag);
    probe_str("w", "drop");
    probe_u32("on", (DWORD) (type_drop != 0 || look_drop != 0));
    probe_s32("d1", (long) type_drop);
    probe_s32("d2", (long) look_drop);
    probe_end();
    if (type_drop != 0 || look_drop != 0) {
        probe_in_key(VK_ESCAPE);
    }
}

/* Typed into the file name, emptied first; nothing typed unless the name has the focus. */
static void q99_type_step(const char *text)
{
    HWND edit = GetDlgItem(q99_dlg, Q99_EDT1);
    int on = edit != NULL && GetFocus() == edit;

    if (on) {
        SetWindowTextA(edit, "");
        q99_type_keys(text);
    }
    probe_start("tkey");
    probe_str("f", q99_tag);
    probe_str("t", text);
    probe_u32("on", (DWORD) on);
    probe_end();
    q99_after_key = text;
}

static void q99_key_step(const Q99Step *step)
{
    int sent = q99_key(step->arg);

    probe_start("key");
    probe_str("f", q99_tag);
    probe_str("k", step->text);
    probe_u32("sent", (DWORD) (sent != 0));
    probe_end();
    q99_after_key = step->text;
}

static void q99_set_text(const Q99Step *step)
{
    BOOL set = SetDlgItemTextA(q99_dlg, step->arg, step->text);

    probe_start("set");
    probe_str("f", q99_tag);
    probe_u32("id", step->arg);
    probe_str("t", step->text);
    probe_u32("r", (DWORD) (set != 0));
    probe_end();
}

/* A combo box's item by its text, then the notice a person's choice would send. */
static void q99_combo_choose(const Q99Step *step)
{
    static char text[64];
    HWND combo = GetDlgItem(q99_dlg, step->arg);
    LRESULT chosen = -2;

    if (combo != NULL) {
        chosen = SendMessageA(combo, CB_SELECTSTRING, (WPARAM) -1, (LPARAM) step->text);
        SendMessageA(q99_dlg, WM_COMMAND, (WPARAM) MAKELONG(step->arg, Q99_CBN_SELCHANGE),
                     (LPARAM) combo);
    }
    text[0] = '\0';
    GetDlgItemTextA(q99_dlg, step->arg, text, sizeof(text));
    probe_start("cbs");
    probe_str("f", q99_tag);
    probe_u32("id", step->arg);
    probe_str("t", step->text);
    probe_s32("r", (long) chosen);
    probe_str("now", text);
    probe_end();
}

/* The Color box's Hue, Sat, Lum, Red, Green and Blue, and its size. */
static void q99_color_fields(void)
{
    static const char *const keys[] = {"hu", "sa", "lu", "re", "gr", "bl"};
    char values[6][8];
    RECT rect;
    HWND focus = GetFocus();
    DWORD index;

    for (index = 0; index < 6; index++) {
        values[index][0] = '\0';
        GetDlgItemTextA(q99_dlg, (int) (Q99_CC_HUE + index), values[index], sizeof(values[index]));
    }
    GetWindowRect(q99_dlg, &rect);
    probe_start("cols");
    probe_str("f", q99_tag);
    for (index = 0; index < 6; index++) {
        probe_str(keys[index], values[index]);
    }
    probe_s32("foc", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
    probe_u32("e", (DWORD) (IsWindowEnabled(GetDlgItem(q99_dlg, Q99_CC_RED)) != 0));
    probe_rect("rc", &rect);
    probe_end();
}

/* The Font box's face, style and size as shown, and the LOGFONT it would answer. */
static void q99_font_fields(void)
{
    char face[32];
    char style[24];
    char size[8];
    LOGFONTA font;
    LRESULT result;
    HWND focus = GetFocus();

    face[0] = '\0';
    style[0] = '\0';
    size[0] = '\0';
    GetDlgItemTextA(q99_dlg, Q99_CF_FACE, face, sizeof(face));
    GetDlgItemTextA(q99_dlg, Q99_CF_STYLE, style, sizeof(style));
    GetDlgItemTextA(q99_dlg, Q99_CF_SIZE, size, sizeof(size));
    probe_zero(&font, sizeof(font));
    result = SendMessageA(q99_dlg, Q99_WM_CHOOSEFONT_GETLOGFONT, 0, (LPARAM) &font);
    probe_start("fnts");
    probe_str("f", q99_tag);
    probe_str("fa", face);
    probe_str("sy", style);
    probe_str("sz", size);
    probe_s32("foc", focus != NULL ? (long) GetDlgCtrlID(focus) : -1);
    probe_end();
    probe_start("fnts");
    probe_str("f", q99_tag);
    probe_s32("r", (long) result);
    probe_s32("h", font.lfHeight);
    probe_s32("w", font.lfWeight);
    probe_u32("it", font.lfItalic);
    probe_u32("cs", font.lfCharSet);
    probe_str("face", font.lfFaceName);
    probe_end();
}

static int q99_ready_step(const Q99Step *step)
{
    if (q99_dlg == NULL) {
        q99_dlg = q99_find_dialog(NULL);
    }
    if (q99_dlg != NULL && IsWindowVisible(q99_dlg) &&
        (!q99_expect_init || q99_initdone || q99_wait > Q99_INIT_TICKS)) {
        probe_name_window(q99_dlg, "dlg");
        if (step->arg != 0) {
            q99_top = q99_dlg;
            q99_dialog_head(q99_tag, q99_dlg);
        } else {
            q99_capture(q99_tag, q99_dlg, q99_full);
        }
        if (q99_shot_name != NULL) {
            probe_shot(q99_shot_name, 0);
        }
        return 1;
    }
    q99_wait++;
    if (q99_wait > Q99_READY_TICKS) {
        HWND any = q99_find_dialog(NULL);

        probe_start("noready");
        probe_str("f", q99_tag);
        probe_set("dlg", q99_dlg);
        probe_set("any", any);
        probe_end();
        if (any != NULL) {
            q99_post_command(any, IDCANCEL);
        }
        q99_done = 1;
    }
    return 0;
}

static void q99_end_step(void)
{
    if (q99_dlg == NULL || !IsWindow(q99_dlg) || !IsWindowVisible(q99_dlg)) {
        q99_done = 1;
        return;
    }
    q99_wait++;
    if (q99_wait == Q99_END_TICKS) {
        probe_start("endcancel");
        probe_str("f", q99_tag);
        probe_end();
        q99_post_command(q99_dlg, IDCANCEL);
    }
    if (q99_wait > 2 * Q99_END_TICKS) {
        q99_done = 1;
    }
}

static int q99_do_step(const Q99Step *step)
{
    long result;
    HWND list;

    switch (step->op) {
        case Q99_OP_READY:
            return q99_ready_step(step);

        case Q99_OP_CDM:
            q99_cdm_lines();
            return 1;

        case Q99_OP_SELECT:
            q99_select(step->text);
            return 1;

        case Q99_OP_NAME:
            q99_copy(q99_name_text, step->text, sizeof(q99_name_text));
            result = (long) SendMessageA(q99_dlg, Q99_CDM_SETCONTROLTEXT, Q99_EDT1,
                                         (LPARAM) q99_name_text);
            probe_start("name");
            probe_str("f", q99_tag);
            probe_s32("r", result != 0);
            probe_str("t", step->text);
            probe_end();
            return 1;

        case Q99_OP_OK:
            q99_post_command(q99_dlg, IDOK);
            q99_act("ok", 0);
            return 1;

        case Q99_OP_CANCEL:
            q99_post_command(q99_dlg, IDCANCEL);
            q99_act("cancel", 0);
            return 1;

        case Q99_OP_BOX:
            return q99_box_step(step);

        case Q99_OP_CHECK:
            SendDlgItemMessageA(q99_dlg, Q99_CHX1, BM_SETCHECK, step->arg, 0);
            result = (long) IsDlgButtonChecked(q99_dlg, Q99_CHX1);
            probe_start("chk");
            probe_str("f", q99_tag);
            probe_u32("set", step->arg);
            probe_s32("now", result);
            probe_end();
            return 1;

        case Q99_OP_SHOT:
            probe_shot(step->text, 0);
            return 1;

        case Q99_OP_STATE:
            q99_state();
            return 1;

        case Q99_OP_WAIT:
            return 1;

        case Q99_OP_KEY:
            q99_key_step(step);
            return 1;

        case Q99_OP_TYPE:
            q99_type_step(step->text);
            return 1;

        case Q99_OP_ESCEDIT:
            q99_escape_edit();
            return 1;

        case Q99_OP_ESCMENU:
            /* A menu may come up a tick late; Esc only goes out once one is there. */
            if (q99_open_menu() == NULL && q99_wait < Q99_MENU_TICKS) {
                q99_wait++;
                return 0;
            }
            q99_escape_menu(step);
            return 1;

        case Q99_OP_ESCDROP:
            q99_escape_drop();
            return 1;

        case Q99_OP_DELNO:
            return q99_delete_step(step);

        case Q99_OP_FILECHK:
            q99_file_check();
            return 1;

        case Q99_OP_LOOKIN:
            q99_look_in(step->text);
            return 1;

        case Q99_OP_TYPEMSG:
            q99_type_message(step->arg);
            return 1;

        case Q99_OP_FOCUS:
            list = q99_list_view();
            if (list != NULL) {
                SetFocus(list);
            }
            probe_start("act");
            probe_str("f", q99_tag);
            probe_str("a", "focus");
            probe_set("lv", list);
            probe_u32("now", (DWORD) (list != NULL && GetFocus() == list));
            probe_end();
            return 1;

        case Q99_OP_COMMAND:
            q99_post_command(q99_dlg, step->arg);
            probe_start("cmd");
            probe_str("f", q99_tag);
            probe_u32("id", step->arg);
            probe_end();
            return 1;

        case Q99_OP_SETTEXT:
            q99_set_text(step);
            return 1;

        case Q99_OP_CBSEL:
            q99_combo_choose(step);
            return 1;

        case Q99_OP_COMBO:
            if (GetDlgItem(q99_dlg, step->arg) != NULL) {
                q99_combo(q99_tag, GetDlgItem(q99_dlg, step->arg));
            }
            return 1;

        case Q99_OP_COLORS:
            q99_color_fields();
            return 1;

        case Q99_OP_FONTS:
            q99_font_fields();
            return 1;

        default:
            return 1;
    }
}

/* Steps that wait for a box of their own: the stray reader must leave it to them. */
static int q99_waits_for_box(BYTE op)
{
    return op == Q99_OP_READY || op == Q99_OP_BOX || op == Q99_OP_WAIT || op == Q99_OP_DELNO ||
           op == Q99_OP_ESCMENU;
}

static void q99_tick(void)
{
    const Q99Step *step;
    int advance;

    if (q99_in_tick || q99_done || q99_steps == NULL) {
        return;
    }
    q99_in_tick = 1;
    q99_ticks++;
    if (q99_after_key != NULL) {
        q99_now_lines(q99_after_key);
        q99_after_key = NULL;
    }
    step = &q99_steps[q99_step];
    if (!q99_waits_for_box(step->op) && q99_stray_box()) {
        /* A box raised after the last step is answered too, before the end waits on the box. */
        advance = 0;
    } else if (step->op == Q99_OP_END) {
        q99_end_step();
        advance = 0;
    } else {
        advance = q99_do_step(step);
    }
    if (advance) {
        q99_step++;
        q99_wait = 0;
    }
    q99_in_tick = 0;
}

/* It answers an int, as the 1994 headers' TIMERPROC has it; nothing reads it. */
static int CALLBACK q99_tick_proc(HWND window, UINT message, UINT id, DWORD time)
{
    (void) window;
    (void) message;
    (void) id;
    (void) time;
    q99_proc_ticks++;
    q99_tick();
    return 0;
}

static DWORD q99_step_count(const Q99Step *steps)
{
    DWORD count = 0;

    while (steps[count].op != Q99_OP_END) {
        count++;
    }
    return count;
}

/* ---- the fixture, the Recent folder and the keys put back -------------------------------- */

/*
 * Everything in a folder, one level of folders deep. The names are gathered
 * first and the search closed, so that nothing is deleted under a search.
 */
static void q99_wipe_dir(const char *directory, DWORD depth)
{
    static char names[2][32][64];
    static BYTE folders[2][32];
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
    search = FindFirstFileA(pattern, &q99_found);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    for (more = TRUE; more && count < 32; more = FindNextFileA(search, &q99_found)) {
        if (lstrcmpA(q99_found.cFileName, ".") == 0 || lstrcmpA(q99_found.cFileName, "..") == 0 ||
            lstrlenA(q99_found.cFileName) >= 64) {
            continue;
        }
        lstrcpyA(names[depth][count], q99_found.cFileName);
        folders[depth][count] = (q99_found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        count++;
    }
    FindClose(search);
    for (index = 0; index < count; index++) {
        lstrcpyA(path, directory);
        lstrcatA(path, "\\");
        lstrcatA(path, names[depth][index]);
        if (folders[depth][index]) {
            q99_wipe_dir(path, depth + 1);
            SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
            RemoveDirectoryA(path);
        } else {
            SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
            DeleteFileA(path);
        }
    }
}

static void q99_fixture_make(const char *const *files, DWORD count)
{
    static const char content[] = "Q99\r\n";
    DWORD index;
    DWORD made = 0;

    q99_wipe_dir(Q99_DIR, 0);
    RemoveDirectoryA(Q99_DIR);
    CreateDirectoryA(Q99_DIR, NULL);
    CreateDirectoryA(Q99_SUB_DIR, NULL);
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
    probe_u32("made", made);
    probe_u32("of", count);
    probe_u32("dir", (DWORD) q99_exists(Q99_DIR));
    probe_end();
}

static int q99_fixture_wipe(void)
{
    BOOL gone;

    q99_wipe_dir(Q99_DIR, 0);
    gone = RemoveDirectoryA(Q99_DIR);
    probe_start("fixgone");
    probe_u32("r", (DWORD) (gone != 0));
    probe_u32("left", (DWORD) q99_exists(Q99_DIR));
    probe_end();
    return !q99_exists(Q99_DIR);
}

/*
 * A shortcut of the reference's own Start menu, copied into the fixture as
 * LINK.LNK: Notepad's, else the first one of Accessories or of Programs.
 */
static void q99_link_make(void)
{
    static const char *const folders[] = {
        "C:\\WINDOWS\\Start Menu\\Programs\\Accessories",
        "C:\\WINDOWS\\Start Menu\\Programs",
    };
    static char source[MAX_PATH];
    char pattern[MAX_PATH];
    HANDLE search;
    DWORD index;

    source[0] = '\0';
    lstrcpyA(source, "C:\\WINDOWS\\Start Menu\\Programs\\Accessories\\Notepad.lnk");
    if (!q99_exists(source)) {
        source[0] = '\0';
        for (index = 0; index < sizeof(folders) / sizeof(folders[0]) && source[0] == '\0';
             index++) {
            lstrcpyA(pattern, folders[index]);
            lstrcatA(pattern, "\\*.lnk");
            search = FindFirstFileA(pattern, &q99_found);
            if (search != INVALID_HANDLE_VALUE) {
                lstrcpyA(source, folders[index]);
                lstrcatA(source, "\\");
                lstrcatA(source, q99_found.cFileName);
                FindClose(search);
            }
        }
    }
    q99_link_made = source[0] != '\0' && CopyFileA(source, Q99_LINK_FILE, FALSE);
    probe_start("link");
    probe_u32("made", (DWORD) q99_link_made);
    q99_text_fields(source, 1);
    probe_end();
}

static int q99_recent_known(const char *name)
{
    DWORD index;

    for (index = 0; index < q99_recent_count; index++) {
        if (lstrcmpiA(q99_recent_names[index], name) == 0) {
            return 1;
        }
    }
    return 0;
}

static void q99_recent_snapshot(void)
{
    char pattern[MAX_PATH];
    HANDLE search;
    BOOL more;

    q99_recent_count = 0;
    q99_recent_over = 0;
    q99_recent_dir[0] = '\0';
    GetWindowsDirectoryA(q99_recent_dir, MAX_PATH - 16);
    lstrcatA(q99_recent_dir, "\\Recent");
    lstrcpyA(pattern, q99_recent_dir);
    lstrcatA(pattern, "\\*.*");
    search = FindFirstFileA(pattern, &q99_found);
    if (search != INVALID_HANDLE_VALUE) {
        for (more = TRUE; more; more = FindNextFileA(search, &q99_found)) {
            if ((q99_found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                continue;
            }
            if (q99_recent_count < 64 && lstrlenA(q99_found.cFileName) < 64) {
                lstrcpyA(q99_recent_names[q99_recent_count], q99_found.cFileName);
                q99_recent_count++;
            } else {
                q99_recent_over = 1;
            }
        }
        FindClose(search);
    }
    probe_start("recent");
    probe_u32("n", q99_recent_count);
    probe_u32("over", (DWORD) q99_recent_over);
    probe_end();
}

/*
 * Shortcuts new in Recent since the start: listed, and deleted unless the list
 * overflowed. Answers how many new ones are left.
 */
static DWORD q99_recent_check(const char *tag)
{
    static char gone[8][64];
    char pattern[MAX_PATH];
    char path[MAX_PATH];
    HANDLE search;
    BOOL more;
    DWORD count = 0;
    DWORD left = 0;
    DWORD index;

    lstrcpyA(pattern, q99_recent_dir);
    lstrcatA(pattern, "\\*.*");
    search = FindFirstFileA(pattern, &q99_found);
    if (search != INVALID_HANDLE_VALUE) {
        for (more = TRUE; more; more = FindNextFileA(search, &q99_found)) {
            if ((q99_found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ||
                q99_recent_known(q99_found.cFileName)) {
                continue;
            }
            if (count < 8 && lstrlenA(q99_found.cFileName) < 64) {
                lstrcpyA(gone[count], q99_found.cFileName);
                count++;
            } else {
                left++;
            }
        }
        FindClose(search);
    }
    for (index = 0; index < count; index++) {
        BOOL deleted = FALSE;

        if (!q99_recent_over) {
            lstrcpyA(path, q99_recent_dir);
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
        q99_text_fields(gone[index], 1);
        probe_end();
    }
    return left;
}

static void q99_keep_snapshot(Q99Keep *keep)
{
    HKEY key;
    DWORD index;

    keep->count = 0;
    keep->over = 0;
    keep->had = RegOpenKeyExA(keep->root, keep->path, 0, KEY_READ, &key) == ERROR_SUCCESS;
    if (keep->had) {
        for (index = 0;; index++) {
            Q99Value *value;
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

static const Q99Value *q99_keep_find(const Q99Keep *keep, const char *name)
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
static int q99_keep_restore(Q99Keep *keep, const char *tag)
{
    static char names[16][Q99_KEEP_NAME];
    static BYTE data[Q99_KEEP_DATA];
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
        DWORD name_size = Q99_KEEP_NAME;
        DWORD type;
        DWORD size = sizeof(data);

        if (RegEnumValueA(key, index, names[added], &name_size, NULL, &type, data, &size) !=
            ERROR_SUCCESS) {
            break;
        }
        if (q99_keep_find(keep, names[added]) == NULL) {
            added++;
        }
    }
    for (index = 0; index < added; index++) {
        RegDeleteValueA(key, names[index]);
    }
    for (index = 0; index < keep->count; index++) {
        const Q99Value *value = &keep->values[index];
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

static long q99_key_count(const char *path, int values)
{
    HKEY key;
    DWORD subkeys = 0;
    DWORD count = 0;
    LONG status;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, path, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return -1;
    }
    status = RegQueryInfoKeyA(key, NULL, NULL, NULL, &subkeys, NULL, NULL, &count, NULL, NULL,
                              NULL, NULL);
    RegCloseKey(key);
    if (status != ERROR_SUCCESS) {
        return -2;
    }
    return (long) (values ? count : subkeys);
}

static void q99_watch(const char *when)
{
    probe_start("regw");
    probe_str("when", when);
    probe_s32("xs", q99_key_count(Q99_EXPLORER_KEY, 0));
    probe_s32("xv", q99_key_count(Q99_EXPLORER_KEY, 1));
    probe_s32("ss", q99_key_count(Q99_STREAMS_KEY, 0));
    probe_s32("rv", q99_key_count(Q99_DOCS_KEY, 1));
    probe_end();
}

/* Names a Save As may leave behind, removed so that later lists stay alike. */
static void q99_leftovers(const char *tag)
{
    DWORD index;

    for (index = 0; index < sizeof(q99_leftover_files) / sizeof(q99_leftover_files[0]); index++) {
        if (q99_exists(q99_leftover_files[index])) {
            SetFileAttributesA(q99_leftover_files[index], FILE_ATTRIBUTE_NORMAL);
            probe_start("leftover");
            probe_str("f", tag);
            probe_u32("i", index);
            probe_u32("del", (DWORD) (DeleteFileA(q99_leftover_files[index]) != 0));
            probe_end();
        }
    }
}

/*
 * Should Delete not have asked, C:\RECYCLED holds A.TXT: when there was no
 * C:\RECYCLED at the start it goes whole, as Q85SHL2 removes it.
 */
static int q99_bin_put_back(void)
{
    int gone;

    if (!q99_bin_touched) {
        return 1;
    }
    if (q99_bin_had) {
        probe_start("bin");
        probe_u32("touched", 1);
        probe_u32("had", 1);
        probe_end();
        return 0;
    }
    q99_wipe_dir(Q99_BIN_DIR, 0);
    SetFileAttributesA(Q99_BIN_DIR, FILE_ATTRIBUTE_NORMAL);
    RemoveDirectoryA(Q99_BIN_DIR);
    gone = !q99_exists(Q99_BIN_DIR);
    probe_start("bin");
    probe_u32("touched", 1);
    probe_u32("had", 0);
    probe_u32("gone", (DWORD) gone);
    probe_end();
    return gone;
}

/* Every change put back, checked again: the last word on the machine's state. */
static void q99_restore_line(int fixture_gone, int bin_back)
{
    DWORD left = q99_recent_check("end");
    int docs = q99_keep_restore(&q99_docs, "end");
    int icon = q99_mode == Q99_MODE_KEYS ? q99_keep_restore(&q99_icon, "end") : 1;
    int all = left == 0 && docs && icon && fixture_gone && bin_back;

    probe_start("restore");
    probe_str("f", "end");
    probe_u32("restored", (DWORD) all);
    probe_u32("rec", left);
    probe_u32("docs", (DWORD) docs);
    probe_u32("icon", (DWORD) icon);
    probe_u32("fix", (DWORD) fixture_gone);
    probe_u32("bin", (DWORD) bin_back);
    probe_end();
}

/* ---- Open and Save As -------------------------------------------------------------------- */

static LPCSTR q99_filter(BYTE filter)
{
    switch (filter) {
        case Q99_FILTER_NONE:
            return NULL;
        case Q99_FILTER_DATA:
            return q99_filter_data;
        case Q99_FILTER_ALL:
            return q99_filter_all;
        case Q99_FILTER_BOTH:
            return q99_filter_both;
        case Q99_FILTER_WILD:
            return q99_filter_wild;
        default:
            return q99_filter_text;
    }
}

static void q99_file_result(const Q99FileCase *c)
{
    static char directory[MAX_PATH];
    DWORD second;

    probe_start("ofn");
    probe_str("f", c->tag);
    q99_text_fields(q99_file, 1);
    probe_end();
    probe_start("ofn2");
    probe_str("f", c->tag);
    probe_u32("off", q99_ofn.nFileOffset);
    probe_u32("ext", q99_ofn.nFileExtension);
    probe_u32("fi", q99_ofn.nFilterIndex);
    probe_hex("fl", q99_ofn.Flags);
    probe_end();
    probe_start("ofn3");
    probe_str("f", c->tag);
    probe_str("ti", q99_title);
    probe_end();
    if (c->custom) {
        /* The custom filter's two strings, as the box left them. */
        second = (DWORD) lstrlenA(q99_custom) + 1;
        probe_start("cust");
        probe_str("f", c->tag);
        probe_str("t0", q99_custom);
        probe_str("t1", second < sizeof(q99_custom) ? q99_custom + second : "");
        probe_end();
    }
    directory[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, directory);
    probe_start("cwd");
    probe_str("f", c->tag);
    probe_u32("same", lstrcmpiA(directory, q99_base) == 0);
    q99_text_fields(directory, 1);
    probe_end();
}

static void q99_copy_block(char *to, const char *from, DWORD size)
{
    DWORD index;

    for (index = 0; index < size; index++) {
        to[index] = from[index];
    }
}

static void q99_file_case(const Q99FileCase *c, DWORD number)
{
    Q99FileFn call = c->save ? q99_save_fn : q99_open_fn;
    HANDLE guard;
    HANDLE change = NULL;
    BOOL answer;
    DWORD error;
    DWORD extended;
    DWORD left;
    DWORD signalled = 0xFFFFFFFFUL;

    if (q99_late(c->tag)) {
        return;
    }
    q99_phase(c->tag);
    q99_reset(c->tag, c->shot, c->full);
    q99_explorer = 1;
    if (call == NULL) {
        q99_missing(c->tag, c->save ? "GetSaveFileNameA" : "GetOpenFileNameA");
        return;
    }
    probe_zero(&q99_ofn, sizeof(q99_ofn));
    probe_zero(q99_file, sizeof(q99_file));
    probe_zero(q99_custom, sizeof(q99_custom));
    q99_title[0] = '\0';
    if (c->file != NULL) {
        q99_copy(q99_file, c->file, sizeof(q99_file));
    }
    q99_ofn.lStructSize = Q99_OFN_SIZE;
    q99_ofn.hwndOwner = q99_owner;
    q99_ofn.lpstrFilter = q99_filter(c->filter);
    if (c->custom) {
        q99_copy_block(q99_custom, q99_custom_filter, sizeof(q99_custom_filter));
        q99_ofn.lpstrCustomFilter = q99_custom;
        q99_ofn.nMaxCustFilter = sizeof(q99_custom);
    }
    q99_ofn.nFilterIndex = c->index;
    q99_ofn.lpstrFile = q99_file;
    q99_ofn.nMaxFile = sizeof(q99_file);
    q99_ofn.lpstrFileTitle = q99_title;
    q99_ofn.nMaxFileTitle = sizeof(q99_title);
    q99_ofn.lpstrInitialDir = c->dir == Q99_DIR_NULL ? NULL : Q99_DIR;
    q99_ofn.Flags = c->flags;
    q99_ofn.lpstrDefExt = c->defext;
    q99_ofn.lCustData = (LPARAM) (Q99_CUSTOM | number);
    q99_ofn.lpfnHook = q99_hook;
    q99_struct = &q99_ofn;
    q99_expect_init = 1;
    q99_watch_name = c->watch;
    if (c->dir == Q99_DIR_NULL) {
        SetCurrentDirectoryA(Q99_SUB_DIR);
    }
    if (c->watch) {
        if (q99_change_fn == NULL || q99_close_change_fn == NULL) {
            q99_missing(c->tag, "FindFirstChangeNotificationA");
        } else {
            change = q99_change_fn(Q99_DIR, FALSE, Q99_CHANGE_FILE_NAME);
            if (change == INVALID_HANDLE_VALUE) {
                change = NULL;
            }
        }
    }
    q99_steps = c->steps;
    SetForegroundWindow(q99_owner);
    q99_pump(50);
    guard = q99_guard_start(c->keys ? Q99_KEYS_GUARD_MS : Q99_GUARD_MS);
    if (c->keys) {
        probe_in_watch(Q99_WATCH_MS);
    }
    SetTimer(q99_owner, Q99_TIMER, Q99_TICK_MS, (TIMERPROC) q99_tick_proc);
    q99_arm();
    answer = call(&q99_ofn);
    error = GetLastError();
    extended = q99_extended();
    KillTimer(q99_owner, Q99_TIMER);
    if (c->keys) {
        probe_in_watch_off();
    }
    q99_guard_end(guard);
    if (change != NULL) {
        /* Windows 95 signals a change on a local drive at once; a little room all the same. */
        signalled = WaitForSingleObject(change, 300) == WAIT_OBJECT_0;
        q99_close_change_fn(change);
    }
    left = q99_find_dialog(NULL) != NULL;
    probe_start("ret");
    probe_str("f", c->tag);
    probe_u32("r", (DWORD) answer);
    q99_error_value(error);
    probe_hex("ext", extended);
    probe_u32("st", q99_step);
    probe_u32("of", q99_step_count(c->steps));
    probe_u32("pt", q99_proc_ticks);
    probe_u32("ht", q99_hook_ticks);
    probe_u32("gd", (DWORD) q99_guard_posts);
    probe_u32("left", left);
    probe_end();
    if (c->keys) {
        probe_start("keys");
        probe_str("f", c->tag);
        probe_u32("watch", probe_in_watch_fired());
        probe_u32("stray", q99_stray);
        probe_u32("nz", q99_noise);
        probe_end();
    }
    if (c->watch) {
        probe_start("chg");
        probe_str("f", c->tag);
        probe_set("h", change);
        probe_s32("sig", (long) signalled);
        probe_u32("ex", (DWORD) q99_exists(Q99_TEST_FILE));
        probe_end();
    }
    q99_file_result(c);
    SetCurrentDirectoryA(q99_base);
    q99_steps = NULL;
    q99_pump(150);
    q99_leftovers(c->tag);
    q99_recent_check(c->tag);
    q99_keep_restore(&q99_docs, c->tag);
}

static void q99_file_cases(const Q99FileCase *cases, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        q99_file_case(&cases[index], index);
    }
}

/* ---- Notepad ----------------------------------------------------------------------------- */

typedef struct Q99Note
{
    PROCESS_INFORMATION process;
    HWND window;
    int running;
} Q99Note;

static Q99Note q99_note;

static BOOL CALLBACK q99_seek_notepad(HWND window, LPARAM parameter)
{
    Q99Seek *seek = (Q99Seek *) parameter;

    if (IsWindowVisible(window) && q99_pid_of(window) == seek->pid &&
        q99_class_is(window, "Notepad")) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

static HWND q99_notepad_window(DWORD pid)
{
    Q99Seek seek;
    DWORD start = GetTickCount();

    seek.found = NULL;
    seek.skip = NULL;
    seek.pid = pid;
    while (seek.found == NULL && GetTickCount() - start < Q99_NP_WAIT_MS) {
        EnumWindows((WNDENUMPROC) q99_seek_notepad, (LPARAM) &seek);
        if (seek.found == NULL) {
            Sleep(100);
        }
    }
    return seek.found;
}

static void q99_note_title(const char *tag)
{
    static char title[128];

    title[0] = '\0';
    if (q99_note.window != NULL) {
        GetWindowTextA(q99_note.window, title, sizeof(title));
    }
    probe_start("npt");
    probe_str("f", tag);
    q99_text_fields(title, 1);
    probe_end();
}

/* Notepad started, with a file named on its command line or none. */
static int q99_note_start(const char *tag, const char *file)
{
    static char command[MAX_PATH + 32];
    STARTUPINFOA startup;
    BOOL started;
    DWORD idle;

    lstrcpyA(command, Q99_NOTEPAD);
    if (file != NULL) {
        lstrcatA(command, " ");
        lstrcatA(command, file);
    }
    probe_zero(&startup, sizeof(startup));
    probe_zero(&q99_note, sizeof(q99_note));
    startup.cb = sizeof(startup);
    q99_arm();
    started = CreateProcessA(Q99_NOTEPAD, command, NULL, NULL, FALSE, 0, NULL, Q99_DIR, &startup,
                             &q99_note.process);
    if (!started) {
        DWORD error = GetLastError();

        probe_start("np");
        probe_str("f", tag);
        probe_u32("started", 0);
        q99_error_value(error);
        probe_end();
        return 0;
    }
    q99_note.running = 1;
    idle = WaitForInputIdle(q99_note.process.hProcess, Q99_NP_WAIT_MS);
    q99_note.window = q99_notepad_window(q99_note.process.dwProcessId);
    Sleep(200);
    probe_name_window(q99_note.window, "np");
    probe_start("np");
    probe_str("f", tag);
    probe_u32("started", 1);
    probe_u32("idle", idle);
    probe_set("w", q99_note.window);
    probe_end();
    q99_note_title(tag);
    return q99_note.window != NULL;
}

/* A send to one of Notepad's windows that cannot hang this probe: -1 when it was not answered. */
static LRESULT q99_note_send(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    DWORD result = 0;

    if (!SendMessageTimeoutA(window, message, wparam, lparam, SMTO_ABORTIFHUNG, 1000, &result)) {
        return -1;
    }
    return (LRESULT) result;
}

/* A box of Notepad's other than @p box: read (title and texts), answered safely. */
static int q99_note_stray(const char *tag, HWND box)
{
    static char text[264];
    static char title[64];
    HWND other = q99_find_box(q99_note.process.dwProcessId, box);
    HWND child;
    DWORD index = 0;
    WORD answer;

    if (other == NULL) {
        return 0;
    }
    title[0] = '\0';
    GetWindowTextA(other, title, sizeof(title));
    probe_start("nps");
    probe_str("f", tag);
    probe_str("t", title);
    probe_window("own", GetWindow(other, GW_OWNER));
    probe_end();
    for (child = GetWindow(other, GW_CHILD); child != NULL; child = GetWindow(child, GW_HWNDNEXT)) {
        if (!q99_class_is(child, "Static")) {
            continue;
        }
        text[0] = '\0';
        /* WM_GETTEXT is carried between processes; GetWindowTextA on a control is not. */
        q99_note_send(child, WM_GETTEXT, sizeof(text), (LPARAM) text);
        if (text[0] != '\0') {
            probe_start("nps");
            probe_str("f", tag);
            probe_u32("i", index);
            probe_s32("id", (long) GetDlgCtrlID(child));
            q99_text_fields(text, 1);
            probe_end();
            q99_text_rest(tag, 0, index, text);
            index++;
        }
    }
    answer = q99_safe_answer(other);
    q99_post_command(other, answer);
    return 1;
}

/*
 * One of Notepad's own boxes: its menu command, the box found, the path set in
 * its file name, OK; any box it raises read and answered, then the box
 * cancelled. Then Notepad's title.
 */
static void q99_note_box(const char *tag, UINT command, const char *path)
{
    static char title[64];
    HWND box = NULL;
    HWND edit;
    RECT rect;
    LRESULT set = 0;
    DWORD start;
    DWORD strays = 0;
    int gone = 0;

    if (q99_late(tag)) {
        return;
    }
    q99_phase(tag);
    PostMessageA(q99_note.window, WM_COMMAND, (WPARAM) command, 0);
    start = GetTickCount();
    while (box == NULL && GetTickCount() - start < Q99_NP_WAIT_MS) {
        Sleep(100);
        box = q99_find_box(q99_note.process.dwProcessId, NULL);
    }
    title[0] = '\0';
    probe_zero(&rect, sizeof(rect));
    if (box != NULL) {
        GetWindowTextA(box, title, sizeof(title));
        GetWindowRect(box, &rect);
    }
    probe_start("npo");
    probe_str("f", tag);
    probe_set("box", box);
    probe_str("t", title);
    probe_rect("rc", &rect);
    probe_window("own", box != NULL ? GetWindow(box, GW_OWNER) : NULL);
    probe_end();
    if (box == NULL) {
        return;
    }
    edit = GetDlgItem(box, Q99_EDT1);
    if (edit != NULL) {
        set = q99_note_send(edit, WM_SETTEXT, 0, (LPARAM) path);
    }
    probe_start("npe");
    probe_str("f", tag);
    probe_set("ed", edit);
    probe_s32("set", (long) set);
    q99_text_fields(path, 1);
    probe_end();
    PostMessageA(box, WM_COMMAND, (WPARAM) MAKELONG(IDOK, BN_CLICKED),
                 (LPARAM) GetDlgItem(box, IDOK));
    start = GetTickCount();
    while (GetTickCount() - start < Q99_NP_WAIT_MS) {
        Sleep(100);
        if (!IsWindow(box) || !IsWindowVisible(box)) {
            gone = 1;
            break;
        }
        if (q99_note_stray(tag, box)) {
            strays++;
            if (strays == 1) {
                /* After the box it raised, the Open or Save As box is not asked again. */
                Sleep(300);
                q99_post_command(box, IDCANCEL);
            }
        }
    }
    if (!gone) {
        q99_post_command(box, IDCANCEL);
        Sleep(300);
    }
    WaitForInputIdle(q99_note.process.hProcess, 2000);
    Sleep(200);
    /* A box Notepad itself raises once the file is chosen. */
    if (q99_note_stray(tag, NULL)) {
        strays++;
        Sleep(300);
    }
    probe_start("npr");
    probe_str("f", tag);
    probe_u32("gone", (DWORD) gone);
    probe_u32("stray", strays);
    probe_end();
    q99_note_title(tag);
    if (command == Q99_NP_SAVEAS) {
        static char with_ext[MAX_PATH];

        lstrcpyA(with_ext, path);
        lstrcatA(with_ext, ".TXT");
        probe_start("npf");
        probe_str("f", tag);
        probe_u32("as", (DWORD) q99_exists(path));
        probe_u32("txt", (DWORD) q99_exists(with_ext));
        probe_end();
    }
}

/* Notepad asked to close; a box it raises is answered No; ended by force at the last. */
static void q99_note_end(const char *tag)
{
    DWORD start = GetTickCount();
    DWORD waited = WAIT_TIMEOUT;
    DWORD code = 0xFFFFFFFFUL;
    DWORD strays = 0;
    int stopped = 0;
    HWND box;

    if (!q99_note.running) {
        return;
    }
    if (q99_note.window != NULL && IsWindow(q99_note.window)) {
        PostMessageA(q99_note.window, WM_CLOSE, 0, 0);
    }
    while (GetTickCount() - start < Q99_NP_EXIT_MS) {
        waited = WaitForSingleObject(q99_note.process.hProcess, 100);
        if (waited == WAIT_OBJECT_0) {
            break;
        }
        box = q99_find_box(q99_note.process.dwProcessId, NULL);
        if (box != NULL && strays < 4) {
            WORD answer = GetDlgItem(box, IDNO) != NULL ? (WORD) IDNO : (WORD) IDCANCEL;

            PostMessageA(box, WM_COMMAND, (WPARAM) answer, 0);
            strays++;
        }
    }
    if (waited != WAIT_OBJECT_0) {
        stopped = 1;
        TerminateProcess(q99_note.process.hProcess, 0xDEAD);
        WaitForSingleObject(q99_note.process.hProcess, 3000);
    }
    GetExitCodeProcess(q99_note.process.hProcess, &code);
    CloseHandle(q99_note.process.hThread);
    CloseHandle(q99_note.process.hProcess);
    q99_note.running = 0;
    q99_note.window = NULL;
    probe_start("npend");
    probe_str("f", tag);
    probe_u32("stopped", (DWORD) stopped);
    probe_u32("stray", strays);
    probe_hex("code", code);
    probe_end();
}

static void q99_note_mode(void)
{
    DWORD index;

    q99_phase("cl");
    q99_note_start("cl", "C:\\W95T\\Q99\\README.TXT");
    q99_note_end("cl");
    q99_recent_check("cl");
    q99_keep_restore(&q99_docs, "cl");
    q99_phase("np");
    if (!q99_note_start("np", NULL)) {
        q99_note_end("np");
        return;
    }
    for (index = 0; index < sizeof(q99_note_cases) / sizeof(q99_note_cases[0]); index++) {
        q99_note_box(q99_note_cases[index].tag, q99_note_cases[index].command,
                     q99_note_cases[index].path);
        if (!IsWindow(q99_note.window)) {
            break;
        }
    }
    q99_phase("npx");
    q99_note_end("npx");
    q99_leftovers("npx");
    q99_recent_check("npx");
    q99_keep_restore(&q99_docs, "npx");
}

/* ---- the children: one box each ---------------------------------------------------------- */

/* Reads each box that comes up, pictures it and answers it safely: up to four. */
static void q99_kid_tick(void)
{
    HWND dialog;

    if (q99_in_tick || q99_done) {
        return;
    }
    q99_in_tick = 1;
    q99_ticks++;
    dialog = q99_find_dialog(NULL);
    if (dialog != NULL) {
        q99_idle = 0;
        if ((dialog != q99_last || q99_ticks - q99_last_tick >= Q99_KID_REREAD_TICKS) &&
            q99_captures < Q99_KID_CAPTURES) {
            static char shot[12];
            WORD answer = q99_safe_answer(dialog);
            DWORD length = (DWORD) lstrlenA(q99_kid_shot);

            q99_copy(shot, q99_kid_shot, sizeof(shot));
            if (q99_captures != 0 && length < 8) {
                shot[length] = (char) ('A' + q99_captures);
                shot[length + 1] = '\0';
            }
            q99_capture(q99_sub(q99_tag, (char) ('0' + q99_captures)), dialog, 1);
            probe_shot(shot, 0);
            probe_start("ans");
            probe_str("f", q99_tag);
            probe_u32("n", q99_captures);
            probe_u32("id", answer);
            probe_end();
            q99_post_command(dialog, answer);
            q99_last = dialog;
            q99_last_tick = q99_ticks;
            q99_captures++;
        }
    } else {
        q99_idle++;
        if (q99_idle > Q99_KID_IDLE_TICKS) {
            q99_done = 1;
        }
    }
    q99_in_tick = 0;
}

static int CALLBACK q99_kid_tick_proc(HWND window, UINT message, UINT id, DWORD time)
{
    (void) window;
    (void) message;
    (void) id;
    (void) time;
    q99_proc_ticks++;
    q99_kid_tick();
    return 0;
}

/*
 * The guard's thread is made before the error is armed, so it cannot touch it.
 * With @p steps the box is driven by them, else every box is read and answered.
 */
static HANDLE q99_kid_start(const void *structure, const Q99Step *steps)
{
    HANDLE guard;

    q99_struct = structure;
    q99_steps = steps;
    SetForegroundWindow(q99_owner);
    q99_pump(50);
    guard = q99_guard_start(Q99_KID_GUARD_MS);
    if (steps != NULL) {
        SetTimer(q99_owner, Q99_TIMER, Q99_KID_TICK_MS, (TIMERPROC) q99_tick_proc);
    } else {
        SetTimer(q99_owner, Q99_TIMER, Q99_KID_TICK_MS, (TIMERPROC) q99_kid_tick_proc);
    }
    q99_arm();
    return guard;
}

static void q99_kid_stop(HANDLE guard, DWORD answer, DWORD error, DWORD extended)
{
    DWORD left;

    KillTimer(q99_owner, Q99_TIMER);
    q99_guard_end(guard);
    left = q99_find_dialog(NULL) != NULL;
    probe_start("kret");
    probe_str("f", q99_tag);
    probe_u32("r", answer);
    q99_error_value(error);
    probe_hex("ext", extended);
    if (q99_steps != NULL) {
        probe_u32("st", q99_step);
        probe_u32("of", q99_step_count(q99_steps));
    } else {
        probe_u32("cap", q99_captures);
    }
    probe_u32("pt", q99_proc_ticks);
    probe_u32("ht", q99_hook_ticks);
    probe_u32("gd", (DWORD) q99_guard_posts);
    probe_u32("left", left);
    probe_end();
    q99_steps = NULL;
}

static COLORREF q99_colors[16];

static void q99_kid_color(DWORD role)
{
    Q99ChooseColor color;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;
    DWORD index;

    if (q99_color_fn == NULL) {
        q99_missing(q99_tag, "ChooseColorA");
        return;
    }
    for (index = 0; index < 16; index++) {
        q99_colors[index] = RGB(255, 255, 255);
    }
    q99_colors[0] = RGB(255, 0, 0);
    probe_zero(&color, sizeof(color));
    color.lStructSize = sizeof(color);
    color.hwndOwner = q99_owner;
    color.rgbResult = RGB(0, 128, 0);
    color.lpCustColors = q99_colors;
    color.Flags = Q99_CC_RGBINIT | Q99_CC_ENABLEHOOK;
    color.lCustData = (LPARAM) (Q99_CUSTOM | role);
    color.lpfnHook = q99_hook;
    guard = q99_kid_start(&color, role == 1 ? q99_steps_color_pick : q99_steps_color_define);
    answer = q99_color_fn(&color);
    error = GetLastError();
    extended = q99_extended();
    q99_kid_stop(guard, (DWORD) answer, error, extended);
    probe_start("kcc");
    probe_str("f", q99_tag);
    probe_u32("sz", sizeof(color));
    probe_hex("rgb", color.rgbResult);
    probe_hex("fl", color.Flags);
    probe_end();
    for (index = 0; index < 16; index += 4) {
        probe_start("kcu");
        probe_str("f", q99_tag);
        probe_u32("i", index);
        probe_hex("a", q99_colors[index]);
        probe_hex("b", q99_colors[index + 1]);
        probe_hex("c", q99_colors[index + 2]);
        probe_hex("d", q99_colors[index + 3]);
        probe_end();
    }
}

static void q99_kid_font(DWORD role)
{
    static LOGFONTA font;
    static char style[64];
    Q99ChooseFont choose;
    const Q99Step *steps;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;

    if (q99_font_fn == NULL) {
        q99_missing(q99_tag, "ChooseFontA");
        return;
    }
    probe_zero(&font, sizeof(font));
    font.lfHeight = -11;
    font.lfWeight = FW_NORMAL;
    q99_copy(font.lfFaceName, "MS Sans Serif", sizeof(font.lfFaceName));
    style[0] = '\0';
    probe_zero(&choose, sizeof(choose));
    choose.lStructSize = sizeof(choose);
    choose.hwndOwner = q99_owner;
    choose.lpLogFont = &font;
    choose.Flags = Q99_CF_SCREENFONTS | Q99_CF_ENABLEHOOK | Q99_CF_INITTOLOGFONTSTRUCT;
    switch (role) {
        case 3:
            choose.Flags |= Q99_CF_EFFECTS;
            steps = q99_steps_font_pick;
            break;
        case 4:
            choose.Flags |= Q99_CF_EFFECTS | Q99_CF_LIMITSIZE;
            choose.nSizeMin = 8;
            choose.nSizeMax = 12;
            steps = q99_steps_font_limit;
            break;
        case 5:
            choose.Flags |= Q99_CF_TTONLY;
            steps = q99_steps_font_list;
            break;
        default:
            choose.Flags |= Q99_CF_FIXEDPITCHONLY;
            steps = q99_steps_font_list;
            break;
    }
    choose.rgbColors = RGB(0, 0, 0);
    choose.lCustData = (LPARAM) (Q99_CUSTOM | role);
    choose.lpfnHook = q99_hook;
    choose.lpszStyle = style;
    guard = q99_kid_start(&choose, steps);
    answer = q99_font_fn(&choose);
    error = GetLastError();
    extended = q99_extended();
    q99_kid_stop(guard, (DWORD) answer, error, extended);
    probe_start("kcf");
    probe_str("f", q99_tag);
    probe_u32("sz", sizeof(choose));
    probe_s32("pt", (long) choose.iPointSize);
    probe_hex("rgb", choose.rgbColors);
    probe_hex("ft", choose.nFontType);
    probe_hex("fl", choose.Flags);
    probe_end();
    probe_start("kcf2");
    probe_str("f", q99_tag);
    probe_str("face", font.lfFaceName);
    probe_str("sty", style);
    probe_end();
    probe_start("kcf3");
    probe_str("f", q99_tag);
    probe_s32("h", font.lfHeight);
    probe_s32("wd", font.lfWidth);
    probe_s32("w", font.lfWeight);
    probe_u32("it", font.lfItalic);
    probe_u32("ul", font.lfUnderline);
    probe_u32("so", font.lfStrikeOut);
    probe_u32("cs", font.lfCharSet);
    probe_u32("op", font.lfOutPrecision);
    probe_u32("q", font.lfQuality);
    probe_hex("pf", font.lfPitchAndFamily);
    probe_end();
}

/* ---- the W forms ------------------------------------------------------------------------- */

static WCHAR q99_wide_file[264];
static WCHAR q99_wide_name[64];
static WCHAR q99_wide_filter[64];
static WCHAR q99_wide_dir[16];
static WCHAR q99_wide_what[40];
static WCHAR q99_wide_with[40];
static WCHAR q99_wide_path[40];
static Q99OpenFileName q99_wide_ofn;
static Q99FindReplace q99_wide_fr;
static Q99ChooseColor q99_wide_cc;
static Q99ChooseFont q99_wide_cf;
static Q99LogFontW q99_wide_lf;
static Q99PrintDlg q99_wide_pd;
static Q99PageSetup q99_wide_ps;

/* A double-NUL list of narrow strings as UTF-16, ending in two NULs too. */
static void q99_widen_list(WCHAR *to, const char *from, DWORD capacity)
{
    DWORD index = 0;

    while (index + 2 < capacity &&
           !(from[index] == '\0' && (index == 0 || from[index - 1] == '\0'))) {
        to[index] = (WCHAR) (BYTE) from[index];
        index++;
    }
    to[index] = 0;
    to[index + 1] = 0;
}

/*
 * A structure each W form would take, valid in every field it needs (wide
 * strings where the A form has narrow ones), or with lStructSize 0. Answers
 * its address and size, for a CRC before and after.
 */
static void *q99_wide_prepare(BYTE kind, int zero, DWORD *size)
{
    probe_zero(q99_wide_file, sizeof(q99_wide_file));
    probe_zero(q99_wide_name, sizeof(q99_wide_name));
    switch (kind) {
        case Q99_W_COLOR:
            probe_zero(&q99_wide_cc, sizeof(q99_wide_cc));
            q99_wide_cc.lStructSize = zero ? 0 : sizeof(q99_wide_cc);
            q99_wide_cc.hwndOwner = q99_owner;
            q99_wide_cc.rgbResult = RGB(0, 128, 0);
            q99_wide_cc.lpCustColors = q99_colors;
            q99_wide_cc.Flags = Q99_CC_RGBINIT;
            *size = sizeof(q99_wide_cc);
            return &q99_wide_cc;

        case Q99_W_FONT:
            probe_zero(&q99_wide_lf, sizeof(q99_wide_lf));
            q99_wide_lf.lfHeight = -11;
            q99_wide_lf.lfWeight = FW_NORMAL;
            q99_widen(q99_wide_lf.lfFaceName, "MS Sans Serif", 32);
            probe_zero(&q99_wide_cf, sizeof(q99_wide_cf));
            q99_wide_cf.lStructSize = zero ? 0 : sizeof(q99_wide_cf);
            q99_wide_cf.hwndOwner = q99_owner;
            q99_wide_cf.lpLogFont = &q99_wide_lf;
            q99_wide_cf.Flags = Q99_CF_SCREENFONTS | Q99_CF_INITTOLOGFONTSTRUCT;
            *size = sizeof(q99_wide_cf);
            return &q99_wide_cf;

        case Q99_W_FIND:
            q99_widen(q99_wide_what, "ab", 40);
            q99_widen(q99_wide_with, "cd", 40);
            probe_zero(&q99_wide_fr, sizeof(q99_wide_fr));
            q99_wide_fr.lStructSize = zero ? 0 : sizeof(q99_wide_fr);
            q99_wide_fr.hwndOwner = q99_owner;
            q99_wide_fr.Flags = Q99_FR_DOWN;
            q99_wide_fr.lpstrFindWhat = (LPSTR) q99_wide_what;
            q99_wide_fr.lpstrReplaceWith = (LPSTR) q99_wide_with;
            q99_wide_fr.wFindWhatLen = sizeof(q99_wide_what);
            q99_wide_fr.wReplaceWithLen = sizeof(q99_wide_with);
            *size = sizeof(q99_wide_fr);
            return &q99_wide_fr;

        case Q99_W_OPEN:
            q99_widen_list(q99_wide_filter, q99_filter_text, 64);
            q99_widen(q99_wide_dir, "C:\\W95T", 16);
            probe_zero(&q99_wide_ofn, sizeof(q99_wide_ofn));
            q99_wide_ofn.lStructSize = zero ? 0 : Q99_OFN_SIZE;
            q99_wide_ofn.hwndOwner = q99_owner;
            q99_wide_ofn.lpstrFilter = (LPCSTR) q99_wide_filter;
            q99_wide_ofn.nFilterIndex = 1;
            q99_wide_ofn.lpstrFile = (LPSTR) q99_wide_file;
            q99_wide_ofn.nMaxFile = sizeof(q99_wide_file) / sizeof(q99_wide_file[0]);
            q99_wide_ofn.lpstrFileTitle = (LPSTR) q99_wide_name;
            q99_wide_ofn.nMaxFileTitle = sizeof(q99_wide_name) / sizeof(q99_wide_name[0]);
            q99_wide_ofn.lpstrInitialDir = (LPCSTR) q99_wide_dir;
            q99_wide_ofn.Flags = Q99_OFN_EXPLORER | Q99_OFN_HIDEREADONLY;
            *size = sizeof(q99_wide_ofn);
            return &q99_wide_ofn;

        case Q99_W_SETUP:
            probe_zero(&q99_wide_ps, sizeof(q99_wide_ps));
            q99_wide_ps.lStructSize = zero ? 0 : sizeof(q99_wide_ps);
            q99_wide_ps.hwndOwner = q99_owner;
            q99_wide_ps.Flags = Q99_PSD_INTHOUSANDTHSOFINCHES;
            *size = sizeof(q99_wide_ps);
            return &q99_wide_ps;

        case Q99_W_PRINT:
            probe_zero(&q99_wide_pd, sizeof(q99_wide_pd));
            q99_wide_pd.lStructSize = zero ? 0 : sizeof(q99_wide_pd);
            q99_wide_pd.hwndOwner = q99_owner;
            q99_wide_pd.Flags = Q99_PD_PRINTSETUP;
            q99_wide_pd.nCopies = 1;
            *size = sizeof(q99_wide_pd);
            return &q99_wide_pd;

        default:
            /* GetFileTitleW: no structure; its buffer is what may change. */
            q99_widen(q99_wide_path, "C:\\W95T\\Q99\\A.TXT", 40);
            q99_widen(q99_wide_name, "XXXX", 64);
            *size = sizeof(q99_wide_name);
            return q99_wide_name;
    }
}

/* CommDlgExtendedError set to CDERR_STRUCTSIZE first, as Q86FIND's x0 set it with no box. */
static DWORD q99_extended_primed(void)
{
    static char what[32];
    Q99FindReplace bad;

    if (q99_find_fn != NULL) {
        probe_zero(&bad, sizeof(bad));
        what[0] = '\0';
        bad.hwndOwner = q99_owner;
        bad.Flags = Q99_FR_DOWN;
        bad.lpstrFindWhat = what;
        bad.wFindWhatLen = sizeof(what);
        q99_find_fn(&bad);
    }
    return q99_extended();
}

static void q99_wide_call(const Q99Wide *wide, FARPROC proc, int zero)
{
    DWORD size = 0;
    void *structure = q99_wide_prepare(wide->kind, zero, &size);
    DWORD before = probe_crc32(0, structure, size);
    DWORD file_before = probe_crc32(0, q99_wide_file, sizeof(q99_wide_file));
    DWORD primed = q99_extended_primed();
    DWORD result;
    DWORD error;
    DWORD extended;
    DWORD start;
    DWORD ms;
    int same;

    q99_arm();
    start = GetTickCount();
    if (wide->kind == Q99_W_TITLE) {
        result = (DWORD) (long) ((Q99WideTitleFn) proc)(q99_wide_path, q99_wide_name,
                                                         (WORD) (zero ? 0 : 64));
    } else {
        result = ((Q99OneFn) proc)(structure);
    }
    ms = GetTickCount() - start;
    error = GetLastError();
    extended = q99_extended();
    same = probe_crc32(0, structure, size) == before &&
           probe_crc32(0, q99_wide_file, sizeof(q99_wide_file)) == file_before;
    probe_start("wf");
    probe_str("f", q99_tag);
    probe_u32("o", wide->ordinal);
    probe_str("s", zero ? "0" : "v");
    q99_small("r", result);
    q99_error_value(error);
    probe_hex("e0", primed);
    probe_hex("ext", extended);
    probe_u32("same", (DWORD) same);
    probe_u32("ms", ms);
    probe_end();
}

/* Each W form by its ordinal, then by its name, then called twice. */
static void q99_kid_wide(void)
{
    DWORD index;
    HANDLE guard;

    guard = q99_kid_start(NULL, NULL);
    for (index = 0; index < sizeof(q99_wides) / sizeof(q99_wides[0]); index++) {
        const Q99Wide *wide = &q99_wides[index];
        FARPROC by_ordinal = q99_proc(q99_comdlg, (LPCSTR) (DWORD) wide->ordinal);
        FARPROC by_name = q99_proc(q99_comdlg, wide->name);

        probe_start("wfn");
        probe_str("f", q99_tag);
        probe_u32("o", wide->ordinal);
        probe_str("nm", wide->name);
        probe_u32("p", (DWORD) (by_ordinal != NULL));
        probe_u32("same", (DWORD) (by_ordinal == by_name));
        probe_end();
        if (by_ordinal == NULL) {
            q99_missing(q99_tag, wide->name);
            continue;
        }
        q99_wide_call(wide, by_ordinal, 0);
        q99_wide_call(wide, by_ordinal, 1);
    }
    q99_kid_stop(guard, 0, Q99_SENTINEL, q99_extended());
}

static void q99_kid_main(DWORD role)
{
    static const char digits[] = "0123456789ABCDEF";

    q99_kid_role = role;
    q99_kid_tag[0] = q99_mode_letter;
    q99_kid_tag[1] = digits[role & 0xF];
    q99_kid_tag[2] = '\0';
    /* Only a box nobody planned is pictured under this name ("Q99Y1"); Q99OPEN2 has Q99Cn. */
    q99_copy(q99_kid_shot, "Q99Y", sizeof(q99_kid_shot));
    q99_kid_shot[4] = digits[role & 0xF];
    q99_kid_shot[5] = '\0';
    probe_in_init(q99_id);
    q99_owner_make();
    q99_reset(q99_kid_tag, NULL, 0);
    probe_start("kidgo");
    probe_str("f", q99_tag);
    probe_u32("role", role);
    probe_end();
    if (q99_mode == Q99_MODE_WIDE) {
        q99_kid_wide();
    } else if (role == 1 || role == 2) {
        q99_kid_color(role);
    } else if (role >= 3 && role <= 6) {
        q99_kid_font(role);
    } else {
        q99_missing(q99_tag, "role");
    }
    DestroyWindow(q99_owner);
    q99_pump(100);
    ExitProcess(Q99_KID_CODE | role);
}

/* Starts this program as a child for one box, and waits for it, pumping messages. */
static void q99_kid_spawn(DWORD role)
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
    q99_phase_end();
    tag[0] = q99_mode_letter;
    tag[1] = digits[role & 0xF];
    tag[2] = '\0';
    if (q99_late(tag)) {
        return;
    }
    q99_phase(tag);
    lstrcpyA(arguments, q99_mode_word);
    lstrcatA(arguments, " " Q99_KID_WORD " ");
    length = (DWORD) lstrlenA(arguments);
    arguments[length++] = digits[role & 0xF];
    arguments[length] = '\0';
    probe_start("kid");
    probe_str("f", tag);
    probe_end();
    q99_arm();
    if (!probe_spawn_self(arguments, &process)) {
        DWORD error = GetLastError();

        probe_start("kidend");
        probe_str("f", tag);
        probe_u32("spawned", 0);
        q99_error_value(error);
        probe_end();
        return;
    }
    start = GetTickCount();
    while (GetTickCount() - start < Q99_KID_WAIT_MS) {
        waited = WaitForSingleObject(process.hProcess, 50);
        if (waited == WAIT_OBJECT_0) {
            break;
        }
        q99_pump(0);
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
    q99_pump(200);
}

/* ---- the entries ------------------------------------------------------------------------- */

static void q99_choose_mode(void)
{
    if (probe_has_argument(Q99_WIDE_WORD)) {
        q99_mode = Q99_MODE_WIDE;
        q99_id = Q99_WIDE_ID;
        q99_mode_word = Q99_WIDE_WORD;
        q99_mode_letter = 'w';
    } else if (probe_has_argument(Q99_COLOR_WORD)) {
        q99_mode = Q99_MODE_COLOR;
        q99_id = Q99_COLOR_ID;
        q99_mode_word = Q99_COLOR_WORD;
        q99_mode_letter = 'c';
    } else if (probe_has_argument(Q99_LOOK_WORD)) {
        q99_mode = Q99_MODE_LOOK;
        q99_id = Q99_LOOK_ID;
        q99_mode_word = Q99_LOOK_WORD;
        q99_mode_letter = 'l';
    } else if (probe_has_argument(Q99_KEYS_WORD)) {
        q99_mode = Q99_MODE_KEYS;
        q99_id = Q99_KEYS_ID;
        q99_mode_word = Q99_KEYS_WORD;
        q99_mode_letter = 'k';
    } else if (probe_has_argument(Q99_FLAGS_WORD)) {
        q99_mode = Q99_MODE_FLAGS;
        q99_id = Q99_FLAGS_ID;
        q99_mode_word = Q99_FLAGS_WORD;
        q99_mode_letter = 'f';
    } else if (probe_has_argument(Q99_NOTE_WORD)) {
        q99_mode = Q99_MODE_NOTE;
        q99_id = Q99_NOTE_ID;
        q99_mode_word = Q99_NOTE_WORD;
        q99_mode_letter = 'n';
    } else {
        q99_mode = Q99_MODE_RULES;
        q99_id = Q99_RULES_ID;
        q99_mode_word = Q99_RULES_WORD;
        q99_mode_letter = 'r';
    }
}

static void q99_run_mode(void)
{
    DWORD role;

    switch (q99_mode) {
        case Q99_MODE_KEYS:
            q99_file_cases(q99_keys_cases, sizeof(q99_keys_cases) / sizeof(q99_keys_cases[0]));
            break;
        case Q99_MODE_LOOK:
            q99_file_cases(q99_look_cases, sizeof(q99_look_cases) / sizeof(q99_look_cases[0]));
            break;
        case Q99_MODE_FLAGS:
            q99_link_make();
            q99_file_cases(q99_flags_cases, sizeof(q99_flags_cases) / sizeof(q99_flags_cases[0]));
            break;
        case Q99_MODE_NOTE:
            q99_note_mode();
            break;
        case Q99_MODE_WIDE:
            ShowWindow(q99_owner, SW_HIDE);
            q99_kid_spawn(1);
            break;
        case Q99_MODE_COLOR:
            ShowWindow(q99_owner, SW_HIDE);
            for (role = 1; role <= 6; role++) {
                q99_kid_spawn(role);
            }
            break;
        default:
            q99_file_cases(q99_rules_cases, sizeof(q99_rules_cases) / sizeof(q99_rules_cases[0]));
            break;
    }
}

void w95t_entry(void)
{
    int fixture_gone;
    int bin_back;

    probe_no_fault_box();
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q99_started = GetTickCount();
    q99_instance = GetModuleHandleA(NULL);
    q99_docs.root = HKEY_CURRENT_USER;
    q99_icon.root = HKEY_CLASSES_ROOT;
    q99_choose_mode();
    probe_begin(q99_id);
    q99_bind();
    if (probe_has_argument(Q99_KID_WORD)) {
        q99_kid_main(probe_argument_hex(Q99_KID_WORD));
    }
    probe_in_init(q99_id);
    probe_env("start");
    probe_in_move(639, 240);
    q99_bind_lines();
    probe_check(q99_comdlg != NULL, "comdlg");
    q99_base[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, q99_base);
    if (q99_mode == Q99_MODE_NOTE) {
        q99_fixture_make(q99_note_files, sizeof(q99_note_files) / sizeof(q99_note_files[0]));
    } else {
        q99_fixture_make(q99_fixture_files,
                         sizeof(q99_fixture_files) / sizeof(q99_fixture_files[0]));
    }
    q99_recent_snapshot();
    q99_keep_snapshot(&q99_docs);
    if (q99_mode == Q99_MODE_KEYS) {
        q99_keep_snapshot(&q99_icon);
        q99_bin_had = q99_exists(Q99_BIN_DIR);
    }
    q99_watch("before");
    q99_owner_make();
    q99_run_mode();
    q99_phase("end");
    DestroyWindow(q99_owner);
    q99_pump(100);
    fixture_gone = q99_fixture_wipe();
    bin_back = q99_bin_put_back();
    q99_restore_line(fixture_gone, bin_back);
    q99_watch("after");
    q99_phase_end();
    probe_env("end");
    probe_finish();
}
