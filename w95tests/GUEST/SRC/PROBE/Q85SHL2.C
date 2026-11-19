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
 * SHELL32's calls a Windows 95 desktop, its folder windows and REGEDIT make,
 * beyond Q79SHEX and Q80SHL. Three entries share this program, each with its
 * own trace and every phase announced on a "phase" line:
 *
 *   Q85SHL2 (no mode word), among the programs that change system state:
 *     - recent: SHAddToRecentDocs with SHARD_PATH, called by a child that adds
 *       seven documents one at a time and waits after each, so that the Recent
 *       folder's links and the RecentDocs values are read after every add and
 *       after the child's end; then SHAddToRecentDocs with no document, which
 *       empties the folder and the shell's list; then the folder's files
 *       (bytes, attributes, times) and the key's values are put back as they
 *       were. Windows 95 writes that list to the registry only later (the Shut
 *       Down dialog does it), so without the clear a later Shut Down would
 *       write this probe's documents back;
 *     - bin: SHFileOperationA deleting into the Recycle Bin a file, two files
 *       at once and a folder, and what C:\RECYCLED becomes; then C:\RECYCLED
 *       is removed and the BitBucket keys put back. Only when C:\RECYCLED is
 *       not there to begin with;
 *     - tray: Shell_NotifyIconA and SHAppBarMessage with no tray, then with a
 *       hidden window of this program's own of the tray's class, which
 *       records what each call sends it;
 *     - info: SHGetFileInfoA with every flag on drives, a folder, files of
 *       each kind, a shortcut, missing names, relative names and edge cases;
 *     - csidl: SHGetSpecialFolderLocation and SHGetPathFromIDListA for every
 *       CSIDL, each item's SHGetFileInfoA, the pidls freed through
 *       SHGetMalloc's allocator and through SHFree; the Shell Folders keys
 *       are compared before and after and put back.
 *   Q85RISK (/risky), after every other entry: SHBrowseForFolderA in
 *     REGEDIT's form (BIF_BROWSEFORCOMPUTER under CSIDL_NETWORK) and for
 *     folders, read and shot (BF01, BF02) once up and cancelled; and
 *     RegConnectRegistryA. Each runs in a child of its own, which a timer, a
 *     guard thread and at last this process's TerminateProcess end.
 *   Q85TRAY (/tray), for a copy of the machine whose shell is Explorer: the
 *     tray phase with the real tray (shots TR01 with the icon, TR02 without),
 *     part of info, and csidl.
 *
 * Every SHELL32 call is taken with GetProcAddress, SHFree by its ordinal, so
 * the program starts where SHELL32 lacks them and says what it missed. Icons
 * are traced as CRCs of their pixels drawn into a DIB section, never as
 * pixels; system image list indexes are printed as "sii" for a test to mask.
 * The recent child prints nothing and answers through events and its exit
 * code; the risky children write their own lines while this process waits,
 * and never a verdict.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include "W95X.H"

#define Q85_ID "Q85SHL2"
#define Q85_RISK_ID "Q85RISK"
#define Q85_TRAY_ID "Q85TRAY"
#define Q85_RISKY "/risky"
#define Q85_TRAYED "/tray"
#define Q85_KID "/q85kid"
#define Q85_KID_RECENT 1
#define Q85_KID_BFNET 2
#define Q85_KID_BFDIR 3
#define Q85_KID_RCLOCAL 4
#define Q85_KID_RCNOSUCH 5
#define Q85_KID_RCSELF 6
#define Q85_CODE 0x85000000UL
#define Q85_SENTINEL 0x8585UL
#define Q85_KEPT 0xC0DEC0DEUL
#define Q85_KEPT_INDEX 0x5A5A5A5AL
#define Q85_KEPT_ATTR 0xA5A5A5A5UL
#define Q85_TMP "C:\\W95T\\TMP"
#define Q85_WORK "C:\\W95T\\TMP\\Q85"
#define Q85_BIN "C:\\RECYCLED"
#define Q85_EV_STEP "Q85STEP"
#define Q85_EV_GO "Q85GO"
#define Q85_TEXT 64

/* Past this a phase is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define Q85_LATE_MS 28000
#define Q85_RISK_LATE_MS 30000

#define Q85_STEP_MS 6000
#define Q85_KID_MS 6000
#define Q85_BFNET_MS 10000
#define Q85_BFDIR_MS 8000
#define Q85_RC_MS 4000
#define Q85_TICK_MS 400
#define Q85_TICKS_MAX 15
#define Q85_TIMER 0x85

#define Q85_NOTIFY_CLASS "W95T_Q85N"
#define Q85_OWNER_CLASS "W95T_Q85O"
#define Q85_TRAY_CLASS "Shell_TrayWnd"
#define Q85_NI_CALLBACK (WM_USER + 0x85)
#define Q85_AB_CALLBACK (WM_USER + 0x86)
#define Q85_NI_ID 0x85

/* The icon and screen cell, and the colours icons are drawn over. */
#define Q85_CELL 48
#define Q85_TEAL RGB(0, 128, 128)
#define Q85_WHITE RGB(255, 255, 255)

/* ---- Windows 95's shell names, which the 1994 headers predate --------------- */

#ifndef SHGFI_ICON
#define SHGFI_LARGEICON 0x00000000
#define SHGFI_SMALLICON 0x00000001
#define SHGFI_OPENICON 0x00000002
#define SHGFI_SHELLICONSIZE 0x00000004
#define SHGFI_PIDL 0x00000008
#define SHGFI_USEFILEATTRIBUTES 0x00000010
#define SHGFI_ICON 0x00000100
#define SHGFI_DISPLAYNAME 0x00000200
#define SHGFI_TYPENAME 0x00000400
#define SHGFI_ATTRIBUTES 0x00000800
#define SHGFI_ICONLOCATION 0x00001000
#define SHGFI_EXETYPE 0x00002000
#define SHGFI_SYSICONINDEX 0x00004000
#define SHGFI_LINKOVERLAY 0x00008000
#define SHGFI_SELECTED 0x00010000
#endif
#ifndef NIM_ADD
#define NIM_ADD 0x00000000
#define NIM_MODIFY 0x00000001
#define NIM_DELETE 0x00000002
#define NIF_MESSAGE 0x00000001
#define NIF_ICON 0x00000002
#define NIF_TIP 0x00000004
#endif
#ifndef ABM_NEW
#define ABM_NEW 0x00000000
#define ABM_REMOVE 0x00000001
#define ABM_QUERYPOS 0x00000002
#define ABM_SETPOS 0x00000003
#define ABM_GETSTATE 0x00000004
#define ABM_GETTASKBARPOS 0x00000005
#define ABM_ACTIVATE 0x00000006
#define ABM_GETAUTOHIDEBAR 0x00000007
#define ABM_SETAUTOHIDEBAR 0x00000008
#define ABM_WINDOWPOSCHANGED 0x00000009
#define ABE_LEFT 0
#define ABE_TOP 1
#define ABE_RIGHT 2
#define ABE_BOTTOM 3
#endif
#ifndef FO_DELETE
#define FO_MOVE 0x0001
#define FO_COPY 0x0002
#define FO_DELETE 0x0003
#define FO_RENAME 0x0004
#define FOF_SILENT 0x0004
#define FOF_NOCONFIRMATION 0x0010
#define FOF_ALLOWUNDO 0x0040
#endif
#ifndef SHARD_PIDL
#define SHARD_PIDL 0x00000001
#define SHARD_PATH 0x00000002
#endif
#ifndef BIF_RETURNONLYFSDIRS
#define BIF_RETURNONLYFSDIRS 0x0001
#define BIF_BROWSEFORCOMPUTER 0x1000
#define BFFM_INITIALIZED 1
#define BFFM_SELCHANGED 2
#endif
#ifndef CSIDL_RECENT
#define CSIDL_RECENT 0x0008
#define CSIDL_NETWORK 0x0012
#endif

/* COMCTL32's tree view, as Windows 95's browse dialog holds one. */
#define Q85_TVM_GETCOUNT 0x1105
#define Q85_TVM_GETNEXTITEM 0x110A
#define Q85_TVM_GETITEMA 0x110C
#define Q85_TVGN_ROOT 0
#define Q85_TVGN_NEXT 1
#define Q85_TVGN_CHILD 4
#define Q85_TVGN_CARET 9
#define Q85_TVIF_ALL 0x007B

/* SHFILEOPSTRUCTA is byte-packed in Windows 95's SHELL32: its WORD of flags is
 * followed at once by fAnyOperationsAborted (offset 18), so it is built as
 * bytes rather than declared. */
#define Q85_OP_SIZE 30
#define Q85_OP_FUNC 4
#define Q85_OP_FROM 8
#define Q85_OP_TO 12
#define Q85_OP_FLAGS 16
#define Q85_OP_ABORTED 18
#define Q85_OP_MAPPINGS 22
#define Q85_OP_TITLE 26

typedef struct Q85FileInfo
{
    HICON hIcon;
    int iIcon;
    DWORD dwAttributes;
    char szDisplayName[MAX_PATH];
    char szTypeName[80];
} Q85FileInfo;

typedef struct Q85NotifyData
{
    DWORD cbSize;
    HWND hWnd;
    UINT uID;
    UINT uFlags;
    UINT uCallbackMessage;
    HICON hIcon;
    char szTip[64];
} Q85NotifyData;

typedef struct Q85AppBar
{
    DWORD cbSize;
    HWND hWnd;
    UINT uCallbackMessage;
    UINT uEdge;
    RECT rc;
    LPARAM lParam;
} Q85AppBar;

typedef int(CALLBACK *Q85BrowseCallback)(HWND window, UINT message, LPARAM lparam, LPARAM data);

typedef struct Q85BrowseInfo
{
    HWND hwndOwner;
    const void *pidlRoot;
    char *pszDisplayName;
    const char *lpszTitle;
    UINT ulFlags;
    Q85BrowseCallback lpfn;
    LPARAM lParam;
    int iImage;
} Q85BrowseInfo;

typedef struct Q85TvItem
{
    UINT mask;
    LPARAM hItem;
    UINT state;
    UINT stateMask;
    char *pszText;
    int cchTextMax;
    int iImage;
    int iSelectedImage;
    int cChildren;
    LPARAM lParam;
} Q85TvItem;

/* The shell's IMalloc, as its vtable is laid out. */
typedef struct Q85MallocVtbl
{
    LONG(WINAPI *QueryInterface)(void *self, const void *iid, void **out);
    ULONG(WINAPI *AddRef)(void *self);
    ULONG(WINAPI *Release)(void *self);
    void *(WINAPI *Alloc)(void *self, ULONG size);
    void *(WINAPI *Realloc)(void *self, void *block, ULONG size);
    void(WINAPI *Free)(void *self, void *block);
    ULONG(WINAPI *GetSize)(void *self, void *block);
    int(WINAPI *DidAlloc)(void *self, void *block);
    void(WINAPI *HeapMinimize)(void *self);
} Q85MallocVtbl;

typedef struct Q85Malloc
{
    const Q85MallocVtbl *vtbl;
} Q85Malloc;

typedef DWORD(WINAPI *Q85GetFileInfo)(LPCSTR path, DWORD attributes, Q85FileInfo *info, UINT size,
                                      UINT flags);
typedef LONG(WINAPI *Q85SpecialFolder)(HWND owner, int folder, void **pidl);
typedef BOOL(WINAPI *Q85PathFromList)(const void *pidl, LPSTR path);
typedef LONG(WINAPI *Q85GetMalloc)(Q85Malloc **allocator);
typedef void(WINAPI *Q85Free)(void *block);
typedef BOOL(WINAPI *Q85NotifyIcon)(DWORD message, Q85NotifyData *data);
typedef UINT(WINAPI *Q85AppBarMessage)(DWORD message, Q85AppBar *data);
typedef void(WINAPI *Q85AddRecent)(UINT flags, LPCVOID item);
typedef int(WINAPI *Q85FileOperation)(void *operation);
typedef void *(WINAPI *Q85Browse)(Q85BrowseInfo *info);
typedef LONG(WINAPI *Q85Connect)(LPCSTR machine, HKEY root, HKEY *result);
typedef int(WINAPI *Q85ImageCount)(DWORD list);
typedef BOOL(WINAPI *Q85ImageSize)(DWORD list, int *cx, int *cy);
typedef BOOL(WINAPI *Q85Unregister)(LPCSTR name, HINSTANCE instance);

typedef struct Q85Bind
{
    FARPROC *slot;
    const char *name;
    WORD ordinal;
    const char *label;
} Q85Bind;

typedef struct Q85Case
{
    const char *tag;
    UINT flags;
} Q85Case;

typedef struct Q85Target
{
    const char *tag;
    DWORD path;
    DWORD attributes;
    UINT extra;
    DWORD set;
} Q85Target;

/* A value's data, with room after it for a terminator the registry may not write. */
#define Q85_DATA 384

typedef struct Q85Value
{
    char name[Q85_TEXT];
    DWORD type;
    DWORD size;
    BYTE data[Q85_DATA + 4];
} Q85Value;

typedef struct Q85Key
{
    const char *tag;
    HKEY root;
    const char *path;
    int saved;
    int existed;
    int complete;
    DWORD count;
    Q85Value values[32];
} Q85Key;

typedef struct Q85Saved
{
    char name[MAX_PATH];
    DWORD attributes;
    FILETIME made;
    FILETIME used;
    FILETIME written;
    DWORD size;
    BYTE data[4096];
} Q85Saved;

typedef struct Q85Fake
{
    HWND from;
    DWORD kind;
    DWORD size;
    DWORD bytes;
    BYTE data[96];
} Q85Fake;

typedef struct Q85Seek
{
    HWND found;
    HWND skip;
} Q85Seek;

/* ---- paths ---------------------------------------------------------------- */

#define Q85_P_TXT 0
#define Q85_P_BMP 1
#define Q85_P_BAT 2
#define Q85_P_UNK 3
#define Q85_P_NOEXT 4
#define Q85_P_MISS 5
#define Q85_P_MISSD 6
#define Q85_P_MISSX 7
#define Q85_P_EXE 8
#define Q85_P_LNK 9
#define Q85_P_DLL 10
#define Q85_P_HLP 11
#define Q85_P_COM 12
#define Q85_P_SELF 13
#define Q85_P_CON 14
#define Q85_P_DEL1 15
#define Q85_P_DEL2 16
#define Q85_P_DELL 17
#define Q85_P_DIR 18
#define Q85_P_INNER 19
#define Q85_P_CD 20
#define Q85_P_C 21
#define Q85_P_WIN 22
#define Q85_P_REL 23
#define Q85_PATHS 24

/* The keys put back afterwards, by slot. */
#define Q85_K_RECENT 0
#define Q85_K_BBLM 1
#define Q85_K_BBCU 2
#define Q85_K_SFCU 3
#define Q85_K_USCU 4
#define Q85_K_SFLM 5
#define Q85_K_USLM 6
#define Q85_K_RDLM 7
#define Q85_KEYS 8

#define Q85_EXPLORER "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer"

/* ---- tables -------------------------------------------------------------------- */

static Q85GetFileInfo q85_get_info;
static Q85SpecialFolder q85_special;
static Q85PathFromList q85_path_of;
static Q85GetMalloc q85_get_malloc;
static Q85Free q85_shfree;
static Q85NotifyIcon q85_notify;
static Q85AppBarMessage q85_appbar;
static Q85AddRecent q85_add_recent;
static Q85FileOperation q85_file_op;
static Q85Browse q85_browse;
static Q85ImageCount q85_image_count;
static Q85ImageSize q85_image_size;

/* SHELL32 as Windows 95 numbers it; SHFree has no name there. */
static const Q85Bind q85_binds[10] = {
    {(FARPROC *) &q85_get_info, "SHGetFileInfoA", 218, "SHGetFileInfoA"},
    {(FARPROC *) &q85_special, "SHGetSpecialFolderLocation", 223, "SHGetSpecialFolderLoc"},
    {(FARPROC *) &q85_path_of, "SHGetPathFromIDListA", 222, "SHGetPathFromIDListA"},
    {(FARPROC *) &q85_get_malloc, "SHGetMalloc", 220, "SHGetMalloc"},
    {(FARPROC *) &q85_shfree, NULL, 195, "#195"},
    {(FARPROC *) &q85_notify, "Shell_NotifyIconA", 250, "Shell_NotifyIconA"},
    {(FARPROC *) &q85_appbar, "SHAppBarMessage", 207, "SHAppBarMessage"},
    {(FARPROC *) &q85_add_recent, "SHAddToRecentDocs", 206, "SHAddToRecentDocs"},
    {(FARPROC *) &q85_file_op, "SHFileOperationA", 212, "SHFileOperationA"},
    {(FARPROC *) &q85_browse, "SHBrowseForFolderA", 209, "SHBrowseForFolderA"},
};

/* Every flag of SHGetFileInfoA, one call each. Sets: 1 the first four and
 * "xl", 2 the first two. */
