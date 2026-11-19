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
 * Windows 95's common dialogs as a program meets them: the Explorer-style Open
 * and Save As boxes, the boxes they raise, Find and Replace, and the old-style
 * boxes (Open, Color, Font, Print, Print Setup and Page Setup). A COMDLG32 of
 * our own is to look and answer as these do.
 *
 * No box waits for a person. A timer on this program's window "ow" (a
 * TIMERPROC, which every modal loop of this thread dispatches) runs a case's
 * steps, one a tick; a hook, where the case has one, traces what the box tells
 * it and answers CDN_FILEOK and CDN_SHAREVIOLATION as the case says, and keeps
 * a timer of its own that takes over should the TIMERPROC never fire; a guard
 * thread posts IDCANCEL, then IDNO, never IDOK or IDYES, to any box of this
 * process still up past the case's deadline. A box any step did not expect is
 * read and answered before the next step. Every box is pictured with
 * probe_shot (CDxx); the lines hold rectangles, styles and texts only.
 *
 * Six entries share this program, each with its own trace:
 *   Q86CDLG  (no word) Explorer-style Open and Save As, with a hook, an owner
 *            and without, the hook's every message, the CDN_ order and
 *            arguments, the CDM_ answers, a selection, a type change, Help, two
 *            folder changes, CDN_FILEOK refused once, then Notepad's own Open
 *            and Save As (no hook) read as they come up;
 *   Q86TMPL  (/tmpl) REGEDIT's Export box, stc32 and all, and the same
 *            template without stc32; multi-select, NOCHANGEDIR and
 *            not, the read-only box, the default extension;
 *   Q86ERR   (/errors) the file-not-found, path-not-found, create and replace
 *            prompts, a buffer too small, a sharing violation, and in children
 *            a bad lStructSize, a hook flag with no hook, a template handle of
 *            NULL and Help with no owner;
 *   Q86FIND  (/find) GetFileTitleA, FindTextA and ReplaceTextA with a hook,
 *            Help and every command, the NO and HIDE flags, and bad arguments,
 *            the hook flag with no hook in a child;
 *   Q86RISK  (/risky) in children, one box each: the old-style Open with a
 *            hook, ChooseColorA plain and full, ChooseFontA, PrintDlgA as
 *            REGEDIT calls it with and without its Print box, Print Setup and
 *            PageSetupDlgA, with the reference's printer;
 *   Q86BARE  (/bare) meant for a machine with no printer: the Open box's Look
 *            In list, dropped down, from a folder and from C:\, then in
 *            children PrintDlgA and PageSetupDlgA, with a box and for the
 *            default alone.
 *
 * A child is this program with the entry's word and "/q86kid N": it writes
 * its own lines, never a verdict, and its parent waits for it. The fixture
 * C:\W95T\Q86 (A.TXT, B.TXT, C.DAT, LOCK.TXT, "Long File Name.txt" and SUB with
 * D.TXT) is made at the start and removed at the end. A call that answers TRUE
 * may add a document to the Start menu's Documents: any shortcut new in
 * C:\WINDOWS\Recent is listed and deleted, and the RecentDocs key put back.
 * Names this project's kernel lacks are taken with GetProcAddress, every
 * COMDLG32 call among them, so the program starts there too and says what it
 * missed.
 *
 * Lines: dlg dlgc dlgo dlgk dlgf (a box), ctl cts tx (each control, at depth
 * d, its rectangle in the box's client), cbn cbi cbd lbn lbi lvn lvi tbn tbb
 * (combo boxes, list boxes, the shell's list view, the toolbar), hki hkn hkx
 * hky hkf hkr hk (what a hook is told), own fr (what "ow" is sent), cdm sel
 * typ name act chk ctls st stf drop ans nobox stray noready endcancel (the
 * steps), ret ofn ofn2 ofn3 ofp ofs cwd fnd fend (what a call answered), kid
 * kidgo kidend and the children's k* lines, gft tpl lock leftover, fix
 * fixgone recent rec docs regw, bind reg missing, phase time late.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include "W95X.H"

/* ---- entries, limits and paths ----------------------------------------------------------- */

#define Q86_ID "Q86CDLG"
#define Q86_TMPL_ID "Q86TMPL"
#define Q86_ERR_ID "Q86ERR"
#define Q86_FIND_ID "Q86FIND"
#define Q86_RISK_ID "Q86RISK"
#define Q86_BARE_ID "Q86BARE"

#define Q86_TMPL_WORD "/tmpl"
#define Q86_ERR_WORD "/errors"
#define Q86_FIND_WORD "/find"
#define Q86_RISK_WORD "/risky"
#define Q86_BARE_WORD "/bare"
#define Q86_KID_WORD "/q86kid"

#define Q86_MODE_MAIN 0
#define Q86_MODE_TMPL 1
#define Q86_MODE_ERR 2
#define Q86_MODE_FIND 3
#define Q86_MODE_RISK 4
#define Q86_MODE_BARE 5

#define Q86_KID_CODE 0x86000000UL
#define Q86_SENTINEL 0x8686
#define Q86_CUSTOM 0x86CD0000UL

#define Q86_TICK_MS 200
#define Q86_KID_TICK_MS 300
#define Q86_HOOK_TICK_MS 300
#define Q86_READY_TICKS 30
#define Q86_INIT_TICKS 10
#define Q86_BOX_TICKS 15
#define Q86_CLOSE_TICKS 15
#define Q86_END_TICKS 10
#define Q86_KID_IDLE_TICKS 25
#define Q86_KID_REREAD_TICKS 4
#define Q86_KID_CAPTURES 4
#define Q86_GUARD_MS 15000
#define Q86_FIND_MS 9000
#define Q86_KID_GUARD_MS 9000
#define Q86_KID_WAIT_MS 14000
#define Q86_LATE_MS 30000
#define Q86_TIMER 0x86
#define Q86_HOOK_TIMER 0x87

#define Q86_OWNER_CLASS "W95T_Q86"
#define Q86_DIR "C:\\W95T\\Q86"
#define Q86_SUB_DIR "C:\\W95T\\Q86\\SUB"
#define Q86_LOCK_FILE "C:\\W95T\\Q86\\LOCK.TXT"
#define Q86_ROOT_DIR "C:\\"

#define Q86_EXPLORER_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer"
#define Q86_STREAMS_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Streams"
#define Q86_DOCS_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RecentDocs"

/* ---- COMDLG32's names, as Windows 95's own headers spell them ---------------------------- */

#define Q86_OFN_SIZE 76
#define Q86_OFN_SIZE_NT5 88
#define Q86_OFN_READONLY 0x00000001UL
#define Q86_OFN_OVERWRITEPROMPT 0x00000002UL
#define Q86_OFN_HIDEREADONLY 0x00000004UL
#define Q86_OFN_NOCHANGEDIR 0x00000008UL
#define Q86_OFN_SHOWHELP 0x00000010UL
#define Q86_OFN_ENABLEHOOK 0x00000020UL
#define Q86_OFN_ENABLETEMPLATEHANDLE 0x00000080UL
#define Q86_OFN_ALLOWMULTISELECT 0x00000200UL
#define Q86_OFN_PATHMUSTEXIST 0x00000800UL
#define Q86_OFN_FILEMUSTEXIST 0x00001000UL
#define Q86_OFN_CREATEPROMPT 0x00002000UL
#define Q86_OFN_NOREADONLYRETURN 0x00008000UL
#define Q86_OFN_EXPLORER 0x00080000UL

#define Q86_OFN_SHARENOWARN 1
#define Q86_OFN_SHAREFALLTHROUGH 2

/* CDN_FIRST is (0U-601U); each notification counts down from it. */
#define Q86_CDN_INITDONE (0U - 601U)
#define Q86_CDN_SELCHANGE (0U - 602U)
#define Q86_CDN_FOLDERCHANGE (0U - 603U)
#define Q86_CDN_SHAREVIOLATION (0U - 604U)
#define Q86_CDN_HELP (0U - 605U)
#define Q86_CDN_FILEOK (0U - 606U)
#define Q86_CDN_TYPECHANGE (0U - 607U)

#define Q86_CDM_GETSPEC (WM_USER + 100)
#define Q86_CDM_GETFILEPATH (WM_USER + 101)
#define Q86_CDM_GETFOLDERPATH (WM_USER + 102)
#define Q86_CDM_GETFOLDERIDLIST (WM_USER + 103)
#define Q86_CDM_SETCONTROLTEXT (WM_USER + 104)
#define Q86_CDM_HIDECONTROL (WM_USER + 105)
#define Q86_CDM_SETDEFEXT (WM_USER + 106)

/* The boxes' controls, as DLGS.H numbers them. */
#define Q86_PSH1 0x0400
#define Q86_PSH2 0x0401
#define Q86_PSH_HELP 0x040E
#define Q86_CHX1 0x0410
#define Q86_STC3 0x0442
#define Q86_CMB1 0x0470
#define Q86_CMB2 0x0471
#define Q86_EDT1 0x0480

#define Q86_FR_DOWN 0x00000001UL
#define Q86_FR_DIALOGTERM 0x00000040UL
#define Q86_FR_SHOWHELP 0x00000080UL
#define Q86_FR_ENABLEHOOK 0x00000100UL
#define Q86_FR_NOUPDOWN 0x00000400UL
#define Q86_FR_NOMATCHCASE 0x00000800UL
#define Q86_FR_NOWHOLEWORD 0x00001000UL
#define Q86_FR_HIDEUPDOWN 0x00004000UL
#define Q86_FR_HIDEMATCHCASE 0x00008000UL
#define Q86_FR_HIDEWHOLEWORD 0x00010000UL

#define Q86_CC_RGBINIT 0x00000001UL
#define Q86_CC_FULLOPEN 0x00000002UL
#define Q86_CC_ENABLEHOOK 0x00000010UL

#define Q86_CF_SCREENFONTS 0x00000001UL
#define Q86_CF_ENABLEHOOK 0x00000008UL
#define Q86_CF_INITTOLOGFONTSTRUCT 0x00000040UL
#define Q86_CF_EFFECTS 0x00000100UL

#define Q86_PD_NOPAGENUMS 0x00000008UL
#define Q86_PD_PRINTSETUP 0x00000040UL
#define Q86_PD_NOWARNING 0x00000080UL
#define Q86_PD_RETURNDC 0x00000100UL
#define Q86_PD_RETURNDEFAULT 0x00000400UL
#define Q86_PD_SHOWHELP 0x00000800UL
#define Q86_PD_ENABLEPRINTHOOK 0x00001000UL
#define Q86_PD_ENABLESETUPHOOK 0x00002000UL
#define Q86_PD_ENABLEPRINTTEMPLATEHANDLE 0x00010000UL

#define Q86_PSD_MARGINS 0x00000002UL
#define Q86_PSD_INTHOUSANDTHSOFINCHES 0x00000004UL
#define Q86_PSD_RETURNDEFAULT 0x00000400UL
#define Q86_PSD_ENABLEPAGESETUPHOOK 0x00002000UL

#define Q86_WM_CHOOSEFONT_GETLOGFONT (WM_USER + 1)

/* COMCTL32's list view and toolbar, for the shell's view inside the Open box. */
#define Q86_LVM_GETITEMCOUNT 0x1004
#define Q86_LVM_GETITEMRECT 0x100E
#define Q86_LVM_SETITEMSTATE 0x102B
#define Q86_LVM_GETITEMSTATE 0x102C
#define Q86_LVM_GETITEMTEXTA 0x102D
#define Q86_LVIS_FOCUSED 0x0001
#define Q86_LVIS_SELECTED 0x0002
#define Q86_TB_GETBUTTON (WM_USER + 23)
#define Q86_TB_BUTTONCOUNT (WM_USER + 24)
#define Q86_TB_GETITEMRECT (WM_USER + 29)

#define Q86_CLASS_BUTTON 0x0080
#define Q86_CLASS_EDIT 0x0081
#define Q86_CLASS_STATIC 0x0082
#define Q86_CLASS_COMBOBOX 0x0085


/* ---- structures -------------------------------------------------------------------------- */

typedef UINT(CALLBACK *Q86Hook)(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam);

typedef struct Q86OpenFileName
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
    Q86Hook lpfnHook;
    LPCSTR lpTemplateName;
} Q86OpenFileName;

/* Room past the 76 bytes for the case that says the structure is longer. */
typedef struct Q86OpenFileNameRoom
{
    Q86OpenFileName ofn;
    DWORD tail[4];
} Q86OpenFileNameRoom;

typedef struct Q86Nmhdr
{
    HWND hwndFrom;
    UINT idFrom;
    UINT code;
} Q86Nmhdr;

typedef struct Q86OfNotify
{
    Q86Nmhdr hdr;
    Q86OpenFileName *lpOFN;
    LPSTR pszFile;
} Q86OfNotify;

typedef struct Q86FindReplace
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
    Q86Hook lpfnHook;
    LPCSTR lpTemplateName;
} Q86FindReplace;

typedef struct Q86ChooseColor
{
    DWORD lStructSize;
    HWND hwndOwner;
    HWND hInstance;
    COLORREF rgbResult;
    COLORREF *lpCustColors;
    DWORD Flags;
    LPARAM lCustData;
    Q86Hook lpfnHook;
    LPCSTR lpTemplateName;
} Q86ChooseColor;

typedef struct Q86ChooseFont
{
    DWORD lStructSize;
    HWND hwndOwner;
    HDC hDC;
    LOGFONTA *lpLogFont;
    INT iPointSize;
    DWORD Flags;
    COLORREF rgbColors;
    LPARAM lCustData;
    Q86Hook lpfnHook;
    LPCSTR lpTemplateName;
    HINSTANCE hInstance;
    LPSTR lpszStyle;
    WORD nFontType;
    WORD wPad;
    INT nSizeMin;
    INT nSizeMax;
} Q86ChooseFont;

/* Byte-packed, as Windows 95's COMMDLG.H packs it: 66 bytes. */
#pragma pack(1)
typedef struct Q86PrintDlg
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
    Q86Hook lpfnPrintHook;
    Q86Hook lpfnSetupHook;
    LPCSTR lpPrintTemplateName;
    LPCSTR lpSetupTemplateName;
    HGLOBAL hPrintTemplate;
    HGLOBAL hSetupTemplate;
} Q86PrintDlg;
#pragma pack()

typedef struct Q86PageSetup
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
    Q86Hook lpfnPageSetupHook;
    Q86Hook lpfnPagePaintHook;
    LPCSTR lpPageSetupTemplateName;
    HGLOBAL hPageSetupTemplate;
} Q86PageSetup;

typedef struct Q86DevNames
{
    WORD wDriverOffset;
    WORD wDeviceOffset;
    WORD wOutputOffset;
    WORD wDefault;
} Q86DevNames;

typedef struct Q86LvItem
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
} Q86LvItem;

typedef struct Q86TbButton
{
    int iBitmap;
    int idCommand;
    BYTE fsState;
    BYTE fsStyle;
    BYTE bReserved[2];
    DWORD dwData;
    int iString;
} Q86TbButton;

typedef BOOL(WINAPI *Q86FileFn)(Q86OpenFileName *ofn);
typedef HWND(WINAPI *Q86FindFn)(Q86FindReplace *find);
typedef BOOL(WINAPI *Q86ColorFn)(Q86ChooseColor *color);
typedef BOOL(WINAPI *Q86FontFn)(Q86ChooseFont *font);
typedef BOOL(WINAPI *Q86PrintFn)(Q86PrintDlg *print);
typedef BOOL(WINAPI *Q86SetupFn)(Q86PageSetup *setup);
typedef DWORD(WINAPI *Q86ErrorFn)(void);
typedef short(WINAPI *Q86TitleFn)(LPCSTR file, LPSTR title, WORD size);
typedef BOOL(WINAPI *Q86PidlFn)(const void *pidl, LPSTR path);

/* ---- steps and cases --------------------------------------------------------------------- */

