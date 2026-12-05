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
 * SHELL32's calls past Q79SHEX, Q80SHL, Q85SHL2 and Q98SHL3, for the rules
 * this project's SHELL32 keeps without a measure: the names and types
 * SHGetFileInfoA gives, the special folders' items, the shell's allocator,
 * FindExecutableA's last error, change notifications, a missing document's
 * shortcut, ShellExecuteA's search for a bare name, and ShellExecuteA on a
 * folder with Explorer and with no shell. Five entries share this program,
 * each with its own trace and every phase announced on a "phase" line:
 *
 *   Q100SHL (/calls), copy A, among the programs that change system state:
 *     - classes: HKEY_CLASSES_ROOT's lnkfile, exefile, .lnk and .exe, key by
 *       key with every value, read only;
 *     - types: SHGetFileInfoA's name, type and attributes for files with no
 *       extension, with an unknown one of four letters and of one, a
 *       mixed-case file named as on disk and typed in lower case, C:\WINDOWS
 *       typed in lower case, and D:, whose label is read beside;
 *     - exetype: SHGFI_EXETYPE on this program copied under .BAT, .COM, no
 *       extension and .TXT, and on text files named .COM, .EXE, .BAT and .PIF
 *       and an empty .BAT (by name, or by what the file holds?);
 *     - link: a shortcut to C:\WINDOWS\NOTEPAD.EXE this program writes itself,
 *       byte for byte as SHELL32 writes one, and SHGetFileInfoA on it;
 *     - special: the item lists of CSIDL_CONTROLS, PRINTERS, DRIVES,
 *       BITBUCKET and NETWORK, byte for byte;
 *     - malloc: SHGetMalloc's object, where it lives, its QueryInterface for
 *       IUnknown, IMalloc and two interfaces it is not; in children:
 *       SHGetMalloc(NULL), QueryInterface with no place and with no IID, and
 *       SHGetMalloc in a process that loaded OLE32 first (whose allocator?);
 *     - fexe: FindExecutableA on a folder, a text document and "", with PATH
 *       and without, each with the last error it leaves;
 *     - notify, in a child: SHChangeNotifyRegister (#2) for a window of its
 *       own, then SHChangeNotify without SHCNF_FLUSH, with it, twice 0.5 s
 *       apart, and SHCNE_RENAMEITEM with two paths of over 220 characters:
 *       when each message comes and what its items name.
 *   Q100SHLR (/recent), copy A, the same block: SHAddToRecentDocs for missing
 *     documents with the stack below the call filled first, right after an
 *     existing document and again (what the shortcut's header holds for a
 *     missing target), and for MiXed.txt, lower.txt and UPPER.TXT (each
 *     shortcut's last item: its name, its 8.3 alias and its attributes); then
 *     the Recent folder and RecentDocs put back as Q85SHL2 does.
 *   Q100SHLX (/search), copy A, the same block: ShellExecuteA of a bare name
 *     found only in lpDirectory, only in the current folder, in both, in
 *     neither of them while lpDirectory names another, only on PATH, only
 *     beside this program, and nowhere; the program started is a copy of this
 *     one, which writes its own path to a file and ends.
 *   Q100SHLF (/folder), copy B under Explorer: ShellExecuteA on a folder with
 *     no window twice (the answer, the same both times?), and with an owner
 *     window that answers SEN_DDEEXECUTE with 0 and then with 1: what the
 *     owner is sent, the answer, the folder window that opens (when, its
 *     title, whose), each closed after.
 *   Q100SHLN (/noshell), copy T1 under Program Manager: ShellExecuteA on a
 *     folder with no shell, in a child (SHELL32 starts Explorer.exe and waits
 *     for it up to 60 s): the answer and its time, the Explorer that came and
 *     its window; then the same call again from this process while that
 *     Explorer runs; the windows closed and that Explorer seen to end.
 *
 * Every SHELL32 call is taken with GetProcAddress, the unnamed ones by
 * ordinal, so the program starts where SHELL32 lacks them and says so. The
 * children write their own lines while this process waits, never a verdict;
 * those that may fault write none and answer through their exit codes.
 * /calls works in C:\W95T\TMP\Q1SH, /recent in C:\W95T\TMP\Q1SR, /search in
 * C:\W95T\TMP\Q1SX, /folder and /noshell in a folder of their own; each is
 * removed at the end, and PATH and the current folder are put back. /folder
 * refuses to run ("skip|nocopyb") without C:\W95T\COPYB.TXT and passes with
 * "absent" where no taskbar is: Explorer keeps each closed window's view.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include "W95X.H"

#define QSH_CALLS_ID "Q100SHL"
#define QSH_RECENT_ID "Q100SHLR"
#define QSH_SEARCH_ID "Q100SHLX"
#define QSH_FOLDER_ID "Q100SHLF"
#define QSH_NOSHELL_ID "Q100SHLN"
#define QSH_RECENT_WORD "/recent"
#define QSH_SEARCH_WORD "/search"
#define QSH_FOLDER_WORD "/folder"
#define QSH_NOSHELL_WORD "/noshell"
#define QSH_KID "/q1sk"
#define QSH_RUN_WORD "/q1sx"
#define QSH_DEPTH "Q1SHDEPTH"
#define QSH_CODE 0x10050000UL
#define QSH_SENTINEL 0x1515UL
#define QSH_KEPT 0xC0DEC0DEUL
#define QSH_KEPT_ATTR 0xA5A5A5A5UL
#define QSH_MARKER "C:\\W95T\\COPYB.TXT"
#define QSH_TMP "C:\\W95T\\TMP"
#define QSH_WORK "C:\\W95T\\TMP\\Q1SH"
#define QSH_RWORK "C:\\W95T\\TMP\\Q1SR"
#define QSH_XWORK "C:\\W95T\\TMP\\Q1SX"
#define QSH_RAN "C:\\W95T\\TMP\\Q1SX\\RAN.TXT"
#define QSH_FWORK "C:\\W95T\\TMP\\Q1SF"
#define QSH_NWORK "C:\\W95T\\TMP\\Q1SN"
#define QSH_OWNER_CLASS "W95T_Q1SO"
#define QSH_NOTIFY_CLASS "W95T_Q1SN"
#define QSH_EXPLORER "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer"
#define QSH_TEXT 64

/* Past this a phase is skipped with a "late" line: TSTRUN ends an entry at 60 s. */
#define QSH_LATE_MS 28000UL
#define QSH_KID_MS 6000UL
#define QSH_NOTIFY_KID_MS 16000UL
#define QSH_NOSHELL_KID_MS 30000UL
#define QSH_RAN_MS 3000UL
#define QSH_WINDOW_MS 3000UL

/* The children's roles, by number. */
#define QSH_K_MALLOC_NULL 1
#define QSH_K_QI_NULL 2
#define QSH_K_QI_NOIID 3
#define QSH_K_OLE 4
#define QSH_K_NOTIFY 5
#define QSH_K_NOSHELL 6

/* The icon cell icons are drawn into for their CRCs. */
#define QSH_CELL 48
#define QSH_TEAL RGB(0, 128, 128)
#define QSH_WHITE RGB(255, 255, 255)

/* ---- Windows 95's shell names, which the 1994 headers predate ------------------------ */

#define QSH_SHGFI_SMALLICON 0x00000001
#define QSH_SHGFI_USEFILEATTRIBUTES 0x00000010
#define QSH_SHGFI_ICON 0x00000100
#define QSH_SHGFI_DISPLAYNAME 0x00000200
#define QSH_SHGFI_TYPENAME 0x00000400
#define QSH_SHGFI_ATTRIBUTES 0x00000800
#define QSH_SHGFI_ICONLOCATION 0x00001000
#define QSH_SHGFI_EXETYPE 0x00002000
#define QSH_SHGFI_SYSICONINDEX 0x00004000
#define QSH_SHGFI_LINKOVERLAY 0x00008000
#define QSH_SHARD_PATH 0x00000002
#define QSH_CSIDL_DESKTOP 0x0000
#define QSH_CSIDL_CONTROLS 0x0003
#define QSH_CSIDL_PRINTERS 0x0004
#define QSH_CSIDL_RECENT 0x0008
#define QSH_CSIDL_BITBUCKET 0x000A
#define QSH_CSIDL_DRIVES 0x0011
#define QSH_CSIDL_NETWORK 0x0012
#define QSH_SHCNE_RENAMEITEM 0x00000001L
#define QSH_SHCNE_CREATE 0x00000002L
#define QSH_SHCNE_UPDATEITEM 0x00002000L
#define QSH_SHCNE_ALLEVENTS 0x7FFFFFFFL
#define QSH_SHCNF_PATH 0x0001
#define QSH_SHCNF_FLUSH 0x1000
#define QSH_SHCNRF_INTERRUPT 0x0001
#define QSH_SHCNRF_SHELL 0x0002
#define QSH_NOTIFY_MESSAGE (WM_USER + 0x55)
/* WM_NOTIFY's code to the owner before a folder's DDE (PROVISIONAL). */
#define QSH_SEN_DDEEXECUTE 0xFFFFFDDAUL

typedef struct QshGuid
{
    DWORD d1;
    WORD d2;
    WORD d3;
    BYTE d4[8];
} QshGuid;

typedef struct QshFileInfo
{
    HICON hIcon;
    int iIcon;
    DWORD dwAttributes;
    char szDisplayName[MAX_PATH];
    char szTypeName[80];
} QshFileInfo;

/* The shell's IMalloc, as its vtable is laid out. */
typedef struct QshMallocVtbl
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
} QshMallocVtbl;

typedef struct QshMalloc
{
    const QshMallocVtbl *vtbl;
} QshMalloc;

/* SHChangeNotifyRegister's entry, as SHELL32 #2 takes it. */
typedef struct QshNotifyEntry
{
    const void *pidl;
    BOOL recursive;
} QshNotifyEntry;

/* Toolhelp's process entry, which the 1994 headers predate. */
typedef struct QshProcessEntry
{
    DWORD dwSize;
    DWORD cntUsage;
    DWORD th32ProcessID;
    DWORD th32DefaultHeapID;
    DWORD th32ModuleID;
    DWORD cntThreads;
    DWORD th32ParentProcessID;
    LONG pcPriClassBase;
    DWORD dwFlags;
    char szExeFile[MAX_PATH];
} QshProcessEntry;

typedef DWORD(WINAPI *QshGetFileInfo)(LPCSTR path, DWORD attributes, QshFileInfo *info, UINT size,
                                      UINT flags);
typedef LONG(WINAPI *QshSpecialFolder)(HWND owner, int folder, void **pidl);
typedef BOOL(WINAPI *QshPathFromList)(const void *pidl, LPSTR path);
typedef LONG(WINAPI *QshGetMalloc)(QshMalloc **allocator);
typedef void(WINAPI *QshFree)(void *block);
typedef void(WINAPI *QshAddRecent)(UINT flags, LPCVOID item);
typedef DWORD(WINAPI *QshFindExecutable)(LPCSTR file, LPCSTR directory, LPSTR result);
typedef DWORD(WINAPI *QshShellExecute)(HWND owner, LPCSTR verb, LPCSTR file, LPCSTR parameters,
                                       LPCSTR directory, int show);
typedef void(WINAPI *QshChangeNotify)(LONG event, UINT flags, LPCVOID first, LPCVOID second);
typedef ULONG(WINAPI *QshNotifyRegister)(HWND window, int sources, LONG events, UINT message,
                                         int count, QshNotifyEntry *entries);
typedef BOOL(WINAPI *QshNotifyDeregister)(ULONG id);
typedef DWORD(WINAPI *QshClock)(void);
typedef LONG(WINAPI *QshCoGetMalloc)(DWORD context, QshMalloc **allocator);
typedef HANDLE(WINAPI *QshSnapshot)(DWORD flags, DWORD process);
typedef BOOL(WINAPI *QshProcessWalk)(HANDLE snapshot, QshProcessEntry *entry);

typedef struct QshBind
{
    FARPROC *slot;
    const char *name;
    WORD ordinal;
    const char *label;
} QshBind;

/* A SHGetFileInfoA target: its tag, path, attributes and extra flags. */
typedef struct QshTarget
{
    const char *tag;
    const char *path;
    DWORD attributes;
    UINT extra;
} QshTarget;

/* The Recent folder's files, as Q85SHL2 keeps them. */
typedef struct QshSaved
{
    char name[MAX_PATH];
    DWORD attributes;
    FILETIME made;
    FILETIME used;
    FILETIME written;
    DWORD size;
    BYTE data[4096];
} QshSaved;

/* A value's data, with room after it for a terminator the registry may not write. */
#define QSH_DATA 384

typedef struct QshValue
{
    char name[QSH_TEXT];
    DWORD type;
    DWORD size;
    BYTE data[QSH_DATA + 4];
} QshValue;

typedef struct QshKey
{
    const char *tag;
    HKEY root;
    const char *path;
    int saved;
    int existed;
    int complete;
    DWORD count;
    QshValue values[32];
} QshKey;

/* One notification the child's window was sent or posted. */
typedef struct QshNote
{
    DWORD at;
    DWORD event;
    DWORD during;
    long first;
    long second;
    DWORD readable;
} QshNote;

/* ---- tables ------------------------------------------------------------------------------ */

static QshGetFileInfo qsh_get_info;
static QshSpecialFolder qsh_special;
static QshPathFromList qsh_path_of;
static QshGetMalloc qsh_get_malloc;
static QshFree qsh_shfree;
static QshAddRecent qsh_add_recent;
static QshFindExecutable qsh_find_exe;
static QshShellExecute qsh_execute;
static QshChangeNotify qsh_change_notify;
static QshNotifyRegister qsh_notify_register;
static QshNotifyDeregister qsh_notify_deregister;
static QshClock qsh_clock;

static const QshBind qsh_binds[11] = {
    {(FARPROC *) &qsh_get_info, "SHGetFileInfoA", 218, "SHGetFileInfoA"},
    {(FARPROC *) &qsh_special, "SHGetSpecialFolderLocation", 223, "SHGetSpecialFolderLoc"},
    {(FARPROC *) &qsh_path_of, "SHGetPathFromIDListA", 222, "SHGetPathFromIDListA"},
    {(FARPROC *) &qsh_get_malloc, "SHGetMalloc", 220, "SHGetMalloc"},
    {(FARPROC *) &qsh_shfree, NULL, 195, "#195"},
    {(FARPROC *) &qsh_add_recent, "SHAddToRecentDocs", 206, "SHAddToRecentDocs"},
    {(FARPROC *) &qsh_find_exe, "FindExecutableA", 186, "FindExecutableA"},
    {(FARPROC *) &qsh_execute, "ShellExecuteA", 245, "ShellExecuteA"},
    {(FARPROC *) &qsh_change_notify, "SHChangeNotify", 210, "SHChangeNotify"},
    {(FARPROC *) &qsh_notify_register, NULL, 2, "#2"},
    {(FARPROC *) &qsh_notify_deregister, NULL, 4, "#4"},
};

static const QshGuid qsh_iid_unknown = {0x00000000UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const QshGuid qsh_iid_malloc = {0x00000002UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const QshGuid qsh_iid_folder = {0x000214E6UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const QshGuid qsh_iid_made_up = {0x1005ABCDUL, 0x1005, 0x1005,
                                        {0x81, 0x00, 0x10, 0x05, 0x10, 0x05, 0x10, 0x05}};

static const QshTarget qsh_types[9] = {
    {"noex", QSH_WORK "\\NOEXTNAM", 0, 0},
    {"noexl", QSH_WORK "\\Q100 no extension", 0, 0},
    {"abcd", QSH_WORK "\\Q100.ABCD", 0, 0},
    {"z1", QSH_WORK "\\Q100.Z", 0, 0},
    {"mix", QSH_WORK "\\MiXed.txt", 0, 0},
    {"mixl", "c:\\w95t\\tmp\\q1sh\\mixed.txt", 0, 0},
    {"winl", "c:\\windows", 0, 0},
    {"d", "D:\\", 0, 0},
    {"nxu", QSH_WORK "\\NOSUCHNX", FILE_ATTRIBUTE_NORMAL, QSH_SHGFI_USEFILEATTRIBUTES},
};

/* SHGFI_EXETYPE's files: this program under other names, and text under program names. */
static const char *const qsh_self_names[4] = {"SELF.BAT", "SELF.COM", "SELFNOEX", "SELF.TXT"};
static const char *const qsh_text_names[5] = {"TEXT.COM", "TEXT.EXE", "TEXT.BAT", "TEXT.PIF",
                                              "EMPTY.BAT"};

/* The special folders whose lists are printed byte for byte. */
static const BYTE qsh_csidls[5] = {QSH_CSIDL_CONTROLS, QSH_CSIDL_PRINTERS, QSH_CSIDL_DRIVES,
                                   QSH_CSIDL_BITBUCKET, QSH_CSIDL_NETWORK};

/* The documents /recent adds, in order: tag, file name, whether the file is made first. */
static const char *const qsh_doc_tags[7] = {"nos1", "exist", "nos2", "nos3",
                                            "mixed", "lower", "upper"};
static const char *const qsh_doc_names[7] = {"NOSUCH1.TXT", "EXIST1.TXT", "NOSUCH2.TXT",
                                             "NOSUCH3.TXT", "MiXed.txt", "lower.txt",
                                             "UPPER.TXT"};
static const int qsh_doc_made[7] = {0, 1, 0, 0, 1, 1, 1};
/* Whether the stack below the call is stained first: the missing ones, but not right after. */
static const int qsh_doc_stain[7] = {1, 0, 0, 1, 0, 0, 0};

/* ---- state ------------------------------------------------------------------------------- */

static const char *qsh_id = QSH_CALLS_ID;
static HINSTANCE qsh_instance;
static HMODULE qsh_shell;
static DWORD qsh_started;
static const char *qsh_phase_name;
static DWORD qsh_phase_start;
static int qsh_tmp_made;
static DWORD qsh_kid_role;
static char qsh_text[QSH_TEXT];
static char qsh_name[QSH_TEXT];
static char qsh_path[MAX_PATH];
static char qsh_other[MAX_PATH];
static char qsh_self[MAX_PATH];
static BYTE qsh_buffer[4096];
static WIN32_FIND_DATAA qsh_find;
static char qsh_tree_path[3][MAX_PATH];
static char qsh_tree_item[3][MAX_PATH];
static WIN32_FIND_DATAA qsh_tree_find[3];
static volatile BYTE qsh_sink;

static HDC qsh_cell_dc;
static HBITMAP qsh_cell_dib;
static HGDIOBJ qsh_cell_old;
static BYTE *qsh_cell_bits;

#define QSH_TREE_KEYS 48
static char qsh_tree_keys[QSH_TREE_KEYS][MAX_PATH];
static long qsh_tree_up[QSH_TREE_KEYS];
static DWORD qsh_tree_depth[QSH_TREE_KEYS];
static BYTE qsh_value_data[1024];
static char qsh_value_name[QSH_TEXT];

static char qsh_recent[MAX_PATH];
static QshSaved qsh_saved[16];
static DWORD qsh_saved_count;
static int qsh_saved_complete;
static char qsh_seen[40][MAX_PATH];
static DWORD qsh_seen_count;
static QshKey qsh_keys[2];
static QshValue qsh_now_value;
static BYTE qsh_value_seen[64];
static char qsh_value_names[64][QSH_TEXT];

static char qsh_old_path[1024];
static DWORD qsh_old_path_length;
static char qsh_old_folder[MAX_PATH];

static HWND qsh_owner;
static DWORD qsh_owner_answer;
static DWORD qsh_notify_count;
static DWORD qsh_notify_code;
static DWORD qsh_notify_from;
static DWORD qsh_notify_tail;
static long qsh_notify_id;
static char qsh_notify_text[QSH_TEXT + QSH_TEXT];

static HWND qsh_note_window;
static QshNote qsh_notes[16];
static DWORD qsh_note_count;
static DWORD qsh_note_began;
static DWORD qsh_note_during;

/* ---- small helpers --------------------------------------------------------------------- */

static DWORD qsh_now(void)
{
    return qsh_clock != NULL ? qsh_clock() : GetTickCount();
}

static void qsh_arm(void)
{
    SetLastError(QSH_SENTINEL);
}

static void qsh_err(const char *key, DWORD error)
{
    if (error == QSH_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static void qsh_missing(const char *tag, const char *name)
{
    probe_start(tag);
    probe_str("missing", name);
    probe_end();
}

/* Half-seconds, rounded, so that a clock's grid does not show. */
static DWORD qsh_bucket(DWORD ms)
{
    return (ms + 250) / 500;
}

static void qsh_phase_end(void)
{
    if (qsh_phase_name == NULL) {
        return;
    }
    probe_start("time");
    probe_str("p", qsh_phase_name);
    probe_u32("el", qsh_bucket(GetTickCount() - qsh_phase_start));
    probe_end();
    qsh_phase_name = NULL;
}

static void qsh_phase(const char *name)
{
    qsh_phase_end();
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
    qsh_phase_name = name;
    qsh_phase_start = GetTickCount();
}

static int qsh_too_late(const char *phase)
{
    if (GetTickCount() - qsh_started < QSH_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", phase);
    probe_end();
    return 1;
}

static void qsh_pump(DWORD ms)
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

static DWORD qsh_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

/* @p from into @p to, which holds @p cap bytes, always terminated. */
static void qsh_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static void qsh_join(char *to, const char *directory, const char *name)
{
    DWORD length;

    qsh_copy(to, directory, MAX_PATH);
    length = qsh_length(to);
    if (length > 0 && to[length - 1] != '\\' && length + 1 < MAX_PATH) {
        to[length] = '\\';
        to[length + 1] = '\0';
    }
    length = qsh_length(to);
    qsh_copy(to + length, name, MAX_PATH - length);
}

static int qsh_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

static int qsh_dots(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

/* The part of a path after its last backslash. */
static const char *qsh_file_part(const char *path)
{
    const char *part = path;
    DWORD index;

    for (index = 0; path[index] != '\0'; index++) {
        if (path[index] == '\\') {
            part = path + index + 1;
        }
    }
    return part;
}

/* A text in up to three 24-character fields, with its whole length. */
static void qsh_fields(const char *text)
{
    char piece[25];
    DWORD length = qsh_length(text);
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
        probe_short_text(keys[field], at != 0 ? piece : "-");
    }
}

static void qsh_text_line(const char *tag, const char *f, const char *text)
{
    probe_start(tag);
    probe_str("f", f);
    qsh_fields(text);
    probe_end();
}

/*
 * A text of any length, 48 characters a line in two fields, each line with its
 * offset and the whole text's length, so that no line passes 120 characters.
 */
static void qsh_long_text(const char *tag, const char *f, DWORD key, DWORD value, const char *text)
{
    static const char *const keys[2] = {"t0", "t1"};
    char piece[25];
    DWORD length = qsh_length(text);
    DWORD offset = 0;
    DWORD field;
    DWORD at;

    do {
        probe_start(tag);
        probe_str("f", f);
        probe_u32("i", key);
        probe_u32("j", value);
        probe_u32("o", offset);
        probe_u32("n", length);
        for (field = 0; field < 2; field++) {
            DWORD from = offset + field * 24;

            if (field != 0 && from >= length) {
                break;
            }
            for (at = 0; at < 24 && from + at < length; at++) {
                piece[at] = text[from + at];
            }
            piece[at] = '\0';
            probe_short_text(keys[field], at != 0 ? piece : "-");
        }
        probe_end();
        offset += 48;
    } while (offset < length && offset < 288);
}

static void qsh_put16(BYTE *to, DWORD value)
{
    to[0] = (BYTE) (value & 0xFF);
    to[1] = (BYTE) ((value >> 8) & 0xFF);
}

static void qsh_put32(BYTE *to, DWORD value)
{
    to[0] = (BYTE) (value & 0xFF);
    to[1] = (BYTE) ((value >> 8) & 0xFF);
    to[2] = (BYTE) ((value >> 16) & 0xFF);
    to[3] = (BYTE) ((value >> 24) & 0xFF);
}

static DWORD qsh_get32(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8) | ((DWORD) from[2] << 16) |
           ((DWORD) from[3] << 24);
}

static DWORD qsh_get16(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8);
}

static void qsh_copy_bytes(void *to, const void *from, DWORD size)
{
    DWORD index;

    for (index = 0; index < size; index++) {
        ((BYTE *) to)[index] = ((const BYTE *) from)[index];
    }
}

static int qsh_same_bytes(const BYTE *a, const BYTE *b, DWORD size)
{
    DWORD index;

    for (index = 0; index < size; index++) {
        if (a[index] != b[index]) {
            return 0;
        }
    }
    return 1;
}

static int qsh_same_time(const FILETIME *a, const FILETIME *b)
{
    return a->dwLowDateTime == b->dwLowDateTime && a->dwHighDateTime == b->dwHighDateTime;
}

/* Rows of four DWORDs, @p limit bytes at most; a partial last word as "b". */
static void qsh_hex_rows(const char *tag, const char *f, const BYTE *data, DWORD size,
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
            probe_hex(keys[at / 4], qsh_get32(data + offset + at));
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

/* An item list item by item: its size and type, its bytes in rows of twelve. */
static void qsh_pidl_lines(const char *f, const BYTE *pidl)
{
    static const char digits[] = "0123456789ABCDEF";
    char row[25];
    DWORD offset = 0;
    DWORD item = 0;
    DWORD size;
    DWORD at;
    DWORD used;

    while (item < 8 && offset < 1024) {
        size = qsh_get16(pidl + offset);
        if (size == 0) {
            break;
        }
        probe_start("pi");
        probe_str("f", f);
        probe_u32("i", item);
        probe_u32("cb", size);
        probe_hex("ty", pidl[offset + 2]);
        probe_end();
        for (at = 0; at < size; at += 12) {
            for (used = 0; used < 12 && at + used < size; used++) {
                BYTE value = pidl[offset + at + used];

                row[2 * used] = digits[value >> 4];
                row[2 * used + 1] = digits[value & 15];
            }
            row[2 * used] = '\0';
            probe_start("ph");
            probe_str("f", f);
            probe_u32("i", item);
            probe_u32("o", at);
            probe_str("h", row);
            probe_end();
        }
        offset += size;
        item++;
    }
    probe_start("pn");
    probe_str("f", f);
    probe_u32("n", item);
    probe_u32("sz", offset + 2);
    probe_end();
}

static DWORD qsh_read_file(const char *path, BYTE *to, DWORD cap)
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

static int qsh_write_file(const char *path, const void *data, DWORD size)
{
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                              NULL);
    DWORD written = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    if (size != 0) {
        WriteFile(file, data, size, &written, NULL);
    }
    CloseHandle(file);
    return written == size;
}

static int qsh_write_text(const char *path, const char *text)
{
    return qsh_write_file(path, text, qsh_length(text));
}

/* Removes @p dir, what it holds and its folders' contents, two levels deep. */
static DWORD qsh_remove_tree(const char *dir, DWORD depth)
{
    HANDLE search;
    DWORD removed = 0;

    if (depth >= 3) {
        return 0;
    }
    qsh_join(qsh_tree_path[depth], dir, "*.*");
    search = FindFirstFileA(qsh_tree_path[depth], &qsh_tree_find[depth]);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (qsh_dots(qsh_tree_find[depth].cFileName)) {
                continue;
            }
            qsh_join(qsh_tree_item[depth], dir, qsh_tree_find[depth].cFileName);
            if (qsh_tree_find[depth].dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                removed += qsh_remove_tree(qsh_tree_item[depth], depth + 1);
            } else {
                SetFileAttributesA(qsh_tree_item[depth], FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileA(qsh_tree_item[depth])) {
                    removed++;
                }
            }
        } while (FindNextFileA(search, &qsh_tree_find[depth]));
        FindClose(search);
    }
    SetFileAttributesA(dir, FILE_ATTRIBUTE_NORMAL);
    if (RemoveDirectoryA(dir)) {
        removed++;
    }
    return removed;
}

/* A work folder made fresh; answers whether it is there. */
static int qsh_work_make(const char *work)
{
    qsh_tmp_made = !qsh_exists(QSH_TMP);
    CreateDirectoryA(QSH_TMP, NULL);
    if (qsh_exists(work)) {
        qsh_remove_tree(work, 0);
    }
    CreateDirectoryA(work, NULL);
    return qsh_exists(work);
}

static int qsh_work_remove(const char *work)
{
    int gone;
    DWORD tries;

    qsh_remove_tree(work, 0);
    /* A program this one started, or Explorer watching a folder, may still hold it a moment. */
    for (tries = 0; tries < 4 && qsh_exists(work); tries++) {
        qsh_pump(500);
        qsh_remove_tree(work, 0);
    }
    gone = !qsh_exists(work);
    if (qsh_tmp_made) {
        RemoveDirectoryA(QSH_TMP);
    }
    probe_start("cleanup");
    probe_u32("work", (DWORD) gone);
    probe_end();
    probe_check(gone, "cleanup");
    return gone;
}

/* ---- binding ------------------------------------------------------------------------------ */

static void qsh_bind(int quiet)
{
    HMODULE winmm = LoadLibraryA("WINMM.DLL");
    DWORD found = 0;
    DWORD missing = 0;
    const char *first = "-";
    DWORD index;

    qsh_clock = winmm != NULL ? (QshClock) GetProcAddress(winmm, "timeGetTime") : NULL;
    qsh_shell = LoadLibraryA("SHELL32.DLL");
    for (index = 0; index < sizeof(qsh_binds) / sizeof(qsh_binds[0]); index++) {
        const QshBind *bind = &qsh_binds[index];
        FARPROC by_name = NULL;
        FARPROC by_ordinal = NULL;

        if (qsh_shell != NULL) {
            if (bind->name != NULL) {
                by_name = GetProcAddress(qsh_shell, bind->name);
            }
            by_ordinal = GetProcAddress(qsh_shell, (LPCSTR) (DWORD) bind->ordinal);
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
    }
    if (!quiet) {
        probe_start("bind");
        probe_str("shell", qsh_shell != NULL ? "s" : "0");
        probe_u32("found", found);
        probe_u32("miss", missing);
        probe_str("first", first);
        probe_u32("tick", (DWORD) (qsh_clock == NULL));
        probe_end();
    }
}

/* ---- children ------------------------------------------------------------------------- */

/* One child of role @p role: started with its role in hex, waited for, ended if it has to be. */
static DWORD qsh_kid_case(const char *tag, DWORD role, DWORD limit)
{
    PROCESS_INFORMATION process;
    char arguments[24];
    DWORD start;
    DWORD code = 0;
    DWORD length;
    int killed = 0;
    BOOL spawned;

    if (qsh_too_late(tag)) {
        return 0;
    }
    qsh_copy(arguments, QSH_KID " ", sizeof(arguments));
    length = qsh_length(arguments);
    probe_format_hex(arguments, length, role);
    start = GetTickCount();
    spawned = probe_spawn_self(arguments, &process);
    if (spawned) {
        if (WaitForSingleObject(process.hProcess, limit) != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
            killed = 1;
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("kid");
    probe_str("c", tag);
    probe_u32("spawned", (DWORD) spawned);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_u32("el", qsh_bucket(GetTickCount() - start));
    probe_end();
    return code;
}

/* ---- icons as CRCs ------------------------------------------------------------------------ */

static void qsh_cell_make(void)
{
    BITMAPINFO info;
    HDC screen = GetDC(NULL);
    void *bits = NULL;

    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = QSH_CELL;
    info.bmiHeader.biHeight = -QSH_CELL;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    qsh_cell_dc = CreateCompatibleDC(screen);
    qsh_cell_dib = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    ReleaseDC(NULL, screen);
    if (qsh_cell_dc != NULL && qsh_cell_dib != NULL && bits != NULL) {
        qsh_cell_old = SelectObject(qsh_cell_dc, qsh_cell_dib);
        qsh_cell_bits = (BYTE *) bits;
    }
}

static void qsh_cell_free(void)
{
    if (qsh_cell_old != NULL) {
        SelectObject(qsh_cell_dc, qsh_cell_old);
    }
    if (qsh_cell_dib != NULL) {
        DeleteObject(qsh_cell_dib);
    }
    if (qsh_cell_dc != NULL) {
        DeleteDC(qsh_cell_dc);
    }
    qsh_cell_old = NULL;
    qsh_cell_dib = NULL;
    qsh_cell_dc = NULL;
    qsh_cell_bits = NULL;
}

/* The CRC of @p icon drawn with @p flags at its own size over @p colour, rows top down. */
static DWORD qsh_draw_crc(HICON icon, long width, long height, UINT flags, COLORREF colour)
{
    DWORD stride = ((DWORD) QSH_CELL * 3 + 3) & ~3UL;
    DWORD crc = 0;
    HBRUSH brush = CreateSolidBrush(colour);
    RECT rect;
    long row;

    SetRect(&rect, 0, 0, QSH_CELL, QSH_CELL);
    if (brush != NULL) {
        FillRect(qsh_cell_dc, &rect, brush);
        DeleteObject(brush);
    }
    DrawIconEx(qsh_cell_dc, 0, 0, icon, (int) width, (int) height, 0, NULL, flags);
    GdiFlush();
    for (row = 0; row < height; row++) {
        crc = probe_crc32(crc, qsh_cell_bits + (DWORD) row * stride, (DWORD) width * 3);
    }
    return crc;
}

static void qsh_icon_line(const char *f, const char *c, HICON icon)
{
    ICONINFO parts;
    BITMAP bitmap;
    long width = 0;
    long height = 0;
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
        } else if (parts.hbmMask != NULL) {
            GetObjectA(parts.hbmMask, sizeof(bitmap), &bitmap);
            width = bitmap.bmWidth;
            height = bitmap.bmHeight / 2;
        }
        if (parts.hbmColor != NULL) {
            DeleteObject(parts.hbmColor);
        }
        if (parts.hbmMask != NULL) {
            DeleteObject(parts.hbmMask);
        }
    }
    if (qsh_cell_bits != NULL && width > 0 && height > 0 && width <= QSH_CELL &&
        height <= QSH_CELL) {
        normal = qsh_draw_crc(icon, width, height, DI_NORMAL, QSH_TEAL);
        mask = qsh_draw_crc(icon, width, height, DI_MASK, QSH_WHITE);
        drawn = 1;
    }
    probe_start("fic");
    probe_str("f", f);
    probe_str("c", c);
    probe_s32("w", width);
    probe_s32("h", height);
    if (drawn) {
        probe_hex("cn", normal);
        probe_hex("cm", mask);
    } else {
        probe_str("cn", "none");
    }
    probe_end();
}

/* ---- SHGetFileInfoA ------------------------------------------------------------------ */

static const char *qsh_text_state(const char *text)
{
    if (text[0] == '~' && text[1] == 'K' && text[2] == '\0') {
        return "k";
    }
    return text[0] == '\0' ? "e" : "s";
}

/*
 * One SHGetFileInfoA call: an "fi" line with the answer and which fields were
 * written, then the icon's "fic", the name's "fin" and the type's "fty".
 */
static void qsh_info_call(const char *f, const char *c, LPCSTR path, DWORD attributes, UINT flags)
{
    static QshFileInfo info;
    DWORD answer;
    DWORD error;
    const char *display;
    const char *type;

    if (qsh_get_info == NULL) {
        return;
    }
    probe_zero(&info, sizeof(info));
    info.hIcon = (HICON) QSH_KEPT;
    info.iIcon = (int) QSH_KEPT;
    info.dwAttributes = QSH_KEPT_ATTR;
    info.szDisplayName[0] = '~';
    info.szDisplayName[1] = 'K';
    info.szTypeName[0] = '~';
    info.szTypeName[1] = 'K';
    qsh_arm();
    answer = qsh_get_info(path, attributes, &info, sizeof(info), flags);
    error = GetLastError();
    display = qsh_text_state(info.szDisplayName);
    type = qsh_text_state(info.szTypeName);
    probe_start("fi");
    probe_str("f", f);
    probe_str("c", c);
    /* An image list's handle is the session's: it is told apart only from 0 and 1. */
    if ((flags & QSH_SHGFI_SYSICONINDEX) != 0 && answer > 1) {
        probe_str("r", "list");
    } else if (answer > 0xFFFF) {
        probe_hex("r", answer);
    } else {
        probe_u32("r", answer);
    }
    qsh_err("e", error);
    probe_str("ic", info.hIcon == (HICON) QSH_KEPT ? "k" : info.hIcon == NULL ? "0" : "s");
    if (info.iIcon == (int) QSH_KEPT) {
        probe_str("ii", "k");
    } else {
        probe_s32("ii", info.iIcon);
    }
    if (info.dwAttributes == QSH_KEPT_ATTR) {
        probe_str("at", "k");
    } else {
        probe_hex("at", info.dwAttributes);
    }
    probe_str("dn", display);
    probe_str("ty", type);
    probe_end();
    if (info.hIcon != NULL && info.hIcon != (HICON) QSH_KEPT) {
        qsh_icon_line(f, c, info.hIcon);
        DestroyIcon(info.hIcon);
    }
    if (display[0] == 's') {
        probe_start("fin");
        probe_str("f", f);
        probe_str("c", c);
        qsh_fields(info.szDisplayName);
        probe_end();
    }
    if (type[0] == 's') {
        probe_start("fty");
        probe_str("f", f);
        probe_str("c", c);
        qsh_fields(info.szTypeName);
        probe_end();
    }
}

/* ---- /calls: classes ------------------------------------------------------------------ */

static void qsh_tree(const char *tag, HKEY root, const char *path)
{
    DWORD count = 1;
    DWORD key;

    qsh_copy(qsh_tree_keys[0], path, MAX_PATH);
    qsh_tree_up[0] = -1;
    qsh_tree_depth[0] = 0;
    for (key = 0; key < count; key++) {
        HKEY handle = NULL;
        LONG opened = RegOpenKeyExA(root, qsh_tree_keys[key], 0, KEY_READ, &handle);
        DWORD values = 0;
        DWORD subkeys = 0;
        DWORD index;

        if (opened == ERROR_SUCCESS) {
            for (index = 0; index < 64; index++) {
                DWORD name_size = sizeof(qsh_value_name);
                DWORD data_size = sizeof(qsh_value_data) - 2;
                DWORD type = 0;

                qsh_value_name[0] = '\0';
                if (RegEnumValueA(handle, index, qsh_value_name, &name_size, NULL, &type,
                                  qsh_value_data, &data_size) == ERROR_NO_MORE_ITEMS) {
                    break;
                }
                values++;
            }
            for (index = 0; index < 64; index++) {
                if (RegEnumKeyA(handle, index, qsh_name, sizeof(qsh_name)) != ERROR_SUCCESS) {
                    break;
                }
                subkeys++;
                if (count < QSH_TREE_KEYS && qsh_tree_depth[key] < 6) {
                    qsh_join(qsh_tree_keys[count], qsh_tree_keys[key], qsh_name);
                    qsh_tree_up[count] = (long) key;
                    qsh_tree_depth[count] = qsh_tree_depth[key] + 1;
                    count++;
                }
            }
        }
        probe_start("rk");
        probe_str("f", tag);
        probe_u32("i", key);
        probe_s32("up", qsh_tree_up[key]);
        probe_u32("d", qsh_tree_depth[key]);
        probe_s32("r", opened);
        probe_u32("nv", values);
        probe_u32("nk", subkeys);
        probe_end();
        qsh_long_text("rkn", tag, key, 0,
                      key == 0 ? qsh_tree_keys[0] : qsh_file_part(qsh_tree_keys[key]));
        if (opened != ERROR_SUCCESS) {
            continue;
        }
        for (index = 0; index < values; index++) {
            DWORD name_size = sizeof(qsh_value_name);
            DWORD data_size = sizeof(qsh_value_data) - 2;
            DWORD type = 0;
            LONG answer;

            qsh_value_name[0] = '\0';
            probe_zero(qsh_value_data, sizeof(qsh_value_data));
            answer = RegEnumValueA(handle, index, qsh_value_name, &name_size, NULL, &type,
                                   qsh_value_data, &data_size);
            probe_start("rv");
            probe_str("f", tag);
            probe_u32("i", key);
            probe_u32("j", index);
            probe_short_text("v", qsh_value_name[0] != '\0' ? qsh_value_name : "(default)");
            probe_s32("r", answer);
            probe_u32("t", type);
            probe_u32("sz", data_size);
            probe_end();
            if (answer != ERROR_SUCCESS) {
                continue;
            }
            if (type == REG_SZ || type == REG_EXPAND_SZ) {
                qsh_long_text("rvt", tag, key, index, (const char *) qsh_value_data);
            } else {
                qsh_hex_rows("rvb", tag, qsh_value_data, data_size, 64);
            }
        }
        RegCloseKey(handle);
    }
    probe_start("rks");
    probe_str("f", tag);
    probe_u32("n", count);
    probe_end();
}

/* ---- /calls: names, types and program kinds ------------------------------------------ */

static void qsh_types_phase(void)
{
    char label[32];
    DWORD serial = 0;
    DWORD length = 0;
    DWORD flags = 0;
    BOOL answer;
    DWORD index;

    qsh_phase("types");
    if (qsh_get_info == NULL) {
        qsh_missing("types", "SHGetFileInfoA");
        return;
    }
    label[0] = '\0';
    answer = GetVolumeInformationA("D:\\", label, sizeof(label), &serial, &length, &flags, NULL,
                                   0);
    probe_start("vol");
    probe_str("d", "D");
    probe_u32("r", (DWORD) answer);
    probe_u32("ty", GetDriveTypeA("D:\\"));
    probe_short_text("lab", label[0] != '\0' ? label : "-");
    probe_end();
    for (index = 0; index < sizeof(qsh_types) / sizeof(qsh_types[0]); index++) {
        const QshTarget *target = &qsh_types[index];

        qsh_info_call(target->tag, "inf", target->path, target->attributes,
                      QSH_SHGFI_DISPLAYNAME | QSH_SHGFI_TYPENAME | QSH_SHGFI_ATTRIBUTES |
                          target->extra);
    }
}

static void qsh_exetype_one(const char *tag, const char *path)
{
    DWORD answer;
    DWORD error;

    qsh_arm();
    answer = qsh_get_info(path, 0, NULL, 0, QSH_SHGFI_EXETYPE);
    error = GetLastError();
    probe_start("ex");
    probe_str("f", tag);
    probe_hex("r", answer);
    qsh_err("e", error);
    probe_u32("there", (DWORD) qsh_exists(path));
    probe_end();
}

static void qsh_exetype_phase(void)
{
    DWORD index;

    qsh_phase("exetype");
    if (qsh_get_info == NULL) {
        qsh_missing("exetype", "SHGetFileInfoA");
        return;
    }
    for (index = 0; index < sizeof(qsh_self_names) / sizeof(qsh_self_names[0]); index++) {
        qsh_join(qsh_path, QSH_WORK, qsh_self_names[index]);
        qsh_exetype_one(qsh_self_names[index], qsh_path);
    }
    for (index = 0; index < sizeof(qsh_text_names) / sizeof(qsh_text_names[0]); index++) {
        qsh_join(qsh_path, QSH_WORK, qsh_text_names[index]);
        qsh_exetype_one(qsh_text_names[index], qsh_path);
    }
}

/* ---- /calls: a shortcut written byte for byte ------------------------------------------ */

/* A find entry's write time as the DOS date (low word) and time (high word) an item holds. */
static DWORD qsh_dos_stamp(const char *path)
{
    HANDLE search = FindFirstFileA(path, &qsh_find);
    FILETIME local;
    WORD date = 0;
    WORD clock = 0;

    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    FindClose(search);
    FileTimeToLocalFileTime(&qsh_find.ftLastWriteTime, &local);
    FileTimeToDosDateTime(&local, &date, &clock);
    return (DWORD) date | ((DWORD) clock << 16);
}

/* A file-system item: cb, type, a pad byte, size, DOS stamp, attributes, name, empty alias. */
static DWORD qsh_link_item(BYTE *at, BYTE type, DWORD size, DWORD stamp, DWORD attributes,
                           const char *name)
{
    DWORD length = qsh_length(name);
    DWORD cb = 14 + length + 1 + 1;

    qsh_put16(at, cb);
    at[2] = type;
    at[3] = 0;
    qsh_put32(at + 4, size);
    qsh_put32(at + 8, stamp);
    qsh_put16(at + 12, attributes);
    qsh_copy_bytes(at + 14, name, length + 1);
    at[14 + length + 1] = 0;
    return cb;
}

static DWORD qsh_link_string(BYTE *at, const char *text)
{
    DWORD length = qsh_length(text);

    qsh_put16(at, length);
    qsh_copy_bytes(at + 2, text, length);
    return 2 + length;
}

/*
 * A shortcut to C:\WINDOWS\NOTEPAD.EXE in the form SHELL32 writes one (Q85SHL2's
 * Q85doc.lnk, 85:82-110): the header with the target's attributes, times and
 * size; the item list through My Computer, C:\ and Windows; LinkInfo with C:'s
 * serial and the local path; the relative path and the working folder.
 * Answers its size, 0 when the target is not there.
 */
static DWORD qsh_link_build(BYTE *bytes)
{
    static const BYTE header_clsid[16] = {0x01, 0x14, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
                                          0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46};
    static const BYTE computer[20] = {0x14, 0x00, 0x1F, 0x00, 0xE0, 0x4F, 0xD0,
                                      0x20, 0xEA, 0x3A, 0x69, 0x10, 0xA2, 0xD8,
                                      0x08, 0x00, 0x2B, 0x30, 0x30, 0x9D};
    static const BYTE drive[25] = {0x19, 0x00, 0x23, 'C', ':', '\\', 0x00, 0x00, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x00, 0x11, 0xEE};
    static const char target[] = "C:\\WINDOWS\\NOTEPAD.EXE";
    WIN32_FIND_DATAA found;
    HANDLE search;
    DWORD serial = 0;
    DWORD length = 0;
    DWORD flags = 0;
    DWORD folder_stamp;
    DWORD at;
    DWORD list;
    DWORD info;

    search = FindFirstFileA(target, &found);
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    FindClose(search);
    folder_stamp = qsh_dos_stamp("C:\\WINDOWS");
    GetVolumeInformationA("C:\\", NULL, 0, &serial, &length, &flags, NULL, 0);
    probe_zero(bytes, 0x4C);
    qsh_put32(bytes, 0x4C);
    qsh_copy_bytes(bytes + 4, header_clsid, 16);
    qsh_put32(bytes + 0x14, 0x1B);
    qsh_put32(bytes + 0x18, found.dwFileAttributes);
    qsh_put32(bytes + 0x1C, found.ftCreationTime.dwLowDateTime);
    qsh_put32(bytes + 0x20, found.ftCreationTime.dwHighDateTime);
    qsh_put32(bytes + 0x24, found.ftLastAccessTime.dwLowDateTime);
    qsh_put32(bytes + 0x28, found.ftLastAccessTime.dwHighDateTime);
    qsh_put32(bytes + 0x2C, found.ftLastWriteTime.dwLowDateTime);
    qsh_put32(bytes + 0x30, found.ftLastWriteTime.dwHighDateTime);
    qsh_put32(bytes + 0x34, found.nFileSizeLow);
    qsh_put32(bytes + 0x3C, SW_SHOWNORMAL);
    at = 0x4C + 2;
    qsh_copy_bytes(bytes + at, computer, sizeof(computer));
    at += sizeof(computer);
    qsh_copy_bytes(bytes + at, drive, sizeof(drive));
    at += sizeof(drive);
    at += qsh_link_item(bytes + at, 0x31, 0, folder_stamp, 0x8010, "Windows");
    at += qsh_link_item(bytes + at, 0x32, found.nFileSizeLow, qsh_dos_stamp(target),
                        0x8000 | (found.dwFileAttributes & 0xFF), "Notepad.exe");
    bytes[at] = 0;
    bytes[at + 1] = 0;
    at += 2;
    list = at - 0x4C - 2;
    qsh_put16(bytes + 0x4C, list);
    info = at;
    qsh_put32(bytes + info + 4, 0x1C);
    qsh_put32(bytes + info + 8, 1);
    qsh_put32(bytes + info + 12, 0x1C);
    qsh_put32(bytes + info + 16, 0x1C + 17);
    qsh_put32(bytes + info + 20, 0);
    qsh_put32(bytes + info + 24, 0x1C + 17 + sizeof(target));
    qsh_put32(bytes + info + 0x1C, 17);
    qsh_put32(bytes + info + 0x1C + 4, DRIVE_FIXED);
    qsh_put32(bytes + info + 0x1C + 8, serial);
    qsh_put32(bytes + info + 0x1C + 12, 0x10);
    bytes[info + 0x1C + 16] = 0;
    qsh_copy_bytes(bytes + info + 0x1C + 17, target, sizeof(target));
    bytes[info + 0x1C + 17 + sizeof(target)] = 0;
    at = info + 0x1C + 17 + sizeof(target) + 1;
    qsh_put32(bytes + info, at - info);
    at += qsh_link_string(bytes + at, "..\\..\\..\\WINDOWS\\NOTEPAD.EXE");
    at += qsh_link_string(bytes + at, "C:\\WINDOWS");
    return at;
}

static void qsh_link_phase(void)
{
    static BYTE link[512];
    DWORD size;
    int written = 0;

    qsh_phase("link");
    if (qsh_get_info == NULL) {
        qsh_missing("link", "SHGetFileInfoA");
        return;
    }
    size = qsh_link_build(link);
    qsh_join(qsh_path, QSH_WORK, "Notepad.lnk");
    if (size != 0) {
        written = qsh_write_file(qsh_path, link, size);
    }
    probe_start("lnkw");
    probe_u32("sz", size);
    probe_u32("ok", (DWORD) written);
    probe_hex("crc", size != 0 ? probe_crc32(0, link, 0x4C) : 0);
    probe_end();
    if (!written) {
        return;
    }
    qsh_info_call("lnk", "inf", qsh_path, 0,
                  QSH_SHGFI_DISPLAYNAME | QSH_SHGFI_TYPENAME | QSH_SHGFI_ATTRIBUTES);
    qsh_info_call("lnk", "il", qsh_path, 0, QSH_SHGFI_ICON);
    qsh_info_call("lnk", "is", qsh_path, 0, QSH_SHGFI_ICON | QSH_SHGFI_SMALLICON);
    qsh_info_call("lnk", "loc", qsh_path, 0, QSH_SHGFI_ICONLOCATION);
    qsh_info_call("lnk", "xl", qsh_path, 0, QSH_SHGFI_SYSICONINDEX);
    qsh_info_call("lnk", "ik", qsh_path, 0, QSH_SHGFI_ICON | QSH_SHGFI_LINKOVERLAY);
    qsh_info_call("lnk", "att", qsh_path, 0, QSH_SHGFI_ATTRIBUTES);
    /* Its target's own, for the arrow to be told from the picture under it. */
    qsh_info_call("npad", "il", "C:\\WINDOWS\\NOTEPAD.EXE", 0, QSH_SHGFI_ICON);
}

/* ---- /calls: special folders' lists --------------------------------------------------- */

static void qsh_special_phase(void)
{
    char tag[8];
    DWORD index;

    qsh_phase("special");
    if (qsh_special == NULL) {
        qsh_missing("special", "SHGetSpecialFolderLocation");
        return;
    }
    for (index = 0; index < sizeof(qsh_csidls); index++) {
        void *pidl = NULL;
        LONG answer;

        tag[0] = 's';
        tag[1] = "0123456789ABCDEF"[qsh_csidls[index] >> 4];
        tag[2] = "0123456789ABCDEF"[qsh_csidls[index] & 15];
        tag[3] = '\0';
        answer = qsh_special(NULL, qsh_csidls[index], &pidl);
        probe_start("sf");
        probe_str("f", tag);
        probe_hex("hr", (DWORD) answer);
        probe_str("p", pidl != NULL ? "s" : "0");
        probe_end();
        if (answer == 0 && pidl != NULL) {
            qsh_pidl_lines(tag, (const BYTE *) pidl);
            if (qsh_shfree != NULL) {
                qsh_shfree(pidl);
            }
        }
    }
}

/* ---- /calls: the shell's allocator ---------------------------------------------------- */

/* Whether @p address lies in @p module's image, by the SizeOfImage its header gives. */
static int qsh_in_module(DWORD address, HMODULE module)
{
    const BYTE *base = (const BYTE *) module;
    DWORD header;
    DWORD size;

    if (module == NULL || IsBadReadPtr(base, 0x40)) {
        return 0;
    }
    header = qsh_get32(base + 0x3C);
    if (header > 0x1000 || IsBadReadPtr(base + header, 0x58)) {
        return 0;
    }
    size = qsh_get32(base + header + 0x50);
    return address >= (DWORD) base && address - (DWORD) base < size;
}

/* "k" the sentinel kept, "0" written NULL, "o" the object itself, "s" anything else. */
static const char *qsh_out_state(void *out, void *object)
{
    if (out == (void *) QSH_KEPT) {
        return "k";
    }
    if (out == NULL) {
        return "0";
    }
    return out == object ? "o" : "s";
}

static void qsh_query(QshMalloc *allocator, const char *c, const QshGuid *iid)
{
    void *out = (void *) QSH_KEPT;
    LONG answer = allocator->vtbl->QueryInterface(allocator, iid, &out);

    probe_start("qi");
    probe_str("c", c);
    probe_hex("hr", (DWORD) answer);
    probe_str("out", qsh_out_state(out, allocator));
    probe_end();
    if (answer == 0 && out != NULL && out != (void *) QSH_KEPT) {
        ((QshMalloc *) out)->vtbl->Release(out);
    }
}

static void qsh_malloc_phase(void)
{
    QshMalloc *allocator = NULL;
    QshMalloc *again = NULL;
    LONG answer;
    LONG second;

    qsh_phase("malloc");
    if (qsh_get_malloc == NULL) {
        qsh_missing("malloc", "SHGetMalloc");
        return;
    }
    answer = qsh_get_malloc(&allocator);
    second = qsh_get_malloc(&again);
    probe_start("mal");
    probe_hex("hr", (DWORD) answer);
    probe_hex("hr2", (DWORD) second);
    probe_str("p", allocator != NULL ? "s" : "0");
    probe_u32("same", (DWORD) (allocator != NULL && allocator == again));
    probe_u32("ins", (DWORD) qsh_in_module((DWORD) allocator, qsh_shell));
    probe_u32("ole", (DWORD) (GetModuleHandleA("OLE32.DLL") != NULL));
    if (allocator != NULL && !IsBadReadPtr(allocator, 4)) {
        probe_u32("vts", (DWORD) qsh_in_module((DWORD) allocator->vtbl, qsh_shell));
    }
    probe_end();
    if (answer == 0 && allocator != NULL) {
        qsh_query(allocator, "unk", &qsh_iid_unknown);
        qsh_query(allocator, "mal", &qsh_iid_malloc);
        qsh_query(allocator, "fold", &qsh_iid_folder);
        qsh_query(allocator, "made", &qsh_iid_made_up);
    }
    qsh_kid_case("mnull", QSH_K_MALLOC_NULL, QSH_KID_MS);
    qsh_kid_case("qinull", QSH_K_QI_NULL, QSH_KID_MS);
    qsh_kid_case("qinoid", QSH_K_QI_NOIID, QSH_KID_MS);
    qsh_kid_case("ole", QSH_K_OLE, QSH_KID_MS);
}

/* The children that may fault: each writes nothing and ends with a code of its own if it lives. */
static void qsh_malloc_kid(DWORD role)
{
    QshMalloc *allocator = NULL;
    LONG answer = 0;

    qsh_bind(1);
    if (qsh_get_malloc == NULL) {
        ExitProcess(QSH_CODE | 0xEE);
    }
    if (role == QSH_K_MALLOC_NULL) {
        answer = qsh_get_malloc(NULL);
    } else if (qsh_get_malloc(&allocator) != 0 || allocator == NULL) {
        ExitProcess(QSH_CODE | 0xED);
    } else if (role == QSH_K_QI_NULL) {
        answer = allocator->vtbl->QueryInterface(allocator, &qsh_iid_malloc, NULL);
    } else {
        void *out = NULL;

        answer = allocator->vtbl->QueryInterface(allocator, NULL, &out);
    }
    /* It came back: the answer's low byte beside the role. */
    ExitProcess(QSH_CODE | (role << 8) | ((DWORD) answer & 0xFF));
}

/* SHGetMalloc in a process that loaded OLE32 first: whose allocator it hands out. */
static void qsh_ole_kid(void)
{
    QshMalloc *allocator = NULL;
    QshMalloc *task = NULL;
    QshCoGetMalloc co_get_malloc = NULL;
    HMODULE ole;
    void *block = NULL;
    LONG answer;
    LONG task_answer = -1;

    probe_begin(QSH_CALLS_ID);
    ole = LoadLibraryA("OLE32.DLL");
    if (ole != NULL) {
        co_get_malloc = (QshCoGetMalloc) GetProcAddress(ole, "CoGetMalloc");
    }
    qsh_bind(1);
    if (qsh_get_malloc == NULL) {
        qsh_missing("olek", "SHGetMalloc");
        ExitProcess(QSH_CODE | 0xEE);
    }
    answer = qsh_get_malloc(&allocator);
    if (co_get_malloc != NULL) {
        task_answer = co_get_malloc(1, &task);
    }
    probe_start("olek");
    probe_str("ole", ole != NULL ? "s" : "0");
    probe_hex("hr", (DWORD) answer);
    probe_str("p", allocator != NULL ? "s" : "0");
    probe_u32("ins", (DWORD) qsh_in_module((DWORD) allocator, qsh_shell));
    probe_u32("ino", (DWORD) qsh_in_module((DWORD) allocator, ole));
    probe_hex("thr", (DWORD) task_answer);
    probe_u32("task", (DWORD) (allocator != NULL && allocator == task));
    probe_end();
    if (answer == 0 && allocator != NULL) {
        qsh_query(allocator, "ounk", &qsh_iid_unknown);
        qsh_query(allocator, "ofold", &qsh_iid_folder);
        block = allocator->vtbl->Alloc(allocator, 16);
        probe_start("olea");
        probe_str("b", block != NULL ? "s" : "0");
        if (block != NULL) {
            probe_u32("gs", allocator->vtbl->GetSize(allocator, block));
            probe_s32("da", allocator->vtbl->DidAlloc(allocator, block));
            allocator->vtbl->Free(allocator, block);
        }
        probe_s32("dan", allocator->vtbl->DidAlloc(allocator, NULL));
        probe_end();
    }
    ExitProcess(QSH_CODE | QSH_K_OLE);
}

/* ---- /calls: FindExecutableA's last error ----------------------------------------------- */

static void qsh_fexe_one(const char *c, const char *file)
{
    static char result[MAX_PATH];
    DWORD answer;
    DWORD error;

    result[0] = '~';
    result[1] = 'K';
    result[2] = '\0';
    qsh_arm();
    answer = qsh_find_exe(file, NULL, result);
    error = GetLastError();
    probe_start("fx");
    probe_str("c", c);
    probe_u32("r", answer);
    qsh_err("e", error);
    probe_end();
    qsh_text_line("fxr", c, result[0] != '\0' ? result : "-");
}

static void qsh_fexe_phase(void)
{
    static char path_now[1024];
    DWORD length;
    int restored;

    qsh_phase("fexe");
    if (qsh_find_exe == NULL) {
        qsh_missing("fexe", "FindExecutableA");
        return;
    }
    qsh_join(qsh_other, QSH_WORK, "Q1DOC.TXT");
    qsh_write_text(qsh_other, "Q100 document\r\n");
    qsh_old_path_length = GetEnvironmentVariableA("PATH", qsh_old_path, sizeof(qsh_old_path));
    qsh_fexe_one("fold", "C:\\WINDOWS");
    qsh_fexe_one("txt", qsh_other);
    qsh_fexe_one("empty", "");
    SetEnvironmentVariableA("PATH", NULL);
    qsh_fexe_one("foldnp", "C:\\WINDOWS");
    qsh_fexe_one("txtnp", qsh_other);
    qsh_fexe_one("emptynp", "");
    if (qsh_old_path_length != 0 && qsh_old_path_length < sizeof(qsh_old_path)) {
        SetEnvironmentVariableA("PATH", qsh_old_path);
    }
    length = GetEnvironmentVariableA("PATH", path_now, sizeof(path_now));
    restored = length == qsh_old_path_length &&
               (length == 0 || lstrcmpA(path_now, qsh_old_path) == 0);
    probe_start("fxc");
    probe_u32("had", (DWORD) (qsh_old_path_length != 0));
    probe_u32("restored", (DWORD) restored);
    probe_end();
    probe_check(restored, "path_put_back");
}

/* ---- /calls: change notifications, in a child --------------------------------------------- */

/* An item's path length through SHGetPathFromIDListA; -1 for none, -2 for an unreadable one. */
static long qsh_item_length(DWORD pidl)
{
    static char path[MAX_PATH * 2];

    if (pidl == 0) {
        return -1;
    }
    if (IsBadReadPtr((const void *) pidl, 2) || qsh_path_of == NULL) {
        return -2;
    }
    path[0] = '\0';
    if (!qsh_path_of((const void *) pidl, path)) {
        return -3;
    }
    return (long) qsh_length(path);
}

static LRESULT CALLBACK qsh_note_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == QSH_NOTIFY_MESSAGE &&
        qsh_note_count < sizeof(qsh_notes) / sizeof(qsh_notes[0])) {
        QshNote *note = &qsh_notes[qsh_note_count];
        const DWORD *items = (const DWORD *) wparam;

        note->at = qsh_now() - qsh_note_began;
        note->event = (DWORD) lparam;
        note->during = qsh_note_during;
        note->readable = wparam != 0 && !IsBadReadPtr(items, 8);
        note->first = note->readable ? qsh_item_length(items[0]) : -4;
        note->second = note->readable ? qsh_item_length(items[1]) : -4;
        qsh_note_count++;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

/* Notifications for @p ms after the call returned, then their lines. */
static void qsh_note_case(const char *c, LONG event, UINT flags, LPCVOID first, LPCVOID second,
                          DWORD ms, int twice)
{
    DWORD index;

    qsh_note_count = 0;
    qsh_note_began = qsh_now();
    qsh_note_during = 1;
    qsh_change_notify(event, flags, first, second);
    qsh_note_during = 0;
    probe_start("nc");
    probe_str("c", c);
    probe_u32("in", qsh_note_count);
    probe_u32("el", qsh_now() - qsh_note_began);
    probe_end();
    if (twice) {
        qsh_pump(500);
        qsh_note_during = 1;
        qsh_change_notify(event, flags, first, second);
        qsh_note_during = 0;
    }
    qsh_pump(ms);
    for (index = 0; index < qsh_note_count; index++) {
        const QshNote *note = &qsh_notes[index];

        probe_start("nm");
        probe_str("c", c);
        probe_u32("j", index);
        probe_u32("t", note->at);
        probe_u32("in", note->during);
        probe_hex("ev", note->event);
        probe_u32("rd", note->readable);
        probe_s32("l1", note->first);
        probe_s32("l2", note->second);
        probe_end();
    }
    probe_start("ncn");
    probe_str("c", c);
    probe_u32("n", qsh_note_count);
    probe_end();
}

/*
 * A folder's or a file's name of 100 characters, a space in each ten but never
 * last (Windows 95 drops a trailing one), so that a path is over 220.
 */
static void qsh_long_name(char *out, char letter)
{
    DWORD index;

    for (index = 0; index < 100; index++) {
        out[index] = (char) (index % 10 == 4 ? ' ' : letter);
    }
    out[100] = '\0';
}

static void qsh_notify_kid(void)
{
    static char folder[MAX_PATH];
    static char first[MAX_PATH];
    static char second[MAX_PATH];
    static char name[128];
    static char short_path[MAX_PATH];
    QshNotifyEntry entry;
    WNDCLASSA wc;
    void *desktop = NULL;
    ULONG id = 0;
    DWORD error;

    probe_begin(QSH_CALLS_ID);
    qsh_bind(1);
    if (qsh_notify_register == NULL || qsh_change_notify == NULL || qsh_special == NULL) {
        qsh_missing("nreg", "#2");
        ExitProcess(QSH_CODE | QSH_K_NOTIFY);
    }
    qsh_long_name(name, 'F');
    qsh_join(folder, QSH_WORK, name);
    CreateDirectoryA(folder, NULL);
    qsh_long_name(name, 'a');
    qsh_copy(name + 100, ".txt", 8);
    qsh_join(first, folder, name);
    qsh_write_text(first, "Q100 long\r\n");
    qsh_long_name(name, 'b');
    qsh_copy(name + 100, ".txt", 8);
    qsh_join(second, folder, name);
    qsh_join(short_path, QSH_WORK, "Q1DOC.TXT");
    qsh_write_text(short_path, "Q100 document\r\n");
    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = qsh_note_proc;
    wc.hInstance = qsh_instance;
    wc.lpszClassName = QSH_NOTIFY_CLASS;
    RegisterClassA(&wc);
    qsh_note_window = CreateWindowExA(0, QSH_NOTIFY_CLASS, "Q100 notify", WS_OVERLAPPED, 0, 0,
                                      10, 10, NULL, NULL, qsh_instance, NULL);
    qsh_special(NULL, QSH_CSIDL_DESKTOP, &desktop);
    entry.pidl = desktop;
    entry.recursive = TRUE;
    qsh_arm();
    id = qsh_notify_register(qsh_note_window, QSH_SHCNRF_INTERRUPT | QSH_SHCNRF_SHELL,
                             QSH_SHCNE_ALLEVENTS, QSH_NOTIFY_MESSAGE, 1, &entry);
    error = GetLastError();
    probe_start("nreg");
    probe_str("w", qsh_note_window != NULL ? "s" : "0");
    probe_str("root", desktop != NULL ? "s" : "0");
    probe_str("id", id != 0 ? "s" : "0");
    qsh_err("e", error);
    probe_u32("l1", qsh_length(first));
    probe_u32("l2", qsh_length(second));
    probe_end();
    if (id != 0) {
        qsh_note_case("one", QSH_SHCNE_CREATE, QSH_SHCNF_PATH, short_path, NULL, 3000, 0);
        qsh_note_case("flush", QSH_SHCNE_CREATE, QSH_SHCNF_PATH | QSH_SHCNF_FLUSH, short_path,
                      NULL, 1000, 0);
        qsh_note_case("two", QSH_SHCNE_UPDATEITEM, QSH_SHCNF_PATH, short_path, NULL, 2500, 1);
        qsh_note_case("long", QSH_SHCNE_RENAMEITEM, QSH_SHCNF_PATH | QSH_SHCNF_FLUSH, first,
                      second, 1000, 0);
        probe_start("ndr");
        probe_u32("r", qsh_notify_deregister != NULL ? (DWORD) qsh_notify_deregister(id) : 2);
        probe_end();
    }
    if (desktop != NULL && qsh_shfree != NULL) {
        qsh_shfree(desktop);
    }
    DestroyWindow(qsh_note_window);
    ExitProcess(QSH_CODE | QSH_K_NOTIFY);
}

static void qsh_calls_entry(void)
{
    char self[MAX_PATH];
    DWORD made = 0;
    DWORD index;

    qsh_phase("setup");
    qsh_work_make(QSH_WORK);
    self[0] = '\0';
    GetModuleFileNameA(NULL, self, MAX_PATH);
    for (index = 0; index < sizeof(qsh_self_names) / sizeof(qsh_self_names[0]); index++) {
        qsh_join(qsh_path, QSH_WORK, qsh_self_names[index]);
        made += (DWORD) CopyFileA(self, qsh_path, FALSE);
    }
    for (index = 0; index < sizeof(qsh_text_names) / sizeof(qsh_text_names[0]); index++) {
        qsh_join(qsh_path, QSH_WORK, qsh_text_names[index]);
        made += (DWORD) qsh_write_text(qsh_path, index == 4 ? "" : "@echo off\r\nrem Q100\r\n");
    }
    made += (DWORD) qsh_write_text(QSH_WORK "\\NOEXTNAM", "Q100\r\n");
    made += (DWORD) qsh_write_text(QSH_WORK "\\Q100 no extension", "Q100\r\n");
    made += (DWORD) qsh_write_text(QSH_WORK "\\Q100.ABCD", "Q100\r\n");
    made += (DWORD) qsh_write_text(QSH_WORK "\\Q100.Z", "Q100\r\n");
    made += (DWORD) qsh_write_text(QSH_WORK "\\MiXed.txt", "Q100\r\n");
    probe_start("setup");
    probe_u32("tmp", (DWORD) qsh_tmp_made);
    probe_u32("work", (DWORD) qsh_exists(QSH_WORK));
    probe_u32("files", made);
    probe_end();

    qsh_phase("classes");
    qsh_tree("lnk", HKEY_CLASSES_ROOT, "lnkfile");
    qsh_tree("exe", HKEY_CLASSES_ROOT, "exefile");
    qsh_tree("dlnk", HKEY_CLASSES_ROOT, ".lnk");
    qsh_tree("dexe", HKEY_CLASSES_ROOT, ".exe");
    if (!qsh_too_late("types")) {
        qsh_types_phase();
    }
    if (!qsh_too_late("exetype")) {
        qsh_exetype_phase();
    }
    if (!qsh_too_late("link")) {
        qsh_link_phase();
    }
    if (!qsh_too_late("special")) {
        qsh_special_phase();
    }
    if (!qsh_too_late("malloc")) {
        qsh_malloc_phase();
    }
    if (!qsh_too_late("fexe")) {
        qsh_fexe_phase();
    }
    if (!qsh_too_late("notify")) {
        qsh_phase("notify");
        qsh_kid_case("notify", QSH_K_NOTIFY, QSH_NOTIFY_KID_MS);
    }
    qsh_phase("cleanup");
    probe_start("end");
    probe_u32("restored", (DWORD) qsh_work_remove(QSH_WORK));
    probe_end();
}

/* ---- /recent ---------------------------------------------------------------------------- */

static DWORD qsh_value_find(const QshKey *key, const char *name)
{
    DWORD index;

    for (index = 0; index < key->count; index++) {
        if (lstrcmpiA(key->values[index].name, name) == 0) {
            return index;
        }
    }
    return 0xFFFFFFFFUL;
}

static void qsh_key_save(DWORD slot, const char *tag, HKEY root, const char *path)
{
    QshKey *key = &qsh_keys[slot];
    HKEY handle = NULL;
    LONG opened = RegOpenKeyExA(root, path, 0, KEY_READ, &handle);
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
            DWORD name_size = sizeof(qsh_now_value.name);
            DWORD data_size = QSH_DATA;
            LONG answer;

            probe_zero(&qsh_now_value, sizeof(qsh_now_value));
            answer = RegEnumValueA(handle, index, qsh_now_value.name, &name_size, NULL,
                                   &qsh_now_value.type, qsh_now_value.data, &data_size);
            if (answer == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (answer != ERROR_SUCCESS || key->count >= 32) {
                key->complete = 0;
                break;
            }
            qsh_now_value.size = data_size;
            qsh_copy_bytes(&key->values[key->count], &qsh_now_value, sizeof(qsh_now_value));
            key->count++;
        }
        RegCloseKey(handle);
    }
    probe_start("ks");
    probe_str("k", tag);
    probe_s32("r", opened);
    probe_u32("n", key->count);
    probe_u32("ok", (DWORD) key->complete);
    probe_end();
}

/* How many values differ from the saved key. */
static DWORD qsh_key_diff(DWORD slot)
{
    QshKey *key = &qsh_keys[slot];
    HKEY handle = NULL;
    DWORD diffs = 0;
    DWORD index;
    DWORD found;

    if (!key->saved) {
        return 0;
    }
    for (index = 0; index < 32; index++) {
        qsh_value_seen[index] = 0;
    }
    if (RegOpenKeyExA(key->root, key->path, 0, KEY_READ, &handle) != ERROR_SUCCESS) {
        return key->existed ? key->count + 1 : 0;
    }
    if (!key->existed) {
        diffs++;
    }
    for (index = 0; index < 64; index++) {
        DWORD name_size = sizeof(qsh_now_value.name);
        DWORD data_size = QSH_DATA;
        LONG answer;

        probe_zero(&qsh_now_value, sizeof(qsh_now_value));
        answer = RegEnumValueA(handle, index, qsh_now_value.name, &name_size, NULL,
                               &qsh_now_value.type, qsh_now_value.data, &data_size);
        if (answer == ERROR_NO_MORE_ITEMS) {
            break;
        }
        if (answer != ERROR_SUCCESS) {
            diffs++;
            continue;
        }
        qsh_now_value.size = data_size;
        found = qsh_value_find(key, qsh_now_value.name);
        if (found == 0xFFFFFFFFUL) {
            diffs++;
            continue;
        }
        qsh_value_seen[found] = 1;
        if (key->values[found].type != qsh_now_value.type ||
            key->values[found].size != qsh_now_value.size ||
            !qsh_same_bytes(key->values[found].data, qsh_now_value.data,
                            qsh_now_value.size < QSH_DATA ? qsh_now_value.size : QSH_DATA)) {
            diffs++;
        }
    }
    for (index = 0; index < key->count; index++) {
        if (!qsh_value_seen[index]) {
            diffs++;
        }
    }
    RegCloseKey(handle);
    return diffs;
}

static int qsh_key_restore(DWORD slot)
{
    QshKey *key = &qsh_keys[slot];
    HKEY handle = NULL;
    DWORD before;
    DWORD left;
    DWORD names = 0;
    DWORD index;

    if (!key->saved) {
        return 1;
    }
    before = qsh_key_diff(slot);
    if (before != 0 && key->complete) {
        if (!key->existed) {
            RegDeleteKeyA(key->root, key->path);
        } else if (RegCreateKeyA(key->root, key->path, &handle) == ERROR_SUCCESS) {
            for (index = 0; index < 64 && names < 64; index++) {
                DWORD name_size = QSH_TEXT;

                qsh_value_names[names][0] = '\0';
                if (RegEnumValueA(handle, index, qsh_value_names[names], &name_size, NULL, NULL,
                                  NULL, NULL) != ERROR_SUCCESS) {
                    break;
                }
                if (qsh_value_find(key, qsh_value_names[names]) == 0xFFFFFFFFUL) {
                    names++;
                }
            }
            for (index = 0; index < names; index++) {
                RegDeleteValueA(handle, qsh_value_names[index]);
            }
            for (index = 0; index < key->count; index++) {
                RegSetValueExA(handle, key->values[index].name, 0, key->values[index].type,
                               key->values[index].data, key->values[index].size);
            }
            RegCloseKey(handle);
        }
    }
    left = qsh_key_diff(slot);
    probe_start("kr");
    probe_str("k", key->tag);
    probe_u32("ch", before);
    probe_u32("ok", (DWORD) key->complete);
    probe_u32("left", left);
    probe_end();
    probe_check(left == 0, "key_put_back");
    return left == 0;
}

static int qsh_recent_where(void)
{
    void *pidl = NULL;
    DWORD length;

    qsh_recent[0] = '\0';
    if (qsh_special(NULL, QSH_CSIDL_RECENT, &pidl) != 0 || pidl == NULL) {
        return 0;
    }
    if (!qsh_path_of(pidl, qsh_recent)) {
        qsh_recent[0] = '\0';
    }
    if (qsh_shfree != NULL) {
        qsh_shfree(pidl);
    }
    length = qsh_length(qsh_recent);
    /* The clear deletes "*.*" in this folder: it must be the Recent folder itself. */
    return length > 9 && lstrcmpiA(qsh_recent + length - 7, "\\Recent") == 0 &&
           qsh_exists(qsh_recent);
}

static int qsh_recent_known(const char *name)
{
    DWORD index;

    for (index = 0; index < qsh_saved_count; index++) {
        if (lstrcmpiA(qsh_saved[index].name, name) == 0) {
            return 1;
        }
    }
    for (index = 0; index < qsh_seen_count; index++) {
        if (lstrcmpiA(qsh_seen[index], name) == 0) {
            return 1;
        }
    }
    return 0;
}

/*
 * Keeps each file of the Recent folder: its bytes, attributes and times. The
 * read goes through a writer that sets the access date it found, so that
 * reading moves nothing (Q85SHL2.C:2023).
 */
static void qsh_recent_save(void)
{
    HANDLE search;
    HANDLE file;
    DWORD got;

    qsh_saved_count = 0;
    qsh_saved_complete = 1;
    qsh_join(qsh_path, qsh_recent, "*.*");
    search = FindFirstFileA(qsh_path, &qsh_find);
    if (search == INVALID_HANDLE_VALUE) {
        return;
    }
    do {
        QshSaved *saved;

        if (qsh_dots(qsh_find.cFileName)) {
            continue;
        }
        if ((qsh_find.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || qsh_saved_count >= 16 ||
            qsh_find.nFileSizeHigh != 0 || qsh_find.nFileSizeLow > 4096) {
            qsh_saved_complete = 0;
            continue;
        }
        saved = &qsh_saved[qsh_saved_count];
        qsh_copy(saved->name, qsh_find.cFileName, MAX_PATH);
        saved->attributes = qsh_find.dwFileAttributes;
        saved->made = qsh_find.ftCreationTime;
        saved->used = qsh_find.ftLastAccessTime;
        saved->written = qsh_find.ftLastWriteTime;
        saved->size = qsh_find.nFileSizeLow;
        qsh_join(qsh_other, qsh_recent, saved->name);
        got = 0;
        file = CreateFileA(qsh_other, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL,
                           OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            ReadFile(file, saved->data, saved->size, &got, NULL);
            SetFileTime(file, NULL, &saved->used, NULL);
            CloseHandle(file);
        } else {
            got = qsh_read_file(qsh_other, saved->data, saved->size);
        }
        if (got != saved->size) {
            qsh_saved_complete = 0;
        }
        qsh_saved_count++;
    } while (FindNextFileA(search, &qsh_find));
    FindClose(search);
}

static DWORD qsh_recent_count(void)
{
    HANDLE search;
    DWORD count = 0;

    qsh_join(qsh_path, qsh_recent, "*.*");
    search = FindFirstFileA(qsh_path, &qsh_find);
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        if (!qsh_dots(qsh_find.cFileName)) {
            count++;
        }
    } while (FindNextFileA(search, &qsh_find));
    FindClose(search);
    return count;
}

/* The first file in Recent neither saved nor seen before; it is then seen. */
static int qsh_recent_new(char *name)
{
    HANDLE search;
    int found = 0;

    name[0] = '\0';
    qsh_join(qsh_path, qsh_recent, "*.*");
    search = FindFirstFileA(qsh_path, &qsh_find);
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        if (qsh_dots(qsh_find.cFileName) || qsh_recent_known(qsh_find.cFileName)) {
            continue;
        }
        qsh_copy(name, qsh_find.cFileName, MAX_PATH);
        found = 1;
        break;
    } while (FindNextFileA(search, &qsh_find));
    FindClose(search);
    if (found && qsh_seen_count < sizeof(qsh_seen) / sizeof(qsh_seen[0])) {
        qsh_copy(qsh_seen[qsh_seen_count], name, MAX_PATH);
        qsh_seen_count++;
    }
    return found;
}

static DWORD qsh_recent_drop_new(void)
{
    HANDLE search;
    DWORD dropped = 0;

    qsh_join(qsh_path, qsh_recent, "*.*");
    search = FindFirstFileA(qsh_path, &qsh_find);
    if (search == INVALID_HANDLE_VALUE) {
        return 0;
    }
    do {
        DWORD index;
        int saved = 0;

        if (qsh_dots(qsh_find.cFileName)) {
            continue;
        }
        for (index = 0; index < qsh_saved_count; index++) {
            if (lstrcmpiA(qsh_saved[index].name, qsh_find.cFileName) == 0) {
                saved = 1;
            }
        }
        if (saved) {
            continue;
        }
        qsh_join(qsh_other, qsh_recent, qsh_find.cFileName);
        SetFileAttributesA(qsh_other, FILE_ATTRIBUTE_NORMAL);
        if (DeleteFileA(qsh_other)) {
            dropped++;
        }
    } while (FindNextFileA(search, &qsh_find));
    FindClose(search);
    return dropped;
}

/* Writes the saved files back where they are missing, with their times and attributes. */
static int qsh_recent_put_back(void)
{
    DWORD index;
    DWORD written = 0;
    DWORD same = 0;
    DWORD files;
    HANDLE file;

    for (index = 0; index < qsh_saved_count; index++) {
        QshSaved *saved = &qsh_saved[index];

        qsh_join(qsh_other, qsh_recent, saved->name);
        if (!qsh_exists(qsh_other)) {
            file = CreateFileA(qsh_other, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                               FILE_ATTRIBUTE_NORMAL, NULL);
            if (file != INVALID_HANDLE_VALUE) {
                DWORD done = 0;

                WriteFile(file, saved->data, saved->size, &done, NULL);
                SetFileTime(file, &saved->made, &saved->used, &saved->written);
                CloseHandle(file);
                SetFileAttributesA(qsh_other, saved->attributes);
                written++;
            }
        }
    }
    for (index = 0; index < qsh_saved_count; index++) {
        QshSaved *saved = &qsh_saved[index];
        HANDLE search;

        qsh_join(qsh_other, qsh_recent, saved->name);
        search = FindFirstFileA(qsh_other, &qsh_find);
        if (search == INVALID_HANDLE_VALUE) {
            continue;
        }
        FindClose(search);
        if (qsh_find.nFileSizeLow == saved->size &&
            qsh_find.dwFileAttributes == saved->attributes &&
            qsh_same_time(&qsh_find.ftCreationTime, &saved->made) &&
            qsh_same_time(&qsh_find.ftLastWriteTime, &saved->written)) {
            same++;
        }
    }
    files = qsh_recent_count();
    probe_start("rsv");
    probe_u32("n", qsh_saved_count);
    probe_u32("wrote", written);
    probe_u32("same", same);
    probe_u32("files", files);
    probe_end();
    probe_check(files == qsh_saved_count && same == qsh_saved_count, "recent_put_back");
    return files == qsh_saved_count && same == qsh_saved_count;
}

/*
 * The stack below this frame filled with 0xA5 six frames of 1.5 KB deep, so
 * that what SHAddToRecentDocs leaves unwritten there can be told from what
 * it wrote: a header field holding 0xA5A5A5A5 came from the stack.
 */
static void qsh_stain(DWORD depth)
{
    BYTE stain[1536];
    DWORD index;

    for (index = 0; index < sizeof(stain); index++) {
        stain[index] = 0xA5;
    }
    if (depth > 1) {
        qsh_stain(depth - 1);
    }
    qsh_sink = stain[depth];
}

/* A shortcut's header fields, then its item list's last item: name, alias, attributes. */
static void qsh_link_lines(const char *f, const char *name)
{
    DWORD size;
    DWORD flags;
    DWORD list;
    DWORD offset;
    DWORD last = 0;
    DWORD cb;
    DWORD at;

    qsh_join(qsh_other, qsh_recent, name);
    size = qsh_read_file(qsh_other, qsh_buffer, sizeof(qsh_buffer));
    probe_start("lnk");
    probe_str("f", f);
    probe_short_text("n", name);
    probe_u32("sz", size);
    if (size < 0x4C) {
        probe_end();
        return;
    }
    flags = qsh_get32(qsh_buffer + 0x14);
    probe_hex("fl", flags);
    probe_hex("fa", qsh_get32(qsh_buffer + 0x18));
    probe_u32("fs", qsh_get32(qsh_buffer + 0x34));
    probe_end();
    probe_start("lkt");
    probe_str("f", f);
    probe_hex("c0", qsh_get32(qsh_buffer + 0x1C));
    probe_hex("c1", qsh_get32(qsh_buffer + 0x20));
    probe_hex("a0", qsh_get32(qsh_buffer + 0x24));
    probe_hex("a1", qsh_get32(qsh_buffer + 0x28));
    probe_hex("w0", qsh_get32(qsh_buffer + 0x2C));
    probe_hex("w1", qsh_get32(qsh_buffer + 0x30));
    probe_end();
    if ((flags & 1) == 0 || size < 0x4E) {
        return;
    }
    list = qsh_get16(qsh_buffer + 0x4C);
    offset = 0x4E;
    while (offset + 2 <= size && offset < 0x4E + list) {
        cb = qsh_get16(qsh_buffer + offset);
        if (cb == 0) {
            break;
        }
        last = offset;
        offset += cb;
    }
    if (last == 0 || last + 14 > size) {
        return;
    }
    cb = qsh_get16(qsh_buffer + last);
    probe_start("lki");
    probe_str("f", f);
    probe_u32("cb", cb);
    probe_hex("ty", qsh_buffer[last + 2]);
    probe_u32("fs", qsh_get32(qsh_buffer + last + 4));
    probe_hex("at", qsh_get16(qsh_buffer + last + 12));
    probe_end();
    if (cb > 14 && last + cb <= size) {
        at = last + 14;
        qsh_copy(qsh_name, (const char *) qsh_buffer + at, sizeof(qsh_name));
        probe_start("lkn");
        probe_str("f", f);
        probe_short_text("n", qsh_name[0] != '\0' ? qsh_name : "-");
        at += qsh_length(qsh_name) + 1;
        if (at < last + cb) {
            qsh_copy(qsh_name, (const char *) qsh_buffer + at, sizeof(qsh_name));
            probe_short_text("s", qsh_name[0] != '\0' ? qsh_name : "-");
        }
        probe_end();
    }
}

static void qsh_recent_adds(void)
{
    char name[MAX_PATH];
    DWORD index;
    DWORD error;

    for (index = 0; index < 7; index++) {
        if (qsh_too_late(qsh_doc_tags[index])) {
            return;
        }
        qsh_join(qsh_path, QSH_RWORK, qsh_doc_names[index]);
        if (qsh_doc_made[index]) {
            qsh_write_text(qsh_path, "Q100 recent document\r\n");
        }
        if (qsh_doc_stain[index]) {
            qsh_stain(6);
        }
        qsh_arm();
        qsh_add_recent(QSH_SHARD_PATH, qsh_path);
        error = GetLastError();
        if (!qsh_recent_new(name)) {
            probe_start("rcf");
            probe_str("f", qsh_doc_tags[index]);
            qsh_err("e", error);
            probe_str("new", "none");
            probe_end();
            continue;
        }
        probe_start("rcf");
        probe_str("f", qsh_doc_tags[index]);
        qsh_err("e", error);
        probe_u32("files", qsh_recent_count());
        probe_end();
        qsh_link_lines(qsh_doc_tags[index], name);
    }
}

static void qsh_recent_entry(void)
{
    DWORD files;
    DWORD dropped;
    DWORD error;
    int restored = 1;

    qsh_phase("setup");
    qsh_work_make(QSH_RWORK);
    if (qsh_add_recent == NULL || qsh_special == NULL || qsh_path_of == NULL) {
        qsh_missing("recent", "SHAddToRecentDocs");
        qsh_work_remove(QSH_RWORK);
        return;
    }
    if (!qsh_recent_where()) {
        qsh_text_line("rcw", "bad", qsh_recent);
        qsh_work_remove(QSH_RWORK);
        return;
    }
    qsh_text_line("rcw", "ok", qsh_recent);
    qsh_key_save(0, "rd", HKEY_CURRENT_USER, QSH_EXPLORER "\\RecentDocs");
    /* Windows 95's clear deletes this one, under HKEY_LOCAL_MACHINE (Q85SHL2.C:2391). */
    qsh_key_save(1, "rdlm", HKEY_LOCAL_MACHINE, QSH_EXPLORER "\\RecentDocs");
    qsh_recent_save();
    files = qsh_recent_count();
    probe_start("rcb");
    probe_u32("n", qsh_saved_count);
    probe_u32("ok", (DWORD) qsh_saved_complete);
    probe_u32("files", files);
    probe_end();
    if (!qsh_saved_complete || !qsh_keys[0].complete || !qsh_keys[1].complete) {
        /* What cannot be put back byte for byte is not touched. */
        probe_start("rcl");
        probe_str("skip", "unsaved");
        probe_end();
        qsh_work_remove(QSH_RWORK);
        return;
    }

    qsh_phase("adds");
    qsh_recent_adds();

    qsh_phase("restore");
    qsh_arm();
    /* No document: the shell empties the folder and frees its list, so no Shut Down writes it. */
    qsh_add_recent(QSH_SHARD_PATH, NULL);
    error = GetLastError();
    probe_start("rcl");
    qsh_err("e", error);
    probe_u32("files", qsh_recent_count());
    probe_end();
    dropped = qsh_recent_drop_new();
    probe_start("rcd");
    probe_u32("dropped", dropped);
    probe_end();
    restored &= qsh_recent_put_back();
    restored &= qsh_key_restore(0);
    restored &= qsh_key_restore(1);
    restored &= qsh_work_remove(QSH_RWORK);
    probe_start("end");
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

/* ---- /search ------------------------------------------------------------------------- */

/* The program ShellExecuteA started: a copy of this one, which says where it lives and ends. */
static void qsh_run_marker(void)
{
    char self[MAX_PATH];

    self[0] = '\0';
    GetModuleFileNameA(NULL, self, MAX_PATH);
    qsh_write_text(QSH_RAN, self);
    ExitProcess(0);
}

/* Which folder a path's program was in: d1, d2, d3, bin or another. */
static const char *qsh_where(const char *path, const char *bin)
{
    static char folder[MAX_PATH];
    DWORD length;

    qsh_copy(folder, path, MAX_PATH);
    length = qsh_length(folder);
    while (length > 0 && folder[length - 1] != '\\') {
        length--;
    }
    if (length > 0) {
        folder[length - 1] = '\0';
    }
    if (lstrcmpiA(folder, QSH_XWORK "\\D1") == 0) {
        return "d1";
    }
    if (lstrcmpiA(folder, QSH_XWORK "\\D2") == 0) {
        return "d2";
    }
    if (lstrcmpiA(folder, QSH_XWORK "\\D3") == 0) {
        return "d3";
    }
    if (lstrcmpiA(folder, bin) == 0) {
        return "bin";
    }
    return "other";
}

/*
 * One search: copies of this program as Q1SX.EXE in the folders @p places
 * names (1 D1, 2 D2, 4 D3, 8 beside this program), ShellExecuteA("Q1SX") with
 * @p directory and the current folder @p current; which copy ran, if any.
 */
static void qsh_search_case(const char *c, DWORD places, const char *directory,
                            const char *current, const char *bin)
{
    static char ran[MAX_PATH];
    static char copies[4][MAX_PATH];
    DWORD index;
    DWORD answer;
    DWORD error;
    DWORD start;
    DWORD waited = 0;
    DWORD got = 0;
    DWORD made = 0;

    qsh_join(copies[0], QSH_XWORK "\\D1", "Q1SX.EXE");
    qsh_join(copies[1], QSH_XWORK "\\D2", "Q1SX.EXE");
    qsh_join(copies[2], QSH_XWORK "\\D3", "Q1SX.EXE");
    qsh_join(copies[3], bin, "Q1SX.EXE");
    for (index = 0; index < 4; index++) {
        if (places & (1UL << index)) {
            made += (DWORD) CopyFileA(qsh_self, copies[index], FALSE);
        }
    }
    DeleteFileA(QSH_RAN);
    SetCurrentDirectoryA(current);
    qsh_arm();
    start = qsh_now();
    answer = qsh_execute(NULL, "open", "Q1SX", QSH_RUN_WORD, directory, SW_SHOWMINNOACTIVE);
    error = GetLastError();
    SetCurrentDirectoryA(qsh_old_folder);
    ran[0] = '\0';
    while (answer > 32 && waited < QSH_RAN_MS) {
        qsh_pump(50);
        waited = qsh_now() - start;
        if (qsh_exists(QSH_RAN)) {
            /* The copy writes it in one call; a short read means it is still writing. */
            got = qsh_read_file(QSH_RAN, (BYTE *) ran, sizeof(ran) - 1);
            ran[got] = '\0';
            if (got != 0) {
                break;
            }
        }
    }
    probe_start("sx");
    probe_str("c", c);
    probe_u32("mk", made);
    probe_u32("r", answer > 32 ? 33 : answer);
    probe_u32("big", (DWORD) (answer > 32));
    qsh_err("e", error);
    probe_str("ran", got != 0 ? qsh_where(ran, bin) : "none");
    probe_end();
    if (got != 0) {
        qsh_text_line("sxp", c, qsh_file_part(ran));
    }
    /* The copy must have ended before its file can go. */
    for (index = 0; index < 4; index++) {
        DWORD tries;

        if ((places & (1UL << index)) == 0) {
            continue;
        }
        for (tries = 0; tries < 20 && qsh_exists(copies[index]); tries++) {
            SetFileAttributesA(copies[index], FILE_ATTRIBUTE_NORMAL);
            if (!DeleteFileA(copies[index])) {
                qsh_pump(100);
            }
        }
    }
    DeleteFileA(QSH_RAN);
}

static void qsh_search_entry(void)
{
    static char path_now[1024];
    static char bin[MAX_PATH];
    DWORD length;
    int restored;

    qsh_phase("setup");
    qsh_work_make(QSH_XWORK);
    CreateDirectoryA(QSH_XWORK "\\D1", NULL);
    CreateDirectoryA(QSH_XWORK "\\D2", NULL);
    CreateDirectoryA(QSH_XWORK "\\D3", NULL);
    qsh_copy(bin, qsh_self, MAX_PATH);
    length = qsh_length(bin);
    while (length > 0 && bin[length - 1] != '\\') {
        length--;
    }
    if (length > 0) {
        bin[length - 1] = '\0';
    }
    qsh_old_folder[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, qsh_old_folder);
    qsh_old_path_length = GetEnvironmentVariableA("PATH", qsh_old_path, sizeof(qsh_old_path));
    probe_start("setup");
    probe_u32("tmp", (DWORD) qsh_tmp_made);
    probe_u32("work", (DWORD) qsh_exists(QSH_XWORK "\\D3"));
    probe_u32("path", (DWORD) (qsh_old_path_length != 0));
    probe_end();
    if (qsh_execute == NULL) {
        qsh_missing("search", "ShellExecuteA");
    } else {
        qsh_phase("search");
        qsh_search_case("dir", 1, QSH_XWORK "\\D1", qsh_old_folder, bin);
        qsh_search_case("cur", 2, NULL, QSH_XWORK "\\D2", bin);
        qsh_search_case("both", 3, QSH_XWORK "\\D1", QSH_XWORK "\\D2", bin);
        qsh_search_case("dircur", 2, QSH_XWORK "\\D1", QSH_XWORK "\\D2", bin);
        if (!qsh_too_late("path") && qsh_old_path_length < sizeof(qsh_old_path) - 64) {
            /* PATH with D3 before what it held, for this process and what it starts. */
            static char path_new[1100];

            qsh_copy(path_new, QSH_XWORK "\\D3;", sizeof(path_new));
            qsh_copy(path_new + qsh_length(path_new), qsh_old_path,
                     sizeof(path_new) - qsh_length(path_new));
            SetEnvironmentVariableA("PATH", path_new);
            qsh_search_case("path", 4, NULL, qsh_old_folder, bin);
            if (qsh_old_path_length != 0) {
                SetEnvironmentVariableA("PATH", qsh_old_path);
            } else {
                SetEnvironmentVariableA("PATH", NULL);
            }
        }
        if (!qsh_too_late("app")) {
            qsh_search_case("app", 8, NULL, qsh_old_folder, bin);
        }
        if (!qsh_too_late("none")) {
            qsh_search_case("none", 0, NULL, qsh_old_folder, bin);
        }
    }
    qsh_phase("cleanup");
    SetCurrentDirectoryA(qsh_old_folder);
    length = GetEnvironmentVariableA("PATH", path_now, sizeof(path_now));
    restored = length == qsh_old_path_length &&
               (length == 0 || lstrcmpA(path_now, qsh_old_path) == 0);
    qsh_join(qsh_path, bin, "Q1SX.EXE");
    restored &= !qsh_exists(qsh_path);
    probe_start("sxc");
    probe_u32("path", (DWORD) restored);
    probe_end();
    restored &= qsh_work_remove(QSH_XWORK);
    probe_start("end");
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

/* ---- /folder and /noshell ------------------------------------------------------------- */

static int qsh_marker(void)
{
    if (qsh_exists(QSH_MARKER)) {
        return 1;
    }
    /* Not the copy made for Explorer: the reference itself stays as it is. */
    probe_start("skip|nocopyb");
    probe_end();
    return 0;
}

static LRESULT CALLBACK qsh_owner_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_NOTIFY && lparam != 0 && !IsBadReadPtr((const void *) lparam, 12)) {
        const DWORD *header = (const DWORD *) lparam;
        const char *text = (const char *) lparam + 12;
        DWORD index;

        qsh_notify_count++;
        qsh_notify_from = header[0] == 0 ? 0 : (HWND) header[0] == window ? 1 : 2;
        qsh_notify_id = (long) header[1];
        qsh_notify_code = header[2];
        /* The block a window is handed: the command from 12 on, a DWORD at 0x214. */
        qsh_notify_tail = IsBadReadPtr((const BYTE *) lparam + 0x214, 4)
                              ? QSH_KEPT
                              : *(const DWORD *) ((const BYTE *) lparam + 0x214);
        qsh_notify_text[0] = '\0';
        for (index = 0; index + 1 < sizeof(qsh_notify_text); index++) {
            if (IsBadReadPtr(text + index, 1) || text[index] == '\0') {
                break;
            }
            qsh_notify_text[index] = text[index];
        }
        qsh_notify_text[index] = '\0';
        return (LRESULT) qsh_owner_answer;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void qsh_owner_make(void)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = qsh_owner_proc;
    wc.hInstance = qsh_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = QSH_OWNER_CLASS;
    RegisterClassA(&wc);
    qsh_owner = CreateWindowExA(0, QSH_OWNER_CLASS, "Q100 owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                40, 300, 200, 100, NULL, NULL, qsh_instance, NULL);
    probe_name_window(qsh_owner, "ow");
    qsh_pump(200);
}

typedef struct QshFolders
{
    HWND windows[24];
    DWORD count;
} QshFolders;

static BOOL CALLBACK qsh_folder_one(HWND window, LPARAM parameter)
{
    QshFolders *folders = (QshFolders *) parameter;
    char name[32];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if ((lstrcmpA(name, "CabinetWClass") == 0 || lstrcmpA(name, "ExploreWClass") == 0) &&
        IsWindowVisible(window) && folders->count < 24) {
        folders->windows[folders->count] = window;
        folders->count++;
    }
    return TRUE;
}

static void qsh_folders(QshFolders *folders)
{
    folders->count = 0;
    EnumWindows((WNDENUMPROC) qsh_folder_one, (LPARAM) folders);
}

/* A folder window not in @p before, or NULL. */
static HWND qsh_folder_new(const QshFolders *before)
{
    QshFolders now;
    DWORD index;
    DWORD seen;

    qsh_folders(&now);
    for (index = 0; index < now.count; index++) {
        int old = 0;

        for (seen = 0; seen < before->count; seen++) {
            if (before->windows[seen] == now.windows[index]) {
                old = 1;
            }
        }
        if (!old) {
            return now.windows[index];
        }
    }
    return NULL;
}

/* A window of another process: its title through WM_GETTEXT, which is carried between them. */
static void qsh_title(HWND window, char *text, DWORD size)
{
    DWORD length = 0;

    text[0] = '\0';
    if (!SendMessageTimeoutA(window, WM_GETTEXT, size, (LPARAM) text, SMTO_NORMAL, 1000, &length)) {
        text[0] = '\0';
    }
    text[size - 1] = '\0';
}

/* The folder window that came, if any within @p ms: when, its class, title, place and owner. */
static HWND qsh_folder_wait(const char *c, const QshFolders *before, DWORD start, DWORD ms)
{
    char name[32];
    RECT rect;
    HWND window = NULL;
    DWORD came = 0;
    DWORD pid = 0;
    DWORD tray_pid = 0;
    HWND tray = FindWindowA("Shell_TrayWnd", NULL);

    while (qsh_now() - start < ms) {
        window = qsh_folder_new(before);
        if (window != NULL) {
            came = qsh_now() - start;
            break;
        }
        qsh_pump(25);
    }
    probe_start("fw");
    probe_str("c", c);
    probe_str("w", window != NULL ? "s" : "0");
    if (window == NULL) {
        probe_end();
        return NULL;
    }
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    GetWindowRect(window, &rect);
    GetWindowThreadProcessId(window, &pid);
    if (tray != NULL) {
        GetWindowThreadProcessId(tray, &tray_pid);
    }
    probe_u32("t", came);
    probe_short_text("cl", name);
    probe_str("pid", pid == tray_pid ? "tray" : pid == GetCurrentProcessId() ? "self" : "other");
    probe_rect("rc", &rect);
    probe_end();
    /* The title comes with the window's first paint; a moment later it is the folder's. */
    qsh_pump(300);
    qsh_title(window, qsh_text, sizeof(qsh_text));
    qsh_text_line("fwt", c, qsh_text[0] != '\0' ? qsh_text : "-");
    return window;
}

/* A folder window closed as its close box would; when it went. */
static void qsh_folder_close(const char *c, HWND window)
{
    DWORD start = qsh_now();

    if (window == NULL) {
        return;
    }
    PostMessageA(window, WM_CLOSE, 0, 0);
    while (IsWindow(window) && qsh_now() - start < 3000) {
        qsh_pump(25);
    }
    probe_start("fwc");
    probe_str("c", c);
    probe_u32("gone", (DWORD) !IsWindow(window));
    probe_u32("t", qsh_now() - start);
    probe_end();
}

/* ShellExecuteA("open") on the folder: its answer, then the window that comes, closed after. */
static void qsh_open_case(const char *c, HWND owner, DWORD owner_answer, const char *folder,
                          DWORD wait_ms)
{
    QshFolders before;
    HWND window;
    DWORD answer;
    DWORD error;
    DWORD start;
    DWORD elapsed;

    qsh_folders(&before);
    qsh_owner_answer = owner_answer;
    qsh_notify_count = 0;
    qsh_notify_code = 0;
    qsh_notify_text[0] = '\0';
    qsh_arm();
    start = qsh_now();
    answer = qsh_execute(owner, "open", folder, NULL, NULL, SW_SHOWNORMAL);
    error = GetLastError();
    elapsed = qsh_now() - start;
    probe_start("fo");
    probe_str("c", c);
    probe_u32("r", answer);
    qsh_err("e", error);
    probe_u32("el", elapsed);
    probe_u32("nb", before.count);
    probe_end();
    if (owner != NULL) {
        probe_start("sen");
        probe_str("c", c);
        probe_u32("n", qsh_notify_count);
        probe_hex("code", qsh_notify_code);
        probe_s32("id", qsh_notify_id);
        probe_u32("from", qsh_notify_from);
        probe_u32("ans", owner_answer);
        probe_hex("tail", qsh_notify_tail);
        probe_end();
        if (qsh_notify_count != 0) {
            qsh_text_line("sent", c, qsh_notify_text);
        }
    }
    window = qsh_folder_wait(c, &before, start, wait_ms);
    qsh_folder_close(c, window);
}

static void qsh_folder_entry(void)
{
    qsh_phase("setup");
    qsh_work_make(QSH_FWORK);
    qsh_owner_make();
    if (qsh_execute == NULL) {
        qsh_missing("folder", "ShellExecuteA");
    } else {
        qsh_phase("open");
        qsh_open_case("nul1", NULL, 0, QSH_FWORK, QSH_WINDOW_MS);
        qsh_open_case("nul2", NULL, 0, QSH_FWORK, QSH_WINDOW_MS);
        if (!qsh_too_late("owned")) {
            qsh_open_case("own0", qsh_owner, 0, QSH_FWORK, QSH_WINDOW_MS);
            qsh_open_case("own1", qsh_owner, 1, QSH_FWORK, 2000);
        }
    }
    qsh_phase("cleanup");
    DestroyWindow(qsh_owner);
    qsh_pump(50);
    probe_start("end");
    probe_u32("restored", (DWORD) qsh_work_remove(QSH_FWORK));
    probe_end();
}

/* The Explorer processes Toolhelp lists, and the last one's id. */
static DWORD qsh_explorers(DWORD *last)
{
    static QshProcessEntry entry;
    HMODULE kernel = GetModuleHandleA("KERNEL32.DLL");
    QshSnapshot snapshot = NULL;
    QshProcessWalk first = NULL;
    QshProcessWalk next = NULL;
    HANDLE list;
    DWORD count = 0;
    BOOL more;

    *last = 0;
    if (kernel != NULL) {
        snapshot = (QshSnapshot) GetProcAddress(kernel, "CreateToolhelp32Snapshot");
        first = (QshProcessWalk) GetProcAddress(kernel, "Process32First");
        next = (QshProcessWalk) GetProcAddress(kernel, "Process32Next");
    }
    if (snapshot == NULL || first == NULL || next == NULL) {
        return 0xFFFFFFFFUL;
    }
    list = snapshot(2, 0);
    if (list == INVALID_HANDLE_VALUE || list == NULL) {
        return 0xFFFFFFFEUL;
    }
    probe_zero(&entry, sizeof(entry));
    entry.dwSize = sizeof(entry);
    for (more = first(list, &entry); more; more = next(list, &entry)) {
        DWORD length = qsh_length(entry.szExeFile);

        if (length >= 12 && lstrcmpiA(entry.szExeFile + length - 12, "EXPLORER.EXE") == 0) {
            count++;
            *last = entry.th32ProcessID;
        }
        entry.dwSize = sizeof(entry);
    }
    CloseHandle(list);
    return count;
}

/* The child that asks with no shell, which may wait for Explorer up to 60 s. */
static void qsh_noshell_kid(void)
{
    DWORD answer;
    DWORD error;
    DWORD start;

    probe_begin(QSH_NOSHELL_ID);
    qsh_bind(1);
    if (qsh_execute == NULL) {
        qsh_missing("nse", "ShellExecuteA");
        ExitProcess(QSH_CODE | 0xEE);
    }
    qsh_arm();
    start = qsh_now();
    answer = qsh_execute(NULL, "open", QSH_NWORK, NULL, NULL, SW_SHOWNORMAL);
    error = GetLastError();
    probe_start("nse");
    probe_u32("r", answer);
    qsh_err("e", error);
    probe_u32("el", qsh_now() - start);
    probe_u32("tick", (DWORD) (qsh_clock == NULL));
    probe_end();
    ExitProcess(QSH_CODE | QSH_K_NOSHELL);
}

static void qsh_noshell_entry(void)
{
    QshFolders before;
    HWND window;
    HWND again;
    DWORD explorer_pid = 0;
    DWORD explorer_count;
    DWORD explorers_before;
    DWORD pid = 0;
    DWORD answer;
    DWORD error;
    DWORD start;
    DWORD waited;
    DWORD index;
    HANDLE process;
    int killed = 0;

    if (FindWindowA("Shell_TrayWnd", NULL) != NULL) {
        /* Explorer is the shell here: this entry is for Program Manager's boot. */
        probe_start("shell");
        probe_str("tray", "present");
        probe_end();
        return;
    }
    qsh_phase("setup");
    qsh_work_make(QSH_NWORK);
    explorers_before = qsh_explorers(&explorer_pid);
    qsh_folders(&before);
    probe_start("pre");
    probe_u32("ex", explorers_before);
    probe_u32("nb", before.count);
    probe_end();

    qsh_phase("noshell");
    qsh_kid_case("nse", QSH_K_NOSHELL, QSH_NOSHELL_KID_MS);
    /* The child's call came back once Explorer was idle: its window is up, or about to be. */
    window = qsh_folder_wait("first", &before, qsh_now(), 2000);
    explorer_count = qsh_explorers(&explorer_pid);
    if (window != NULL) {
        GetWindowThreadProcessId(window, &pid);
    }
    probe_start("post");
    probe_u32("ex", explorer_count);
    probe_u32("same", (DWORD) (pid != 0 && pid == explorer_pid));
    probe_end();

    /*
     * Again from here while that Explorer runs, so that it answers the DDE;
     * never with no Explorer, which would make this call start one and wait.
     */
    if (window != NULL && !qsh_too_late("again") && qsh_execute != NULL) {
        qsh_phase("again");
        qsh_arm();
        start = qsh_now();
        answer = qsh_execute(NULL, "open", QSH_NWORK, NULL, NULL, SW_SHOWNORMAL);
        error = GetLastError();
        probe_start("fo");
        probe_str("c", "again");
        probe_u32("r", answer);
        qsh_err("e", error);
        probe_u32("el", qsh_now() - start);
        probe_end();
        qsh_pump(1500);
        again = qsh_folder_new(&before);
        probe_start("fwa");
        probe_str("w", again != NULL ? "s" : "0");
        probe_u32("same", (DWORD) (again != NULL && again == window));
        probe_end();
    }

    qsh_phase("close");
    if (pid == 0 && explorer_count < 0xFFFFFFFEUL && explorer_count > explorers_before) {
        /* No window came, yet an Explorer runs: the one Toolhelp listed last. */
        pid = explorer_pid;
    }
    for (index = 0; index < 4; index++) {
        HWND left = qsh_folder_new(&before);

        if (left == NULL) {
            break;
        }
        if (pid == 0) {
            GetWindowThreadProcessId(left, &pid);
        }
        qsh_folder_close("close", left);
    }
    waited = 2;
    if (pid != 0) {
        process = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
        if (process != NULL) {
            waited = WaitForSingleObject(process, 5000) == WAIT_OBJECT_0 ? 1 : 0;
            if (!waited) {
                /* A non-shell Explorer still running would outlive this list's every entry. */
                TerminateProcess(process, 0x1005);
                WaitForSingleObject(process, 3000);
                killed = 1;
            }
            CloseHandle(process);
        }
    }
    probe_start("exend");
    probe_u32("pid", (DWORD) (pid != 0));
    probe_u32("ended", waited);
    probe_u32("killed", (DWORD) killed);
    probe_u32("ex", qsh_explorers(&explorer_pid));
    probe_end();
    qsh_phase("cleanup");
    probe_start("end");
    probe_u32("restored", (DWORD) qsh_work_remove(QSH_NWORK));
    probe_end();
}

/* ---- the entry ---------------------------------------------------------------------------- */

static void qsh_kid(void)
{
    switch (qsh_kid_role) {
    case QSH_K_MALLOC_NULL:
    case QSH_K_QI_NULL:
    case QSH_K_QI_NOIID:
        qsh_malloc_kid(qsh_kid_role);
        break;
    case QSH_K_OLE:
        qsh_ole_kid();
        break;
    case QSH_K_NOTIFY:
        qsh_notify_kid();
        break;
    case QSH_K_NOSHELL:
        qsh_noshell_kid();
        break;
    default:
        break;
    }
    ExitProcess(QSH_CODE | 0xFF);
}

void w95t_entry(void)
{
    static const char *const ids[5] = {QSH_CALLS_ID, QSH_RECENT_ID, QSH_SEARCH_ID,
                                       QSH_FOLDER_ID, QSH_NOSHELL_ID};
    char depth[8];
    int mode;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    qsh_started = GetTickCount();
    qsh_instance = GetModuleHandleA(NULL);
    qsh_self[0] = '\0';
    GetModuleFileNameA(NULL, qsh_self, MAX_PATH);
    if (probe_has_argument(QSH_RUN_WORD)) {
        qsh_run_marker();
    }
    if (probe_has_argument(QSH_KID)) {
        qsh_kid_role = probe_argument_hex(QSH_KID);
        qsh_kid();
    }
    probe_zero(depth, sizeof(depth));
    /* Never one entry inside another, should a shell call start this program again. */
    if (GetEnvironmentVariableA(QSH_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(QSH_CODE | 0xEE);
    }
    SetEnvironmentVariableA(QSH_DEPTH, "1");
    mode = probe_has_argument(QSH_NOSHELL_WORD)  ? 4
           : probe_has_argument(QSH_FOLDER_WORD) ? 3
           : probe_has_argument(QSH_SEARCH_WORD) ? 2
           : probe_has_argument(QSH_RECENT_WORD) ? 1
                                                 : 0;
    qsh_id = ids[mode];
    probe_begin(qsh_id);
    probe_in_init(qsh_id);
    probe_env("start");
    qsh_bind(0);
    qsh_cell_make();
    switch (mode) {
    case 4:
        qsh_noshell_entry();
        break;
    case 3:
        if (FindWindowA("Shell_TrayWnd", NULL) == NULL) {
            probe_start("tray");
            probe_str("found", "absent");
            probe_end();
        } else if (qsh_marker()) {
            qsh_folder_entry();
        }
        break;
    case 2:
        qsh_search_entry();
        break;
    case 1:
        qsh_recent_entry();
        break;
    default:
        qsh_calls_entry();
        break;
    }
    qsh_cell_free();
    qsh_phase_end();
    probe_env("end");
    probe_finish();
}