static const Q85Case q85_cases[14] = {
    {"inf", SHGFI_DISPLAYNAME | SHGFI_TYPENAME | SHGFI_ATTRIBUTES},
    {"il", SHGFI_ICON},
    {"is", SHGFI_ICON | SHGFI_SMALLICON},
    {"loc", SHGFI_ICONLOCATION},
    {"io", SHGFI_ICON | SHGFI_OPENICON},
    {"ios", SHGFI_ICON | SHGFI_OPENICON | SHGFI_SMALLICON},
    {"ik", SHGFI_ICON | SHGFI_LINKOVERLAY},
    {"ie", SHGFI_ICON | SHGFI_SELECTED},
    {"iz", SHGFI_ICON | SHGFI_SHELLICONSIZE},
    {"izs", SHGFI_ICON | SHGFI_SMALLICON | SHGFI_SHELLICONSIZE},
    {"xl", SHGFI_SYSICONINDEX},
    {"xs", SHGFI_SYSICONINDEX | SHGFI_SMALLICON},
    {"xo", SHGFI_SYSICONINDEX | SHGFI_OPENICON},
    {"exe", SHGFI_EXETYPE},
};

/* What info asks about, in Q85SHL2: set 0 every case, 1 inf/il/is/loc/xl, 2 inf/il. */
static const Q85Target q85_targets[17] = {
    {"c", Q85_P_C, 0, 0, 0},
    {"cd", Q85_P_CD, 0, 0, 0},
    {"win", Q85_P_WIN, 0, 0, 0},
    {"exe", Q85_P_EXE, 0, 0, 0},
    {"txt", Q85_P_TXT, 0, 0, 0},
    {"lnk", Q85_P_LNK, 0, 0, 0},
    {"bmp", Q85_P_BMP, 0, 0, 0},
    {"dll", Q85_P_DLL, 0, 0, 0},
    {"bat", Q85_P_BAT, 0, 0, 0},
    {"unk", Q85_P_UNK, 0, 0, 0},
    {"miss", Q85_P_MISS, 0, 0, 2},
    {"missu", Q85_P_MISS, FILE_ATTRIBUTE_NORMAL, SHGFI_USEFILEATTRIBUTES, 0},
    {"missd", Q85_P_MISSD, FILE_ATTRIBUTE_DIRECTORY, SHGFI_USEFILEATTRIBUTES, 1},
    {"missx", Q85_P_MISSX, FILE_ATTRIBUTE_NORMAL, SHGFI_USEFILEATTRIBUTES, 1},
    {"txtd", Q85_P_TXT, FILE_ATTRIBUTE_DIRECTORY, SHGFI_USEFILEATTRIBUTES, 2},
    {"dsys", Q85_P_MISSD, FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_SYSTEM,
     SHGFI_USEFILEATTRIBUTES, 2},
    {"rel", Q85_P_REL, 0, 0, 2},
};

/* What info asks about in Q85TRAY, all with set 1. */
static const Q85Target q85_tray_targets[6] = {
    {"c", Q85_P_C, 0, 0, 1},
    {"win", Q85_P_WIN, 0, 0, 1},
    {"exe", Q85_P_EXE, 0, 0, 1},
    {"txt", Q85_P_TXT, 0, 0, 1},
    {"lnk", Q85_P_LNK, 0, 0, 1},
    {"missu", Q85_P_MISS, FILE_ATTRIBUTE_NORMAL, SHGFI_USEFILEATTRIBUTES, 1},
};

/* SHGFI_EXETYPE alone, on each kind of program. */
static const Q85Target q85_exe_targets[5] = {
    {"hlp", Q85_P_HLP, 0, 0, 3},
    {"com", Q85_P_COM, 0, 0, 3},
    {"self", Q85_P_SELF, 0, 0, 3},
    {"con", Q85_P_CON, 0, 0, 3},
    {"noex", Q85_P_NOEXT, 0, 0, 3},
};

/* Every CSIDL Windows 95 might know, two it does not, and the network last. */
static const BYTE q85_csidls[24] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
                                    0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
                                    0x10, 0x11, 0x13, 0x14, 0x15, 0x16, 0x40, 0x12};

/* The documents the recent child adds, in order, by path slot. */
static const DWORD q85_docs[7] = {Q85_P_TXT,   Q85_P_BMP, Q85_P_TXT, Q85_P_NOEXT,
                                  Q85_P_UNK,   Q85_P_EXE, Q85_P_MISS};
static const char *const q85_doc_tags[7] = {"txt", "bmp", "txt2", "noext", "unk", "exe", "miss"};

/* A 2x2 24-bit bitmap of this probe's own. */
static const BYTE q85_bitmap[70] = {
    0x42, 0x4D, 0x46, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x36, 0x00, 0x00, 0x00,
    0x28, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x00,
    0x18, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x13, 0x0B, 0x00, 0x00,
    0x13, 0x0B, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0x00,
    0x00, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0xFF, 0x00, 0x00};

/* ---- state --------------------------------------------------------------------- */

static const char *q85_id = Q85_ID;
static HINSTANCE q85_instance;
static HMODULE q85_shell;
static HMODULE q85_comctl;
static DWORD q85_started;
static const char *q85_phase_name;
static DWORD q85_phase_start;
static char q85_text[Q85_TEXT];
static char q85_name[Q85_TEXT];
static char q85_paths[Q85_PATHS][MAX_PATH];
static char q85_cd_letter;
static int q85_tmp_made;
static char q85_csidl_tag[8];

static DWORD q85_lists[4];
static DWORD q85_list_count;

static HDC q85_cell_dc;
static HBITMAP q85_cell_dib;
static HGDIOBJ q85_cell_old;
static BYTE *q85_cell_bits;

static Q85Key q85_keys[Q85_KEYS];
static Q85Value q85_now;
static BYTE q85_seen[64];
static char q85_names[64][Q85_TEXT];

static char q85_recent[MAX_PATH];
static Q85Saved q85_saved[16];
static DWORD q85_saved_count;
static int q85_saved_complete;
static char q85_file_path[MAX_PATH];
static WIN32_FIND_DATAA q85_find;
static BYTE q85_buffer[4096];

static char q85_tree_path[3][MAX_PATH];
static char q85_tree_item[3][MAX_PATH];
static WIN32_FIND_DATAA q85_tree_find[3];

static HWND q85_notify_window;
static HICON q85_icon_a;
static HICON q85_icon_b;
static UINT q85_callbacks[8];
static WPARAM q85_callback_codes[8];
static DWORD q85_callback_count;
static HWND q85_tray;
static Q85Fake q85_fakes[4];
static DWORD q85_fake_count;
static DWORD q85_fake_answer;

static volatile LONG q85_watch_stop;
static HWND q85_watch_windows[8];
static char q85_watch_titles[8][25];
static DWORD q85_watch_rounds[8];
static volatile DWORD q85_watch_count;
static const char *q85_watch_case;
static const char *q85_watch_during[8];

static volatile LONG q85_guard_stop;
static volatile DWORD q85_guard_until;
static volatile LONG q85_guard_posts;

static HWND q85_bf_owner;
static HWND q85_bf_dialog;
static const char *q85_bf_tag;
static const char *q85_bf_shot;
static int q85_bf_done;
static int q85_bf_in_tick;
static DWORD q85_bf_ticks;
static DWORD q85_bf_init_tick;
static char q85_bf_order[24];
static DWORD q85_bf_order_count;
static DWORD q85_bf_selections;
static char q85_bf_selected[MAX_PATH];
static HWND q85_bf_boxes[4];
static DWORD q85_bf_box_rounds[4];
static DWORD q85_bf_box_count;

/* ---- helpers --------------------------------------------------------------------- */

static void q85_arm(void)
{
    SetLastError(Q85_SENTINEL);
}

static void q85_err(const char *key, DWORD error)
{
    if (error == Q85_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static void q85_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

/* Half-seconds, rounded, so that a clock's grid does not show. */
static DWORD q85_bucket(DWORD ms)
{
    return (ms + 250) / 500;
}

/* Tenths of a second, rounded. */
static DWORD q85_tenths(DWORD ms)
{
    return (ms + 50) / 100;
}

static void q85_phase_end(void)
{
    if (q85_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", q85_phase_name);
    probe_u32("el", q85_bucket(GetTickCount() - q85_phase_start));
    probe_end();
    q85_phase_name = NULL;
}

static void q85_phase(const char *name)
{
    q85_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    q85_phase_name = name;
    q85_phase_start = GetTickCount();
}

static int q85_too_late(const char *phase, DWORD limit)
{
    if (GetTickCount() - q85_started < limit) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static void q85_pump(DWORD ms)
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

static int q85_ours(HWND window)
{
    DWORD pid = 0;

    if (window == NULL) {
        return 0;
    }
    GetWindowThreadProcessId(window, &pid);
    return pid == GetCurrentProcessId();
}

static DWORD q85_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

/* @p from into @p to, which holds @p cap bytes, always terminated. */
static void q85_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static void q85_join(char *to, const char *directory, const char *name)
{
    DWORD length;

    q85_copy(to, directory, MAX_PATH);
    length = q85_length(to);
    if (length > 0 && to[length - 1] != '\\' && length + 1 < MAX_PATH) {
        to[length] = '\\';
        to[length + 1] = '\0';
    }
    length = q85_length(to);
    q85_copy(to + length, name, MAX_PATH - length);
}

static int q85_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

static int q85_dots(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

/* A text in up to three 24-character fields, with its whole length. */
static void q85_fields(const char *text)
{
    char piece[25];
    DWORD length = q85_length(text);
    DWORD field;
    DWORD at;
    static const char *const keys[3] = {"t0", "t1", "t2"};

    probe_u32("n", length);
    for (field = 0; field < 3; field++) {
        if (field != 0 && field * 24 >= length) {
            break;
        }
        for (at = 0; at < 24 && field * 24 + at < length; at++) {
            piece[at] = text[field * 24 + at];
        }
        piece[at] = '\0';
        probe_str(keys[field], at != 0 ? piece : "-");
    }
}

static void q85_text_line(const char *tag, const char *f, const char *c, const char *text)
{
    probe_start(tag);
    probe_str("f", f);
    if (c != NULL) {
        probe_str("c", c);
    }
    q85_fields(text);
    probe_end();
}

/* "k" when @p value is still @p kept, "0" when null, "s" when set. */
static void q85_kos(const char *key, DWORD value, DWORD kept)
{
    probe_str(key, value == kept ? "k" : value == 0 ? "0" : "s");
}

static void q85_put32(BYTE *to, DWORD value)
{
    to[0] = (BYTE) (value & 0xFF);
    to[1] = (BYTE) ((value >> 8) & 0xFF);
    to[2] = (BYTE) ((value >> 16) & 0xFF);
    to[3] = (BYTE) ((value >> 24) & 0xFF);
}

static DWORD q85_get32(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8) | ((DWORD) from[2] << 16) |
           ((DWORD) from[3] << 24);
}

static DWORD q85_get16(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8);
}

static void q85_copy_bytes(void *to, const void *from, DWORD size)
{
    DWORD index;

    for (index = 0; index < size; index++) {
        ((BYTE *) to)[index] = ((const BYTE *) from)[index];
    }
}

static int q85_same_bytes(const BYTE *a, const BYTE *b, DWORD size)
{
    DWORD index;

    for (index = 0; index < size; index++) {
        if (a[index] != b[index]) {
            return 0;
        }
    }
    return 1;
}

static int q85_same_time(const FILETIME *a, const FILETIME *b)
{
    return a->dwLowDateTime == b->dwLowDateTime && a->dwHighDateTime == b->dwHighDateTime;
}

/* Rows of four DWORDs, @p limit bytes at most; a partial last word as "b". */
static void q85_hex_rows(const char *tag, const char *f, const BYTE *data, DWORD size,
                         DWORD limit)
{
    static const char *const keys[4] = {"d0", "d1", "d2", "d3"};
    DWORD offset;
    DWORD at;

    for (offset = 0; offset < size && offset < limit; offset += 16) {
        probe_start(tag);
        probe_str("f", f);
        probe_u32("o", offset);
        for (at = 0; at < 16 && offset + at + 4 <= size; at += 4) {
            probe_hex(keys[at / 4], q85_get32(data + offset + at));
        }
        if (at < 16 && offset + at < size) {
            DWORD rest = size - offset - at;
            DWORD tail = 0;
            DWORD index;

            for (index = 0; index < rest; index++) {
                tail |= (DWORD) data[offset + at + index] << (8 * index);
            }
            probe_hex("b", tail);
        }
        probe_end();
    }
}

static DWORD q85_read_file(const char *path, BYTE *to, DWORD cap)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD got = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    if (!ReadFile(file, to, cap, &got, NULL)) {
        got = 0;
    }
    CloseHandle(file);
    return got;
}

static int q85_write_file(const char *path, const void *data, DWORD size)
{
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                              NULL);
    DWORD written = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    WriteFile(file, data, size, &written, NULL);
    CloseHandle(file);
    return written == size;
}

/* Removes @p dir, what it holds and its folders' contents, two levels deep. */
static DWORD q85_remove_tree(const char *dir, DWORD depth)
{
    HANDLE search;
    DWORD removed = 0;

    if (depth >= 3) {
        return 0;
    }
    q85_join(q85_tree_path[depth], dir, "*.*");
    search = FindFirstFileA(q85_tree_path[depth], &q85_tree_find[depth]);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (q85_dots(q85_tree_find[depth].cFileName)) {
                continue;
            }
            q85_join(q85_tree_item[depth], dir, q85_tree_find[depth].cFileName);
            if (q85_tree_find[depth].dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                removed += q85_remove_tree(q85_tree_item[depth], depth + 1);
            } else {
                SetFileAttributesA(q85_tree_item[depth], FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileA(q85_tree_item[depth])) {
                    removed++;
                }
            }
        } while (FindNextFileA(search, &q85_tree_find[depth]));
        FindClose(search);
    }
    SetFileAttributesA(dir, FILE_ATTRIBUTE_NORMAL);
    if (RemoveDirectoryA(dir)) {
        removed++;
    }
    return removed;
}

/* ---- the paths and the work folder --------------------------------------------- */

static void q85_paths_build(void)
{
    char windows[MAX_PATH];
    char system[MAX_PATH];
    char self[MAX_PATH];
    DWORD length;
    char letter;

    windows[0] = '\0';
    system[0] = '\0';
    self[0] = '\0';
    GetWindowsDirectoryA(windows, MAX_PATH);
    GetSystemDirectoryA(system, MAX_PATH);
    GetModuleFileNameA(NULL, self, MAX_PATH);
    q85_join(q85_paths[Q85_P_TXT], Q85_WORK, "Q85DOC.TXT");
    q85_join(q85_paths[Q85_P_BMP], Q85_WORK, "Q85PIC.BMP");
    q85_join(q85_paths[Q85_P_BAT], Q85_WORK, "Q85RUN.BAT");
    q85_join(q85_paths[Q85_P_UNK], Q85_WORK, "Q85 Unknown File.q85");
    q85_join(q85_paths[Q85_P_NOEXT], Q85_WORK, "Q85NOEXT");
    q85_join(q85_paths[Q85_P_MISS], Q85_WORK, "NOSUCH.TXT");
    q85_join(q85_paths[Q85_P_MISSD], Q85_WORK, "NOSUCHDIR");
    q85_join(q85_paths[Q85_P_MISSX], Q85_WORK, "NOSUCH.EXE");
    q85_join(q85_paths[Q85_P_EXE], windows, "NOTEPAD.EXE");
    q85_join(q85_paths[Q85_P_LNK], windows, "Start Menu\\Programs\\Accessories\\Notepad.lnk");
    q85_join(q85_paths[Q85_P_DLL], system, "KERNEL32.DLL");
    q85_join(q85_paths[Q85_P_HLP], windows, "WINHELP.EXE");
    q85_copy(q85_paths[Q85_P_COM], "C:\\COMMAND.COM", MAX_PATH);
    q85_copy(q85_paths[Q85_P_SELF], self, MAX_PATH);
    length = q85_length(self);
    while (length > 0 && self[length - 1] != '\\') {
        length--;
    }
    self[length] = '\0';
    q85_join(q85_paths[Q85_P_CON], self, "TSTRUN.EXE");
    q85_join(q85_paths[Q85_P_DEL1], Q85_WORK, "Q85DEL.TXT");
    q85_join(q85_paths[Q85_P_DEL2], Q85_WORK, "Q85DEL2.TXT");
    q85_join(q85_paths[Q85_P_DELL], Q85_WORK, "Q85 Deleted Long.txt");
    q85_join(q85_paths[Q85_P_DIR], Q85_WORK, "Q85DIR");
    q85_join(q85_paths[Q85_P_INNER], q85_paths[Q85_P_DIR], "INNER.TXT");
    q85_copy(q85_paths[Q85_P_C], "C:\\", MAX_PATH);
    q85_copy(q85_paths[Q85_P_WIN], windows, MAX_PATH);
    q85_copy(q85_paths[Q85_P_REL], "Q85DOC.TXT", MAX_PATH);
    q85_cd_letter = '\0';
    for (letter = 'C'; letter <= 'Z' && q85_cd_letter == '\0'; letter++) {
        char root[4];

        root[0] = letter;
        root[1] = ':';
        root[2] = '\\';
        root[3] = '\0';
        if (GetDriveTypeA(root) == DRIVE_CDROM) {
            q85_cd_letter = letter;
        }
    }
    q85_paths[Q85_P_CD][0] = q85_cd_letter;
    q85_paths[Q85_P_CD][1] = ':';
    q85_paths[Q85_P_CD][2] = '\\';
    q85_paths[Q85_P_CD][3] = '\0';
}