#define Q86_OP_END 0
#define Q86_OP_READY 1  /* the box up and drawn: read it, picture it */
#define Q86_OP_CDM 2    /* every CDM_ question */
#define Q86_OP_SELECT 3 /* text: an item of the shell's list; arg 1 adds to the selection */
#define Q86_OP_TYPE 4   /* arg: the file type to choose */
#define Q86_OP_HELP 5
#define Q86_OP_NAME 6 /* text into the file name */
#define Q86_OP_OK 7
#define Q86_OP_CANCEL 8
#define Q86_OP_BOX 9 /* a box raised: read, picture (text), answer arg */
#define Q86_OP_CTLS 10
#define Q86_OP_CHECK 11 /* the read-only box set to arg */
#define Q86_OP_SHOT 12
#define Q86_OP_STATE 13
#define Q86_OP_WAIT 14
#define Q86_OP_DROP 15    /* the Look In list dropped (arg 1) or closed */
#define Q86_OP_COMMAND 16 /* Find and Replace: WM_COMMAND arg */
#define Q86_OP_CLOSE 17   /* Find and Replace: IDCANCEL, then wait for the box to go */

typedef struct Q86Step
{
    BYTE op;
    WORD arg;
    const char *text;
} Q86Step;

#define Q86_FILTER_TEXT 0
#define Q86_FILTER_REG 1

#define Q86_TEMPLATE_NONE 0
#define Q86_TEMPLATE_EXPORT 1
#define Q86_TEMPLATE_BARE 2

typedef struct Q86FileCase
{
    const char *tag;
    const char *shot;
    BYTE save;
    BYTE owner;
    BYTE hook;
    BYTE full;
    BYTE templ;
    BYTE filter;
    BYTE custom;
    BYTE lock;
    BYTE refuse;
    BYTE share1;
    BYTE share2;
    DWORD flags;
    DWORD max_file;
    const char *defext;
    const char *dir;
    const Q86Step *steps;
} Q86FileCase;

typedef struct Q86FindCase
{
    const char *tag;
    const char *shot;
    BYTE replace;
    BYTE owner;
    BYTE hook;
    BYTE full;
    WORD what_len;
    WORD with_len;
    DWORD size;
    DWORD flags;
    const Q86Step *steps;
} Q86FindCase;

typedef struct Q86Item
{
    DWORD style;
    short x;
    short y;
    short cx;
    short cy;
    WORD id;
    WORD atom;
    const char *text;
} Q86Item;

typedef struct Q86Title
{
    const char *tag;
    const char *path;
    WORD size;
} Q86Title;

typedef struct Q86Seek
{
    HWND found;
    HWND skip;
} Q86Seek;

#define Q86_DOCS_MAX 40
#define Q86_DOCS_NAME 32
#define Q86_DOCS_DATA 600

typedef struct Q86Value
{
    char name[Q86_DOCS_NAME];
    DWORD type;
    DWORD size;
    BYTE data[Q86_DOCS_DATA];
} Q86Value;

/* ---- the steps of each case -------------------------------------------------------------- */