static int q85_make(DWORD slot, const char *text)
{
    return q85_write_file(q85_paths[slot], text, q85_length(text));
}

static void q85_setup(void)
{
    DWORD made = 0;
    DWORD work;
    DWORD link;
    DWORD console;

    q85_phase("setup");
    q85_tmp_made = !q85_exists(Q85_TMP);
    CreateDirectoryA(Q85_TMP, NULL);
    /* Whatever a run that ended early left. */
    if (q85_exists(Q85_WORK)) {
        q85_remove_tree(Q85_WORK, 0);
    }
    CreateDirectoryA(Q85_WORK, NULL);
    CreateDirectoryA(q85_paths[Q85_P_DIR], NULL);
    made += (DWORD) q85_make(Q85_P_TXT, "Q85 text\r\n");
    made += (DWORD) q85_write_file(q85_paths[Q85_P_BMP], q85_bitmap, sizeof(q85_bitmap));
    made += (DWORD) q85_make(Q85_P_BAT, "@echo off\r\nrem Q85\r\n");
    made += (DWORD) q85_make(Q85_P_UNK, "q85\r\n");
    made += (DWORD) q85_make(Q85_P_NOEXT, "q85\r\n");
    made += (DWORD) q85_make(Q85_P_DEL1, "Q85 delete 1\r\n");
    made += (DWORD) q85_make(Q85_P_DEL2, "Q85 delete 2\r\n");
    made += (DWORD) q85_make(Q85_P_DELL, "Q85 delete long\r\n");
    made += (DWORD) q85_make(Q85_P_INNER, "Q85 inner\r\n");
    work = (DWORD) q85_exists(Q85_WORK);
    link = (DWORD) q85_exists(q85_paths[Q85_P_LNK]);
    console = (DWORD) q85_exists(q85_paths[Q85_P_CON]);
    probe_start("setup");
    probe_u32("tmp", (DWORD) q85_tmp_made);
    probe_u32("work", work);
    probe_u32("files", made);
    probe_str("cd", q85_cd_letter != '\0' ? q85_paths[Q85_P_CD] : "none");
    probe_u32("lnk", link);
    probe_u32("con", console);
    probe_end();
}

static void q85_cleanup(void)
{
    DWORD work;
    DWORD tmp;

    q85_phase("cleanup");
    q85_remove_tree(Q85_WORK, 0);
    if (q85_tmp_made) {
        RemoveDirectoryA(Q85_TMP);
    }
    work = (DWORD) !q85_exists(Q85_WORK);
    tmp = (DWORD) (q85_tmp_made ? !q85_exists(Q85_TMP) : 2);
    probe_start("cleanup");
    probe_u32("work", work);
    probe_u32("tmp", tmp);
    probe_end();
    probe_check(work == 1 && tmp != 0, "cleanup");
}

/* ---- binding ----------------------------------------------------------------------- */

static void q85_bind(int quiet)
{
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";
    DWORD index;

    q85_shell = LoadLibraryA("SHELL32.DLL");
    for (index = 0; index < 10; index++) {
        const Q85Bind *bind = &q85_binds[index];
        FARPROC by_name = NULL;
        FARPROC by_ordinal = NULL;

        if (q85_shell != NULL) {
            if (bind->name != NULL) {
                by_name = GetProcAddress(q85_shell, bind->name);
            }
            by_ordinal = GetProcAddress(q85_shell, (LPCSTR) (DWORD) bind->ordinal);
        }
        *bind->slot = by_name != NULL ? by_name : by_ordinal;
        if (*bind->slot != NULL) {
            found++;
        } else {
            if (missing == 0) {
                first = bind->label;
            }
            missing++;
        }
        if (!quiet) {
            probe_start("ord");
            probe_str("n", bind->label);
            probe_u32("o", bind->ordinal);
            if (bind->name != NULL) {
                probe_str("byn", by_name != NULL ? "s" : "0");
            } else {
                probe_str("byn", "-");
            }
            probe_str("byo", by_ordinal != NULL ? "s" : "0");
            probe_u32("same", (DWORD) (by_name != NULL && by_name == by_ordinal));
            probe_end();
        }
    }
    q85_comctl = GetModuleHandleA("COMCTL32.DLL");
    if (q85_comctl != NULL) {
        q85_image_count = (Q85ImageCount) GetProcAddress(q85_comctl, "ImageList_GetImageCount");
        q85_image_size = (Q85ImageSize) GetProcAddress(q85_comctl, "ImageList_GetIconSize");
    }
    if (!quiet) {
        probe_start("bind");
        probe_str("shell", q85_shell != NULL ? "s" : "0");
        probe_str("comctl", q85_comctl != NULL ? "s" : "0");
        probe_u32("found", found);
        probe_u32("miss", missing);
        probe_str("first", first);
        probe_end();
    }
}

/* ---- keys saved and put back ----------------------------------------------------- */

static DWORD q85_value_find(const Q85Key *key, const char *name)
{
    DWORD index;

    for (index = 0; index < key->count; index++) {
        if (lstrcmpiA(key->values[index].name, name) == 0) {
            return index;
        }
    }
    return 0xFFFFFFFFUL;
}

static DWORD q85_value_crc(const Q85Value *value, DWORD crc)
{
    crc = probe_crc32(crc, value->name, q85_length(value->name));
    crc = probe_crc32(crc, &value->type, sizeof(value->type));
    return probe_crc32(crc, value->data, value->size < Q85_DATA ? value->size : Q85_DATA);
}

static void q85_key_save(DWORD slot, const char *tag, HKEY root, const char *path)
{
    Q85Key *key = &q85_keys[slot];
    HKEY handle = NULL;
    LONG opened = RegOpenKeyExA(root, path, 0, KEY_READ, &handle);
    DWORD crc = 0;
    DWORD index;

    key->tag = tag;
    key->root = root;
    key->path = path;
    key->saved = 1;
    key->existed = opened == ERROR_SUCCESS;
    key->complete = 1;
    key->count = 0;
    if (key->existed) {
        for (index = 0; index < 64; index++) {
            DWORD name_size = sizeof(q85_now.name);
            DWORD data_size = Q85_DATA;
            LONG answer;

            probe_zero(&q85_now, sizeof(q85_now));
            answer = RegEnumValueA(handle, index, q85_now.name, &name_size, NULL, &q85_now.type,
                                   q85_now.data, &data_size);
            if (answer == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (answer != ERROR_SUCCESS || key->count >= 32) {
                key->complete = 0;
                break;
            }
            q85_now.size = data_size;
            crc = q85_value_crc(&q85_now, crc);
            q85_copy_bytes(&key->values[key->count], &q85_now, sizeof(q85_now));
            key->count++;
        }
        RegCloseKey(handle);
    }
    probe_start("ks");
    probe_str("k", tag);
    probe_s32("r", opened);
    probe_u32("n", key->count);
    probe_u32("ok", (DWORD) key->complete);
    probe_hex("crc", crc);
    probe_end();
}

static void q85_value_lines(const Q85Key *key, const char *at, const char *state,
                            const Q85Value *value)
{
    probe_start("kd");
    probe_str("k", key->tag);
    probe_str("at", at);
    probe_str("v", value->name[0] != '\0' ? value->name : "(default)");
    probe_str("st", state);
    probe_u32("t", value->type);
    probe_u32("sz", value->size);
    probe_end();
    if (state[0] == 'd') {
        return;
    }
    if (value->type == REG_SZ || value->type == REG_EXPAND_SZ) {
        q85_text_line("kdt", key->tag, NULL, (const char *) value->data);
        return;
    }
    probe_start("kdc");
    probe_str("k", key->tag);
    probe_hex("crc", probe_crc32(0, value->data, value->size < Q85_DATA ? value->size : Q85_DATA));
    probe_end();
    q85_hex_rows("kdb", key->tag, value->data, value->size < Q85_DATA ? value->size : Q85_DATA,
                 128);
}

/* How many values differ from the saved key; each one's lines when @p at is given. */
static DWORD q85_key_diff(DWORD slot, const char *at)
{
    Q85Key *key = &q85_keys[slot];
    HKEY handle = NULL;
    DWORD diffs = 0;
    DWORD index;
    DWORD found;

    if (!key->saved) {
        return 0;
    }
    for (index = 0; index < 32; index++) {
        q85_seen[index] = 0;
    }
    if (RegOpenKeyExA(key->root, key->path, 0, KEY_READ, &handle) != ERROR_SUCCESS) {
        if (key->existed && at != NULL) {
            probe_start("kd");
            probe_str("k", key->tag);
            probe_str("at", at);
            probe_str("key", "gone");
            probe_end();
        }
        return key->existed ? key->count + 1 : 0;
    }
    if (!key->existed) {
        diffs++;
        if (at != NULL) {
            probe_start("kd");
            probe_str("k", key->tag);
            probe_str("at", at);
            probe_str("key", "new");
            probe_end();
        }
    }
    for (index = 0; index < 64; index++) {
        DWORD name_size = sizeof(q85_now.name);
        DWORD data_size = Q85_DATA;
        LONG answer;

        probe_zero(&q85_now, sizeof(q85_now));
        answer = RegEnumValueA(handle, index, q85_now.name, &name_size, NULL, &q85_now.type,
                               q85_now.data, &data_size);
        if (answer == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (answer != ERROR_SUCCESS) {
            diffs++;
            continue;
        }
        q85_now.size = data_size;
        found = q85_value_find(key, q85_now.name);
        if (found == 0xFFFFFFFFUL) {
            diffs++;
            if (at != NULL) {
                q85_value_lines(key, at, "add", &q85_now);
            }
            continue;
        }
        q85_seen[found] = 1;
        if (key->values[found].type != q85_now.type || key->values[found].size != q85_now.size ||
            !q85_same_bytes(key->values[found].data, q85_now.data,
                            q85_now.size < Q85_DATA ? q85_now.size : Q85_DATA)) {
            diffs++;
            if (at != NULL) {
                q85_value_lines(key, at, "chg", &q85_now);
            }
        }
    }
    for (index = 0; index < key->count; index++) {
        if (!q85_seen[index]) {
            diffs++;
            if (at != NULL) {
                q85_value_lines(key, at, "del", &key->values[index]);
            }
        }
    }
    RegCloseKey(handle);
    return diffs;
}

static void q85_key_restore(DWORD slot)
{
    Q85Key *key = &q85_keys[slot];
    HKEY handle = NULL;
    DWORD before;
    DWORD left;
    DWORD names = 0;
    DWORD index;

    if (!key->saved) {
        return;
    }
    before = q85_key_diff(slot, NULL);
    if (before != 0 && key->complete) {
        if (!key->existed) {
            RegDeleteKeyA(key->root, key->path);
        } else if (RegCreateKeyA(key->root, key->path, &handle) == ERROR_SUCCESS) {
            for (index = 0; index < 64 && names < 64; index++) {
                DWORD name_size = Q85_TEXT;

                q85_names[names][0] = '\0';
                if (RegEnumValueA(handle, index, q85_names[names], &name_size, NULL, NULL, NULL,
                                  NULL) != ERROR_SUCCESS) {
                    break;
                }
                if (q85_value_find(key, q85_names[names]) == 0xFFFFFFFFUL) {
                    names++;
                }
            }
            for (index = 0; index < names; index++) {
                RegDeleteValueA(handle, q85_names[index]);
            }
            for (index = 0; index < key->count; index++) {
                RegSetValueExA(handle, key->values[index].name, 0, key->values[index].type,
                               key->values[index].data, key->values[index].size);
            }
            RegCloseKey(handle);
        }
    }
    left = q85_key_diff(slot, NULL);
    probe_start("kr");
    probe_str("k", key->tag);
    probe_u32("ch", before);
    probe_u32("ok", (DWORD) key->complete);
    probe_u32("left", left);
    probe_end();
    probe_check(left == 0, "key_put_back");
}

/* ---- icons as CRCs ------------------------------------------------------------------ */

static void q85_cell_make(void)
{
    BITMAPINFO info;
    HDC screen = GetDC(NULL);
    void *bits = NULL;

    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = Q85_CELL;
    info.bmiHeader.biHeight = -Q85_CELL;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    q85_cell_dc = CreateCompatibleDC(screen);
    q85_cell_dib = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    ReleaseDC(NULL, screen);
    if (q85_cell_dc != NULL && q85_cell_dib != NULL && bits != NULL) {
        q85_cell_old = SelectObject(q85_cell_dc, q85_cell_dib);
        q85_cell_bits = (BYTE *) bits;
    }
}

static void q85_cell_free(void)
{
    if (q85_cell_old != NULL) {
        SelectObject(q85_cell_dc, q85_cell_old);
    }
    if (q85_cell_dib != NULL) {
        DeleteObject(q85_cell_dib);
    }
    if (q85_cell_dc != NULL) {
        DeleteDC(q85_cell_dc);
    }
    q85_cell_old = NULL;
    q85_cell_dib = NULL;
    q85_cell_dc = NULL;
    q85_cell_bits = NULL;
}

/* The CRC of @p icon drawn with @p flags at its own size over @p colour, rows top down. */
static DWORD q85_draw_crc(HICON icon, long width, long height, UINT flags, COLORREF colour)
{
    DWORD stride = ((DWORD) Q85_CELL * 3 + 3) & ~3UL;
    DWORD crc = 0;
    HBRUSH brush = CreateSolidBrush(colour);
    RECT rect;
    long row;

    SetRect(&rect, 0, 0, Q85_CELL, Q85_CELL);
    if (brush != NULL) {
        FillRect(q85_cell_dc, &rect, brush);
        DeleteObject(brush);
    }
    DrawIconEx(q85_cell_dc, 0, 0, icon, (int) width, (int) height, 0, NULL, flags);
    GdiFlush();
    for (row = 0; row < height; row++) {
        crc = probe_crc32(crc, q85_cell_bits + (DWORD) row * stride, (DWORD) width * 3);
    }
    return crc;
}

static void q85_icon_line(const char *tag, const char *f, const char *c, HICON icon)
{
    ICONINFO parts;
    BITMAP bitmap;
    long width = 0;
    long height = 0;
    long depth = 0;
    DWORD normal = 0;
    DWORD mask = 0;
    int drawn = 0;

    probe_zero(&parts, sizeof(parts));
    probe_zero(&bitmap, sizeof(bitmap));
    if (GetIconInfo(icon, &parts)) {
        if (parts.hbmColor != NULL) {
            GetObjectA(parts.hbmColor, sizeof(bitmap), &bitmap);
            width = bitmap.bmWidth;
            height = bitmap.bmHeight;
            depth = bitmap.bmBitsPixel;
        } else if (parts.hbmMask != NULL) {
            GetObjectA(parts.hbmMask, sizeof(bitmap), &bitmap);
            width = bitmap.bmWidth;
            height = bitmap.bmHeight / 2;
            depth = 1;
        }
        if (parts.hbmColor != NULL) {
            DeleteObject(parts.hbmColor);
        }
        if (parts.hbmMask != NULL) {
            DeleteObject(parts.hbmMask);
        }
    }
    if (q85_cell_bits != NULL && width > 0 && height > 0 && width <= Q85_CELL &&
        height <= Q85_CELL) {
        normal = q85_draw_crc(icon, width, height, DI_NORMAL, Q85_TEAL);
        mask = q85_draw_crc(icon, width, height, DI_MASK, Q85_WHITE);
        drawn = 1;
    }
    probe_start(tag);
    probe_str("f", f);
    probe_str("c", c);
    probe_s32("w", width);
    probe_s32("h", height);
    probe_s32("bp", depth);
    if (drawn) {
        probe_hex("cn", normal);
        probe_hex("cm", mask);
    } else {
        probe_str("cn", "none");
    }
    probe_end();
}

/* ---- SHGetFileInfoA ------------------------------------------------------------------ */

/* Names a returned image list by the order lists were first seen: L0, L1 ... */
static int q85_list_slot(DWORD value, int *added)
{
    DWORD index;

    *added = 0;
    for (index = 0; index < q85_list_count; index++) {
        if (q85_lists[index] == value) {
            return (int) index;
        }
    }
    if (q85_list_count < 4) {
        q85_lists[q85_list_count] = value;
        q85_list_count++;
        *added = 1;
        return (int) q85_list_count - 1;
    }
    return -1;
}

static void q85_list_line(int slot)
{
    int count = -1;
    int cx = -1;
    int cy = -1;
    DWORD list = q85_lists[slot];

    if (q85_image_count != NULL) {
        count = q85_image_count(list);
    }
    if (q85_image_size != NULL) {
        q85_image_size(list, &cx, &cy);
    }
    probe_start("il");
    probe_u32("l", (DWORD) slot);
    probe_s32("n", count);
    probe_s32("cx", cx);
    probe_s32("cy", cy);
    probe_end();
}

/*
 * "|r=": an image list by the order lists were first seen (L0, L1 ...), a
 * program's kind in hex, anything else in decimal. Answers the slot of a list
 * seen for the first time, for an "il" line after this one, or -1.
 */
static int q85_answer(DWORD answer, UINT flags)
{
    int slot = -1;
    int added = 0;

    if (answer > 1 && flags != SHGFI_EXETYPE) {
        slot = q85_list_slot(answer, &added);
    }
    if (slot >= 0) {
        q85_text[0] = 'L';
        q85_text[1] = (char) ('0' + slot);
        q85_text[2] = '\0';
        probe_str("r", q85_text);
    } else if (answer > 1) {
        probe_hex("r", answer);
    } else {
        probe_u32("r", answer);
    }
    return added ? slot : -1;
}

static void q85_info_fill(Q85FileInfo *info)
{
    probe_zero(info, sizeof(*info));
    info->hIcon = (HICON) Q85_KEPT;
    info->iIcon = (int) Q85_KEPT_INDEX;
    info->dwAttributes = Q85_KEPT_ATTR;
    info->szDisplayName[0] = '~';
    info->szDisplayName[1] = 'K';
    info->szTypeName[0] = '~';
    info->szTypeName[1] = 'K';
}

static const char *q85_text_state(const char *text)
{
    if (text[0] == '~' && text[1] == 'K' && text[2] == '\0') {
        return "k";
    }
    return text[0] == '\0' ? "e" : "s";
}

/*
 * One SHGetFileInfoA call: a "fi" line with the answer and which fields were
 * written, then the icon's "fic", the name's "fin" and the type's "fty".
 */
static void q85_info_call(const char *f, const char *c, LPCSTR path, DWORD attributes,
                          UINT flags, UINT size)
{
    static Q85FileInfo info;
    DWORD answer;
    DWORD error;
    int added;
    const char *display;
    const char *type;

    if (q85_get_info == NULL) {
        return;
    }
    q85_info_fill(&info);
    q85_arm();
    answer = q85_get_info(path, attributes, &info, size, flags);
    error = GetLastError();
    display = q85_text_state(info.szDisplayName);
    type = q85_text_state(info.szTypeName);
    probe_start("fi");
    probe_str("f", f);
    probe_str("c", c);
    added = q85_answer(answer, flags);
    q85_err("e", error);
    q85_kos("ic", (DWORD) info.hIcon, Q85_KEPT);
    if (info.iIcon == (int) Q85_KEPT_INDEX) {
        probe_str("ii", "k");
    } else if (flags & SHGFI_ICONLOCATION) {
        probe_s32("lix", info.iIcon);
    } else {
        probe_s32("sii", info.iIcon);
    }
    if (info.dwAttributes == Q85_KEPT_ATTR) {
        probe_str("at", "k");
    } else {
        probe_hex("at", info.dwAttributes);
    }
    probe_str("dn", display);
    probe_str("ty", type);
    probe_end();
    if (info.hIcon != NULL && info.hIcon != (HICON) Q85_KEPT) {
        q85_icon_line("fic", f, c, info.hIcon);
        DestroyIcon(info.hIcon);
    }
    if (display[0] == 's') {
        q85_text_line("fin", f, c, info.szDisplayName);
    }
    if (type[0] == 's') {
        q85_text_line("fty", f, c, info.szTypeName);
    }
    if (added >= 0) {
        q85_list_line(added);
    }
}

/* Which cases a target's set takes: 0 all, 1 five, 2 two, 3 only SHGFI_EXETYPE. */
static int q85_case_in(DWORD set, DWORD index)
{
    switch (set) {
    case 0:
        return 1;
    case 1:
        return index <= 3 || index == 10;
    case 2:
        return index <= 1;
    default:
        return index == 13;
    }
}

static void q85_target_run(const Q85Target *target)
{
    DWORD index;

    if (target->path == Q85_P_CD && q85_cd_letter == '\0') {
        probe_start("fi");
        probe_str("f", target->tag);
        probe_str("skip", "nodrive");
        probe_end();
        return;
    }
    for (index = 0; index < 14; index++) {
        if (q85_case_in(target->set, index)) {
            q85_info_call(target->tag, q85_cases[index].tag, q85_paths[target->path],
                          target->attributes, q85_cases[index].flags | target->extra,
                          sizeof(Q85FileInfo));
        }
    }
}

static void q85_info_phase(int tray)
{
    char directory[MAX_PATH];
    DWORD index;

    q85_phase("info");
    if (q85_get_info == NULL) {
        q85_missing("info", "SHGetFileInfoA");
        return;
    }
    directory[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, directory);
    SetCurrentDirectoryA(Q85_WORK);
    if (tray) {
        for (index = 0; index < 6; index++) {
            q85_target_run(&q85_tray_targets[index]);
        }
    } else {
        for (index = 0; index < 17; index++) {
            if (q85_too_late("info", Q85_LATE_MS)) {
                break;
            }
            q85_target_run(&q85_targets[index]);
        }
    }
    SetCurrentDirectoryA(directory);
}

static void q85_edge_phase(void)
{
    DWORD answer;
    DWORD error;
    DWORD index;
    int added;

    q85_phase("edge");
    if (q85_get_info == NULL) {
        return;
    }
    q85_info_call("nul", "inf", NULL, 0, SHGFI_DISPLAYNAME | SHGFI_TYPENAME | SHGFI_ATTRIBUTES,
                  sizeof(Q85FileInfo));
    q85_info_call("csz", "inf", q85_paths[Q85_P_TXT], 0,
                  SHGFI_DISPLAYNAME | SHGFI_TYPENAME | SHGFI_ATTRIBUTES, 0);
    q85_info_call("exe", "exd", q85_paths[Q85_P_EXE], 0, SHGFI_EXETYPE | SHGFI_DISPLAYNAME,
                  sizeof(Q85FileInfo));
    q85_info_call("txt", "att", q85_paths[Q85_P_TXT], 0, SHGFI_ATTRIBUTES, sizeof(Q85FileInfo));
    q85_info_call("txt", "dn", q85_paths[Q85_P_TXT], 0, SHGFI_DISPLAYNAME, sizeof(Q85FileInfo));
    q85_info_call("txt", "ty", q85_paths[Q85_P_TXT], 0, SHGFI_TYPENAME, sizeof(Q85FileInfo));
    q85_info_call("txt", "non", q85_paths[Q85_P_TXT], 0, 0, sizeof(Q85FileInfo));
    for (index = 0; index < 5; index++) {
        q85_target_run(&q85_exe_targets[index]);
    }
    /* No structure: the image list alone, if Windows 95 gives it. */
    q85_arm();
    answer = q85_get_info(q85_paths[Q85_P_C], 0, NULL, 0, SHGFI_SYSICONINDEX);
    error = GetLastError();
    probe_start("fi");
    probe_str("f", "c");
    probe_str("c", "nps");
    added = q85_answer(answer, SHGFI_SYSICONINDEX);
    q85_err("e", error);
    probe_end();
    if (added >= 0) {
        q85_list_line(added);
    }
}

/* ---- csidl ----------------------------------------------------------------------- */

static DWORD q85_pidl_size(const BYTE *pidl, DWORD *items)
{
    DWORD total = 0;
    DWORD size;

    *items = 0;
    while (total < 4096 && (size = q85_get16(pidl + total)) != 0) {
        total += size;
        (*items)++;
    }
    return total + 2;
}

static void q85_csidl_one(BYTE csidl, Q85Malloc *allocator)
{
    static char path[MAX_PATH];
    void *pidl = (void *) Q85_KEPT;
    LONG answer;
    DWORD error;
    DWORD items = 0;
    DWORD size = 0;
    DWORD block = 0;
    long owned = 0;
    const char *freed = "none";
    BOOL got = FALSE;
    int valid;

    q85_csidl_tag[0] = 's';
    q85_csidl_tag[1] = "0123456789ABCDEF"[(csidl >> 4) & 0xF];
    q85_csidl_tag[2] = "0123456789ABCDEF"[csidl & 0xF];
    q85_csidl_tag[3] = '\0';
    q85_arm();
    answer = q85_special(NULL, (int) csidl, &pidl);
    error = GetLastError();
    valid = pidl != NULL && pidl != (void *) Q85_KEPT;
    path[0] = '~';
    path[1] = 'K';
    path[2] = '\0';
    if (valid) {
        size = q85_pidl_size((const BYTE *) pidl, &items);
        if (q85_path_of != NULL) {
            got = q85_path_of(pidl, path);
        }
    }
    probe_start("sf");
    probe_u32("c", csidl);
    probe_hex("hr", (DWORD) answer);
    q85_err("e", error);
    q85_kos("p", (DWORD) pidl, Q85_KEPT);
    probe_u32("len", size);
    probe_u32("n", items);
    probe_u32("gp", (DWORD) got);
    probe_str("pa", q85_text_state(path));
    probe_end();
    if (valid && path[0] != '\0' && !(path[0] == '~' && path[1] == 'K')) {
        q85_text_line("sfp", q85_csidl_tag, NULL, path);
    }
    if (!valid) {
        return;
    }
    if (q85_get_info != NULL) {
        q85_info_call(q85_csidl_tag, "inf", (LPCSTR) pidl, 0,
                      SHGFI_PIDL | SHGFI_DISPLAYNAME | SHGFI_TYPENAME | SHGFI_ATTRIBUTES,
                      sizeof(Q85FileInfo));
        q85_info_call(q85_csidl_tag, "il", (LPCSTR) pidl, 0, SHGFI_PIDL | SHGFI_ICON,
                      sizeof(Q85FileInfo));
        q85_info_call(q85_csidl_tag, "is", (LPCSTR) pidl, 0,
                      SHGFI_PIDL | SHGFI_ICON | SHGFI_SMALLICON, sizeof(Q85FileInfo));
        q85_info_call(q85_csidl_tag, "loc", (LPCSTR) pidl, 0, SHGFI_PIDL | SHGFI_ICONLOCATION,
                      sizeof(Q85FileInfo));
        q85_info_call(q85_csidl_tag, "xl", (LPCSTR) pidl, 0, SHGFI_PIDL | SHGFI_SYSICONINDEX,
                      sizeof(Q85FileInfo));
    }
    if (allocator != NULL) {
        block = allocator->vtbl->GetSize(allocator, pidl);
        owned = allocator->vtbl->DidAlloc(allocator, pidl);
    }
    if ((csidl & 1) == 0 && allocator != NULL) {
        allocator->vtbl->Free(allocator, pidl);
        freed = "m";
    } else if (q85_shfree != NULL) {
        q85_shfree(pidl);
        freed = "s";
    }
    probe_start("sff");
    probe_u32("c", csidl);
    if (allocator != NULL) {
        probe_u32("sz", block);
        probe_s32("da", owned);
    }
    probe_str("by", freed);
    probe_end();
}

static void q85_csidl_phase(void)
{
    Q85Malloc *allocator = (Q85Malloc *) Q85_KEPT;
    Q85Malloc *again = (Q85Malloc *) Q85_KEPT;
    LONG answer = -1;
    LONG second = -1;
    DWORD index;

    q85_phase("csidl");
    if (q85_special == NULL) {
        q85_missing("csidl", "SHGetSpecialFolderLoc");
        return;
    }
    q85_key_save(Q85_K_SFCU, "sfcu", HKEY_CURRENT_USER, Q85_EXPLORER "\\Shell Folders");
    q85_key_save(Q85_K_USCU, "uscu", HKEY_CURRENT_USER, Q85_EXPLORER "\\User Shell Folders");
    q85_key_save(Q85_K_SFLM, "sflm", HKEY_LOCAL_MACHINE, Q85_EXPLORER "\\Shell Folders");
    q85_key_save(Q85_K_USLM, "uslm", HKEY_LOCAL_MACHINE, Q85_EXPLORER "\\User Shell Folders");
    if (q85_get_malloc != NULL) {
        answer = q85_get_malloc(&allocator);
        second = q85_get_malloc(&again);
    }
    probe_start("mal");
    probe_hex("hr", (DWORD) answer);
    q85_kos("p", (DWORD) allocator, Q85_KEPT);
    probe_hex("hr2", (DWORD) second);
    probe_u32("same", (DWORD) (allocator == again));
    probe_end();
    if (allocator == (Q85Malloc *) Q85_KEPT || answer != 0) {
        allocator = NULL;
    }
    if (allocator != NULL) {
        DWORD added = allocator->vtbl->AddRef(allocator);
        DWORD released = allocator->vtbl->Release(allocator);

        probe_start("malr");
        probe_u32("ar", added);
        probe_u32("rl", released);
        probe_s32("dast", allocator->vtbl->DidAlloc(allocator, q85_buffer));
        probe_end();
    }
    for (index = 0; index < 24; index++) {
        if (q85_too_late("csidl", Q85_LATE_MS + 4000)) {
            break;
        }
        q85_csidl_one(q85_csidls[index], allocator);
    }
    q85_key_diff(Q85_K_SFCU, "csidl");
    q85_key_diff(Q85_K_USCU, "csidl");
    q85_key_diff(Q85_K_SFLM, "csidl");
    q85_key_diff(Q85_K_USLM, "csidl");
    q85_key_restore(Q85_K_SFCU);
    q85_key_restore(Q85_K_USCU);
    q85_key_restore(Q85_K_SFLM);
    q85_key_restore(Q85_K_USLM);
}

/* ---- boxes a shell call may bring, closed by a watchdog ------------------------------- */

static int q85_is_dialog(HWND window)
{
    char name[16];

    if (!IsWindowVisible(window) || !q85_ours(window)) {
        return 0;
    }
    probe_zero(name, sizeof(name));
    GetClassNameA(window, name, sizeof(name));
    return lstrcmpA(name, "#32770") == 0;
}

static BOOL CALLBACK q85_watch_one(HWND window, LPARAM parameter)
{
    DWORD index;

    (void) parameter;
    if (!q85_is_dialog(window)) {
        return TRUE;
    }
    for (index = 0; index < q85_watch_count; index++) {
        if (q85_watch_windows[index] == window) {
            return TRUE;
        }
    }
    if (q85_watch_count < 8) {
        index = q85_watch_count;
        q85_watch_windows[index] = window;
        q85_watch_titles[index][0] = '\0';
        GetWindowTextA(window, q85_watch_titles[index], sizeof(q85_watch_titles[0]));
        q85_watch_rounds[index] = 0;
        q85_watch_during[index] = q85_watch_case;
        q85_watch_count = index + 1;
    }
    return TRUE;
}

/* Each new box of this process: IDCANCEL, then IDOK, then WM_CLOSE, 250 ms apart. */
static DWORD WINAPI q85_watchdog(LPVOID parameter)
{
    DWORD index;

    (void) parameter;
    while (!q85_watch_stop) {
        EnumWindows((WNDENUMPROC) q85_watch_one, 0);
        for (index = 0; index < q85_watch_count; index++) {
            HWND window = q85_watch_windows[index];

            if (window == NULL || !IsWindow(window)) {
                continue;
            }
            q85_watch_rounds[index]++;
            switch (q85_watch_rounds[index] % 3) {
            case 1:
                PostMessageA(window, WM_COMMAND, IDCANCEL, 0);
                break;
            case 2:
                PostMessageA(window, WM_COMMAND, IDOK, 0);
                break;
            default:
                PostMessageA(window, WM_CLOSE, 0, 0);
                break;
            }
        }
        Sleep(250);
    }
    return 0;
}

static HANDLE q85_watch_start(void)
{
    DWORD id;

    q85_watch_stop = 0;
    q85_watch_count = 0;
    q85_watch_case = "-";
    return CreateThread(NULL, 0, q85_watchdog, NULL, 0, &id);
}

static void q85_watch_end(HANDLE thread, const char *phase)
{
    DWORD index;

    q85_watch_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
    for (index = 0; index < q85_watch_count; index++) {
        DWORD gone = (DWORD) !IsWindow(q85_watch_windows[index]);

        probe_start("box");
        probe_str("p", phase);
        probe_u32("i", index);
        probe_str("during", q85_watch_during[index]);
        probe_u32("rounds", q85_watch_rounds[index]);
        probe_u32("gone", gone);
        probe_str("t", q85_watch_titles[index]);
        probe_end();
    }
    probe_start("boxes");
    probe_str("p", phase);
    probe_u32("n", q85_watch_count);
    probe_end();
}

/* ---- children ----------------------------------------------------------------------- */

static BOOL q85_kid_spawn(DWORD role, PROCESS_INFORMATION *process)
{
    char arguments[24];
    DWORD length;

    q85_copy(arguments, Q85_KID " ", sizeof(arguments));
    length = q85_length(arguments);
    arguments[length] = (char) ('0' + role);
    arguments[length + 1] = '\0';
    return probe_spawn_self(arguments, process);
}

/* Waits up to @p limit ms for the child, then ends it; answers its exit code. */
static DWORD q85_kid_finish(PROCESS_INFORMATION *process, DWORD limit, int *killed)
{
    DWORD code = 0;

    *killed = 0;
    if (WaitForSingleObject(process->hProcess, limit) != WAIT_OBJECT_0) {
        TerminateProcess(process->hProcess, 0xDEAD);
        WaitForSingleObject(process->hProcess, 3000);
        *killed = 1;
    }
    GetExitCodeProcess(process->hProcess, &code);
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    return code;
}

/* ---- recent ------------------------------------------------------------------------- */

static void q85_recent_kid(void)
{
    HANDLE step = CreateEventA(NULL, FALSE, FALSE, Q85_EV_STEP);
    HANDLE go = CreateEventA(NULL, FALSE, FALSE, Q85_EV_GO);
    HMODULE shell = LoadLibraryA("SHELL32.DLL");
    Q85AddRecent add = NULL;
    DWORD index;

    if (shell != NULL) {
        add = (Q85AddRecent) GetProcAddress(shell, "SHAddToRecentDocs");
    }
    if (add == NULL || step == NULL || go == NULL) {
        ExitProcess(Q85_CODE | 0xEE);
    }
    for (index = 0; index < 7; index++) {
        add(SHARD_PATH, q85_paths[q85_docs[index]]);
        SetEvent(step);
        if (WaitForSingleObject(go, 8000) != WAIT_OBJECT_0) {
            ExitProcess(Q85_CODE | 0xE0 | index);
        }
    }
    ExitProcess(Q85_CODE | Q85_KID_RECENT);
}

/* Whether @p name is one of the Recent folder's saved files. */
static int q85_recent_known(const char *name)
{
    DWORD index;

    for (index = 0; index < q85_saved_count; index++) {
        if (lstrcmpiA(q85_saved[index].name, name) == 0) {
            return 1;
        }
    }
    return 0;
}

/*
 * Keeps each file of the Recent folder: its bytes, attributes and times. The
 * read goes through a writer that sets the access date it found, so that
 * reading moves nothing.
 */
static void q85_recent_save(void)
{
    HANDLE search;
    HANDLE file;
    DWORD got;

    q85_saved_count = 0;
    q85_saved_complete = 1;
    q85_join(q85_file_path, q85_recent, "*.*");
    search = FindFirstFileA(q85_file_path, &q85_find);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        Q85Saved *saved;

        if (q85_dots(q85_find.cFileName)) {
            continue;
        }
        if ((q85_find.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || q85_saved_count >= 16 ||
            q85_find.nFileSizeHigh != 0 || q85_find.nFileSizeLow > 4096) {
            q85_saved_complete = 0;
            continue;
        }
        saved = &q85_saved[q85_saved_count];
        q85_copy(saved->name, q85_find.cFileName, MAX_PATH);
        saved->attributes = q85_find.dwFileAttributes;
        saved->made = q85_find.ftCreationTime;
        saved->used = q85_find.ftLastAccessTime;
        saved->written = q85_find.ftLastWriteTime;
        saved->size = q85_find.nFileSizeLow;
        q85_join(q85_file_path, q85_recent, saved->name);
        got = 0;
        file = CreateFileA(q85_file_path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            ReadFile(file, saved->data, saved->size, &got, NULL);
            SetFileTime(file, NULL, &saved->used, NULL);
            CloseHandle(file);
        } else {
            /* A read-only file: its access date moves, and the put-back sets it again. */
            got = q85_read_file(q85_file_path, saved->data, saved->size);
        }
        if (got != saved->size) {
            q85_saved_complete = 0;
        }
        q85_saved_count++;
    } while (FindNextFileA(search, &q85_find));
    FindClose(search);
}

/* The Recent folder's files that are not saved ones: their lines, and their count. */
static DWORD q85_recent_new(const char *step, int lines)
{
    HANDLE search;
    DWORD count = 0;

    q85_join(q85_file_path, q85_recent, "*.*");
    search = FindFirstFileA(q85_file_path, &q85_find);
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        if (q85_dots(q85_find.cFileName) || q85_recent_known(q85_find.cFileName)) {
            continue;
        }
        count++;
        if (lines) {
            probe_start("rcf");
            probe_str("k", step);
            probe_str("n", q85_find.cFileName);
            probe_u32("nl", q85_length(q85_find.cFileName));
            probe_str("s", q85_find.cAlternateFileName[0] != '\0' ? q85_find.cAlternateFileName
                                                                  : "-");
            probe_u32("sz", q85_find.nFileSizeLow);
            probe_hex("at", q85_find.dwFileAttributes);
            probe_end();
        }
    } while (FindNextFileA(search, &q85_find));
    FindClose(search);
    return count;
}

static DWORD q85_recent_count(void)
{
    HANDLE search;
    DWORD count = 0;

    q85_join(q85_file_path, q85_recent, "*.*");
    search = FindFirstFileA(q85_file_path, &q85_find);
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        if (!q85_dots(q85_find.cFileName)) {
            count++;
        }
    } while (FindNextFileA(search, &q85_find));
    FindClose(search);
    return count;
}