static const Q86Step q86_steps_look[] = {
    {Q86_OP_READY, 0, NULL},
    {Q86_OP_CANCEL, 0, NULL},
    {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_open_full[] = {
    {Q86_OP_READY, 0, NULL},     {Q86_OP_CDM, 0, NULL},        {Q86_OP_SELECT, 0, "A"},
    {Q86_OP_CDM, 0, NULL},       {Q86_OP_TYPE, 1, NULL},       {Q86_OP_STATE, 0, NULL},
    {Q86_OP_HELP, 0, NULL},      {Q86_OP_WAIT, 0, NULL},       {Q86_OP_NAME, 0, "SUB"},
    {Q86_OP_OK, 0, NULL},        {Q86_OP_WAIT, 0, NULL},       {Q86_OP_STATE, 0, NULL},
    {Q86_OP_NAME, 0, ".."},      {Q86_OP_OK, 0, NULL},         {Q86_OP_WAIT, 0, NULL},
    {Q86_OP_STATE, 0, NULL},     {Q86_OP_CTLS, 0, NULL},       {Q86_OP_SHOT, 0, "CD02"},
    {Q86_OP_NAME, 0, "C"},       {Q86_OP_OK, 0, NULL},         {Q86_OP_WAIT, 0, NULL},
    {Q86_OP_STATE, 0, NULL},     {Q86_OP_OK, 0, NULL},         {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_save_full[] = {
    {Q86_OP_READY, 0, NULL}, {Q86_OP_CDM, 0, NULL}, {Q86_OP_NAME, 0, "NEW"},
    {Q86_OP_OK, 0, NULL},    {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_multi[] = {
    {Q86_OP_READY, 0, NULL}, {Q86_OP_SELECT, 0, "A"}, {Q86_OP_SELECT, 1, "B"},
    {Q86_OP_STATE, 0, NULL}, {Q86_OP_CDM, 0, NULL},   {Q86_OP_OK, 0, NULL},
    {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_subfolder[] = {
    {Q86_OP_READY, 0, NULL},      {Q86_OP_NAME, 0, "SUB"}, {Q86_OP_OK, 0, NULL},
    {Q86_OP_WAIT, 0, NULL},       {Q86_OP_STATE, 0, NULL}, {Q86_OP_NAME, 0, "D.TXT"},
    {Q86_OP_OK, 0, NULL},         {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_readonly[] = {
    {Q86_OP_READY, 0, NULL}, {Q86_OP_CHECK, 0, NULL}, {Q86_OP_NAME, 0, "A.TXT"},
    {Q86_OP_OK, 0, NULL},    {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_name_b[] = {
    {Q86_OP_READY, 0, NULL}, {Q86_OP_NAME, 0, "B"}, {Q86_OP_OK, 0, NULL}, {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_name_c_dat[] = {
    {Q86_OP_READY, 0, NULL},
    {Q86_OP_NAME, 0, "C.DAT"},
    {Q86_OP_OK, 0, NULL},
    {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_missing_file[] = {
    {Q86_OP_READY, 0, NULL},          {Q86_OP_NAME, 0, "NOSUCH.TXT"}, {Q86_OP_OK, 0, NULL},
    {Q86_OP_BOX, IDOK, "CD21"},       {Q86_OP_STATE, 0, NULL},        {Q86_OP_CANCEL, 0, NULL},
    {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_missing_path[] = {
    {Q86_OP_READY, 0, NULL},
    {Q86_OP_NAME, 0, "NODIR\\X.TXT"},
    {Q86_OP_OK, 0, NULL},
    {Q86_OP_BOX, IDOK, "CD22"},
    {Q86_OP_CANCEL, 0, NULL},
    {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_create[] = {
    {Q86_OP_READY, 0, NULL},     {Q86_OP_NAME, 0, "NEW2.TXT"}, {Q86_OP_OK, 0, NULL},
    {Q86_OP_BOX, IDNO, "CD23"},  {Q86_OP_STATE, 0, NULL},      {Q86_OP_CANCEL, 0, NULL},
    {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_replace_file[] = {
    {Q86_OP_READY, 0, NULL},     {Q86_OP_NAME, 0, "A.TXT"}, {Q86_OP_OK, 0, NULL},
    {Q86_OP_BOX, IDYES, "CD24"}, {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_small[] = {
    {Q86_OP_READY, 0, NULL},
    {Q86_OP_NAME, 0, "LOCK.TXT"},
    {Q86_OP_OK, 0, NULL},
    {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_share[] = {
    {Q86_OP_READY, 0, NULL},  {Q86_OP_NAME, 0, "LOCK.TXT"}, {Q86_OP_OK, 0, NULL},
    {Q86_OP_WAIT, 0, NULL},   {Q86_OP_STATE, 0, NULL},      {Q86_OP_OK, 0, NULL},
    {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_lookin[] = {
    {Q86_OP_READY, 0, NULL},     {Q86_OP_DROP, 1, NULL},   {Q86_OP_SHOT, 0, "CDL2"},
    {Q86_OP_DROP, 0, NULL},      {Q86_OP_CANCEL, 0, NULL}, {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_find_hook[] = {
    {Q86_OP_READY, 0, NULL},
    {Q86_OP_COMMAND, IDOK, NULL},
    {Q86_OP_COMMAND, Q86_PSH_HELP, NULL},
    {Q86_OP_WAIT, 0, NULL},
    {Q86_OP_CLOSE, 0, NULL},
    {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_replace_hook[] = {
    {Q86_OP_READY, 0, NULL},          {Q86_OP_COMMAND, IDOK, NULL},
    {Q86_OP_COMMAND, Q86_PSH1, NULL}, {Q86_OP_COMMAND, Q86_PSH2, NULL},
    {Q86_OP_COMMAND, Q86_PSH_HELP, NULL}, {Q86_OP_WAIT, 0, NULL},
    {Q86_OP_CLOSE, 0, NULL},          {Q86_OP_END, 0, NULL},
};

static const Q86Step q86_steps_box_look[] = {
    {Q86_OP_READY, 0, NULL},
    {Q86_OP_CLOSE, 0, NULL},
    {Q86_OP_END, 0, NULL},
};

/* ---- the cases --------------------------------------------------------------------------- */

#define Q86_EH (Q86_OFN_EXPLORER | Q86_OFN_ENABLEHOOK)

/*
 * tag, shot, save, owner, hook, full, templ, filter, custom, lock, refuse, share1, share2,
 * flags, max_file, defext, dir, steps
 */
static const Q86FileCase q86_main_cases[] = {
    {"o1", "CD01", 0, 1, 1, 1, 0, 0, 0, 0, 1, 0, 0,
     Q86_EH | Q86_OFN_SHOWHELP | Q86_OFN_FILEMUSTEXIST | Q86_OFN_PATHMUSTEXIST, 0, NULL, NULL,
     q86_steps_open_full},
    {"o2", "CD03", 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_FILEMUSTEXIST | Q86_OFN_PATHMUSTEXIST, 0, NULL, NULL, q86_steps_look},
    {"s1", "CD04", 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_HIDEREADONLY | Q86_OFN_OVERWRITEPROMPT | Q86_OFN_PATHMUSTEXIST |
         Q86_OFN_NOREADONLYRETURN,
     0, "TXT", NULL, q86_steps_save_full},
    {"s2", "CD05", 1, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_HIDEREADONLY | Q86_OFN_OVERWRITEPROMPT | Q86_OFN_PATHMUSTEXIST |
         Q86_OFN_NOREADONLYRETURN,
     0, "TXT", NULL, q86_steps_look},
    /* NOTEPAD.EXE 4.00.950's own Open (0x1004) and Save As (0x8806): no hook, no template. */
    {"p1", "CD06", 0, 1, 0, 1, 0, 0, 1, 0, 0, 0, 0,
     Q86_OFN_FILEMUSTEXIST | Q86_OFN_HIDEREADONLY, 0, NULL, NULL, q86_steps_look},
    {"p2", "CD07", 1, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0,
     Q86_OFN_NOREADONLYRETURN | Q86_OFN_PATHMUSTEXIST | Q86_OFN_HIDEREADONLY |
         Q86_OFN_OVERWRITEPROMPT,
     0, NULL, NULL, q86_steps_look},
};

/* REGEDIT's Export: 0x88866 with its template by name; here the same template by handle. */
#define Q86_EXPORT_FLAGS                                                                           \
    (Q86_EH | Q86_OFN_PATHMUSTEXIST | Q86_OFN_ENABLETEMPLATEHANDLE | Q86_OFN_HIDEREADONLY |        \
     Q86_OFN_OVERWRITEPROMPT | Q86_OFN_NOREADONLYRETURN)

static const Q86FileCase q86_tmpl_cases[] = {
    {"t1", "CD11", 1, 1, 1, 1, Q86_TEMPLATE_EXPORT, Q86_FILTER_REG, 0, 0, 0, 0, 0,
     Q86_EXPORT_FLAGS, 0, "reg", NULL, q86_steps_look},
    {"t2", "CD12", 1, 1, 1, 1, Q86_TEMPLATE_BARE, Q86_FILTER_REG, 0, 0, 0, 0, 0,
     Q86_EXPORT_FLAGS, 0, "reg", NULL, q86_steps_look},
    {"m1", "CD13", 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_ALLOWMULTISELECT | Q86_OFN_HIDEREADONLY | Q86_OFN_FILEMUSTEXIST, 0, NULL,
     NULL, q86_steps_multi},
    {"n1", NULL, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_NOCHANGEDIR | Q86_OFN_HIDEREADONLY | Q86_OFN_FILEMUSTEXIST, 0, NULL, NULL,
     q86_steps_subfolder},
    {"n2", NULL, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_HIDEREADONLY | Q86_OFN_FILEMUSTEXIST, 0, NULL, NULL, q86_steps_subfolder},
    {"r1", "CD14", 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_READONLY | Q86_OFN_FILEMUSTEXIST, 0, NULL, NULL, q86_steps_readonly},
    {"d1", NULL, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_FILEMUSTEXIST | Q86_OFN_HIDEREADONLY, 0, "TXT", NULL, q86_steps_name_b},
    {"d2", NULL, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_FILEMUSTEXIST | Q86_OFN_HIDEREADONLY, 0, "TXT", NULL, q86_steps_name_c_dat},
};

static const Q86FileCase q86_err_cases[] = {
    {"e2", NULL, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_FILEMUSTEXIST | Q86_OFN_HIDEREADONLY, 0, NULL, NULL,
     q86_steps_missing_file},
    {"e3", NULL, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_PATHMUSTEXIST | Q86_OFN_HIDEREADONLY, 0, NULL, NULL,
     q86_steps_missing_path},
    {"e4", NULL, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_CREATEPROMPT | Q86_OFN_HIDEREADONLY, 0, NULL, NULL, q86_steps_create},
    {"e5", NULL, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0,
     Q86_EH | Q86_OFN_OVERWRITEPROMPT | Q86_OFN_HIDEREADONLY, 0, NULL, NULL,
     q86_steps_replace_file},
    {"e9", NULL, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, Q86_EH | Q86_OFN_HIDEREADONLY, 8, NULL, NULL,
     q86_steps_small},
    {"es", NULL, 0, 1, 1, 0, 0, 0, 0, 1, 0, Q86_OFN_SHARENOWARN, Q86_OFN_SHAREFALLTHROUGH,
     Q86_EH | Q86_OFN_HIDEREADONLY, 0, NULL, NULL, q86_steps_share},
};

static const Q86FileCase q86_bare_cases[] = {
    {"lk", "CDL1", 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, Q86_EH | Q86_OFN_HIDEREADONLY, 0, NULL, NULL,
     q86_steps_lookin},
    {"lr", "CDL3", 0, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, Q86_EH | Q86_OFN_HIDEREADONLY, 0, NULL,
     Q86_ROOT_DIR, q86_steps_look},
};

/* tag, shot, replace, owner, hook, full, what_len, with_len, size, flags, steps */
static const Q86FindCase q86_find_cases[] = {
    {"fh", "CD31", 0, 1, 1, 1, 32, 32, 40, Q86_FR_DOWN | Q86_FR_SHOWHELP | Q86_FR_ENABLEHOOK,
     q86_steps_find_hook},
    {"fn", "CD32", 0, 1, 0, 0, 32, 32, 40,
     Q86_FR_DOWN | Q86_FR_NOUPDOWN | Q86_FR_NOMATCHCASE | Q86_FR_NOWHOLEWORD, q86_steps_box_look},
    {"fx", "CD33", 0, 1, 0, 0, 32, 32, 40,
     Q86_FR_DOWN | Q86_FR_HIDEUPDOWN | Q86_FR_HIDEMATCHCASE | Q86_FR_HIDEWHOLEWORD,
     q86_steps_box_look},
    {"rh", "CD34", 1, 1, 1, 1, 32, 32, 40, Q86_FR_DOWN | Q86_FR_SHOWHELP | Q86_FR_ENABLEHOOK,
     q86_steps_replace_hook},
    {"rp", "CD35", 1, 1, 0, 0, 32, 32, 40, 0, q86_steps_box_look},
    {"x0", NULL, 0, 1, 0, 0, 32, 32, 0, Q86_FR_DOWN, NULL},
    {"x1", NULL, 0, 0, 0, 0, 32, 32, 40, Q86_FR_DOWN, NULL},
    {"x2", NULL, 0, 1, 0, 0, 0, 32, 40, Q86_FR_DOWN, NULL},
    {"x4", NULL, 1, 1, 0, 0, 32, 0, 40, Q86_FR_DOWN, NULL},
};

static const Q86Title q86_titles[] = {
    {"fx", "C:\\W95T\\Q86\\A.TXT", 64},
    {"lfn", "C:\\W95T\\Q86\\Long File Name.txt", 64},
    {"dat", "C:\\W95T\\Q86\\C.DAT", 64},
    {"sub", "C:\\W95T\\Q86\\SUB", 64},
    {"drv", "C:", 64},
    {"root", "C:\\", 64},
    {"dot", ".", 64},
    {"up", "..\\X.TXT", 64},
    {"tdot", "X.", 64},
    {"tsp", "X.TXT ", 64},
    {"mix", "A\\B/C.TXT", 64},
    {"lt", "A<B.TXT", 64},
    {"colon", "A:B:C.TXT", 64},
    {"star", "C:\\*.*", 64},
    {"quest", "C:\\DIR\\FILE?.TXT", 64},
    {"space", "C:\\DIR\\A B.TXT", 64},
    {"exact", "C:\\DIR\\FILE.TXT", 9},
    {"one", "C:\\DIR\\FILE.TXT", 1},
};

/* The child template of REGEDIT's Export box. */
static const Q86Item q86_export_items[] = {
    {0x48020000UL, 0, 0, 264, 131, 1119, Q86_CLASS_STATIC, ""},
    {0x50000007UL, 4, 131, 196, 54, 1283, Q86_CLASS_BUTTON, "Export range"},
    {0x50030009UL, 12, 143, 76, 12, 1280, Q86_CLASS_BUTTON, "&All"},
    {0x50000009UL, 12, 156, 76, 12, 1281, Q86_CLASS_BUTTON, "S&elected branch"},
    {0x50830080UL, 30, 169, 162, 12, 1282, Q86_CLASS_EDIT, ""},
};

/* REGEDIT's Print box. */
static const Q86Item q86_print_items[] = {
    {0x50020007UL, 8, 4, 272, 84, 1075, Q86_CLASS_BUTTON, "Printer"},
    {0x50020000UL, 16, 20, 36, 8, 1093, Q86_CLASS_STATIC, "&Name:"},
    {0x50230103UL, 52, 18, 152, 152, 1139, Q86_CLASS_COMBOBOX, ""},
    {0x50030000UL, 212, 17, 60, 14, 1025, Q86_CLASS_BUTTON, "P&roperties"},
    {0x50020080UL, 16, 36, 36, 8, 1095, Q86_CLASS_STATIC, "Status:"},
    {0x50030880UL, 52, 36, 224, 12, 1099, Q86_CLASS_EDIT, ""},
    {0x50020080UL, 16, 48, 36, 8, 1094, Q86_CLASS_STATIC, "Type:"},
    {0x50030880UL, 52, 48, 224, 12, 1098, Q86_CLASS_EDIT, ""},
    {0x50020080UL, 16, 60, 36, 8, 1097, Q86_CLASS_STATIC, "Where:"},
    {0x50030880UL, 52, 60, 224, 12, 1101, Q86_CLASS_EDIT, ""},
    {0x50020080UL, 16, 72, 36, 8, 1096, Q86_CLASS_STATIC, "Comment:"},
    {0x50030880UL, 52, 72, 152, 12, 1100, Q86_CLASS_EDIT, ""},
    {0x50030003UL, 212, 70, 64, 12, 1040, Q86_CLASS_BUTTON, "Print to fi&le"},
    {0x50020007UL, 8, 92, 272, 56, 1072, Q86_CLASS_BUTTON, "Print range"},
    {0x50030009UL, 16, 104, 64, 12, 1280, Q86_CLASS_BUTTON, "&All"},
    {0x50000009UL, 16, 117, 76, 12, 1281, Q86_CLASS_BUTTON, "S&elected branch"},
    {0x50830080UL, 34, 130, 238, 12, 1282, Q86_CLASS_EDIT, ""},
    {0x50030001UL, 180, 156, 48, 14, IDOK, Q86_CLASS_BUTTON, "OK"},
    {0x50010000UL, 232, 156, 48, 14, IDCANCEL, Q86_CLASS_BUTTON, "Cancel"},
    {0x40030009UL, -1, -1, 0, 0, 1056, Q86_CLASS_BUTTON, ""},
    {0x40000009UL, -1, -1, 0, 0, 1058, Q86_CLASS_BUTTON, "Pa&ges"},
    {0x40000009UL, -1, -1, 0, 0, 1057, Q86_CLASS_BUTTON, ""},
    {0x40020002UL, -1, -1, 0, 0, 1089, Q86_CLASS_STATIC, ""},
    {0x40832000UL, -1, -1, 0, 0, 1152, Q86_CLASS_EDIT, ""},
    {0x40020002UL, -1, -1, 0, 0, 1090, Q86_CLASS_STATIC, ""},
    {0x40832000UL, -1, -1, 0, 0, 1153, Q86_CLASS_EDIT, ""},
    {0x40020007UL, -1, -1, 0, 0, 1073, Q86_CLASS_BUTTON, ""},
    {0x40020000UL, -1, -1, 0, 0, 1092, Q86_CLASS_STATIC, ""},
    {0x40832000UL, -1, -1, 0, 0, 1154, Q86_CLASS_EDIT, ""},
    {0x40020003UL, -1, -1, 0, 0, 1086, Q86_CLASS_STATIC, ""},
    {0x40030003UL, -1, -1, 0, 0, 1041, Q86_CLASS_BUTTON, ""},
};

static const char *const q86_fixture_files[] = {
    "C:\\W95T\\Q86\\A.TXT",    "C:\\W95T\\Q86\\B.TXT",
    "C:\\W95T\\Q86\\C.DAT",    "C:\\W95T\\Q86\\LOCK.TXT",
    "C:\\W95T\\Q86\\Long File Name.txt", "C:\\W95T\\Q86\\SUB\\D.TXT",
};

/* Literals end in one NUL of their own, so each list ends in two. */
static const char q86_filter_text[] = "Text Documents (*.txt)\0*.txt\0All Files (*.*)\0*.*\0";
static const char q86_filter_reg[] = "Registration Files\0*.reg\0All Files\0*.*\0";

/* ---- state ------------------------------------------------------------------------------- */

static const char *q86_id = Q86_ID;
static DWORD q86_mode;
static const char *q86_mode_word = "";
static char q86_mode_letter = 'm';
static HINSTANCE q86_instance;
static DWORD q86_started;
static HWND q86_owner;
static char q86_base[MAX_PATH];

static HMODULE q86_comdlg;
static HMODULE q86_shell;
static Q86FileFn q86_open_fn;
static Q86FileFn q86_save_fn;
static Q86FindFn q86_find_fn;
static Q86FindFn q86_replace_fn;
static Q86ColorFn q86_color_fn;
static Q86FontFn q86_font_fn;
static Q86PrintFn q86_print_fn;
static Q86SetupFn q86_setup_fn;
static Q86ErrorFn q86_error_fn;
static Q86TitleFn q86_title_fn;
static Q86PidlFn q86_pidl_fn;

static UINT q86_msg_fileok;
static UINT q86_msg_share;
static UINT q86_msg_help;
static UINT q86_msg_lbsel;
static UINT q86_msg_find;
static UINT q86_msg_colorok;
static UINT q86_msg_setrgb;

static const char *q86_phase_name;
static DWORD q86_phase_start;

/* The case under way: its steps, the box, what the hook was told. */
static const char *q86_tag = "-";
static const char *q86_shot_name;
static int q86_full;
static const Q86Step *q86_steps;
static DWORD q86_step;
static DWORD q86_wait;
static DWORD q86_ticks;
static DWORD q86_proc_ticks;
static DWORD q86_hook_ticks;
static int q86_in_tick;
static int q86_done;
static HWND q86_dlg;
static HWND q86_hook_dlg;
static HWND q86_top;
static int q86_expect_init;
static int q86_initdone;
static DWORD q86_refuse;
static DWORD q86_share1;
static DWORD q86_share2;
static DWORD q86_fileok_count;
static DWORD q86_share_count;
static DWORD q86_hook_index;
static DWORD q86_noise;
static const void *q86_struct;
static int q86_term;
static DWORD q86_stray;

/* A child's reader: the boxes it answered. */
static DWORD q86_kid_role;
static char q86_kid_tag[8];
static char q86_kid_shot[8];
static HWND q86_last;
static DWORD q86_last_tick;
static DWORD q86_captures;
static DWORD q86_idle;

static volatile LONG q86_guard_stop;
static volatile DWORD q86_guard_until;
static volatile LONG q86_guard_posts;
static volatile LONG q86_guard_round;

static Q86OpenFileNameRoom q86_ofnx;
static Q86FindReplace q86_fr;
static char q86_file[264];
static char q86_title[64];
static char q86_custom[64];
static char q86_what[40];
static char q86_with[40];
static char q86_name_text[32];

static DWORD q86_template_store[640];
static DWORD q86_template_used;

static char q86_recent_dir[MAX_PATH];
static char q86_recent_names[64][64];
static DWORD q86_recent_count;
static int q86_recent_over;
static WIN32_FIND_DATAA q86_found;

static Q86Value q86_docs[Q86_DOCS_MAX];
static DWORD q86_docs_count;
static int q86_docs_had;
static int q86_docs_over;

/* ---- small helpers ----------------------------------------------------------------------- */

static void q86_arm(void)
{
    SetLastError(Q86_SENTINEL);
}

static void q86_error_value(DWORD error)
{
    if (error == Q86_SENTINEL) {
        probe_str("err", "kept");
    } else {
        probe_u32("err", error);
    }
}

static DWORD q86_extended(void)
{
    return q86_error_fn != NULL ? q86_error_fn() : 0xFFFFFFFFUL;
}

/* A number that may be a pointer: its value when small, "big" otherwise. */
static void q86_small(const char *key, DWORD value)
{
    if (value < 0x10000UL) {
        probe_hex(key, value);
    } else {
        probe_str(key, "big");
    }
}

static void q86_missing(const char *tag, const char *name)
{
    probe_start("missing");
    probe_str("f", tag);
    probe_str("name", name);
    probe_end();
}

static void q86_phase_end(void)
{
    if (q86_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", q86_phase_name);
    probe_u32("ms", GetTickCount() - q86_phase_start);
    probe_end();
    q86_phase_name = NULL;
}

static void q86_phase(const char *name)
{
    q86_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    q86_phase_name = name;
    q86_phase_start = GetTickCount();
}

static int q86_late(const char *tag)
{
    if (GetTickCount() - q86_started < Q86_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", tag);
    probe_end();
    return 1;
}

static void q86_pump(DWORD ms)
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

static int q86_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

static int q86_class_is(HWND window, const char *class_name)
{
    char name[32];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpiA(name, class_name) == 0;
}

static int q86_is_dialog(HWND window)
{
    return IsWindowVisible(window) && q86_ours(window) && q86_class_is(window, "#32770");
}

static BOOL CALLBACK q86_seek_one(HWND window, LPARAM parameter)
{
    Q86Seek *seek = (Q86Seek *) parameter;

    if (window != seek->skip && q86_is_dialog(window)) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

/* The frontmost visible box of this process other than @p skip. */
static HWND q86_find_dialog(HWND skip)
{
    Q86Seek seek;

    seek.found = NULL;
    seek.skip = skip;
    EnumWindows((WNDENUMPROC) q86_seek_one, (LPARAM) &seek);
    return seek.found;
}

static HWND q86_child_of_class(HWND parent, const char *class_name)
{
    HWND child;

    if (parent == NULL) {
        return NULL;
    }
    for (child = GetWindow(parent, GW_CHILD); child != NULL;
         child = GetWindow(child, GW_HWNDNEXT)) {
        if (q86_class_is(child, class_name)) {
            return child;
        }
    }
    return NULL;
}

/* The shell's list inside an Explorer-style box. */
static HWND q86_list_view(void)
{
    return q86_child_of_class(q86_child_of_class(q86_dlg, "SHELLDLL_DefView"), "SysListView32");
}

static void q86_copy(char *to, const char *from, DWORD capacity)
{
    DWORD index;

    for (index = 0; index + 1 < capacity && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static void q86_fill(char *buffer, DWORD size)
{
    DWORD index;

    for (index = 0; index + 1 < size; index++) {
        buffer[index] = 'X';
    }
    buffer[size - 1] = '\0';
}

/* A case's tag with one more letter, for the lines of a box it raised. */
static const char *q86_sub(const char *tag, char suffix)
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
static void q86_text_fields(const char *text, int two)
{
    DWORD length = (DWORD) lstrlenA(text);

    probe_u32("n", length);
    probe_str("t0", text);
    if (two && length > 24) {
        probe_str("t1", text + 24);
    }
}

/* What lies past a text's first 24 characters, 72 to a line. */
static void q86_text_rest(const char *tag, DWORD depth, DWORD index, const char *text)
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

static void q86_post_command(HWND window, WORD id)
{
    HWND control = GetDlgItem(window, id);

    PostMessageA(window, WM_COMMAND, (WPARAM) MAKELONG(id, BN_CLICKED), (LPARAM) control);
}

/* Cancel where there is a Cancel, No where there is a No, else OK; never Yes. */
static WORD q86_safe_answer(HWND box)
{
    if (GetDlgItem(box, IDCANCEL) != NULL) {
        return IDCANCEL;
    }
    if (GetDlgItem(box, IDNO) != NULL) {
        return IDNO;
    }
    return IDOK;
}

static const char *q86_registered(UINT message)
{
    if (message < 0xC000) {
        return NULL;
    }
    if (message == q86_msg_fileok) {
        return "FILEOK";
    }
    if (message == q86_msg_share) {
        return "SHAREVI";
    }
    if (message == q86_msg_help) {
        return "HELP";
    }
    if (message == q86_msg_lbsel) {
        return "LBSELCH";
    }
    if (message == q86_msg_find) {
        return "FINDMSG";
    }
    if (message == q86_msg_colorok) {
        return "COLOROK";
    }
    if (message == q86_msg_setrgb) {
        return "SETRGB";
    }
    return NULL;
}

static const char *q86_cdn_name(UINT code)
{
    if (code == Q86_CDN_INITDONE) {
        return "INITDONE";
    }
    if (code == Q86_CDN_SELCHANGE) {
        return "SELCHANGE";
    }
    if (code == Q86_CDN_FOLDERCHANGE) {
        return "FOLDERCHANGE";
    }
    if (code == Q86_CDN_SHAREVIOLATION) {
        return "SHAREVIOLATION";
    }
    if (code == Q86_CDN_HELP) {
        return "HELP";
    }
    if (code == Q86_CDN_FILEOK) {
        return "FILEOK";
    }
    if (code == Q86_CDN_TYPECHANGE) {
        return "TYPECHANGE";
    }
    return NULL;
}

/* ---- binding ----------------------------------------------------------------------------- */

static FARPROC q86_proc(HMODULE module, LPCSTR name)
{
    return module != NULL ? GetProcAddress(module, name) : NULL;
}

static void q86_bind(void)
{
    q86_comdlg = LoadLibraryA("COMDLG32.DLL");
    q86_shell = LoadLibraryA("SHELL32.DLL");
    q86_open_fn = (Q86FileFn) q86_proc(q86_comdlg, "GetOpenFileNameA");
    q86_save_fn = (Q86FileFn) q86_proc(q86_comdlg, "GetSaveFileNameA");
    q86_find_fn = (Q86FindFn) q86_proc(q86_comdlg, "FindTextA");
    q86_replace_fn = (Q86FindFn) q86_proc(q86_comdlg, "ReplaceTextA");
    q86_color_fn = (Q86ColorFn) q86_proc(q86_comdlg, "ChooseColorA");
    q86_font_fn = (Q86FontFn) q86_proc(q86_comdlg, "ChooseFontA");
    q86_print_fn = (Q86PrintFn) q86_proc(q86_comdlg, "PrintDlgA");
    q86_setup_fn = (Q86SetupFn) q86_proc(q86_comdlg, "PageSetupDlgA");
    q86_error_fn = (Q86ErrorFn) q86_proc(q86_comdlg, "CommDlgExtendedError");
    q86_title_fn = (Q86TitleFn) q86_proc(q86_comdlg, "GetFileTitleA");
    q86_pidl_fn = (Q86PidlFn) q86_proc(q86_shell, "SHGetPathFromIDListA");
    q86_msg_fileok = RegisterWindowMessageA("commdlg_FileNameOK");
    q86_msg_share = RegisterWindowMessageA("commdlg_ShareViolation");
    q86_msg_help = RegisterWindowMessageA("commdlg_help");
    q86_msg_lbsel = RegisterWindowMessageA("commdlg_LBSelChangedNotify");
    q86_msg_find = RegisterWindowMessageA("commdlg_FindReplace");
    q86_msg_colorok = RegisterWindowMessageA("commdlg_ColorOK");
    q86_msg_setrgb = RegisterWindowMessageA("commdlg_SetRGBColor");
}

static void q86_bind_lines(void)
{
    probe_start("bind");
    probe_set("cd", q86_comdlg);
    probe_set("sh", q86_shell);
    probe_u32("open", q86_open_fn != NULL);
    probe_u32("save", q86_save_fn != NULL);
    probe_u32("find", q86_find_fn != NULL);
    probe_u32("repl", q86_replace_fn != NULL);
    probe_u32("color", q86_color_fn != NULL);
    probe_u32("font", q86_font_fn != NULL);
    probe_u32("print", q86_print_fn != NULL);
    probe_u32("setup", q86_setup_fn != NULL);
    probe_u32("ext", q86_error_fn != NULL);
    probe_u32("title", q86_title_fn != NULL);
    probe_u32("pidl", q86_pidl_fn != NULL);
    probe_end();
    probe_start("reg");
    probe_u32("ok", q86_msg_fileok != 0 && q86_msg_share != 0 && q86_msg_help != 0 &&
                        q86_msg_lbsel != 0 && q86_msg_find != 0 && q86_msg_colorok != 0 &&
                        q86_msg_setrgb != 0);
    probe_u32("apart", q86_msg_fileok != q86_msg_share && q86_msg_help != q86_msg_find);
    probe_end();
}

/* ---- reading a box ----------------------------------------------------------------------- */

static void q86_dialog_head(const char *tag, HWND dialog)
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
                    : q86_ours(front) ? "ours"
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

static void q86_item_words(const char *tag, long id, long index, DWORD data)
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

static void q86_combo(const char *tag, HWND combo)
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
        q86_small("d", (DWORD) data);
        probe_s32("len", (long) length);
        q86_text_fields(text, 1);
        probe_end();
        if (id == Q86_CMB2) {
            q86_item_words(tag, id, index, (DWORD) data);
        }
    }
}

static void q86_listbox(const char *tag, HWND list)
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
        q86_text_fields(text, 1);
        probe_end();
    }
}

static void q86_listview(const char *tag, HWND list)
{
    static char text[264];
    Q86LvItem item;
    RECT rect;
    DWORD style = (DWORD) GetWindowLongA(list, GWL_STYLE);
    LRESULT count = SendMessageA(list, Q86_LVM_GETITEMCOUNT, 0, 0);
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
        SendMessageA(list, Q86_LVM_GETITEMTEXTA, (WPARAM) index, (LPARAM) &item);
        state = SendMessageA(list, Q86_LVM_GETITEMSTATE, (WPARAM) index,
                             Q86_LVIS_SELECTED | Q86_LVIS_FOCUSED);
        probe_zero(&rect, sizeof(rect));
        SendMessageA(list, Q86_LVM_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
        probe_start("lvi");
        probe_str("f", tag);
        probe_s32("i", index);
        probe_hex("s", (DWORD) state);
        probe_rect("rc", &rect);
        q86_text_fields(text, 0);
        probe_end();
    }
}

static void q86_toolbar(const char *tag, HWND bar)
{
    Q86TbButton button;
    RECT rect;
    LRESULT count = SendMessageA(bar, Q86_TB_BUTTONCOUNT, 0, 0);
    long index;

    probe_start("tbn");
    probe_str("f", tag);
    probe_s32("n", (long) count);
    probe_end();
    for (index = 0; index < (long) count && index < 12; index++) {
        probe_zero(&button, sizeof(button));
        probe_zero(&rect, sizeof(rect));
        SendMessageA(bar, Q86_TB_GETBUTTON, (WPARAM) index, (LPARAM) &button);
        SendMessageA(bar, Q86_TB_GETITEMRECT, (WPARAM) index, (LPARAM) &rect);
        probe_start("tbb");
        probe_str("f", tag);
        probe_s32("i", index);
        probe_s32("cmd", (long) button.idCommand);
        probe_s32("img", (long) button.iBitmap);
        probe_hex("fs", (DWORD) button.fsState);
        probe_hex("sty", (DWORD) button.fsStyle);
        probe_rect("rc", &rect);
        probe_end();
    }
}

static void q86_children(const char *tag, HWND parent, DWORD depth, int full);

static void q86_control(const char *tag, HWND child, DWORD depth, DWORD index, int full)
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
    MapWindowPoints(NULL, q86_top, (POINT *) &rect, 2);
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
    q86_text_fields(text, 0);
    probe_end();
    q86_text_rest(tag, depth, index, text);
    if (full) {
        if (lstrcmpiA(name, "ComboBox") == 0) {
            q86_combo(tag, child);
        } else if (lstrcmpiA(name, "ListBox") == 0) {
            q86_listbox(tag, child);
        } else if (lstrcmpiA(name, "SysListView32") == 0) {
            q86_listview(tag, child);
        } else if (lstrcmpiA(name, "ToolbarWindow32") == 0) {
            q86_toolbar(tag, child);
        }
    }
    if (depth == 0 &&
        (lstrcmpiA(name, "#32770") == 0 || lstrcmpiA(name, "SHELLDLL_DefView") == 0)) {
        q86_children(tag, child, depth + 1, full);
    }
}

static void q86_children(const char *tag, HWND parent, DWORD depth, int full)
{
    HWND child;
    DWORD index = 0;

    for (child = GetWindow(parent, GW_CHILD); child != NULL && index < 40;
         child = GetWindow(child, GW_HWNDNEXT)) {
        q86_control(tag, child, depth, index, full);
        index++;
    }
}

/* Every control of a box, in the box's client; @p full adds the lists' items. */
static void q86_capture(const char *tag, HWND dialog, int full)
{
    q86_top = dialog;
    q86_dialog_head(tag, dialog);
    q86_children(tag, dialog, 0, full);
}

/* ---- the hook ---------------------------------------------------------------------------- */

static void q86_hook_head(const char *line)
{
    probe_start(line);
    probe_str("c", q86_tag);
    probe_u32("i", q86_hook_index);
    q86_hook_index++;
}

static int q86_hook_noise(UINT message)
{
    return message == WM_PAINT || message == WM_ERASEBKGND || message == WM_NCPAINT ||
           (message >= 0x0132 && message <= 0x0138) || message == 0x0019 ||
           message == WM_NCHITTEST || message == WM_SETCURSOR || message == WM_TIMER ||
           message == WM_ENTERIDLE || message == WM_GETDLGCODE || message == 0x0118 ||
           (message >= WM_MOUSEFIRST && message <= 0x020A) ||
           (message >= WM_NCMOUSEMOVE && message <= 0x00A9);
}

static void q86_hook_generic(UINT message, WPARAM wparam, LPARAM lparam)
{
    const char *name = probe_message_name(message);

    q86_hook_head("hk");
    if (name != NULL) {
        probe_str("m", name);
    } else {
        probe_hex("m", message);
    }
    switch (message) {
        case WM_SETFONT:
            probe_set("font", (const void *) wparam);
            probe_u32("redraw", lparam != 0);
            break;

        case WM_COMMAND:
            probe_u32("id", (DWORD) LOWORD(wparam));
            probe_u32("code", (DWORD) HIWORD(wparam));
            probe_window("l", (HWND) lparam);
            break;

        case WM_SHOWWINDOW:
        case WM_NCACTIVATE:
            probe_u32("w", (DWORD) wparam);
            probe_u32("l", (DWORD) lparam);
            break;

        case WM_WINDOWPOSCHANGING:
        case WM_WINDOWPOSCHANGED:
            if (lparam != 0) {
                const WINDOWPOS *pos = (const WINDOWPOS *) lparam;

                probe_point("pos", pos->x, pos->y);
                probe_point("size", pos->cx, pos->cy);
                probe_hex("fl", pos->flags);
            }
            break;

        case WM_SIZE:
            probe_u32("w", (DWORD) wparam);
            probe_point("size", (long) LOWORD(lparam), (long) HIWORD(lparam));
            break;

        case WM_MOVE:
            probe_point("pos", (long) (short) LOWORD(lparam), (long) (short) HIWORD(lparam));
            break;

        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            probe_window("w", (HWND) wparam);
            break;

        case WM_ACTIVATE:
            probe_u32("w", (DWORD) LOWORD(wparam));
            probe_window("l", (HWND) lparam);
            break;

        case WM_SETTEXT:
            probe_str("t", lparam != 0 ? (const char *) lparam : "null");
            break;

        case WM_GETTEXT:
            probe_u32("w", (DWORD) wparam);
            break;

        case WM_DESTROY:
        case WM_NCDESTROY:
            break;

        default:
            q86_small("w", (DWORD) wparam);
            q86_small("l", (DWORD) lparam);
            break;
    }
    probe_end();
}

static void q86_hook_init(HWND dialog, LPARAM lparam)
{
    RECT rect;
    RECT top_rect;
    DWORD style = (DWORD) GetWindowLongA(dialog, GWL_STYLE);
    DWORD child = (style & WS_CHILD) != 0;
    HWND top = child ? GetParent(dialog) : dialog;
    DWORD visible = top != NULL && IsWindowVisible(top);

    q86_hook_dlg = dialog;
    if (child || q86_dlg == NULL) {
        q86_dlg = top;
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
    SetTimer(dialog, Q86_HOOK_TIMER, Q86_HOOK_TICK_MS, NULL);
    q86_hook_head("hki");
    probe_str("l", lparam == 0                              ? "null"
                   : (const void *) lparam == q86_struct ? "same"
                                                         : "other");
    probe_u32("ch", child);
    probe_hex("st", style);
    probe_rect("rc", &rect);
    probe_u32("pv", visible);
    probe_rect("pr", &top_rect);
    probe_end();
}

static long q86_cdm(UINT message, char *buffer, DWORD size)
{
    buffer[0] = '\0';
    return (long) SendMessageA(q86_dlg, message, (WPARAM) size, (LPARAM) buffer);
}

static UINT q86_hook_notify(HWND dialog, const Q86OfNotify *notify)
{
    static char spec[264];
    static char folder[264];
    UINT code = notify->hdr.code;
    const char *name = q86_cdn_name(code);
    const Q86OpenFileName *ofn;
    DWORD result = 0;
    UINT answer = 0;
    long spec_size = 0;
    long folder_size = 0;
    int ask_folder = code == Q86_CDN_INITDONE || code == Q86_CDN_FOLDERCHANGE;
    DWORD index = 0xFFFFFFFFUL;
    const char *file = NULL;

    spec[0] = '\0';
    folder[0] = '\0';
    if (name == NULL) {
        /* Not COMDLG32's: only the header is sure to be there. */
        q86_hook_head("hkn");
        probe_s32("cd", (long) code);
        probe_u32("id", notify->hdr.idFrom);
        probe_window("fr", notify->hdr.hwndFrom);
        probe_end();
        return 0;
    }
    ofn = notify->lpOFN;
    if (code == Q86_CDN_FILEOK) {
        q86_fileok_count++;
        if (q86_fileok_count <= q86_refuse) {
            result = 1;
            answer = 1;
        }
    } else if (code == Q86_CDN_SHAREVIOLATION) {
        q86_share_count++;
        result = q86_share_count == 1 ? q86_share1 : q86_share2;
        answer = 1;
        if (notify->pszFile != NULL && !IsBadReadPtr(notify->pszFile, 1)) {
            file = notify->pszFile;
        }
    }
    if (q86_dlg != NULL) {
        spec_size = q86_cdm(Q86_CDM_GETSPEC, spec, sizeof(spec));
        if (ask_folder) {
            folder_size = q86_cdm(Q86_CDM_GETFOLDERPATH, folder, sizeof(folder));
        }
    }
    if (ofn != NULL && !IsBadReadPtr(ofn, sizeof(*ofn))) {
        index = ofn->nFilterIndex;
    }
    q86_hook_head("hkn");
    probe_str("cd", name);
    probe_u32("id", notify->hdr.idFrom);
    probe_window("fr", notify->hdr.hwndFrom);
    probe_str("ofn", ofn == NULL ? "null" : ofn == &q86_ofnx.ofn ? "same" : "other");
    probe_u32("ans", result);
    probe_end();
    if (file != NULL) {
        q86_hook_head("hkf");
        q86_text_fields(file, 1);
        probe_end();
    }
    q86_hook_head("hkx");
    probe_s32("fi", (long) index);
    probe_s32("sp", spec_size);
    probe_str("t0", spec);
    probe_end();
    if (ask_folder) {
        q86_hook_head("hky");
        probe_s32("fo", folder_size);
        probe_str("t0", folder);
        probe_end();
    }
    if (code == Q86_CDN_INITDONE) {
        q86_initdone = 1;
    }
    if (answer) {
        SetWindowLongA(dialog, DWL_MSGRESULT, (LONG) result);
    }
    return answer;
}

static void q86_hook_registered(const char *name, WPARAM wparam, LPARAM lparam)
{
    q86_hook_head("hkr");
    probe_str("m", name);
    q86_small("w", (DWORD) wparam);
    if (lparam != 0 && (const void *) lparam == q86_struct) {
        probe_str("l", "same");
    } else {
        probe_hex("l", (DWORD) lparam);
    }
    probe_end();
}

static void q86_kid_tick(void);
static void q86_tick(void);

/* One hook for every box: it traces, and answers as the case says. */
static UINT CALLBACK q86_hook(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam)
{
    const char *registered;

    if (message == WM_INITDIALOG) {
        q86_hook_init(dialog, lparam);
        return TRUE;
    }
    if (message == WM_TIMER && wparam == Q86_HOOK_TIMER) {
        q86_hook_ticks++;
        if (q86_proc_ticks == 0 && q86_hook_ticks >= 3) {
            if (q86_kid_role != 0) {
                q86_kid_tick();
            } else {
                q86_tick();
            }
        }
        return TRUE;
    }
    if (message == WM_NOTIFY && lparam != 0) {
        return q86_hook_notify(dialog, (const Q86OfNotify *) lparam);
    }
    registered = q86_registered(message);
    if (registered != NULL) {
        q86_hook_registered(registered, wparam, lparam);
        return 0;
    }
    if (q86_hook_noise(message)) {
        q86_noise++;
        return 0;
    }
    if (q86_full || message == WM_COMMAND || message == WM_DESTROY) {
        q86_hook_generic(message, wparam, lparam);
    }
    return 0;
}

/* ---- the owner window -------------------------------------------------------------------- */

static void q86_find_message(LPARAM lparam)
{
    const Q86FindReplace *find = (const Q86FindReplace *) lparam;
    int same = find == &q86_fr;

    q86_hook_head("fr");
    probe_str("l", same ? "same" : find != NULL ? "other" : "null");
    if (same) {
        probe_hex("fl", find->Flags);
        probe_str("w", find->lpstrFindWhat != NULL ? find->lpstrFindWhat : "null");
        probe_str("r", find->lpstrReplaceWith != NULL ? find->lpstrReplaceWith : "null");
    }
    probe_end();
    if (same && (find->Flags & Q86_FR_DIALOGTERM) != 0) {
        q86_term = 1;
    }
}

static LRESULT CALLBACK q86_owner_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    const char *registered = q86_registered(message);

    if (registered != NULL) {
        if (message == q86_msg_find) {
            q86_find_message(lparam);
        } else {
            q86_hook_head("own");
            probe_str("m", registered);
            probe_window("w", (HWND) wparam);
            probe_str("l", lparam == 0                              ? "null"
                           : (const void *) lparam == q86_struct ? "same"
                                                                 : "other");
            probe_end();
        }
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void q86_owner_make(void)
{
    WNDCLASSA window_class;

    probe_zero(&window_class, sizeof(window_class));
    window_class.lpfnWndProc = q86_owner_proc;
    window_class.hInstance = q86_instance;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszClassName = Q86_OWNER_CLASS;
    RegisterClassA(&window_class);
    q86_owner = CreateWindowExA(0, Q86_OWNER_CLASS, "Q86 owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                20, 20, 200, 120, NULL, NULL, q86_instance, NULL);
    probe_name_window(q86_owner, "ow");
    probe_start("owner");
    probe_set("w", q86_owner);
    probe_end();
    q86_pump(100);
}

/* ---- guard ------------------------------------------------------------------------------- */

static BOOL CALLBACK q86_guard_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q86_is_dialog(window)) {
        PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
        if ((q86_guard_round & 1) != 0) {
            PostMessageA(window, WM_COMMAND, IDNO, 0);
        }
        q86_guard_posts++;
    }
    return TRUE;
}

/* Past its deadline, IDCANCEL (and every other round IDNO) to each box of this process. */
static DWORD WINAPI q86_guard(LPVOID parameter)
{
    (void) parameter;
    while (!q86_guard_stop) {
        Sleep(250);
        if (!q86_guard_stop && (long) (GetTickCount() - q86_guard_until) >= 0) {
            EnumWindows((WNDENUMPROC) q86_guard_one, 0);
            q86_guard_round++;
            Sleep(500);
        }
    }
    return 0;
}

static HANDLE q86_guard_start(DWORD ms)
{
    DWORD id;

    q86_guard_stop = 0;
    q86_guard_posts = 0;
    q86_guard_round = 0;
    q86_guard_until = GetTickCount() + ms;
    return CreateThread(NULL, 0, q86_guard, NULL, 0, &id);
}

static void q86_guard_end(HANDLE thread)
{
    q86_guard_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
}

/* ---- the steps --------------------------------------------------------------------------- */

static void q86_reset(const char *tag, const char *shot, int full)
{
    q86_tag = tag;
    q86_shot_name = shot;
    q86_full = full;
    q86_steps = NULL;
    q86_step = 0;
    q86_wait = 0;
    q86_ticks = 0;
    q86_proc_ticks = 0;
    q86_hook_ticks = 0;
    q86_in_tick = 0;
    q86_done = 0;
    q86_dlg = NULL;
    q86_hook_dlg = NULL;
    q86_expect_init = 0;
    q86_initdone = 0;
    q86_refuse = 0;
    q86_share1 = 0;
    q86_share2 = 0;
    q86_fileok_count = 0;
    q86_share_count = 0;
    q86_hook_index = 0;
    q86_noise = 0;
    q86_struct = NULL;
    q86_term = 0;
    q86_stray = 0;
    q86_last = NULL;
    q86_last_tick = 0;
    q86_captures = 0;
    q86_idle = 0;
    probe_forget_windows(1);
}

static void q86_act(const char *what, long result)
{
    probe_start("act");
    probe_str("f", q86_tag);
    probe_str("a", what);
    probe_s32("r", result);
    probe_end();
}

/* A box no step expected: read it and answer it, so that the steps can go on. */
static int q86_stray_box(void)
{
    HWND box = q86_find_dialog(q86_dlg);
    WORD answer;

    if (box == NULL || q86_dlg == NULL) {
        return 0;
    }
    answer = q86_safe_answer(box);
    q86_capture(q86_sub(q86_tag, 'u'), box, 0);
    probe_start("stray");
    probe_str("f", q86_tag);
    probe_u32("step", q86_step);
    probe_u32("ans", answer);
    probe_end();
    q86_post_command(box, answer);
    q86_stray++;
    return 1;
}

static void q86_cdm_lines(void)
{
    static char spec[264];
    static char path[264];
    static char folder[264];
    static BYTE idl[512];
    static char idl_path[264];
    /*
     * The small buffers sit inside a margin of their own: a copy cut to no
     * room at all may still write its terminator just before the buffer.
     */
    static char margin[24];
    char *one = margin + 8;
    long spec_size = q86_cdm(Q86_CDM_GETSPEC, spec, sizeof(spec));
    long path_size = q86_cdm(Q86_CDM_GETFILEPATH, path, sizeof(path));
    long folder_size = q86_cdm(Q86_CDM_GETFOLDERPATH, folder, sizeof(folder));
    long idl_size;
    long spec_one;
    long path_none;
    BYTE one_byte;
    BYTE none_byte;
    DWORD idl_ok = 0;

    probe_zero(idl, sizeof(idl));
    idl_size = (long) SendMessageA(q86_dlg, Q86_CDM_GETFOLDERIDLIST, sizeof(idl), (LPARAM) idl);
    idl_path[0] = '\0';
    if (idl_size > 0 && idl_size <= (long) sizeof(idl) && q86_pidl_fn != NULL) {
        idl_ok = q86_pidl_fn(idl, idl_path) ? 1 : 2;
    }
    q86_fill(margin, sizeof(margin));
    spec_one = (long) SendMessageA(q86_dlg, Q86_CDM_GETSPEC, 1, (LPARAM) one);
    one_byte = (BYTE) one[0];
    q86_fill(margin, sizeof(margin));
    path_none = (long) SendMessageA(q86_dlg, Q86_CDM_GETFILEPATH, 0, (LPARAM) one);
    none_byte = (BYTE) one[0];

    probe_start("cdm");
    probe_str("f", q86_tag);
    probe_str("m", "spec");
    probe_s32("r", spec_size);
    q86_text_fields(spec, 1);
    probe_end();
    probe_start("cdm");
    probe_str("f", q86_tag);
    probe_str("m", "path");
    probe_s32("r", path_size);
    q86_text_fields(path, 1);
    probe_end();
    probe_start("cdm");
    probe_str("f", q86_tag);
    probe_str("m", "folder");
    probe_s32("r", folder_size);
    q86_text_fields(folder, 1);
    probe_end();
    probe_start("cdm");
    probe_str("f", q86_tag);
    probe_str("m", "idl");
    probe_s32("r", idl_size);
    probe_u32("ok", idl_ok);
    q86_text_fields(idl_path, 1);
    probe_end();
    probe_start("cdm");
    probe_str("f", q86_tag);
    probe_str("m", "small");
    probe_s32("r1", spec_one);
    probe_hex("b1", one_byte);
    probe_s32("r0", path_none);
    probe_hex("b0", none_byte);
    probe_end();
}

static int q86_same_name(const char *text, const char *name)
{
    char head[64];
    DWORD index;

    if (lstrcmpiA(text, name) == 0) {
        return 1;
    }
    for (index = 0; index + 1 < sizeof(head) && text[index] != '\0' && text[index] != '.';
         index++) {
        head[index] = text[index];
    }
    head[index] = '\0';
    return lstrcmpiA(head, name) == 0;
}

static void q86_edit_text(char *text, DWORD size)
{
    text[0] = '\0';
    if (q86_dlg != NULL) {
        GetDlgItemTextA(q86_dlg, Q86_EDT1, text, (int) size);
    }
}

static void q86_select(const char *name, int add)
{
    static char text[264];
    static char edit[264];
    Q86LvItem item;
    HWND list = q86_list_view();
    LRESULT count = list != NULL ? SendMessageA(list, Q86_LVM_GETITEMCOUNT, 0, 0) : 0;
    long found = -1;
    long index;

    for (index = 0; index < (long) count && found < 0; index++) {
        probe_zero(&item, sizeof(item));
        text[0] = '\0';
        item.pszText = text;
        item.cchTextMax = sizeof(text);
        SendMessageA(list, Q86_LVM_GETITEMTEXTA, (WPARAM) index, (LPARAM) &item);
        if (q86_same_name(text, name)) {
            found = index;
        }
    }
    if (list != NULL && !add) {
        probe_zero(&item, sizeof(item));
        item.stateMask = Q86_LVIS_SELECTED | Q86_LVIS_FOCUSED;
        SendMessageA(list, Q86_LVM_SETITEMSTATE, (WPARAM) -1, (LPARAM) &item);
    }
    if (found >= 0) {
        probe_zero(&item, sizeof(item));
        item.state = Q86_LVIS_SELECTED | Q86_LVIS_FOCUSED;
        item.stateMask = Q86_LVIS_SELECTED | Q86_LVIS_FOCUSED;
        SendMessageA(list, Q86_LVM_SETITEMSTATE, (WPARAM) found, (LPARAM) &item);
    }
    q86_edit_text(edit, sizeof(edit));
    probe_start("sel");
    probe_str("f", q86_tag);
    probe_str("nm", name);
    probe_u32("add", (DWORD) add);
    probe_set("lv", list);
    probe_s32("i", found);
    probe_s32("cnt", (long) count);
    q86_text_fields(edit, 1);
    probe_end();
}

static void q86_type(DWORD index)
{
    HWND combo = GetDlgItem(q86_dlg, Q86_CMB1);
    LRESULT set = SendMessageA(combo, CB_SETCURSEL, (WPARAM) index, 0);
    HWND list;
    LRESULT count;
    LRESULT selected;

    SendMessageA(q86_dlg, WM_COMMAND, (WPARAM) MAKELONG(Q86_CMB1, CBN_SELCHANGE), (LPARAM) combo);
    list = q86_list_view();
    count = list != NULL ? SendMessageA(list, Q86_LVM_GETITEMCOUNT, 0, 0) : -1;
    selected = SendMessageA(combo, CB_GETCURSEL, 0, 0);
    probe_start("typ");
    probe_str("f", q86_tag);
    probe_s32("r", (long) set);
    probe_s32("sel", (long) selected);
    probe_u32("fi", q86_ofnx.ofn.nFilterIndex);
    probe_s32("lv", (long) count);
    probe_end();
}

static void q86_state(void)
{
    static char edit[264];
    static char folder[264];
    long folder_size = q86_cdm(Q86_CDM_GETFOLDERPATH, folder, sizeof(folder));
    HWND list = q86_list_view();
    DWORD read_only = (DWORD) IsDlgButtonChecked(q86_dlg, Q86_CHX1);

    q86_edit_text(edit, sizeof(edit));
    probe_start("st");
    probe_str("f", q86_tag);
    probe_u32("ro", read_only);
    q86_text_fields(edit, 1);
    probe_end();
    probe_start("stf");
    probe_str("f", q86_tag);
    probe_s32("r", folder_size);
    q86_text_fields(folder, 1);
    probe_end();
    if (list != NULL) {
        q86_listview(q86_tag, list);
    }
}

static void q86_ctls(void)
{
    static char ok_text[32];
    static char name_text[32];
    long set_ok = (long) SendMessageA(q86_dlg, Q86_CDM_SETCONTROLTEXT, IDOK, (LPARAM) "Go");
    long set_name =
        (long) SendMessageA(q86_dlg, Q86_CDM_SETCONTROLTEXT, Q86_STC3, (LPARAM) "Name:");
    long hide = (long) SendMessageA(q86_dlg, Q86_CDM_HIDECONTROL, Q86_CHX1, 0);
    long ext = (long) SendMessageA(q86_dlg, Q86_CDM_SETDEFEXT, 0, (LPARAM) "DAT");
    HWND box = GetDlgItem(q86_dlg, Q86_CHX1);

    ok_text[0] = '\0';
    GetDlgItemTextA(q86_dlg, IDOK, ok_text, sizeof(ok_text));
    name_text[0] = '\0';
    GetDlgItemTextA(q86_dlg, Q86_STC3, name_text, sizeof(name_text));
    probe_start("ctls");
    probe_str("f", q86_tag);
    probe_s32("ok", set_ok);
    probe_s32("nm", set_name);
    probe_s32("hide", hide);
    probe_s32("ext", ext);
    probe_str("okt", ok_text);
    probe_str("nmt", name_text);
    probe_u32("rov", (DWORD) (box != NULL && IsWindowVisible(box)));
    probe_end();
}

static int q86_box_step(const Q86Step *step)
{
    HWND box = q86_find_dialog(q86_dlg);
    WORD answer = step->arg;

    if (box == NULL) {
        q86_wait++;
        if (q86_wait > Q86_BOX_TICKS) {
            probe_start("nobox");
            probe_str("f", q86_tag);
            probe_end();
            return 1;
        }
        return 0;
    }
    probe_name_window(box, "box");
    q86_capture(q86_sub(q86_tag, 'b'), box, 0);
    if (step->text != NULL) {
        probe_shot(step->text, 0);
    }
    if (GetDlgItem(box, answer) == NULL) {
        answer = q86_safe_answer(box);
    }
    probe_start("ans");
    probe_str("f", q86_tag);
    probe_u32("want", step->arg);
    probe_u32("id", answer);
    probe_end();
    q86_post_command(box, answer);
    return 1;
}

static int q86_ready_step(void)
{
    if (q86_dlg == NULL) {
        q86_dlg = q86_find_dialog(NULL);
    }
    if (q86_dlg != NULL && IsWindowVisible(q86_dlg) &&
        (!q86_expect_init || q86_initdone || q86_wait > Q86_INIT_TICKS)) {
        probe_name_window(q86_dlg, "dlg");
        q86_capture(q86_tag, q86_dlg, q86_full);
        if (q86_shot_name != NULL) {
            probe_shot(q86_shot_name, 0);
        }
        return 1;
    }
    q86_wait++;
    if (q86_wait > Q86_READY_TICKS) {
        HWND any = q86_find_dialog(NULL);

        probe_start("noready");
        probe_str("f", q86_tag);
        probe_set("dlg", q86_dlg);
        probe_set("any", any);
        probe_end();
        if (any != NULL) {
            q86_post_command(any, IDCANCEL);
        }
        q86_done = 1;
    }
    return 0;
}

static int q86_close_step(void)
{
    if (q86_wait == 0) {
        q86_post_command(q86_dlg, IDCANCEL);
        q86_act("close", 0);
    }
    q86_wait++;
    if (!IsWindow(q86_dlg) || !IsWindowVisible(q86_dlg) || q86_wait > Q86_CLOSE_TICKS) {
        return 1;
    }
    return 0;
}

static void q86_end_step(void)
{
    if (q86_dlg == NULL || !IsWindow(q86_dlg) || !IsWindowVisible(q86_dlg)) {
        q86_done = 1;
        return;
    }
    q86_wait++;
    if (q86_wait == Q86_END_TICKS) {
        probe_start("endcancel");
        probe_str("f", q86_tag);
        probe_end();
        q86_post_command(q86_dlg, IDCANCEL);
    }
    if (q86_wait > 2 * Q86_END_TICKS) {
        q86_done = 1;
    }
}

static int q86_do_step(const Q86Step *step)
{
    HWND combo;
    long result;

    switch (step->op) {
        case Q86_OP_READY:
            return q86_ready_step();

        case Q86_OP_CDM:
            q86_cdm_lines();
            return 1;

        case Q86_OP_SELECT:
            q86_select(step->text, step->arg != 0);
            return 1;

        case Q86_OP_TYPE:
            q86_type(step->arg);
            return 1;

        case Q86_OP_HELP:
            q86_post_command(q86_dlg, Q86_PSH_HELP);
            q86_act("help", 0);
            return 1;

        case Q86_OP_NAME:
            q86_copy(q86_name_text, step->text, sizeof(q86_name_text));
            result = (long) SendMessageA(q86_dlg, Q86_CDM_SETCONTROLTEXT, Q86_EDT1,
                                         (LPARAM) q86_name_text);
            probe_start("name");
            probe_str("f", q86_tag);
            probe_s32("r", result);
            probe_str("t", step->text);
            probe_end();
            return 1;

        case Q86_OP_OK:
            q86_post_command(q86_dlg, IDOK);
            q86_act("ok", 0);
            return 1;

        case Q86_OP_CANCEL:
            q86_post_command(q86_dlg, IDCANCEL);
            q86_act("cancel", 0);
            return 1;

        case Q86_OP_BOX:
            return q86_box_step(step);

        case Q86_OP_CTLS:
            q86_ctls();
            return 1;

        case Q86_OP_CHECK:
            SendDlgItemMessageA(q86_dlg, Q86_CHX1, BM_SETCHECK, step->arg, 0);
            result = (long) IsDlgButtonChecked(q86_dlg, Q86_CHX1);
            probe_start("chk");
            probe_str("f", q86_tag);
            probe_u32("set", step->arg);
            probe_s32("now", result);
            probe_end();
            return 1;

        case Q86_OP_SHOT:
            probe_shot(step->text, 0);
            return 1;

        case Q86_OP_STATE:
            q86_state();
            return 1;

        case Q86_OP_WAIT:
            return 1;

        case Q86_OP_DROP:
            combo = GetDlgItem(q86_dlg, Q86_CMB2);
            result = (long) SendMessageA(combo, CB_SHOWDROPDOWN, step->arg, 0);
            {
                RECT rect;
                LRESULT dropped;

                probe_zero(&rect, sizeof(rect));
                SendMessageA(combo, CB_GETDROPPEDCONTROLRECT, 0, (LPARAM) &rect);
                dropped = SendMessageA(combo, CB_GETDROPPEDSTATE, 0, 0);
                probe_start("drop");
                probe_str("f", q86_tag);
                probe_u32("a", step->arg);
                probe_s32("r", result);
                probe_s32("st", (long) dropped);
                probe_rect("rc", &rect);
                probe_end();
            }
            return 1;

        case Q86_OP_COMMAND:
            q86_post_command(q86_dlg, step->arg);
            q86_act("cmd", (long) step->arg);
            return 1;

        case Q86_OP_CLOSE:
            return q86_close_step();

        default:
            return 1;
    }
}

static void q86_tick(void)
{
    const Q86Step *step;
    int advance;

    if (q86_in_tick || q86_done || q86_steps == NULL) {
        return;
    }
    q86_in_tick = 1;
    q86_ticks++;
    step = &q86_steps[q86_step];
    if (step->op == Q86_OP_END) {
        q86_end_step();
        advance = 0;
    } else if (step->op != Q86_OP_READY && step->op != Q86_OP_BOX && step->op != Q86_OP_WAIT &&
               q86_stray_box()) {
        advance = 0;
    } else {
        advance = q86_do_step(step);
    }
    if (advance) {
        q86_step++;
        q86_wait = 0;
    }
    q86_in_tick = 0;
}

/* It answers an int, as the 1994 headers' TIMERPROC has it; nothing reads it. */
static int CALLBACK q86_tick_proc(HWND window, UINT message, UINT id, DWORD time)
{
    (void) window;
    (void) message;
    (void) id;
    (void) time;
    q86_proc_ticks++;
    q86_tick();
    return 0;
}

static DWORD q86_step_count(const Q86Step *steps)
{
    DWORD count = 0;

    while (steps[count].op != Q86_OP_END) {
        count++;
    }
    return count;
}

/* ---- templates in memory ----------------------------------------------------------------- */

static void q86_template_word(WORD value)
{
    WORD *words = (WORD *) q86_template_store;

    if (q86_template_used < 2 * (sizeof(q86_template_store) / sizeof(q86_template_store[0]))) {
        words[q86_template_used] = value;
        q86_template_used++;
    }
}

static void q86_template_dword(DWORD value)
{
    q86_template_word(LOWORD(value));
    q86_template_word(HIWORD(value));
}

static void q86_template_wide(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        q86_template_word((WORD) (BYTE) text[index]);
    }
    q86_template_word(0);
}

/* A DLGTEMPLATE in "MS Shell Dlg" 8, the items DWORD-aligned, in a fixed block. */
static HGLOBAL q86_template(DWORD style, short x, short y, short cx, short cy, const char *title,
                            const Q86Item *items, DWORD count)
{
    HGLOBAL block;
    DWORD index;

    q86_template_used = 0;
    q86_template_dword(style);
    q86_template_dword(0);
    q86_template_word((WORD) count);
    q86_template_word((WORD) x);
    q86_template_word((WORD) y);
    q86_template_word((WORD) cx);
    q86_template_word((WORD) cy);
    q86_template_word(0);
    q86_template_word(0);
    q86_template_wide(title);
    q86_template_word(8);
    q86_template_wide("MS Shell Dlg");
    for (index = 0; index < count; index++) {
        if ((q86_template_used & 1) != 0) {
            q86_template_word(0);
        }
        q86_template_dword(items[index].style);
        q86_template_dword(0);
        q86_template_word((WORD) items[index].x);
        q86_template_word((WORD) items[index].y);
        q86_template_word((WORD) items[index].cx);
        q86_template_word((WORD) items[index].cy);
        q86_template_word(items[index].id);
        q86_template_word(0xFFFF);
        q86_template_word(items[index].atom);
        q86_template_wide(items[index].text);
        q86_template_word(0);
    }
    block = GlobalAlloc(GMEM_FIXED, q86_template_used * 2 + 4);
    if (block != NULL) {
        BYTE *to = (BYTE *) block;
        const BYTE *from = (const BYTE *) q86_template_store;

        for (index = 0; index < q86_template_used * 2; index++) {
            to[index] = from[index];
        }
    }
    probe_start("tpl");
    probe_str("f", q86_tag);
    probe_u32("items", count);
    probe_u32("bytes", q86_template_used * 2);
    probe_set("block", block);
    probe_end();
    return block;
}

static HGLOBAL q86_export_template(int with_stc32)
{
    DWORD first = with_stc32 ? 0 : 1;

    /* WS_CHILD, WS_VISIBLE, WS_CLIPSIBLINGS, DS_CONTROL, DS_SETFONT and DS_3DLOOK. */
    return q86_template(0x54000444UL, 32, 24, 264, 191, "", q86_export_items + first,
                        sizeof(q86_export_items) / sizeof(q86_export_items[0]) - first);
}

static HGLOBAL q86_print_template(void)
{
    return q86_template(0x90C820C4UL, 32, 32, 288, 178, "Print", q86_print_items,
                        sizeof(q86_print_items) / sizeof(q86_print_items[0]));
}

/* ---- the fixture, the Recent folder and the RecentDocs key ------------------------------- */

/*
 * Everything in a folder, one level of folders deep. The names are gathered
 * first and the search closed, so that nothing is deleted under a search.
 */
static void q86_wipe_dir(const char *directory, DWORD depth)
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
    search = FindFirstFileA(pattern, &q86_found);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    for (more = TRUE; more && count < 32; more = FindNextFileA(search, &q86_found)) {
        if (lstrcmpA(q86_found.cFileName, ".") == 0 || lstrcmpA(q86_found.cFileName, "..") == 0 ||
            lstrlenA(q86_found.cFileName) >= 64) {
            continue;
        }
        lstrcpyA(names[depth][count], q86_found.cFileName);
        folders[depth][count] = (q86_found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        count++;
    }
    FindClose(search);
    for (index = 0; index < count; index++) {
        lstrcpyA(path, directory);
        lstrcatA(path, "\\");
        lstrcatA(path, names[depth][index]);
        if (folders[depth][index]) {
            q86_wipe_dir(path, depth + 1);
            RemoveDirectoryA(path);
        } else {
            SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
            DeleteFileA(path);
        }
    }
}

static void q86_fixture_make(void)
{
    static const char content[] = "Q86\r\n";
    DWORD index;
    DWORD made = 0;

    q86_wipe_dir(Q86_DIR, 0);
    RemoveDirectoryA(Q86_DIR);
    CreateDirectoryA(Q86_DIR, NULL);
    CreateDirectoryA(Q86_SUB_DIR, NULL);
    for (index = 0; index < sizeof(q86_fixture_files) / sizeof(q86_fixture_files[0]); index++) {
        HANDLE file = CreateFileA(q86_fixture_files[index], GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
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
    probe_u32("of", sizeof(q86_fixture_files) / sizeof(q86_fixture_files[0]));
    probe_u32("dir", GetFileAttributesA(Q86_DIR) != 0xFFFFFFFFUL);
    probe_end();
}

static void q86_fixture_wipe(void)
{
    BOOL gone;

    q86_wipe_dir(Q86_DIR, 0);
    gone = RemoveDirectoryA(Q86_DIR);
    probe_start("fixgone");
    probe_u32("r", (DWORD) (gone != 0));
    probe_u32("left", GetFileAttributesA(Q86_DIR) != 0xFFFFFFFFUL);
    probe_end();
}

static int q86_recent_known(const char *name)
{
    DWORD index;

    for (index = 0; index < q86_recent_count; index++) {
        if (lstrcmpiA(q86_recent_names[index], name) == 0) {
            return 1;
        }
    }
    return 0;
}

static void q86_recent_snapshot(void)
{
    char pattern[MAX_PATH];
    HANDLE search;
    BOOL more;

    q86_recent_count = 0;
    q86_recent_over = 0;
    q86_recent_dir[0] = '\0';
    GetWindowsDirectoryA(q86_recent_dir, MAX_PATH - 16);
    lstrcatA(q86_recent_dir, "\\Recent");
    lstrcpyA(pattern, q86_recent_dir);
    lstrcatA(pattern, "\\*.*");
    search = FindFirstFileA(pattern, &q86_found);
    if (search != INVALID_HANDLE_VALUE) {
        for (more = TRUE; more; more = FindNextFileA(search, &q86_found)) {
            if ((q86_found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                continue;
            }
            if (q86_recent_count < 64 && lstrlenA(q86_found.cFileName) < 64) {
                lstrcpyA(q86_recent_names[q86_recent_count], q86_found.cFileName);
                q86_recent_count++;
            } else {
                q86_recent_over = 1;
            }
        }
        FindClose(search);
    }
    probe_start("recent");
    probe_u32("n", q86_recent_count);
    probe_u32("over", (DWORD) q86_recent_over);
    probe_end();
}

/* Shortcuts new in Recent since the start: listed, and deleted unless the list overflowed. */
static void q86_recent_check(const char *tag)
{
    static char gone[8][64];
    char pattern[MAX_PATH];
    char path[MAX_PATH];
    HANDLE search;
    BOOL more;
    DWORD count = 0;
    DWORD index;

    lstrcpyA(pattern, q86_recent_dir);
    lstrcatA(pattern, "\\*.*");
    search = FindFirstFileA(pattern, &q86_found);
    if (search != INVALID_HANDLE_VALUE) {
        for (more = TRUE; more; more = FindNextFileA(search, &q86_found)) {
            if ((q86_found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ||
                q86_recent_known(q86_found.cFileName)) {
                continue;
            }
            if (count < 8 && lstrlenA(q86_found.cFileName) < 64) {
                lstrcpyA(gone[count], q86_found.cFileName);
                count++;
            }
        }
        FindClose(search);
    }
    for (index = 0; index < count; index++) {
        BOOL deleted = FALSE;

        if (!q86_recent_over) {
            lstrcpyA(path, q86_recent_dir);
            lstrcatA(path, "\\");
            lstrcatA(path, gone[index]);
            SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
            deleted = DeleteFileA(path);
        }
        probe_start("rec");
        probe_str("f", tag);
        probe_u32("del", (DWORD) (deleted != 0));
        q86_text_fields(gone[index], 1);
        probe_end();
    }
}

static void q86_docs_snapshot(void)
{
    HKEY key;
    DWORD index;

    q86_docs_count = 0;
    q86_docs_over = 0;
    q86_docs_had = RegOpenKeyExA(HKEY_CURRENT_USER, Q86_DOCS_KEY, 0, KEY_READ, &key) ==
                   ERROR_SUCCESS;
    if (q86_docs_had) {
        for (index = 0;; index++) {
            Q86Value *value;
            DWORD name_size;
            LONG status;

            if (q86_docs_count >= Q86_DOCS_MAX) {
                q86_docs_over = 1;
                break;
            }
            value = &q86_docs[q86_docs_count];
            name_size = sizeof(value->name);
            value->size = sizeof(value->data);
            status = RegEnumValueA(key, index, value->name, &name_size, NULL, &value->type,
                                   value->data, &value->size);
            if (status == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (status != ERROR_SUCCESS) {
                q86_docs_over = 1;
                break;
            }
            q86_docs_count++;
        }
        RegCloseKey(key);
    }
    probe_start("docs");
    probe_str("f", "start");
    probe_u32("had", (DWORD) q86_docs_had);
    probe_u32("n", q86_docs_count);
    probe_u32("over", (DWORD) q86_docs_over);
    probe_end();
}

static const Q86Value *q86_docs_find(const char *name)
{
    DWORD index;

    for (index = 0; index < q86_docs_count; index++) {
        if (lstrcmpiA(q86_docs[index].name, name) == 0) {
            return &q86_docs[index];
        }
    }
    return NULL;
}

/* RecentDocs as it was at the start: values added go, values changed are written back. */
static void q86_docs_restore(const char *tag)
{
    static char names[16][Q86_DOCS_NAME];
    static BYTE data[Q86_DOCS_DATA];
    HKEY key;
    DWORD added = 0;
    DWORD changed = 0;
    DWORD index;

    if (q86_docs_over) {
        return;
    }
    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q86_DOCS_KEY, 0, KEY_ALL_ACCESS, &key) != ERROR_SUCCESS) {
        return;
    }
    if (!q86_docs_had) {
        RegCloseKey(key);
        probe_start("docs");
        probe_str("f", tag);
        probe_u32("made", 1);
        probe_u32("del", (DWORD) (RegDeleteKeyA(HKEY_CURRENT_USER, Q86_DOCS_KEY) ==
                                  ERROR_SUCCESS));
        probe_end();
        return;
    }
    for (index = 0; added < 16; index++) {
        DWORD name_size = Q86_DOCS_NAME;
        DWORD type;
        DWORD size = sizeof(data);

        if (RegEnumValueA(key, index, names[added], &name_size, NULL, &type, data, &size) !=
            ERROR_SUCCESS) {
            break;
        }
        if (q86_docs_find(names[added]) == NULL) {
            added++;
        }
    }
    for (index = 0; index < added; index++) {
        RegDeleteValueA(key, names[index]);
    }
    for (index = 0; index < q86_docs_count; index++) {
        const Q86Value *value = &q86_docs[index];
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
        probe_u32("added", added);
        probe_u32("chg", changed);
        probe_end();
    }
}

static long q86_key_count(const char *path, int values)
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

static void q86_watch(const char *when)
{
    probe_start("regw");
    probe_str("when", when);
    probe_s32("xs", q86_key_count(Q86_EXPLORER_KEY, 0));
    probe_s32("xv", q86_key_count(Q86_EXPLORER_KEY, 1));
    probe_s32("ss", q86_key_count(Q86_STREAMS_KEY, 0));
    probe_s32("rv", q86_key_count(Q86_DOCS_KEY, 1));
    probe_end();
}

/* ---- Open and Save As -------------------------------------------------------------------- */

/* Names a Save or a create prompt may leave behind, removed so that later lists stay alike. */
static void q86_leftovers(const char *tag)
{
    static const char *const names[] = {"C:\\W95T\\Q86\\NEW.TXT", "C:\\W95T\\Q86\\NEW2.TXT",
                                        "C:\\W95T\\Q86\\NEW"};
    DWORD index;

    for (index = 0; index < sizeof(names) / sizeof(names[0]); index++) {
        if (GetFileAttributesA(names[index]) != 0xFFFFFFFFUL) {
            SetFileAttributesA(names[index], FILE_ATTRIBUTE_NORMAL);
            probe_start("leftover");
            probe_str("f", tag);
            probe_u32("i", index);
            probe_u32("del", (DWORD) (DeleteFileA(names[index]) != 0));
            probe_end();
        }
    }
}

static void q86_file_result(const char *tag, const Q86FileCase *c, BOOL answer, DWORD extended)
{
    static char directory[MAX_PATH];

    probe_start("ofn");
    probe_str("f", tag);
    q86_text_fields(q86_file, 1);
    probe_end();
    probe_start("ofn2");
    probe_str("f", tag);
    probe_u32("off", q86_ofnx.ofn.nFileOffset);
    probe_u32("ext", q86_ofnx.ofn.nFileExtension);
    probe_u32("fi", q86_ofnx.ofn.nFilterIndex);
    probe_hex("fl", q86_ofnx.ofn.Flags);
    probe_end();
    probe_start("ofn3");
    probe_str("f", tag);
    probe_str("ti", q86_title);
    if (c->custom) {
        probe_str("cu", q86_custom);
    }
    probe_end();
    if (answer && (c->flags & Q86_OFN_ALLOWMULTISELECT) != 0) {
        DWORD at = 0;
        DWORD part;

        for (part = 0; part < 8 && at < sizeof(q86_file) && q86_file[at] != '\0'; part++) {
            probe_start("ofp");
            probe_str("f", tag);
            probe_u32("i", part);
            probe_u32("at", at);
            q86_text_fields(q86_file + at, 1);
            probe_end();
            while (at < sizeof(q86_file) && q86_file[at] != '\0') {
                at++;
            }
            at++;
        }
    }
    if (!answer && extended == 0x3003) {
        probe_start("ofs");
        probe_str("f", tag);
        probe_u32("w", (DWORD) *(const WORD *) q86_file);
        probe_hex("b2", (BYTE) q86_file[2]);
        probe_end();
    }
    directory[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, directory);
    probe_start("cwd");
    probe_str("f", tag);
    probe_u32("same", lstrcmpiA(directory, q86_base) == 0);
    q86_text_fields(directory, 1);
    probe_end();
}

static void q86_file_case(const Q86FileCase *c, DWORD number)
{
    Q86FileFn call = c->save ? q86_save_fn : q86_open_fn;
    HGLOBAL block = NULL;
    HANDLE lock = INVALID_HANDLE_VALUE;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;
    DWORD left;

    if (q86_late(c->tag)) {
        return;
    }
    q86_phase(c->tag);
    q86_reset(c->tag, c->shot, c->full);
    if (call == NULL) {
        q86_missing(c->tag, c->save ? "GetSaveFileNameA" : "GetOpenFileNameA");
        return;
    }
    probe_zero(&q86_ofnx, sizeof(q86_ofnx));
    probe_zero(q86_file, sizeof(q86_file));
    q86_title[0] = '\0';
    q86_custom[0] = '\0';
    if (c->templ != Q86_TEMPLATE_NONE) {
        block = q86_export_template(c->templ == Q86_TEMPLATE_EXPORT);
    }
    q86_ofnx.ofn.lStructSize = Q86_OFN_SIZE;
    q86_ofnx.ofn.hwndOwner = c->owner ? q86_owner : NULL;
    q86_ofnx.ofn.hInstance = (HINSTANCE) block;
    q86_ofnx.ofn.lpstrFilter = c->filter == Q86_FILTER_REG ? q86_filter_reg : q86_filter_text;
    if (c->custom) {
        q86_ofnx.ofn.lpstrCustomFilter = q86_custom;
        q86_ofnx.ofn.nMaxCustFilter = sizeof(q86_custom);
    }
    q86_ofnx.ofn.nFilterIndex = 1;
    q86_ofnx.ofn.lpstrFile = q86_file;
    q86_ofnx.ofn.nMaxFile = c->max_file != 0 ? c->max_file : sizeof(q86_file);
    q86_ofnx.ofn.lpstrFileTitle = q86_title;
    q86_ofnx.ofn.nMaxFileTitle = sizeof(q86_title);
    q86_ofnx.ofn.lpstrInitialDir = c->dir != NULL ? c->dir : Q86_DIR;
    q86_ofnx.ofn.Flags = c->flags;
    q86_ofnx.ofn.lpstrDefExt = c->defext;
    q86_ofnx.ofn.lCustData = (LPARAM) (Q86_CUSTOM | number);
    q86_ofnx.ofn.lpfnHook = c->hook ? q86_hook : NULL;
    q86_struct = &q86_ofnx.ofn;
    q86_refuse = c->refuse;
    q86_share1 = c->share1;
    q86_share2 = c->share2;
    q86_expect_init = c->hook && (c->flags & Q86_OFN_EXPLORER) != 0;
    if (c->lock) {
        lock = CreateFileA(Q86_LOCK_FILE, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
                           FILE_ATTRIBUTE_NORMAL, NULL);
        probe_start("lock");
        probe_str("f", c->tag);
        probe_u32("held", lock != INVALID_HANDLE_VALUE);
        probe_end();
    }
    q86_steps = c->steps;
    SetForegroundWindow(q86_owner);
    q86_pump(50);
    guard = q86_guard_start(Q86_GUARD_MS);
    SetTimer(q86_owner, Q86_TIMER, Q86_TICK_MS, (TIMERPROC) q86_tick_proc);
    q86_arm();
    answer = call(&q86_ofnx.ofn);
    error = GetLastError();
    extended = q86_extended();
    KillTimer(q86_owner, Q86_TIMER);
    q86_guard_end(guard);
    if (lock != INVALID_HANDLE_VALUE) {
        CloseHandle(lock);
    }
    left = q86_find_dialog(NULL) != NULL;
    probe_start("ret");
    probe_str("f", c->tag);
    probe_u32("r", (DWORD) answer);
    q86_error_value(error);
    probe_hex("ext", extended);
    probe_u32("st", q86_step);
    probe_u32("of", q86_step_count(c->steps));
    probe_u32("pt", q86_proc_ticks);
    probe_u32("ht", q86_hook_ticks);
    probe_u32("gd", (DWORD) q86_guard_posts);
    probe_u32("nz", q86_noise);
    probe_u32("left", left);
    probe_end();
    q86_file_result(c->tag, c, answer, extended);
    if (block != NULL) {
        GlobalFree(block);
    }
    SetCurrentDirectoryA(q86_base);
    q86_steps = NULL;
    q86_pump(150);
    q86_leftovers(c->tag);
    q86_recent_check(c->tag);
    q86_docs_restore(c->tag);
}

static void q86_file_cases(const Q86FileCase *cases, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        q86_file_case(&cases[index], index);
    }
}

/* ---- Find and Replace -------------------------------------------------------------------- */

static void q86_modeless(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    while (!q86_done && GetTickCount() - start < ms) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            if (q86_dlg != NULL && IsWindow(q86_dlg) && IsDialogMessageA(q86_dlg, &message)) {
                continue;
            }
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(10);
    }
}

static void q86_find_case(const Q86FindCase *c, DWORD number)
{
    Q86FindFn call = c->replace ? q86_replace_fn : q86_find_fn;
    HANDLE guard;
    HWND box;
    DWORD error;
    DWORD extended;
    DWORD left;

    if (q86_late(c->tag)) {
        return;
    }
    q86_phase(c->tag);
    q86_reset(c->tag, c->shot, c->full);
    if (call == NULL) {
        q86_missing(c->tag, c->replace ? "ReplaceTextA" : "FindTextA");
        return;
    }
    probe_zero(&q86_fr, sizeof(q86_fr));
    q86_copy(q86_what, "ab", sizeof(q86_what));
    q86_copy(q86_with, "cd", sizeof(q86_with));
    q86_fr.lStructSize = c->size;
    q86_fr.hwndOwner = c->owner ? q86_owner : NULL;
    q86_fr.Flags = c->flags;
    q86_fr.lpstrFindWhat = q86_what;
    q86_fr.lpstrReplaceWith = q86_with;
    q86_fr.wFindWhatLen = c->what_len;
    q86_fr.wReplaceWithLen = c->with_len;
    q86_fr.lCustData = (LPARAM) (Q86_CUSTOM | number);
    q86_fr.lpfnHook = c->hook ? q86_hook : NULL;
    q86_struct = &q86_fr;
    SetForegroundWindow(q86_owner);
    q86_pump(50);
    guard = q86_guard_start(Q86_FIND_MS);
    q86_arm();
    box = call(&q86_fr);
    error = GetLastError();
    extended = q86_extended();
    probe_start("fnd");
    probe_str("f", c->tag);
    probe_set("r", box);
    q86_error_value(error);
    probe_hex("ext", extended);
    probe_hex("fl", q86_fr.Flags);
    probe_end();
    if (box != NULL) {
        q86_dlg = box;
        probe_name_window(box, "dlg");
        if (c->steps != NULL) {
            q86_steps = c->steps;
            SetTimer(q86_owner, Q86_TIMER, Q86_TICK_MS, (TIMERPROC) q86_tick_proc);
            q86_modeless(Q86_FIND_MS - 1000);
            KillTimer(q86_owner, Q86_TIMER);
        } else {
            q86_post_command(box, IDCANCEL);
            q86_done = 0;
            q86_modeless(500);
        }
    }
    q86_guard_end(guard);
    left = box != NULL && IsWindow(box) && IsWindowVisible(box);
    if (left) {
        DestroyWindow(box);
    }
    probe_start("fend");
    probe_str("f", c->tag);
    probe_u32("st", q86_step);
    probe_u32("of", c->steps != NULL ? q86_step_count(c->steps) : 0);
    probe_u32("term", (DWORD) q86_term);
    probe_u32("pt", q86_proc_ticks);
    probe_u32("gd", (DWORD) q86_guard_posts);
    probe_u32("nz", q86_noise);
    probe_u32("left", left);
    probe_end();
    q86_steps = NULL;
    q86_pump(150);
}

static void q86_titles_phase(void)
{
    static char title[64];
    DWORD index;
    short need;

    q86_phase("gft");
    if (q86_title_fn == NULL) {
        q86_missing("gft", "GetFileTitleA");
        return;
    }
    for (index = 0; index < sizeof(q86_titles) / sizeof(q86_titles[0]); index++) {
        short result;

        q86_fill(title, sizeof(title));
        result = q86_title_fn(q86_titles[index].path, title, q86_titles[index].size);
        probe_start("gft");
        probe_str("n", q86_titles[index].tag);
        probe_s32("r", (long) result);
        probe_str("t", title);
        probe_end();
    }
    need = q86_title_fn("C:\\W95T\\Q86\\Long File Name.txt", NULL, 0);
    probe_start("gft");
    probe_str("n", "need");
    probe_s32("r", (long) need);
    probe_end();
}

/* ---- the children: one box each ---------------------------------------------------------- */

static void q86_kid_extra(HWND dialog)
{
    LOGFONTA font;
    LRESULT result;

    if (q86_kid_role != 4) {
        return;
    }
    probe_zero(&font, sizeof(font));
    result = SendMessageA(dialog, Q86_WM_CHOOSEFONT_GETLOGFONT, 0, (LPARAM) &font);
    probe_start("kcfl");
    probe_str("f", q86_tag);
    probe_s32("r", (long) result);
    probe_s32("h", font.lfHeight);
    probe_s32("w", font.lfWeight);
    probe_u32("it", font.lfItalic);
    probe_str("face", font.lfFaceName);
    probe_end();
}

/* Reads each box that comes up, pictures it and answers it safely: up to four. */
static void q86_kid_tick(void)
{
    HWND dialog;

    if (q86_in_tick || q86_done) {
        return;
    }
    q86_in_tick = 1;
    q86_ticks++;
    dialog = q86_find_dialog(NULL);
    if (dialog != NULL) {
        q86_idle = 0;
        if ((dialog != q86_last || q86_ticks - q86_last_tick >= Q86_KID_REREAD_TICKS) &&
            q86_captures < Q86_KID_CAPTURES) {
            static char shot[12];
            WORD answer = q86_safe_answer(dialog);
            DWORD length = (DWORD) lstrlenA(q86_kid_shot);

            q86_copy(shot, q86_kid_shot, sizeof(shot));
            if (q86_captures != 0 && length < 8) {
                shot[length] = (char) ('A' + q86_captures);
                shot[length + 1] = '\0';
            }
            q86_capture(q86_sub(q86_tag, (char) ('0' + q86_captures)), dialog, 1);
            q86_kid_extra(dialog);
            probe_shot(shot, 0);
            probe_start("ans");
            probe_str("f", q86_tag);
            probe_u32("n", q86_captures);
            probe_u32("id", answer);
            probe_end();
            q86_post_command(dialog, answer);
            q86_last = dialog;
            q86_last_tick = q86_ticks;
            q86_captures++;
        }
    } else {
        q86_idle++;
        if (q86_idle > Q86_KID_IDLE_TICKS) {
            q86_done = 1;
        }
    }
    q86_in_tick = 0;
}

static int CALLBACK q86_kid_tick_proc(HWND window, UINT message, UINT id, DWORD time)
{
    (void) window;
    (void) message;
    (void) id;
    (void) time;
    q86_proc_ticks++;
    q86_kid_tick();
    return 0;
}

/* The guard's thread is made before the error is armed, so it cannot touch it. */
static HANDLE q86_kid_start(const void *structure)
{
    HANDLE guard;

    q86_struct = structure;
    SetForegroundWindow(q86_owner);
    q86_pump(50);
    guard = q86_guard_start(Q86_KID_GUARD_MS);
    SetTimer(q86_owner, Q86_TIMER, Q86_KID_TICK_MS, (TIMERPROC) q86_kid_tick_proc);
    q86_arm();
    return guard;
}

static void q86_kid_stop(HANDLE guard, DWORD answer, DWORD error, DWORD extended)
{
    DWORD left;

    KillTimer(q86_owner, Q86_TIMER);
    q86_guard_end(guard);
    left = q86_find_dialog(NULL) != NULL;
    probe_start("kret");
    probe_str("f", q86_tag);
    probe_u32("r", answer);
    q86_error_value(error);
    probe_hex("ext", extended);
    probe_u32("cap", q86_captures);
    probe_u32("pt", q86_proc_ticks);
    probe_u32("ht", q86_hook_ticks);
    probe_u32("gd", (DWORD) q86_guard_posts);
    probe_u32("nz", q86_noise);
    probe_u32("left", left);
    probe_end();
}

static void q86_dev_names(HGLOBAL handle)
{
    const Q86DevNames *names;

    if (handle == NULL) {
        return;
    }
    names = (const Q86DevNames *) GlobalLock(handle);
    if (names != NULL) {
        const char *base = (const char *) names;

        probe_start("kdn");
        probe_str("f", q86_tag);
        probe_u32("def", names->wDefault);
        probe_str("drv", base + names->wDriverOffset);
        probe_str("dev", base + names->wDeviceOffset);
        probe_str("port", base + names->wOutputOffset);
        probe_end();
        GlobalUnlock(handle);
    }
}

static void q86_kid_file(DWORD role)
{
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;

    if (q86_open_fn == NULL) {
        q86_missing(q86_tag, "GetOpenFileNameA");
        return;
    }
    probe_zero(&q86_ofnx, sizeof(q86_ofnx));
    probe_zero(q86_file, sizeof(q86_file));
    q86_ofnx.ofn.lStructSize = Q86_OFN_SIZE;
    q86_ofnx.ofn.hwndOwner = q86_owner;
    q86_ofnx.ofn.lpstrFilter = q86_filter_text;
    q86_ofnx.ofn.nFilterIndex = 1;
    q86_ofnx.ofn.lpstrFile = q86_file;
    q86_ofnx.ofn.nMaxFile = sizeof(q86_file);
    q86_ofnx.ofn.lpstrInitialDir = Q86_DIR;
    q86_ofnx.ofn.Flags = Q86_OFN_HIDEREADONLY | Q86_OFN_FILEMUSTEXIST;
    q86_ofnx.ofn.lCustData = (LPARAM) (Q86_CUSTOM | role);
    switch (role) {
        case 1:
            /* The old style: a hook without OFN_EXPLORER. */
            q86_ofnx.ofn.Flags |= Q86_OFN_ENABLEHOOK;
            q86_ofnx.ofn.lpfnHook = q86_hook;
            q86_full = 1;
            break;
        case 0xC:
            q86_ofnx.ofn.lStructSize = 0;
            q86_ofnx.ofn.Flags |= Q86_OFN_EXPLORER;
            break;
        case 0xD:
            q86_ofnx.ofn.lStructSize = Q86_OFN_SIZE_NT5;
            q86_ofnx.ofn.Flags |= Q86_OFN_EXPLORER;
            break;
        case 0xE:
            q86_ofnx.ofn.Flags |= Q86_EH;
            break;
        case 0xF:
            q86_ofnx.ofn.Flags |= Q86_EH | Q86_OFN_ENABLETEMPLATEHANDLE;
            q86_ofnx.ofn.lpfnHook = q86_hook;
            break;
        default:
            q86_ofnx.ofn.Flags |= Q86_EH | Q86_OFN_SHOWHELP;
            q86_ofnx.ofn.hwndOwner = NULL;
            q86_ofnx.ofn.lpfnHook = q86_hook;
            break;
    }
    guard = q86_kid_start(&q86_ofnx.ofn);
    answer = q86_open_fn(&q86_ofnx.ofn);
    error = GetLastError();
    extended = q86_extended();
    q86_kid_stop(guard, (DWORD) answer, error, extended);
    probe_start("kof");
    probe_str("f", q86_tag);
    probe_hex("fl", q86_ofnx.ofn.Flags);
    q86_text_fields(q86_file, 1);
    probe_end();
}

/* FR_ENABLEHOOK with no hook: in a child, in case the box calls the hook it was not given. */
static void q86_kid_find(void)
{
    HANDLE guard;
    HWND box;
    DWORD error;
    DWORD extended;

    if (q86_find_fn == NULL) {
        q86_missing(q86_tag, "FindTextA");
        return;
    }
    probe_zero(&q86_fr, sizeof(q86_fr));
    q86_copy(q86_what, "ab", sizeof(q86_what));
    q86_fr.lStructSize = sizeof(q86_fr);
    q86_fr.hwndOwner = q86_owner;
    q86_fr.Flags = Q86_FR_DOWN | Q86_FR_ENABLEHOOK;
    q86_fr.lpstrFindWhat = q86_what;
    q86_fr.wFindWhatLen = sizeof(q86_what);
    guard = q86_kid_start(&q86_fr);
    box = q86_find_fn(&q86_fr);
    error = GetLastError();
    extended = q86_extended();
    if (box != NULL) {
        q86_modeless(2000);
    }
    q86_kid_stop(guard, (DWORD) (box != NULL), error, extended);
    if (box != NULL && IsWindow(box)) {
        DestroyWindow(box);
    }
}

static void q86_kid_color(int full_open)
{
    static COLORREF custom[16];
    Q86ChooseColor color;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;
    DWORD index;

    if (q86_color_fn == NULL) {
        q86_missing(q86_tag, "ChooseColorA");
        return;
    }
    for (index = 0; index < 16; index++) {
        custom[index] = RGB(255, 255, 255);
    }
    custom[0] = RGB(255, 0, 0);
    probe_zero(&color, sizeof(color));
    color.lStructSize = sizeof(color);
    color.hwndOwner = q86_owner;
    color.rgbResult = RGB(0, 128, 0);
    color.lpCustColors = custom;
    color.Flags = Q86_CC_RGBINIT | Q86_CC_ENABLEHOOK | (full_open ? Q86_CC_FULLOPEN : 0);
    color.lCustData = (LPARAM) Q86_CUSTOM;
    color.lpfnHook = q86_hook;
    q86_full = 1;
    guard = q86_kid_start(&color);
    answer = q86_color_fn(&color);
    error = GetLastError();
    extended = q86_extended();
    q86_kid_stop(guard, (DWORD) answer, error, extended);
    probe_start("kcc");
    probe_str("f", q86_tag);
    probe_u32("sz", sizeof(color));
    probe_hex("rgb", color.rgbResult);
    probe_hex("fl", color.Flags);
    probe_hex("c0", custom[0]);
    probe_end();
}

static void q86_kid_font(void)
{
    static LOGFONTA font;
    static char style[64];
    Q86ChooseFont choose;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;

    if (q86_font_fn == NULL) {
        q86_missing(q86_tag, "ChooseFontA");
        return;
    }
    probe_zero(&font, sizeof(font));
    font.lfHeight = -11;
    font.lfWeight = FW_NORMAL;
    q86_copy(font.lfFaceName, "MS Sans Serif", sizeof(font.lfFaceName));
    style[0] = '\0';
    probe_zero(&choose, sizeof(choose));
    choose.lStructSize = sizeof(choose);
    choose.hwndOwner = q86_owner;
    choose.lpLogFont = &font;
    choose.Flags = Q86_CF_SCREENFONTS | Q86_CF_ENABLEHOOK | Q86_CF_INITTOLOGFONTSTRUCT |
                   Q86_CF_EFFECTS;
    choose.rgbColors = RGB(0, 0, 0);
    choose.lCustData = (LPARAM) Q86_CUSTOM;
    choose.lpfnHook = q86_hook;
    choose.lpszStyle = style;
    q86_full = 1;
    guard = q86_kid_start(&choose);
    answer = q86_font_fn(&choose);
    error = GetLastError();
    extended = q86_extended();
    q86_kid_stop(guard, (DWORD) answer, error, extended);
    probe_start("kcf");
    probe_str("f", q86_tag);
    probe_u32("sz", sizeof(choose));
    probe_s32("pt", (long) choose.iPointSize);
    probe_hex("rgb", choose.rgbColors);
    probe_hex("ft", choose.nFontType);
    probe_s32("h", font.lfHeight);
    probe_end();
    probe_start("kcf2");
    probe_str("f", q86_tag);
    probe_str("face", font.lfFaceName);
    probe_str("sty", style);
    probe_end();
}

static void q86_kid_print(DWORD role)
{
    Q86PrintDlg print;
    HGLOBAL block = NULL;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;

    if (q86_print_fn == NULL) {
        q86_missing(q86_tag, "PrintDlgA");
        return;
    }
    probe_zero(&print, sizeof(print));
    print.lStructSize = sizeof(print);
    print.hwndOwner = q86_owner;
    print.lCustData = (LPARAM) Q86_CUSTOM;
    q86_full = 1;
    switch (role) {
        case 5:
            /* REGEDIT's own flags (0x5908), its template left out. */
            print.Flags = Q86_PD_ENABLEPRINTHOOK | Q86_PD_SHOWHELP | Q86_PD_RETURNDC |
                          Q86_PD_NOPAGENUMS;
            print.lpfnPrintHook = q86_hook;
            break;
        case 6:
            block = q86_print_template();
            print.Flags = Q86_PD_ENABLEPRINTTEMPLATEHANDLE | Q86_PD_ENABLEPRINTHOOK |
                          Q86_PD_SHOWHELP | Q86_PD_RETURNDC | Q86_PD_NOPAGENUMS;
            print.hPrintTemplate = block;
            print.lpfnPrintHook = q86_hook;
            break;
        case 7:
            print.Flags = Q86_PD_PRINTSETUP | Q86_PD_ENABLESETUPHOOK;
            print.lpfnSetupHook = q86_hook;
            break;
        case 9:
            print.Flags = Q86_PD_RETURNDEFAULT;
            break;
        default:
            print.Flags = Q86_PD_RETURNDEFAULT | Q86_PD_NOWARNING;
            break;
    }
    guard = q86_kid_start(&print);
    answer = q86_print_fn(&print);
    error = GetLastError();
    extended = q86_extended();
    q86_kid_stop(guard, (DWORD) answer, error, extended);
    probe_start("kpd");
    probe_str("f", q86_tag);
    probe_u32("sz", sizeof(print));
    probe_hex("fl", print.Flags);
    probe_set("dm", print.hDevMode);
    probe_set("dn", print.hDevNames);
    probe_set("dc", print.hDC);
    probe_u32("from", print.nFromPage);
    probe_u32("to", print.nToPage);
    probe_u32("cp", print.nCopies);
    probe_end();
    q86_dev_names(print.hDevNames);
    if (print.hDevNames != NULL) {
        GlobalFree(print.hDevNames);
    }
    if (print.hDevMode != NULL) {
        GlobalFree(print.hDevMode);
    }
    if (print.hDC != NULL) {
        DeleteDC(print.hDC);
    }
    if (block != NULL) {
        GlobalFree(block);
    }
}

static void q86_kid_setup(DWORD role)
{
    Q86PageSetup setup;
    HANDLE guard;
    BOOL answer;
    DWORD error;
    DWORD extended;

    if (q86_setup_fn == NULL) {
        q86_missing(q86_tag, "PageSetupDlgA");
        return;
    }
    probe_zero(&setup, sizeof(setup));
    setup.lStructSize = sizeof(setup);
    setup.hwndOwner = q86_owner;
    setup.lCustData = (LPARAM) Q86_CUSTOM;
    setup.rtMargin.left = 750;
    setup.rtMargin.top = 1000;
    setup.rtMargin.right = 750;
    setup.rtMargin.bottom = 1000;
    q86_full = 1;
    if (role == 8) {
        /* NOTEPAD.EXE's units and margins, its template left out. */
        setup.Flags = Q86_PSD_MARGINS | Q86_PSD_INTHOUSANDTHSOFINCHES | Q86_PSD_ENABLEPAGESETUPHOOK;
        setup.lpfnPageSetupHook = q86_hook;
    } else {
        setup.Flags = Q86_PSD_RETURNDEFAULT | Q86_PSD_INTHOUSANDTHSOFINCHES;
    }
    guard = q86_kid_start(&setup);
    answer = q86_setup_fn(&setup);
    error = GetLastError();
    extended = q86_extended();
    q86_kid_stop(guard, (DWORD) answer, error, extended);
    probe_start("kps");
    probe_str("f", q86_tag);
    probe_u32("sz", sizeof(setup));
    probe_hex("fl", setup.Flags);
    probe_set("dm", setup.hDevMode);
    probe_set("dn", setup.hDevNames);
    probe_point("pp", setup.ptPaperSize.x, setup.ptPaperSize.y);
    probe_end();
    probe_start("kps2");
    probe_str("f", q86_tag);
    probe_rect("mg", &setup.rtMargin);
    probe_rect("mm", &setup.rtMinMargin);
    probe_end();
    q86_dev_names(setup.hDevNames);
    if (setup.hDevNames != NULL) {
        GlobalFree(setup.hDevNames);
    }
    if (setup.hDevMode != NULL) {
        GlobalFree(setup.hDevMode);
    }
}

static void q86_kid_main(DWORD role)
{
    static const char digits[] = "0123456789ABCDEF";
    DWORD length = 0;

    q86_kid_role = role;
    q86_kid_tag[length++] = q86_mode_letter;
    if (role >= 16) {
        q86_kid_tag[length++] = digits[(role >> 4) & 0xF];
    }
    q86_kid_tag[length++] = digits[role & 0xF];
    q86_kid_tag[length] = '\0';
    q86_copy(q86_kid_shot, "CD", sizeof(q86_kid_shot));
    q86_kid_shot[2] = (char) (q86_mode_letter - 'a' + 'A');
    q86_copy(q86_kid_shot + 3, q86_kid_tag + 1, sizeof(q86_kid_shot) - 3);
    q86_owner_make();
    q86_reset(q86_kid_tag, q86_kid_shot, 1);
    probe_start("kidgo");
    probe_str("f", q86_tag);
    probe_u32("role", role);
    probe_end();
    switch (role) {
        case 1:
        case 0xC:
        case 0xD:
        case 0xE:
        case 0xF:
        case 0x10:
            q86_kid_file(role);
            break;
        case 0x11:
            q86_kid_find();
            break;
        case 2:
            q86_kid_color(0);
            break;
        case 3:
            q86_kid_color(1);
            break;
        case 4:
            q86_kid_font();
            break;
        case 5:
        case 6:
        case 7:
        case 9:
        case 0xA:
            q86_kid_print(role);
            break;
        case 8:
        case 0xB:
            q86_kid_setup(role);
            break;
        default:
            q86_missing(q86_tag, "role");
            break;
    }
    DestroyWindow(q86_owner);
    q86_pump(100);
    ExitProcess(Q86_KID_CODE | role);
}

/* Starts this program as a child for one box, and waits for it, pumping messages. */
static void q86_kid_spawn(DWORD role)
{
    static const char digits[] = "0123456789ABCDEF";
    static char tag[8];
    char arguments[40];
    PROCESS_INFORMATION process;
    DWORD length = 0;
    DWORD start;
    DWORD code = 0xFFFFFFFFUL;
    DWORD waited = WAIT_TIMEOUT;
    int stopped = 0;

    /* The last phase's time first: its name lives in the buffer about to be rewritten. */
    q86_phase_end();
    tag[length++] = q86_mode_letter;
    if (role >= 16) {
        tag[length++] = digits[(role >> 4) & 0xF];
    }
    tag[length++] = digits[role & 0xF];
    tag[length] = '\0';
    if (q86_late(tag)) {
        return;
    }
    q86_phase(tag);
    lstrcpyA(arguments, q86_mode_word);
    lstrcatA(arguments, " " Q86_KID_WORD " ");
    length = (DWORD) lstrlenA(arguments);
    if (role >= 16) {
        arguments[length++] = digits[(role >> 4) & 0xF];
    }
    arguments[length++] = digits[role & 0xF];
    arguments[length] = '\0';
    probe_start("kid");
    probe_str("f", tag);
    probe_end();
    q86_arm();
    if (!probe_spawn_self(arguments, &process)) {
        DWORD error = GetLastError();

        probe_start("kidend");
        probe_str("f", tag);
        probe_u32("spawned", 0);
        q86_error_value(error);
        probe_end();
        return;
    }
    start = GetTickCount();
    while (GetTickCount() - start < Q86_KID_WAIT_MS) {
        waited = WaitForSingleObject(process.hProcess, 50);
        if (waited == WAIT_OBJECT_0) {
            break;
        }
        q86_pump(0);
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
    q86_pump(200);
}

/* ---- the entries ------------------------------------------------------------------------- */

static void q86_main_mode(void)
{
    q86_file_cases(q86_main_cases, sizeof(q86_main_cases) / sizeof(q86_main_cases[0]));
}

static void q86_tmpl_mode(void)
{
    q86_file_cases(q86_tmpl_cases, sizeof(q86_tmpl_cases) / sizeof(q86_tmpl_cases[0]));
}

static void q86_err_mode(void)
{
    static const DWORD roles[] = {0xC, 0xD, 0xE, 0xF, 0x10};
    DWORD index;

    q86_file_cases(q86_err_cases, sizeof(q86_err_cases) / sizeof(q86_err_cases[0]));
    ShowWindow(q86_owner, SW_HIDE);
    for (index = 0; index < sizeof(roles) / sizeof(roles[0]); index++) {
        q86_kid_spawn(roles[index]);
    }
}

static void q86_find_mode(void)
{
    DWORD index;

    q86_titles_phase();
    for (index = 0; index < sizeof(q86_find_cases) / sizeof(q86_find_cases[0]); index++) {
        q86_find_case(&q86_find_cases[index], index);
    }
    ShowWindow(q86_owner, SW_HIDE);
    q86_kid_spawn(0x11);
}

static void q86_risk_mode(void)
{
    DWORD role;

    ShowWindow(q86_owner, SW_HIDE);
    for (role = 1; role <= 8; role++) {
        q86_kid_spawn(role);
    }
}

static void q86_bare_mode(void)
{
    static const DWORD roles[] = {9, 0xA, 5, 8, 0xB};
    DWORD index;

    q86_file_cases(q86_bare_cases, sizeof(q86_bare_cases) / sizeof(q86_bare_cases[0]));
    ShowWindow(q86_owner, SW_HIDE);
    for (index = 0; index < sizeof(roles) / sizeof(roles[0]); index++) {
        q86_kid_spawn(roles[index]);
    }
}

void w95t_entry(void)
{
    probe_no_fault_box();
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q86_started = GetTickCount();
    q86_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q86_TMPL_WORD)) {
        q86_mode = Q86_MODE_TMPL;
        q86_id = Q86_TMPL_ID;
        q86_mode_word = Q86_TMPL_WORD;
        q86_mode_letter = 't';
    } else if (probe_has_argument(Q86_ERR_WORD)) {
        q86_mode = Q86_MODE_ERR;
        q86_id = Q86_ERR_ID;
        q86_mode_word = Q86_ERR_WORD;
        q86_mode_letter = 'e';
    } else if (probe_has_argument(Q86_FIND_WORD)) {
        q86_mode = Q86_MODE_FIND;
        q86_id = Q86_FIND_ID;
        q86_mode_word = Q86_FIND_WORD;
        q86_mode_letter = 'f';
    } else if (probe_has_argument(Q86_RISK_WORD)) {
        q86_mode = Q86_MODE_RISK;
        q86_id = Q86_RISK_ID;
        q86_mode_word = Q86_RISK_WORD;
        q86_mode_letter = 'r';
    } else if (probe_has_argument(Q86_BARE_WORD)) {
        q86_mode = Q86_MODE_BARE;
        q86_id = Q86_BARE_ID;
        q86_mode_word = Q86_BARE_WORD;
        q86_mode_letter = 'b';
    }
    probe_begin(q86_id);
    q86_bind();
    if (probe_has_argument(Q86_KID_WORD)) {
        q86_kid_main(probe_argument_hex(Q86_KID_WORD));
    }
    probe_in_init(q86_id);
    probe_env("start");
    probe_in_move(639, 240);
    q86_bind_lines();
    probe_check(q86_comdlg != NULL, "comdlg");
    q86_base[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, q86_base);
    q86_fixture_make();
    q86_recent_snapshot();
    q86_docs_snapshot();
    q86_watch("before");
    q86_owner_make();
    switch (q86_mode) {
        case Q86_MODE_TMPL:
            q86_tmpl_mode();
            break;
        case Q86_MODE_ERR:
            q86_err_mode();
            break;
        case Q86_MODE_FIND:
            q86_find_mode();
            break;
        case Q86_MODE_RISK:
            q86_risk_mode();
            break;
        case Q86_MODE_BARE:
            q86_bare_mode();
            break;
        default:
            q86_main_mode();
            break;
    }
    q86_phase("end");
    DestroyWindow(q86_owner);
    q86_pump(100);
    q86_recent_check("end");
    q86_docs_restore("end");
    q86_watch("after");
    q86_fixture_wipe();
    q86_phase_end();
    probe_env("end");
    probe_finish();
}