/* The RecentDocs key now: how many values, MRUList, how far from the saved key. */
static void q85_recent_key_line(const char *step)
{
    HKEY handle = NULL;
    DWORD values = 0;
    DWORD size = sizeof(q85_text);
    DWORD type = 0;
    DWORD diffs;
    LONG opened;

    q85_text[0] = '\0';
    opened = RegOpenKeyExA(HKEY_CURRENT_USER, Q85_EXPLORER "\\RecentDocs", 0, KEY_READ, &handle);
    if (opened == ERROR_SUCCESS) {
        for (values = 0; values < 64; values++) {
            DWORD name_size = sizeof(q85_name);

            if (RegEnumValueA(handle, values, q85_name, &name_size, NULL, NULL, NULL, NULL) !=
                ERROR_SUCCESS) {
                break;
            }
        }
        if (RegQueryValueExA(handle, "MRUList", NULL, &type, (BYTE *) q85_text, &size) !=
            ERROR_SUCCESS) {
            q85_text[0] = '\0';
        }
        RegCloseKey(handle);
    }
    q85_text[24] = '\0';
    diffs = q85_key_diff(Q85_K_RECENT, NULL);
    probe_start("rcr");
    probe_str("k", step);
    probe_s32("r", opened);
    probe_u32("kn", values);
    probe_str("mru", q85_text[0] != '\0' ? q85_text : "-");
    probe_u32("df", diffs);
    probe_end();
}

/* A shell link's header fields, its pidl's and LinkInfo's sizes; every byte when @p dump. */
static void q85_link_lines(const char *name, int dump)
{
    DWORD size;
    DWORD flags;
    DWORD at;
    DWORD items = 0;

    q85_join(q85_file_path, q85_recent, name);
    size = q85_read_file(q85_file_path, q85_buffer, sizeof(q85_buffer));
    probe_start("lnk");
    probe_str("n", name);
    probe_u32("sz", size);
    if (size < 0x4C) {
        probe_end();
        return;
    }
    flags = q85_get32(q85_buffer + 0x14);
    probe_hex("hs", q85_get32(q85_buffer));
    probe_hex("cl", probe_crc32(0, q85_buffer + 4, 16));
    probe_hex("fl", flags);
    probe_hex("fa", q85_get32(q85_buffer + 0x18));
    probe_end();
    probe_start("lnk2");
    probe_u32("fs", q85_get32(q85_buffer + 0x34));
    probe_s32("ic", (long) q85_get32(q85_buffer + 0x38));
    probe_u32("sw", q85_get32(q85_buffer + 0x3C));
    probe_hex("hk", q85_get16(q85_buffer + 0x40));
    at = 0x4C;
    if ((flags & 1) && at + 2 <= size) {
        DWORD list = q85_get16(q85_buffer + at);

        if (at + 2 + list <= size && list >= 2) {
            q85_pidl_size(q85_buffer + at + 2, &items);
        }
        probe_u32("idl", list);
        probe_u32("idn", items);
        at += 2 + list;
    }
    if ((flags & 2) && at + 4 <= size) {
        probe_u32("li", q85_get32(q85_buffer + at));
        if (at + 12 <= size) {
            probe_hex("lif", q85_get32(q85_buffer + at + 8));
        }
        at += q85_get32(q85_buffer + at);
    }
    probe_u32("rest", at <= size ? size - at : 0);
    probe_end();
    if (dump) {
        q85_hex_rows("lkb", name, q85_buffer, size, 1024);
    }
}

static void q85_recent_links(void)
{
    HANDLE search;
    DWORD count = 0;

    q85_join(q85_file_path, q85_recent, "*.*");
    search = FindFirstFileA(q85_file_path, &q85_find);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        if (q85_dots(q85_find.cFileName) || q85_recent_known(q85_find.cFileName)) {
            continue;
        }
        /* The search's own name survives the calls, which use q85_file_path alone. */
        q85_copy(q85_name, q85_find.cFileName, sizeof(q85_name));
        q85_link_lines(q85_name, count == 0);
        count++;
    } while (FindNextFileA(search, &q85_find) && count < 8);
    FindClose(search);
}

static DWORD q85_recent_drop_new(void)
{
    HANDLE search;
    DWORD dropped = 0;

    q85_join(q85_file_path, q85_recent, "*.*");
    search = FindFirstFileA(q85_file_path, &q85_find);
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        if (q85_dots(q85_find.cFileName) || q85_recent_known(q85_find.cFileName)) {
            continue;
        }
        q85_join(q85_tree_item[0], q85_recent, q85_find.cFileName);
        SetFileAttributesA(q85_tree_item[0], FILE_ATTRIBUTE_NORMAL);
        if (DeleteFileA(q85_tree_item[0])) {
            dropped++;
        }
    } while (FindNextFileA(search, &q85_find));
    FindClose(search);
    return dropped;
}

/* Writes the saved files back where they are missing, with their times and attributes. */
static void q85_recent_put_back(void)
{
    DWORD index;
    DWORD written = 0;
    DWORD same = 0;
    DWORD files;
    HANDLE file;

    for (index = 0; index < q85_saved_count; index++) {
        Q85Saved *saved = &q85_saved[index];

        q85_join(q85_file_path, q85_recent, saved->name);
        if (!q85_exists(q85_file_path)) {
            file = CreateFileA(q85_file_path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, NULL);
            if (file != INVALID_HANDLE_VALUE) {
                DWORD done = 0;

                WriteFile(file, saved->data, saved->size, &done, NULL);
                SetFileTime(file, &saved->made, &saved->used, &saved->written);
                CloseHandle(file);
                SetFileAttributesA(q85_file_path, saved->attributes);
                written++;
            }
        }
    }
    for (index = 0; index < q85_saved_count; index++) {
        Q85Saved *saved = &q85_saved[index];
        HANDLE search;
        DWORD size;

        q85_join(q85_file_path, q85_recent, saved->name);
        search = FindFirstFileA(q85_file_path, &q85_find);
        if (search == INVALID_HANDLE_VALUE) {
            continue;
        }
        FindClose(search);
        size = q85_find.nFileSizeLow;
        probe_start("rsr");
        probe_u32("i", index);
        probe_u32("sz", (DWORD) (size == saved->size));
        probe_u32("at", (DWORD) (q85_find.dwFileAttributes == saved->attributes));
        probe_u32("ct", (DWORD) q85_same_time(&q85_find.ftCreationTime, &saved->made));
        probe_u32("lt", (DWORD) q85_same_time(&q85_find.ftLastAccessTime, &saved->used));
        probe_u32("wt", (DWORD) q85_same_time(&q85_find.ftLastWriteTime, &saved->written));
        probe_end();
        if (size == saved->size && q85_find.dwFileAttributes == saved->attributes &&
            q85_same_time(&q85_find.ftCreationTime, &saved->made) &&
            q85_same_time(&q85_find.ftLastWriteTime, &saved->written)) {
            same++;
        }
    }
    files = q85_recent_count();
    probe_start("rsv");
    probe_u32("n", q85_saved_count);
    probe_u32("wrote", written);
    probe_u32("same", same);
    probe_u32("files", files);
    probe_end();
    probe_check(files == q85_saved_count && same == q85_saved_count, "recent_put_back");
}

static void q85_recent_steps(HANDLE step, HANDLE go)
{
    DWORD index;
    DWORD waited;
    DWORD files;
    DWORD fresh;

    for (index = 0; index < 7; index++) {
        waited = WaitForSingleObject(step, Q85_STEP_MS);
        files = q85_recent_count();
        fresh = q85_recent_new(q85_doc_tags[index], 0);
        probe_start("rcs");
        probe_str("k", q85_doc_tags[index]);
        probe_u32("w", waited);
        probe_u32("files", files);
        probe_u32("nw", fresh);
        probe_end();
        if (waited != WAIT_OBJECT_0) {
            break;
        }
        q85_recent_new(q85_doc_tags[index], 1);
        q85_recent_key_line(q85_doc_tags[index]);
        SetEvent(go);
    }
}

static int q85_recent_where(void)
{
    void *pidl = NULL;
    DWORD length;

    q85_recent[0] = '\0';
    if (q85_special(NULL, CSIDL_RECENT, &pidl) != 0 || pidl == NULL) {
        return 0;
    }
    if (!q85_path_of(pidl, q85_recent)) {
        q85_recent[0] = '\0';
    }
    if (q85_shfree != NULL) {
        q85_shfree(pidl);
    }
    length = q85_length(q85_recent);
    /* The clear deletes "*.*" in this folder: it must be the Recent folder itself. */
    return length > 9 && lstrcmpiA(q85_recent + length - 7, "\\Recent") == 0 &&
           q85_exists(q85_recent);
}

static void q85_recent_phase(void)
{
    char directory[MAX_PATH];
    PROCESS_INFORMATION process;
    HANDLE step;
    HANDLE go;
    HANDLE watch;
    DWORD start;
    DWORD code = 0;
    DWORD error;
    DWORD files;
    DWORD dropped;
    int killed = 0;
    int spawned;

    q85_phase("recent");
    if (q85_add_recent == NULL || q85_special == NULL || q85_path_of == NULL) {
        q85_missing("recent", "SHAddToRecentDocs");
        return;
    }
    if (!q85_recent_where()) {
        q85_text_line("rcw", "bad", NULL, q85_recent);
        return;
    }
    q85_text_line("rcw", "ok", NULL, q85_recent);
    q85_key_save(Q85_K_RECENT, "rd", HKEY_CURRENT_USER, Q85_EXPLORER "\\RecentDocs");
    /* Windows 95's clear deletes this one, under HKEY_LOCAL_MACHINE. */
    q85_key_save(Q85_K_RDLM, "rdlm", HKEY_LOCAL_MACHINE, Q85_EXPLORER "\\RecentDocs");
    q85_recent_save();
    files = q85_recent_count();
    probe_start("rcb");
    probe_u32("n", q85_saved_count);
    probe_u32("ok", (DWORD) q85_saved_complete);
    probe_u32("files", files);
    probe_end();
    q85_recent_key_line("before");
    step = CreateEventA(NULL, FALSE, FALSE, Q85_EV_STEP);
    go = CreateEventA(NULL, FALSE, FALSE, Q85_EV_GO);
    start = GetTickCount();
    spawned = step != NULL && go != NULL && q85_kid_spawn(Q85_KID_RECENT, &process);
    if (spawned) {
        q85_recent_steps(step, go);
        code = q85_kid_finish(&process, Q85_KID_MS, &killed);
    }
    probe_start("rcx");
    probe_u32("spawned", (DWORD) spawned);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_u32("el", q85_bucket(GetTickCount() - start));
    probe_end();
    q85_recent_key_line("exit");
    q85_key_diff(Q85_K_RECENT, "exit");
    q85_recent_new("exit", 1);
    q85_recent_links();
    /* No document: the shell empties the folder, deletes the key and frees its list. */
    if (q85_saved_complete) {
        directory[0] = '\0';
        GetCurrentDirectoryA(MAX_PATH, directory);
        SetCurrentDirectoryA(q85_recent);
        watch = q85_watch_start();
        q85_watch_case = "clear";
        q85_arm();
        start = GetTickCount();
        q85_add_recent(SHARD_PATH, NULL);
        error = GetLastError();
        q85_watch_end(watch, "clear");
        SetCurrentDirectoryA(directory);
        start = GetTickCount() - start;
        files = q85_recent_count();
        probe_start("rcl");
        q85_err("e", error);
        probe_u32("el", q85_bucket(start));
        probe_u32("files", files);
        probe_end();
        q85_recent_key_line("clear");
        q85_key_diff(Q85_K_RECENT, "clear");
        q85_key_diff(Q85_K_RDLM, "clear");
    } else {
        probe_start("rcl");
        probe_str("skip", "unsaved");
        probe_str("mru", "kept");
        probe_end();
    }
    dropped = q85_recent_drop_new();
    probe_start("rcd");
    probe_u32("dropped", dropped);
    probe_end();
    q85_recent_put_back();
    q85_key_restore(Q85_K_RECENT);
    q85_key_restore(Q85_K_RDLM);
    q85_recent_key_line("after");
    if (step != NULL) {
        CloseHandle(step);
    }
    if (go != NULL) {
        CloseHandle(go);
    }
}

/* ---- bin ----------------------------------------------------------------------------- */

static void q85_bin_delete(const char *c, const char *from, DWORD first, DWORD second)
{
    BYTE operation[32];
    DWORD start;
    DWORD error;
    DWORD aborted;
    DWORD mappings;
    DWORD gone_first;
    DWORD gone_second;
    int answer;

    probe_zero(operation, sizeof(operation));
    q85_put32(operation + Q85_OP_FUNC, FO_DELETE);
    q85_put32(operation + Q85_OP_FROM, (DWORD) from);
    operation[Q85_OP_FLAGS] = (BYTE) (FOF_SILENT | FOF_NOCONFIRMATION | FOF_ALLOWUNDO);
    q85_put32(operation + Q85_OP_ABORTED, Q85_KEPT);
    q85_put32(operation + Q85_OP_MAPPINGS, Q85_KEPT);
    q85_watch_case = c;
    q85_arm();
    start = GetTickCount();
    answer = q85_file_op(operation);
    error = GetLastError();
    start = GetTickCount() - start;
    aborted = q85_get32(operation + Q85_OP_ABORTED);
    mappings = q85_get32(operation + Q85_OP_MAPPINGS);
    gone_first = (DWORD) !q85_exists(q85_paths[first]);
    gone_second = second < Q85_PATHS ? (DWORD) !q85_exists(q85_paths[second]) : 2;
    probe_start("bdel");
    probe_str("c", c);
    probe_s32("r", answer);
    q85_err("e", error);
    q85_kos("ab", aborted, Q85_KEPT);
    probe_u32("abv", aborted == Q85_KEPT ? 0 : aborted);
    q85_kos("nm", mappings, Q85_KEPT);
    probe_u32("g1", gone_first);
    if (second < Q85_PATHS) {
        probe_u32("g2", gone_second);
    }
    probe_u32("el", q85_bucket(start));
    probe_end();
}

static void q85_bin_list(const char *dir, DWORD depth)
{
    HANDLE search;

    if (depth >= 2) {
        return;
    }
    q85_join(q85_tree_path[depth], dir, "*.*");
    search = FindFirstFileA(q85_tree_path[depth], &q85_tree_find[depth]);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        const WIN32_FIND_DATAA *found = &q85_tree_find[depth];

        if (q85_dots(found->cFileName)) {
            continue;
        }
        probe_start(depth == 0 ? "bls" : "bls2");
        probe_str("n", found->cFileName);
        probe_str("s", found->cAlternateFileName[0] != '\0' ? found->cAlternateFileName : "-");
        probe_hex("at", found->dwFileAttributes);
        probe_u32("sz", found->nFileSizeLow);
        probe_end();
        if (found->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            q85_join(q85_tree_item[depth], dir, found->cFileName);
            q85_bin_list(q85_tree_item[depth], depth + 1);
        }
    } while (FindNextFileA(search, &q85_tree_find[depth]));
    FindClose(search);
}

/* Seconds from @p earlier to @p later, roughly, signed; past about four days it says so. */
static long q85_seconds(const FILETIME *later, const FILETIME *earlier)
{
    DWORD low;
    DWORD high;
    int negative = 0;

    if (later->dwHighDateTime < earlier->dwHighDateTime ||
        (later->dwHighDateTime == earlier->dwHighDateTime &&
         later->dwLowDateTime < earlier->dwLowDateTime)) {
        const FILETIME *swap = later;

        later = earlier;
        earlier = swap;
        negative = 1;
    }
    low = later->dwLowDateTime - earlier->dwLowDateTime;
    high = later->dwHighDateTime - earlier->dwHighDateTime -
           (later->dwLowDateTime < earlier->dwLowDateTime ? 1 : 0);
    if (high > 800) {
        return negative ? -999999L : 999999L;
    }
    low = high * 429 + (high * 4967296UL) / 10000000UL + low / 10000000UL;
    return negative ? -(long) low : (long) low;
}

static void q85_bin_info(void)
{
    SYSTEMTIME now;
    FILETIME utc;
    FILETIME local;
    DWORD size;
    DWORD header;
    DWORD record;
    DWORD at;
    DWORD tail;
    DWORD index = 0;
    static const char *const keys[5] = {"h0", "h1", "h2", "h3", "h4"};

    q85_join(q85_file_path, Q85_BIN, "INFO");
    size = q85_read_file(q85_file_path, q85_buffer, sizeof(q85_buffer));
    probe_start("binfo");
    probe_u32("sz", size);
    for (at = 0; at < 5 && at * 4 + 4 <= size; at++) {
        probe_hex(keys[at], q85_get32(q85_buffer + at * 4));
    }
    probe_end();
    if (size < 16) {
        return;
    }
    record = 280;
    header = (size - 16) % record == 0 ? 16 : (size - 20) % record == 0 ? 20 : 16;
    GetSystemTime(&now);
    SystemTimeToFileTime(&now, &utc);
    FileTimeToLocalFileTime(&utc, &local);
    for (at = header; at + record <= size && index < 8; at += record) {
        const BYTE *entry = q85_buffer + at;
        FILETIME deleted;

        q85_copy(q85_file_path, (const char *) entry, 261);
        deleted.dwLowDateTime = q85_get32(entry + 268);
        deleted.dwHighDateTime = q85_get32(entry + 272);
        q85_text_line("brp", "info", NULL, q85_file_path);
        probe_start("brf");
        probe_u32("i", index);
        probe_u32("hd", header);
        probe_u32("ix", q85_get32(entry + 260));
        probe_u32("dr", q85_get32(entry + 264));
        probe_u32("sz", q85_get32(entry + 276));
        probe_s32("du", q85_seconds(&utc, &deleted));
        probe_s32("dl", q85_seconds(&local, &deleted));
        probe_end();
        for (tail = q85_length(q85_file_path) + 1; tail < 260 && entry[tail] == 0; tail++) {
        }
        probe_start("brt");
        probe_u32("i", index);
        probe_hex("tl", deleted.dwLowDateTime);
        probe_hex("th", deleted.dwHighDateTime);
        probe_u32("pz", (DWORD) (tail >= 260));
        probe_end();
        index++;
    }
    probe_start("brn");
    probe_u32("n", index);
    probe_u32("tail", size >= header ? (size - header) % record : size);
    probe_end();
}

static void q85_bin_ini(void)
{
    DWORD attributes;
    DWORD size;
    DWORD at = 0;
    DWORD line = 0;

    q85_join(q85_file_path, Q85_BIN, "DESKTOP.INI");
    size = q85_read_file(q85_file_path, q85_buffer, 255);
    q85_buffer[size] = '\0';
    attributes = GetFileAttributesA(q85_file_path);
    probe_start("bini");
    probe_u32("sz", size);
    probe_hex("at", attributes);
    probe_hex("crc", probe_crc32(0, q85_buffer, size));
    probe_end();
    while (at < size && line < 8) {
        DWORD length = 0;

        while (at + length < size && q85_buffer[at + length] != '\r' &&
               q85_buffer[at + length] != '\n') {
            length++;
        }
        q85_copy(q85_name, (const char *) q85_buffer + at,
                 length + 1 < Q85_TEXT ? length + 1 : Q85_TEXT);
        probe_start("binl");
        probe_u32("i", line);
        probe_u32("e", at + length < size ? (DWORD) q85_buffer[at + length] : 0);
        q85_fields(q85_name);
        probe_end();
        at += length;
        if (at < size && q85_buffer[at] == '\r') {
            at++;
        }
        if (at < size && q85_buffer[at] == '\n') {
            at++;
        }
        line++;
    }
}

static void q85_bin_phase(void)
{
    static char pair[MAX_PATH * 2 + 2];
    static char single[MAX_PATH + 2];
    HANDLE watch;
    DWORD length;
    DWORD removed;
    DWORD again;
    DWORD attributes;

    q85_phase("bin");
    if (q85_file_op == NULL) {
        q85_missing("bin", "SHFileOperationA");
        return;
    }
    attributes = GetFileAttributesA(Q85_BIN);
    probe_start("bpre");
    probe_hex("at", attributes);
    probe_end();
    if (q85_exists(Q85_BIN)) {
        /* Never another's bin: only one this probe makes is taken apart again. */
        return;
    }
    q85_key_save(Q85_K_BBLM, "bblm", HKEY_LOCAL_MACHINE, Q85_EXPLORER "\\BitBucket");
    q85_key_save(Q85_K_BBCU, "bbcu", HKEY_CURRENT_USER, Q85_EXPLORER "\\BitBucket");
    watch = q85_watch_start();
    probe_zero(single, sizeof(single));
    q85_copy(single, q85_paths[Q85_P_DEL1], MAX_PATH);
    q85_bin_delete("one", single, Q85_P_DEL1, Q85_PATHS);
    probe_zero(pair, sizeof(pair));
    q85_copy(pair, q85_paths[Q85_P_DEL2], MAX_PATH);
    length = q85_length(pair) + 1;
    q85_copy(pair + length, q85_paths[Q85_P_DELL], MAX_PATH);
    q85_bin_delete("two", pair, Q85_P_DEL2, Q85_P_DELL);
    probe_zero(single, sizeof(single));
    q85_copy(single, q85_paths[Q85_P_DIR], MAX_PATH);
    q85_bin_delete("dir", single, Q85_P_DIR, Q85_P_INNER);
    q85_watch_end(watch, "bin");
    attributes = GetFileAttributesA(Q85_BIN);
    probe_start("bdir");
    probe_hex("at", attributes);
    probe_end();
    q85_bin_list(Q85_BIN, 0);
    q85_bin_ini();
    q85_bin_info();
    q85_key_diff(Q85_K_BBLM, "bin");
    q85_key_diff(Q85_K_BBCU, "bin");
    removed = q85_remove_tree(Q85_BIN, 0);
    again = 0;
    if (q85_exists(Q85_BIN)) {
        /* Should the shell still hold INFO open, once more after a pause. */
        q85_pump(500);
        again = q85_remove_tree(Q85_BIN, 0);
    }
    attributes = GetFileAttributesA(Q85_BIN);
    probe_start("bgone");
    probe_u32("removed", removed);
    probe_u32("again", again);
    probe_u32("gone", (DWORD) (attributes == 0xFFFFFFFFUL));
    probe_end();
    probe_check(attributes == 0xFFFFFFFFUL, "bin_removed");
    q85_key_restore(Q85_K_BBLM);
    q85_key_restore(Q85_K_BBCU);
}

/* ---- tray ---------------------------------------------------------------------------- */

static LRESULT CALLBACK q85_notify_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if ((message == Q85_NI_CALLBACK || message == Q85_AB_CALLBACK) && q85_callback_count < 8) {
        q85_callbacks[q85_callback_count] = message;
        q85_callback_codes[q85_callback_count] = wparam;
        q85_callback_count++;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* The tray's own class, in this process: it keeps what SHELL32 sends it. */
static LRESULT CALLBACK q85_fake_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_COPYDATA && lparam != 0) {
        const COPYDATASTRUCT *copy = (const COPYDATASTRUCT *) lparam;

        if (q85_fake_count < 4) {
            Q85Fake *fake = &q85_fakes[q85_fake_count];
            DWORD index;

            fake->from = (HWND) wparam;
            fake->kind = copy->dwData;
            fake->size = copy->cbData;
            fake->bytes = copy->cbData < 96 ? copy->cbData : 96;
            if (copy->lpData == NULL) {
                fake->bytes = 0;
            }
            for (index = 0; index < fake->bytes; index++) {
                fake->data[index] = ((const BYTE *) copy->lpData)[index];
            }
            q85_fake_count++;
            /* A rectangle of the tray's own for the calls that bring one back. */
            if (fake->kind == 0 && fake->bytes >= 44) {
                DWORD asked = q85_get32(fake->data + 36);
                RECT *shared = (RECT *) q85_get32(fake->data + 40);

                if (shared != NULL && (asked == ABM_QUERYPOS || asked == ABM_SETPOS ||
                                       asked == ABM_GETTASKBARPOS)) {
                    SetRect(shared, 11, 22, 333, 444);
                }
            }
        }
        return (LRESULT) q85_fake_answer;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static HICON q85_make_icon(COLORREF colour)
{
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP mask = CreateBitmap(16, 16, 1, 1, NULL);
    HBITMAP image = CreateCompatibleBitmap(screen, 16, 16);
    HBRUSH brush = CreateSolidBrush(colour);
    HGDIOBJ old;
    ICONINFO info;
    HICON icon = NULL;
    RECT rect;

    if (dc != NULL && mask != NULL && image != NULL && brush != NULL) {
        SetRect(&rect, 2, 2, 14, 14);
        old = SelectObject(dc, mask);
        PatBlt(dc, 0, 0, 16, 16, WHITENESS);
        FillRect(dc, &rect, (HBRUSH) GetStockObject(BLACK_BRUSH));
        SelectObject(dc, image);
        PatBlt(dc, 0, 0, 16, 16, BLACKNESS);
        FillRect(dc, &rect, brush);
        SelectObject(dc, old);
        probe_zero(&info, sizeof(info));
        info.fIcon = TRUE;
        info.hbmMask = mask;
        info.hbmColor = image;
        icon = CreateIconIndirect(&info);
    }
    if (brush != NULL) {
        DeleteObject(brush);
    }
    if (image != NULL) {
        DeleteObject(image);
    }
    if (mask != NULL) {
        DeleteObject(mask);
    }
    if (dc != NULL) {
        DeleteDC(dc);
    }
    ReleaseDC(NULL, screen);
    return icon;
}

static void q85_register(const char *name, WNDPROC proc)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = proc;
    wc.hInstance = q85_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    RegisterClassA(&wc);
}

static void q85_work_area(const char *tag)
{
    RECT rect;

    SetRect(&rect, -1, -1, -1, -1);
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &rect, 0);
    probe_start("wa");
    probe_str("at", tag);
    probe_rect("rc", &rect);
    probe_end();
}

static void q85_fake_lines(void)
{
    DWORD index;

    for (index = 0; index < q85_fake_count; index++) {
        const Q85Fake *fake = &q85_fakes[index];
        const BYTE *data = fake->data;

        probe_start("fkr");
        probe_u32("i", index);
        probe_window("w", fake->from);
        probe_u32("dd", fake->kind);
        probe_u32("cb", fake->size);
        probe_end();
        if (fake->kind == 1 && fake->bytes >= 96) {
            probe_start("fkn");
            probe_hex("sig", q85_get32(data));
            probe_u32("m", q85_get32(data + 4));
            probe_u32("cb", q85_get32(data + 8));
            probe_window("hw", (HWND) q85_get32(data + 12));
            probe_hex("id", q85_get32(data + 16));
            probe_hex("fl", q85_get32(data + 20));
            probe_hex("cbm", q85_get32(data + 24));
            probe_str("ic", q85_get32(data + 28) == 0 ? "0" : "s");
            probe_end();
            q85_copy(q85_name, (const char *) data + 32, Q85_TEXT);
            q85_text_line("fkt", "tip", NULL, q85_name);
        } else if (fake->kind == 0 && fake->bytes >= 44) {
            RECT rect;

            SetRect(&rect, (int) q85_get32(data + 16), (int) q85_get32(data + 20),
                    (int) q85_get32(data + 24), (int) q85_get32(data + 28));
            probe_start("fka");
            probe_u32("cb", q85_get32(data));
            probe_window("hw", (HWND) q85_get32(data + 4));
            probe_hex("cbm", q85_get32(data + 8));
            probe_u32("e", q85_get32(data + 12));
            probe_rect("rc", &rect);
            probe_u32("lp", q85_get32(data + 32));
            probe_u32("m", q85_get32(data + 36));
            probe_str("sh", q85_get32(data + 40) == 0 ? "0" : "s");
            probe_u32("hi", (DWORD) (q85_get32(data + 40) >= 0x80000000UL));
            probe_end();
        } else {
            q85_hex_rows("fkb", "raw", data, fake->bytes, 96);
        }
    }
}

static void q85_callback_line(const char *c)
{
    DWORD index;

    probe_start("cbk");
    probe_str("c", c);
    probe_u32("n", q85_callback_count);
    for (index = 0; index < q85_callback_count && index < 3; index++) {
        static const char *const keys[3] = {"m0", "m1", "m2"};
        static const char *const codes[3] = {"w0", "w1", "w2"};

        probe_hex(keys[index], q85_callbacks[index]);
        probe_u32(codes[index], (DWORD) q85_callback_codes[index]);
    }
    probe_end();
    q85_callback_count = 0;
}

static void q85_notify_case(const char *c, DWORD message, HWND window, UINT id, UINT flags,
                            HICON icon, const char *tip, DWORD size)
{
    Q85NotifyData data;
    BOOL answer;
    DWORD error;

    probe_zero(&data, sizeof(data));
    data.cbSize = size;
    data.hWnd = window;
    data.uID = id;
    data.uFlags = flags;
    data.uCallbackMessage = Q85_NI_CALLBACK;
    data.hIcon = icon;
    q85_copy(data.szTip, tip, sizeof(data.szTip));
    q85_fake_count = 0;
    q85_arm();
    answer = q85_notify(message, &data);
    error = GetLastError();
    q85_pump(q85_tray != NULL ? 150 : 0);
    probe_start("ni");
    probe_str("c", c);
    probe_hex("r", (DWORD) answer);
    q85_err("e", error);
    probe_u32("fk", q85_fake_count);
    probe_end();
    q85_fake_lines();
    if (q85_callback_count != 0) {
        q85_callback_line(c);
    }
}

/* A strip at the screen's right edge: there a bar reserved for a moment moves no desktop icon. */
static void q85_appbar_case(const char *c, DWORD message, UINT edge, long left, long right,
                            DWORD size)
{
    Q85AppBar data;
    UINT answer;
    DWORD error;

    probe_zero(&data, sizeof(data));
    data.cbSize = size;
    data.hWnd = q85_notify_window;
    data.uCallbackMessage = Q85_AB_CALLBACK;
    data.uEdge = edge;
    SetRect(&data.rc, (int) left, 0, (int) right, 480);
    data.lParam = 0;
    q85_fake_count = 0;
    q85_arm();
    answer = q85_appbar(message, &data);
    error = GetLastError();
    q85_pump(q85_tray != NULL ? 150 : 0);
    probe_start("ab");
    probe_str("c", c);
    probe_hex("r", answer);
    q85_err("e", error);
    probe_rect("rc", &data.rc);
    probe_u32("ed", data.uEdge);
    probe_window("w", data.hWnd);
    probe_u32("fk", q85_fake_count);
    probe_end();
    q85_fake_lines();
    if (q85_callback_count != 0) {
        q85_callback_line(c);
    }
}

static HWND q85_tray_part;
static const char *q85_tray_part_class;

static BOOL CALLBACK q85_tray_child(HWND window, LPARAM parameter)
{
    RECT rect;
    DWORD *count = (DWORD *) parameter;
    long id;
    DWORD visible;

    q85_name[0] = '\0';
    GetClassNameA(window, q85_name, sizeof(q85_name));
    if (q85_tray_part_class != NULL) {
        if (lstrcmpA(q85_name, q85_tray_part_class) == 0) {
            q85_tray_part = window;
            return FALSE;
        }
        return TRUE;
    }
    GetWindowRect(window, &rect);
    id = (long) GetDlgCtrlID(window);
    visible = (DWORD) (IsWindowVisible(window) != 0);
    probe_start("trc");
    probe_u32("i", *count);
    probe_str("c", q85_name);
    probe_s32("id", id);
    probe_u32("v", visible);
    probe_rect("rc", &rect);
    probe_end();
    (*count)++;
    return *count < 16;
}

static void q85_tray_rect(const char *at)
{
    RECT rect;

    SetRect(&rect, 0, 0, 0, 0);
    q85_tray_part = NULL;
    q85_tray_part_class = "TrayNotifyWnd";
    if (q85_tray != NULL) {
        EnumChildWindows(q85_tray, (WNDENUMPROC) q85_tray_child, 0);
    }
    q85_tray_part_class = NULL;
    if (q85_tray_part != NULL) {
        GetWindowRect(q85_tray_part, &rect);
    }
    probe_start("trn");
    probe_str("at", at);
    probe_str("w", q85_tray_part != NULL ? "s" : "0");
    probe_rect("rc", &rect);
    probe_end();
}

static void q85_notify_all(DWORD tray_pid)
{
    q85_notify_case("add", NIM_ADD, q85_notify_window, Q85_NI_ID,
                    NIF_MESSAGE | NIF_ICON | NIF_TIP, q85_icon_a, "Q85 tray tip", 88);
    if (q85_tray != NULL) {
        q85_pump(800);
        q85_tray_rect("add");
        probe_shot("TR01", tray_pid);
    }
    q85_notify_case("add2", NIM_ADD, q85_notify_window, Q85_NI_ID,
                    NIF_MESSAGE | NIF_ICON | NIF_TIP, q85_icon_a, "Q85 again", 88);
    q85_notify_case("mod", NIM_MODIFY, q85_notify_window, Q85_NI_ID, NIF_ICON | NIF_TIP,
                    q85_icon_b, "Q85 modified tip", 88);
    q85_notify_case("modx", NIM_MODIFY, q85_notify_window, Q85_NI_ID + 1, NIF_TIP, NULL,
                    "Q85 none", 88);
    q85_notify_case("del", NIM_DELETE, q85_notify_window, Q85_NI_ID, 0, NULL, "", 88);
    if (q85_tray != NULL) {
        q85_pump(800);
        q85_tray_rect("del");
        probe_shot("TR02", tray_pid);
    }
    q85_notify_case("del2", NIM_DELETE, q85_notify_window, Q85_NI_ID, 0, NULL, "", 88);
    q85_notify_case("bad", 3, q85_notify_window, Q85_NI_ID, NIF_TIP, NULL, "Q85 bad", 88);
    q85_notify_case("cb0", NIM_ADD, q85_notify_window, Q85_NI_ID + 2, NIF_ICON | NIF_TIP,
                    q85_icon_a, "Q85 size 0", 0);
    q85_notify_case("cb0d", NIM_DELETE, q85_notify_window, Q85_NI_ID + 2, 0, NULL, "", 0);
    /* A real tray might keep an icon no window owns; only asked where there is none. */
    if (q85_tray == NULL) {
        q85_notify_case("nown", NIM_ADD, NULL, Q85_NI_ID + 3, NIF_ICON | NIF_TIP, q85_icon_a,
                        "Q85 no window", 88);
        q85_notify_case("nownd", NIM_DELETE, NULL, Q85_NI_ID + 3, 0, NULL, "", 88);
    }
}

static void q85_appbar_all(void)
{
    q85_work_area("pre");
    q85_appbar_case("gtp", ABM_GETTASKBARPOS, 0, 0, 0, 36);
    q85_appbar_case("gst", ABM_GETSTATE, 0, 0, 0, 36);
    q85_appbar_case("gah", ABM_GETAUTOHIDEBAR, ABE_BOTTOM, 0, 0, 36);
    q85_appbar_case("new", ABM_NEW, ABE_RIGHT, 0, 0, 36);
    q85_appbar_case("new2", ABM_NEW, ABE_RIGHT, 0, 0, 36);
    q85_appbar_case("qpos", ABM_QUERYPOS, ABE_RIGHT, 620, 640, 36);
    q85_appbar_case("spos", ABM_SETPOS, ABE_RIGHT, 620, 640, 36);
    q85_work_area("spos");
    q85_appbar_case("act", ABM_ACTIVATE, ABE_RIGHT, 620, 640, 36);
    q85_appbar_case("wpc", ABM_WINDOWPOSCHANGED, ABE_RIGHT, 620, 640, 36);
    q85_appbar_case("rem", ABM_REMOVE, ABE_RIGHT, 620, 640, 36);
    q85_work_area("rem");
    q85_appbar_case("rem2", ABM_REMOVE, ABE_RIGHT, 620, 640, 36);
    q85_appbar_case("cb0", ABM_GETTASKBARPOS, 0, 0, 0, 0);
    q85_appbar_case("cb40", ABM_GETTASKBARPOS, 0, 0, 0, 40);
    q85_appbar_case("bad", 10, 0, 0, 0, 36);
}

/* UnregisterClassA, taken by name: this project's kernel may lack it. */
static void q85_unregister(const char *name)
{
    Q85Unregister unregister =
        (Q85Unregister) GetProcAddress(GetModuleHandleA("USER32.DLL"), "UnregisterClassA");

    if (unregister != NULL) {
        unregister(name, q85_instance);
    }
}

/* The calls again, answered by a window of the tray's class that this process owns. */
static void q85_fake_tray(void)
{
    HWND fake;
    DWORD found;

    q85_register(Q85_TRAY_CLASS, q85_fake_proc);
    fake = CreateWindowExA(0, Q85_TRAY_CLASS, "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, q85_instance,
                           NULL);
    probe_name_window(fake, "ft");
    found = (DWORD) (FindWindowA(Q85_TRAY_CLASS, NULL) == fake);
    probe_start("fake");
    probe_str("w", fake != NULL ? "s" : "0");
    probe_u32("found", found);
    probe_end();
    if (fake == NULL) {
        q85_unregister(Q85_TRAY_CLASS);
        return;
    }
    q85_fake_answer = 0x851;
    q85_notify_case("fadd", NIM_ADD, q85_notify_window, Q85_NI_ID,
                    NIF_MESSAGE | NIF_ICON | NIF_TIP, q85_icon_a, "Q85 fake tip", 88);
    q85_fake_answer = 0x852;
    q85_notify_case("fmod", NIM_MODIFY, q85_notify_window, Q85_NI_ID, 0x7F, NULL,
                    "Q85 fake flags", 88);
    q85_fake_answer = 0x853;
    q85_notify_case("fdel", NIM_DELETE, q85_notify_window, Q85_NI_ID, 0, NULL, "", 0);
    q85_fake_answer = 0x854;
    q85_appbar_case("fnew", ABM_NEW, ABE_RIGHT, 0, 0, 36);
    q85_fake_answer = 0x855;
    q85_appbar_case("fqpos", ABM_QUERYPOS, ABE_RIGHT, 620, 640, 36);
    q85_fake_answer = 0x856;
    q85_appbar_case("fspos", ABM_SETPOS, ABE_LEFT, 0, 20, 36);
    q85_fake_answer = 0x857;
    q85_appbar_case("fgtp", ABM_GETTASKBARPOS, 0, 0, 0, 36);
    q85_fake_answer = 0x858;
    q85_appbar_case("fgst", ABM_GETSTATE, 0, 0, 0, 36);
    q85_fake_answer = 0x859;
    q85_appbar_case("frem", ABM_REMOVE, ABE_RIGHT, 0, 0, 0);
    q85_fake_answer = 0x85A;
    q85_appbar_case("fcb40", ABM_GETSTATE, 0, 0, 0, 40);
    DestroyWindow(fake);
    q85_unregister(Q85_TRAY_CLASS);
    found = (DWORD) (FindWindowA(Q85_TRAY_CLASS, NULL) != NULL);
    probe_start("fake");
    probe_str("w", "gone");
    probe_u32("found", found);
    probe_end();
}

static void q85_tray_phase(void)
{
    DWORD tray_pid = 0;
    DWORD count = 0;
    DWORD own;
    RECT rect;

    q85_phase("tray");
    q85_tray = FindWindowA(Q85_TRAY_CLASS, NULL);
    SetRect(&rect, 0, 0, 0, 0);
    if (q85_tray != NULL) {
        GetWindowThreadProcessId(q85_tray, &tray_pid);
        GetWindowRect(q85_tray, &rect);
    }
    own = (DWORD) q85_ours(q85_tray);
    probe_start("trw");
    probe_str("w", q85_tray != NULL ? "s" : "0");
    probe_u32("own", own);
    probe_rect("rc", &rect);
    probe_end();
    if (q85_tray != NULL) {
        EnumChildWindows(q85_tray, (WNDENUMPROC) q85_tray_child, (LPARAM) &count);
        q85_tray_rect("pre");
    }
    q85_register(Q85_NOTIFY_CLASS, q85_notify_proc);
    q85_notify_window = CreateWindowExA(0, Q85_NOTIFY_CLASS, "Q85 notify", WS_POPUP, 0, 0, 10, 10,
                                        NULL, NULL, q85_instance, NULL);
    probe_name_window(q85_notify_window, "nw");
    q85_icon_a = q85_make_icon(RGB(0, 160, 0));
    q85_icon_b = q85_make_icon(RGB(200, 0, 0));
    probe_start("trs");
    probe_str("nw", q85_notify_window != NULL ? "s" : "0");
    probe_str("ia", q85_icon_a != NULL ? "s" : "0");
    probe_str("ib", q85_icon_b != NULL ? "s" : "0");
    probe_end();
    if (q85_notify == NULL) {
        q85_missing("ni", "Shell_NotifyIconA");
    } else {
        q85_notify_all(tray_pid);
    }
    if (q85_appbar == NULL) {
        q85_missing("ab", "SHAppBarMessage");
    } else {
        q85_appbar_all();
    }
    if (q85_tray == NULL && q85_notify != NULL && q85_appbar != NULL) {
        q85_fake_tray();
    }
    if (q85_notify_window != NULL) {
        DestroyWindow(q85_notify_window);
    }
    q85_pump(50);
    if (q85_icon_a != NULL) {
        DestroyIcon(q85_icon_a);
    }
    if (q85_icon_b != NULL) {
        DestroyIcon(q85_icon_b);
    }
}

/* ---- Q85RISK: the browse dialogs, in children ------------------------------------------ */

static int q85_seek_skip_ok(HWND window, HWND skip)
{
    return window != skip && q85_is_dialog(window);
}

static BOOL CALLBACK q85_seek_one(HWND window, LPARAM parameter)
{
    Q85Seek *seek = (Q85Seek *) parameter;

    if (q85_seek_skip_ok(window, seek->skip)) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

static HWND q85_seek(HWND skip)
{
    Q85Seek seek;

    seek.found = NULL;
    seek.skip = skip;
    EnumWindows((WNDENUMPROC) q85_seek_one, (LPARAM) &seek);
    return seek.found;
}

static BOOL CALLBACK q85_guard_one(HWND window, LPARAM parameter)
{
    (void) parameter;
    if (q85_is_dialog(window)) {
        PostMessageA(window, WM_COMMAND, (q85_guard_posts & 1) ? IDOK : IDCANCEL, 0);
        q85_guard_posts++;
    }
    return TRUE;
}

/* Past its deadline, IDCANCEL and IDOK in turn to every dialog of this process. */
static DWORD WINAPI q85_guard(LPVOID parameter)
{
    (void) parameter;
    while (!q85_guard_stop) {
        Sleep(250);
        if (!q85_guard_stop && (long) (GetTickCount() - q85_guard_until) >= 0) {
            EnumWindows((WNDENUMPROC) q85_guard_one, 0);
            Sleep(250);
        }
    }
    return 0;
}

static HANDLE q85_guard_start(DWORD ms)
{
    DWORD id;

    q85_guard_stop = 0;
    q85_guard_posts = 0;
    q85_guard_until = GetTickCount() + ms;
    return CreateThread(NULL, 0, q85_guard, NULL, 0, &id);
}

static void q85_guard_end(HANDLE thread)
{
    q85_guard_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 3000);
        CloseHandle(thread);
    }
}

static HWND q85_child_of_class(HWND parent, const char *name)
{
    HWND child;

    for (child = GetWindow(parent, GW_CHILD); child != NULL;
         child = GetWindow(child, GW_HWNDNEXT)) {
        q85_name[0] = '\0';
        GetClassNameA(child, q85_name, sizeof(q85_name));
        if (lstrcmpiA(q85_name, name) == 0) {
            return child;
        }
    }
    return NULL;
}

static void q85_control_lines(const char *tag, HWND dialog)
{
    static char text[128];
    HWND child;
    DWORD index = 0;

    for (child = GetWindow(dialog, GW_CHILD); child != NULL && index < 24;
         child = GetWindow(child, GW_HWNDNEXT)) {
        RECT rect;
        long id;
        DWORD style;
        DWORD ex_style;
        DWORD visible;
        DWORD enabled;

        q85_name[0] = '\0';
        GetClassNameA(child, q85_name, sizeof(q85_name));
        text[0] = '\0';
        GetWindowTextA(child, text, sizeof(text));
        GetWindowRect(child, &rect);
        MapWindowPoints(NULL, dialog, (POINT *) &rect, 2);
        id = (long) GetDlgCtrlID(child);
        style = (DWORD) GetWindowLongA(child, GWL_STYLE);
        ex_style = (DWORD) GetWindowLongA(child, GWL_EXSTYLE);
        visible = (DWORD) (IsWindowVisible(child) != 0);
        enabled = (DWORD) (IsWindowEnabled(child) != 0);
        probe_start("ctl");
        probe_str("f", tag);
        probe_u32("i", index);
        probe_str("c", q85_name);
        probe_s32("id", id);
        probe_hex("st", style);
        probe_u32("v", visible);
        probe_u32("en", enabled);
        probe_rect("rc", &rect);
        probe_end();
        probe_start("ctlx");
        probe_str("f", tag);
        probe_u32("i", index);
        probe_hex("ex", ex_style);
        probe_end();
        q85_text_line("ctlt", tag, NULL, text);
        index++;
    }
}

static void q85_dialog_lines(const char *tag, HWND dialog)
{
    RECT rect;
    RECT client;
    HWND owner = GetWindow(dialog, GW_OWNER);
    HWND focus = GetFocus();
    HWND front = GetForegroundWindow();
    LRESULT defid = SendMessageA(dialog, DM_GETDEFID, 0, 0);
    long focus_id = focus != NULL ? (long) GetDlgCtrlID(focus) : -1;
    DWORD style = (DWORD) GetWindowLongA(dialog, GWL_STYLE);
    DWORD ex_style = (DWORD) GetWindowLongA(dialog, GWL_EXSTYLE);
    const char *whose = front == dialog    ? "dlg"
                        : front == NULL    ? "null"
                        : q85_ours(front) ? "ours"
                                          : "other";

    q85_text[0] = '\0';
    GetWindowTextA(dialog, q85_text, sizeof(q85_text));
    GetWindowRect(dialog, &rect);
    GetClientRect(dialog, &client);
    probe_start("dlg");
    probe_str("f", tag);
    probe_str("t", q85_text);
    probe_rect("rc", &rect);
    probe_hex("st", style);
    probe_hex("ex", ex_style);
    probe_end();
    probe_start("dlgo");
    probe_str("f", tag);
    probe_window("own", owner);
    probe_s32("foc", focus_id);
    probe_hex("def", (DWORD) defid);
    probe_str("fg", whose);
    probe_rect("cl", &client);
    probe_end();
    q85_control_lines(tag, dialog);
}

static void q85_tree_entry(const char *tag, HWND tree, LPARAM item, DWORD index, DWORD depth,
                           LPARAM caret)
{
    static char text[MAX_PATH];
    Q85TvItem entry;

    probe_zero(&entry, sizeof(entry));
    text[0] = '\0';
    entry.mask = Q85_TVIF_ALL;
    entry.hItem = item;
    entry.stateMask = 0xFFFF;
    entry.pszText = text;
    entry.cchTextMax = sizeof(text);
    SendMessageA(tree, Q85_TVM_GETITEMA, 0, (LPARAM) &entry);
    text[MAX_PATH - 1] = '\0';
    probe_start("tvi");
    probe_str("f", tag);
    probe_u32("i", index);
    probe_u32("d", depth);
    probe_hex("st", entry.state);
    probe_s32("ch", entry.cChildren);
    probe_u32("cur", (DWORD) (item == caret));
    probe_s32("sii", entry.iImage);
    probe_s32("ssi", entry.iSelectedImage);
    probe_end();
    q85_text_line("tvt", tag, NULL, text);
}

/* The tree's items depth first, four levels and 32 items at most. */
static void q85_tree_lines(const char *tag, HWND dialog)
{
    HWND tree = q85_child_of_class(dialog, "SysTreeView32");
    LPARAM stack[5];
    LPARAM item;
    LPARAM next;
    LPARAM caret;
    DWORD depth = 0;
    DWORD index = 0;

    if (tree == NULL) {
        probe_start("tv");
        probe_str("f", tag);
        probe_str("tree", "none");
        probe_end();
        return;
    }
    caret = SendMessageA(tree, Q85_TVM_GETNEXTITEM, Q85_TVGN_CARET, 0);
    probe_start("tv");
    probe_str("f", tag);
    probe_s32("n", (long) SendMessageA(tree, Q85_TVM_GETCOUNT, 0, 0));
    probe_str("sel", caret != 0 ? "s" : "0");
    probe_end();
    item = SendMessageA(tree, Q85_TVM_GETNEXTITEM, Q85_TVGN_ROOT, 0);
    while (item != 0 && index < 32) {
        q85_tree_entry(tag, tree, item, index, depth, caret);
        index++;
        next = SendMessageA(tree, Q85_TVM_GETNEXTITEM, Q85_TVGN_CHILD, item);
        if (next != 0 && depth < 4) {
            stack[depth] = item;
            depth++;
            item = next;
            continue;
        }
        next = SendMessageA(tree, Q85_TVM_GETNEXTITEM, Q85_TVGN_NEXT, item);
        while (next == 0 && depth > 0) {
            depth--;
            next = SendMessageA(tree, Q85_TVM_GETNEXTITEM, Q85_TVGN_NEXT, stack[depth]);
        }
        item = next;
    }
}

static int CALLBACK q85_bf_callback(HWND dialog, UINT message, LPARAM lparam, LPARAM data)
{
    (void) data;
    if (q85_bf_order_count + 1 < sizeof(q85_bf_order)) {
        q85_bf_order[q85_bf_order_count] = message == BFFM_INITIALIZED   ? 'I'
                                           : message == BFFM_SELCHANGED ? 'S'
                                                                        : '?';
        q85_bf_order_count++;
        q85_bf_order[q85_bf_order_count] = '\0';
    }
    if (message == BFFM_INITIALIZED) {
        q85_bf_dialog = dialog;
        q85_bf_init_tick = q85_bf_ticks;
    } else if (message == BFFM_SELCHANGED) {
        q85_bf_selections++;
        q85_bf_selected[0] = '\0';
        if (q85_path_of != NULL && lparam != 0 &&
            !q85_path_of((const void *) lparam, q85_bf_selected)) {
            q85_bf_selected[0] = '\0';
        }
    }
    return 0;
}

/* A box that is not the browse dialog: read once, then IDCANCEL, IDOK, WM_CLOSE. */
static void q85_bf_box(HWND box)
{
    DWORD index;

    for (index = 0; index < q85_bf_box_count; index++) {
        if (q85_bf_boxes[index] == box) {
            q85_bf_box_rounds[index]++;
            PostMessageA(box, q85_bf_box_rounds[index] % 2 ? WM_CLOSE : WM_COMMAND, IDOK, 0);
            return;
        }
    }
    if (q85_bf_box_count < 4) {
        q85_bf_boxes[q85_bf_box_count] = box;
        q85_bf_box_rounds[q85_bf_box_count] = 0;
        q85_bf_box_count++;
        q85_dialog_lines("box", box);
        PostMessageA(box, WM_COMMAND, IDCANCEL, 0);
    }
}

/*
 * The browse dialog is read and shot two ticks after BFFM_INITIALIZED, once
 * it is up and painted (the callback comes before the dialog shows), then
 * cancelled. It answers an int, as the 1994 headers' TIMERPROC has it.
 */
static int CALLBACK q85_bf_tick(HWND window, UINT message, UINT id, DWORD time)
{
    HWND dialog = q85_bf_dialog;
    HWND box;

    (void) window;
    (void) message;
    (void) id;
    (void) time;
    if (q85_bf_in_tick) {
        return 0;
    }
    q85_bf_in_tick = 1;
    q85_bf_ticks++;
    box = q85_seek(dialog);
    if (box != NULL) {
        q85_bf_box(box);
    } else if (!q85_bf_done && dialog != NULL && IsWindow(dialog) && IsWindowVisible(dialog) &&
               q85_bf_ticks >= q85_bf_init_tick + 2) {
        q85_dialog_lines(q85_bf_tag, dialog);
        q85_tree_lines(q85_bf_tag, dialog);
        probe_shot(q85_bf_shot, 0);
        q85_bf_done = 1;
        PostMessageA(dialog, WM_COMMAND, IDCANCEL, 0);
    } else if (q85_bf_ticks >= Q85_TICKS_MAX) {
        q85_bf_done = 1;
        if (dialog != NULL && IsWindow(dialog)) {
            PostMessageA(dialog, WM_COMMAND, IDCANCEL, 0);
        }
    }
    q85_bf_in_tick = 0;
    return 0;
}

static void q85_browse_kid(DWORD role)
{
    static char display[MAX_PATH];
    static char path[MAX_PATH];
    Q85BrowseInfo info;
    HANDLE guard;
    void *pidl;
    DWORD start;
    DWORD elapsed;
    DWORD error;
    DWORD left;
    int net = role == Q85_KID_BFNET;

    probe_begin(Q85_RISK_ID);
    q85_bind(1);
    q85_bf_tag = net ? "bfn" : "bfd";
    q85_bf_shot = net ? "BF01" : "BF02";
    if (q85_browse == NULL) {
        q85_missing("bfm", "SHBrowseForFolderA");
        ExitProcess(Q85_CODE | 0xEE);
    }
    q85_register(Q85_OWNER_CLASS, DefWindowProcA);
    q85_bf_owner = CreateWindowExA(0, Q85_OWNER_CLASS, "Q85 owner",
                                   WS_OVERLAPPEDWINDOW | WS_VISIBLE, 200, 150, 240, 120, NULL,
                                   NULL, q85_instance, NULL);
    probe_name_window(q85_bf_owner, "ow");
    SetForegroundWindow(q85_bf_owner);
    q85_pump(150);
    probe_zero(&info, sizeof(info));
    display[0] = '~';
    display[1] = 'K';
    display[2] = '\0';
    info.hwndOwner = q85_bf_owner;
    info.pidlRoot = net ? (const void *) (DWORD) CSIDL_NETWORK : NULL;
    info.pszDisplayName = display;
    info.lpszTitle = net ? "Q85 computer" : "Q85 folder";
    info.ulFlags = net ? BIF_BROWSEFORCOMPUTER : BIF_RETURNONLYFSDIRS;
    info.lpfn = q85_bf_callback;
    info.lParam = 0x85;
    info.iImage = (int) Q85_KEPT_INDEX;
    probe_start("bfa");
    probe_str("f", q85_bf_tag);
    probe_hex("fl", info.ulFlags);
    probe_u32("root", net ? CSIDL_NETWORK : 0);
    probe_str("own", q85_bf_owner != NULL ? "s" : "0");
    probe_end();
    guard = q85_guard_start(net ? 6500 : 5000);
    SetTimer(q85_bf_owner, Q85_TIMER, Q85_TICK_MS, (TIMERPROC) q85_bf_tick);
    q85_arm();
    start = GetTickCount();
    pidl = q85_browse(&info);
    elapsed = GetTickCount() - start;
    error = GetLastError();
    KillTimer(q85_bf_owner, Q85_TIMER);
    q85_guard_end(guard);
    probe_start("bfr");
    probe_str("f", q85_bf_tag);
    probe_str("r", pidl != NULL ? "s" : "0");
    q85_err("e", error);
    probe_u32("el", q85_bucket(elapsed));
    probe_str("ord", q85_bf_order_count != 0 ? q85_bf_order : "-");
    probe_u32("sel", q85_bf_selections);
    probe_u32("tk", q85_bf_ticks);
    probe_u32("gd", (DWORD) q85_guard_posts);
    probe_u32("bx", q85_bf_box_count);
    probe_u32("read", (DWORD) (q85_bf_done && q85_bf_dialog != NULL));
    probe_end();
    left = (DWORD) (q85_seek(NULL) != NULL);
    probe_start("bfo");
    probe_str("f", q85_bf_tag);
    probe_str("dn", q85_text_state(display));
    if (info.iImage == (int) Q85_KEPT_INDEX) {
        probe_str("img", "k");
    } else {
        probe_s32("sii", info.iImage);
    }
    probe_u32("left", left);
    probe_end();
    if (q85_bf_selections != 0) {
        q85_text_line("bfs", q85_bf_tag, NULL, q85_bf_selected);
    }
    if (pidl != NULL) {
        path[0] = '\0';
        if (q85_path_of != NULL) {
            q85_path_of(pidl, path);
        }
        q85_text_line("bfp", q85_bf_tag, NULL, path);
        if (q85_shfree != NULL) {
            q85_shfree(pidl);
        }
    }
    DestroyWindow(q85_bf_owner);
    q85_pump(50);
    ExitProcess(Q85_CODE | role);
}

/* ---- Q85RISK: RegConnectRegistryA, in children --------------------------------------- */

static Q85Connect q85_connect;

static void q85_connect_case(const char *c, LPCSTR machine, HKEY root, int with_result)
{
    HKEY key = (HKEY) Q85_KEPT;
    LONG answer;
    DWORD start;
    DWORD elapsed;
    DWORD error;

    q85_arm();
    start = GetTickCount();
    answer = q85_connect(machine, root, with_result ? &key : NULL);
    elapsed = GetTickCount() - start;
    error = GetLastError();
    probe_start("rcn");
    probe_str("c", c);
    probe_s32("r", answer);
    q85_err("e", error);
    probe_str("k", key == (HKEY) Q85_KEPT ? "k"
                   : key == NULL          ? "0"
                   : key == root          ? "root"
                                          : "other");
    probe_u32("el", q85_tenths(elapsed));
    probe_end();
    if (answer == ERROR_SUCCESS && key != NULL && key != (HKEY) Q85_KEPT) {
        HKEY sub = NULL;
        LONG opened = RegOpenKeyExA(key, "Software", 0, KEY_READ, &sub);

        if (opened == ERROR_SUCCESS) {
            RegCloseKey(sub);
        }
        probe_start("rco");
        probe_str("c", c);
        probe_s32("open", opened);
        if (key != root) {
            probe_s32("close", RegCloseKey(key));
        }
        probe_end();
    }
}

static void q85_connect_kid(DWORD role)
{
    static char name[MAX_PATH];
    static char unc[MAX_PATH + 4];
    HMODULE advapi = LoadLibraryA("ADVAPI32.DLL");
    FARPROC by_name = NULL;
    FARPROC by_ordinal = NULL;
    DWORD size = MAX_PATH;
    BOOL named;

    probe_begin(Q85_RISK_ID);
    if (advapi != NULL) {
        by_name = GetProcAddress(advapi, "RegConnectRegistryA");
        by_ordinal = GetProcAddress(advapi, (LPCSTR) (DWORD) 152);
    }
    q85_connect = (Q85Connect) (by_name != NULL ? by_name : by_ordinal);
    probe_start("rcb");
    probe_u32("role", role);
    probe_str("byn", by_name != NULL ? "s" : "0");
    probe_str("byo", by_ordinal != NULL ? "s" : "0");
    probe_u32("same", (DWORD) (by_name != NULL && by_name == by_ordinal));
    probe_end();
    if (q85_connect == NULL) {
        ExitProcess(Q85_CODE | 0xEE);
    }
    if (role == Q85_KID_RCLOCAL) {
        q85_connect_case("nul", NULL, HKEY_LOCAL_MACHINE, 1);
        q85_connect_case("emp", "", HKEY_LOCAL_MACHINE, 1);
        q85_connect_case("nulcu", NULL, HKEY_CURRENT_USER, 1);
        q85_connect_case("nulus", NULL, HKEY_USERS, 1);
        q85_connect_case("badk", NULL, (HKEY) 0x1234, 1);
        q85_connect_case("badk7", NULL, (HKEY) 0x80000007UL, 1);
        q85_connect_case("nores", NULL, HKEY_LOCAL_MACHINE, 0);
    } else if (role == Q85_KID_RCNOSUCH) {
        q85_connect_case("nosuch", "\\\\NOSUCH", HKEY_LOCAL_MACHINE, 1);
        q85_connect_case("nosuch2", "NOSUCH", HKEY_LOCAL_MACHINE, 1);
        q85_connect_case("nosuchu", "\\\\NOSUCH", HKEY_USERS, 1);
    } else {
        name[0] = '\0';
        named = GetComputerNameA(name, &size);
        probe_start("rcm");
        probe_u32("r", (DWORD) named);
        probe_u32("n", q85_length(name));
        probe_end();
        q85_copy(unc, "\\\\", sizeof(unc));
        q85_copy(unc + 2, name, MAX_PATH);
        q85_connect_case("self", unc, HKEY_LOCAL_MACHINE, 1);
        q85_connect_case("self2", name, HKEY_LOCAL_MACHINE, 1);
        q85_connect_case("selfu", unc, HKEY_USERS, 1);
    }
    ExitProcess(Q85_CODE | role);
}

/* One risky child: started, waited for, ended if it has to be. */
static void q85_kid_case(DWORD role, const char *tag, DWORD limit)
{
    PROCESS_INFORMATION process;
    DWORD start;
    DWORD code = 0;
    int killed = 0;
    BOOL spawned;

    if (q85_too_late(tag, Q85_RISK_LATE_MS)) {
        return;
    }
    start = GetTickCount();
    spawned = q85_kid_spawn(role, &process);
    if (spawned) {
        code = q85_kid_finish(&process, limit, &killed);
    }
    probe_start("kid");
    probe_str("c", tag);
    probe_u32("spawned", (DWORD) spawned);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_u32("el", q85_bucket(GetTickCount() - start));
    probe_end();
}

static void q85_risky(void)
{
    q85_phase("browse");
    q85_kid_case(Q85_KID_BFNET, "bfnet", Q85_BFNET_MS);
    q85_kid_case(Q85_KID_BFDIR, "bfdir", Q85_BFDIR_MS);
    q85_phase("connect");
    q85_kid_case(Q85_KID_RCLOCAL, "rclocal", Q85_RC_MS);
    q85_kid_case(Q85_KID_RCNOSUCH, "rcnosuch", Q85_RC_MS);
    q85_kid_case(Q85_KID_RCSELF, "rcself", Q85_RC_MS);
}

/* ---- the entry ---------------------------------------------------------------------- */

static void q85_kid(DWORD role)
{
    q85_paths_build();
    if (role == Q85_KID_RECENT) {
        q85_recent_kid();
    }
    if (role == Q85_KID_BFNET || role == Q85_KID_BFDIR) {
        q85_browse_kid(role);
    }
    if (role >= Q85_KID_RCLOCAL && role <= Q85_KID_RCSELF) {
        q85_connect_kid(role);
    }
    ExitProcess(Q85_CODE | 0xFF);
}

void w95t_entry(void)
{
    HANDLE watch;
    int risky;
    int tray;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    q85_started = GetTickCount();
    q85_instance = GetModuleHandleA(NULL);
    if (probe_has_argument(Q85_KID)) {
        q85_kid(probe_argument_hex(Q85_KID));
    }
    risky = probe_has_argument(Q85_RISKY);
    tray = !risky && probe_has_argument(Q85_TRAYED);
    q85_id = risky ? Q85_RISK_ID : tray ? Q85_TRAY_ID : Q85_ID;
    probe_begin(q85_id);
    probe_in_init(q85_id);
    probe_env("start");
    q85_paths_build();
    q85_bind(0);
    q85_cell_make();
    probe_start("cell");
    probe_str("dib", q85_cell_bits != NULL ? "s" : "0");
    probe_end();
    if (risky) {
        q85_risky();
    } else if (tray) {
        q85_setup();
        q85_tray_phase();
        watch = q85_watch_start();
        q85_watch_case = "info";
        q85_info_phase(1);
        q85_watch_case = "csidl";
        q85_csidl_phase();
        q85_watch_end(watch, "info");
        q85_cleanup();
    } else {
        q85_setup();
        if (!q85_too_late("recent", Q85_LATE_MS)) {
            q85_recent_phase();
        }
        if (!q85_too_late("bin", Q85_LATE_MS)) {
            q85_bin_phase();
        }
        if (!q85_too_late("tray", Q85_LATE_MS)) {
            q85_tray_phase();
        }
        /* An empty drive or a virtual folder might bring a box: the watchdog closes it. */
        watch = q85_watch_start();
        q85_watch_case = "info";
        q85_info_phase(0);
        if (!q85_too_late("edge", Q85_LATE_MS)) {
            q85_watch_case = "edge";
            q85_edge_phase();
        }
        q85_watch_case = "csidl";
        q85_csidl_phase();
        q85_watch_end(watch, "info");
        q85_cleanup();
    }
    q85_cell_free();
    q85_phase_end();
    probe_env("end");
    probe_finish();
}
