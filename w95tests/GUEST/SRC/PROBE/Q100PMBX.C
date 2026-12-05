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
 * Program Manager's DDE as Windows 95's Explorer serves it, the shortcut
 * classes' keys and the Recycle Bin's boxes, past what Q98PM2, Q98PM3 and
 * Q98SHL3 measured, for the rules the shell's PROGMAN server and its folder
 * windows keep PROVISIONAL. Five entries share this program, each with its
 * own trace, all for copy B's Explorer boot. Those that change anything pass
 * with "absent" where there is no taskbar (Program Manager itself would carry
 * out every command) and refuse to run ("skip|nocopyb") where
 * C:\W95T\COPYB.TXT is not:
 *
 *   Q100PGS (/pmshow): CreateGroup of a new group, its window looked for at
 *     the very moment the answer comes; ShowGroup 1, 4, 5 and 8 with the
 *     group's window open behind a window of this program's; CreateGroup again
 *     with it open; ShowGroup 4, 5 and 8 with it closed. After each, the
 *     window's state, whether it is in front, and whether it is above ours.
 *   Q100PGX (/pmmulti): executes of several commands, one refused in the
 *     middle (an unknown command, an AddItem of ten arguments), and of two
 *     good ones: which shortcuts each leaves; AddItem of a text document, a
 *     picture, an unregistered document and a file of a mixed-case 8.3 name
 *     in a folder of one, then the group's lines (each item's icon file) and
 *     the new shortcuts' item ID lists.
 *   Q100PGC (/pmclass): HKEY_CLASSES_ROOT's lnkfile, exefile, .lnk and .exe,
 *     key by key with every value. It only reads, so it runs anywhere.
 *   Q100RCY1 (/rcboxes): SHFileOperationA's delete box for one file, with an
 *     owner and twice without, answered No: the ownerless box's owner (its
 *     class, process, thread, caption and place), and when each box came and
 *     went, timed with WINMM's clock.
 *   Q100RCY2 (/rcempty), only into an empty bin: twelve files sent there
 *     without a box, then Empty Recycle Bin through the bin's own
 *     IContextMenu: every control of its box, shown or hidden, with its whole
 *     text; desktop.ini's bytes and attributes after the deletes, right after
 *     the Empty, as they change over 3 s, and after a profile flush.
 *
 * Every DDEML and SHELL32 call is taken with GetProcAddress, so the program
 * starts where they are missing and says so. The boxes are read and answered
 * by a watcher thread, which only records; this thread writes every line.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include <dde.h>
#include <ddeml.h>

#define QP_MARKER "C:\\W95T\\COPYB.TXT"
#define QP_TMP "C:\\W95T\\TMP"
#define QP_WORK "C:\\W95T\\TMP\\Q100P"
#define QP_RWORK "C:\\W95T\\TMP\\Q100R"
#define QP_PROGRAMS "C:\\WINDOWS\\Start Menu\\Programs"
#define QP_SHOW_GROUP "W95T Q100S"
#define QP_MULTI_GROUP "W95T Q100M"
#define QP_BIN "C:\\RECYCLED"
#define QP_INI "C:\\RECYCLED\\desktop.ini"
#define QP_BIN_ICON "CLSID\\{645FF040-5081-101B-9F08-00AA002F954E}\\DefaultIcon"
#define QP_OWNER_CLASS "W95T_Q100P"
#define QP_TEXT 64
#define QP_COMMAND 400

/* Past this a case is skipped with a "late" line: PROBEIN ends a probe at 50 s, TSTRUNW at 60. */
#define QP_LATE_MS 28000
#define QP_DDE_MS 5000
#define QP_SETTLE_MS 400
#define QP_LINK_MS 2000

/* The watcher: a poll every 10 ms, a box read on its third and answered on its thirtieth. */
#define QP_POLL_MS 10
#define QP_READ_POLLS 3
#define QP_ANSWER_POLLS 30
#define QP_GIVE_UP_POLLS 600
#define QP_BOXES 6
#define QP_KIDS 12
#define QP_KID_TEXT 256

/* SHELL32's numbers; SHFILEOPSTRUCTA is byte-packed in Windows 95 (Q85SHL2.C:189-199). */
#define QP_FO_DELETE 0x0003
#define QP_FOF_NOCONFIRMATION 0x0010
#define QP_FOF_ALLOWUNDO 0x0040
#define QP_OP_OWNER 0
#define QP_OP_FUNC 4
#define QP_OP_FROM 8
#define QP_OP_FLAGS 16
#define QP_OP_ABORTED 18
#define QP_OP_SIZE 30
#define QP_CSIDL_BITBUCKET 0x000A
#define QP_CMF_NORMAL 0x00000000
#define QP_SENTINEL 0x9898UL

typedef UINT(WINAPI *QpInitialize)(LPDWORD instance, PFNCALLBACK callback, DWORD flags,
                                   DWORD reserved);
typedef HSZ(WINAPI *QpCreateString)(DWORD instance, LPCSTR text, int code_page);
typedef BOOL(WINAPI *QpFreeString)(DWORD instance, HSZ string);
typedef HCONV(WINAPI *QpConnect)(DWORD instance, HSZ service, HSZ topic, PCONVCONTEXT context);
typedef HDDEDATA(WINAPI *QpTransaction)(LPBYTE data, DWORD size, HCONV conversation, HSZ item,
                                        UINT format, UINT type, DWORD timeout, LPDWORD result);
typedef BOOL(WINAPI *QpDisconnect)(HCONV conversation);
typedef BOOL(WINAPI *QpUninitialize)(DWORD instance);
typedef DWORD(WINAPI *QpGetData)(HDDEDATA data, LPBYTE to, DWORD size, DWORD offset);
typedef BOOL(WINAPI *QpFreeData)(HDDEDATA data);
typedef UINT(WINAPI *QpLastError)(DWORD instance);
typedef int(WINAPI *QpFileOperation)(void *operation);
typedef LONG(WINAPI *QpSpecialFolder)(HWND owner, int folder, void **pidl);
typedef LONG(WINAPI *QpDesktopFolder)(void **folder);
typedef void(WINAPI *QpFree)(void *block);
typedef DWORD(WINAPI *QpTime)(void);
typedef ULONG(WINAPI *QpRelease)(void *self);

typedef struct QpGuid
{
    DWORD d1;
    WORD d2;
    WORD d3;
    BYTE d4[8];
} QpGuid;

/* CMINVOKECOMMANDINFO, which VC2's headers predate. */
typedef struct QpInvoke
{
    DWORD cbSize;
    DWORD fMask;
    HWND hwnd;
    LPCSTR lpVerb;
    LPCSTR lpParameters;
    LPCSTR lpDirectory;
    int nShow;
    DWORD dwHotKey;
    HANDLE hIcon;
} QpInvoke;

typedef LONG(WINAPI *QpUiObject)(void *self, HWND owner, UINT count, const void **items,
                                 const QpGuid *iid, UINT *reserved, void **out);
typedef LONG(WINAPI *QpQueryMenu)(void *self, HMENU menu, UINT index, UINT first, UINT last,
                                  UINT flags);
typedef LONG(WINAPI *QpInvokeCommand)(void *self, QpInvoke *info);

typedef struct QpBind
{
    FARPROC *slot;
    const char *module;
    const char *name;
    WORD ordinal;
} QpBind;

/* A box the watcher met, and what it read of it and of its owner. */
typedef struct QpBox
{
    HWND window;
    HWND owner;
    DWORD first;
    DWORD gone;
    DWORD answered;
    DWORD polls;
    int read;
    RECT rect;
    char class_name[24];
    char title[QP_TEXT];
    char owner_class[24];
    char owner_title[QP_TEXT];
    DWORD owner_pid;
    DWORD owner_tid;
    int owner_visible;
    HWND owner_owner;
    RECT owner_rect;
    DWORD kids;
} QpBox;

typedef struct QpKid
{
    char class_name[16];
    long id;
    int visible;
    RECT rect;
    char text[QP_KID_TEXT];
} QpKid;

typedef struct QpMode
{
    const char *word;
    const char *id;
    int changes;
    void (*run)(void);
} QpMode;

/* ---- tables ------------------------------------------------------------------------- */

static QpInitialize qp_initialize;
static QpCreateString qp_create_string;
static QpFreeString qp_free_string;
static QpConnect qp_connect;
static QpTransaction qp_transaction;
static QpDisconnect qp_disconnect;
static QpUninitialize qp_uninitialize;
static QpGetData qp_get_data;
static QpFreeData qp_free_data;
static QpLastError qp_last_error;
static QpFileOperation qp_file_op;
static QpSpecialFolder qp_special;
static QpDesktopFolder qp_desktop_folder;
static QpFree qp_shfree;
static QpTime qp_time_get;

/* SHELL32's as Windows 95 numbers them; SHFree has no name there. */
static const QpBind qp_binds[15] = {
    {(FARPROC *) &qp_initialize, "USER32.DLL", "DdeInitializeA", 0},
    {(FARPROC *) &qp_create_string, "USER32.DLL", "DdeCreateStringHandleA", 0},
    {(FARPROC *) &qp_free_string, "USER32.DLL", "DdeFreeStringHandle", 0},
    {(FARPROC *) &qp_connect, "USER32.DLL", "DdeConnect", 0},
    {(FARPROC *) &qp_transaction, "USER32.DLL", "DdeClientTransaction", 0},
    {(FARPROC *) &qp_disconnect, "USER32.DLL", "DdeDisconnect", 0},
    {(FARPROC *) &qp_uninitialize, "USER32.DLL", "DdeUninitialize", 0},
    {(FARPROC *) &qp_get_data, "USER32.DLL", "DdeGetData", 0},
    {(FARPROC *) &qp_free_data, "USER32.DLL", "DdeFreeDataHandle", 0},
    {(FARPROC *) &qp_last_error, "USER32.DLL", "DdeGetLastError", 0},
    {(FARPROC *) &qp_file_op, "SHELL32.DLL", "SHFileOperationA", 212},
    {(FARPROC *) &qp_special, "SHELL32.DLL", "SHGetSpecialFolderLocation", 223},
    {(FARPROC *) &qp_desktop_folder, "SHELL32.DLL", "SHGetDesktopFolder", 216},
    {(FARPROC *) &qp_shfree, "SHELL32.DLL", NULL, 195},
    {(FARPROC *) &qp_time_get, "WINMM.DLL", "timeGetTime", 0},
};

/* IID_IContextMenu. */
static const QpGuid qp_iid_menu = {0x000214E4UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

/* ---- state -------------------------------------------------------------------------- */

static const char *qp_id = "Q100PGS";
static DWORD qp_started;
static HINSTANCE qp_instance;
static DWORD qp_dde;
static HSZ qp_service;
static HCONV qp_conversation;
static HWND qp_owner;
static int qp_tmp_made;
static char qp_command[QP_COMMAND];
static char qp_group_dir[MAX_PATH];
static char qp_path[MAX_PATH];
static char qp_list[MAX_PATH * 13 + 2];
static char qp_text[QP_TEXT];
static char qp_known[32][QP_TEXT];
static DWORD qp_known_count;
static WIN32_FIND_DATAA qp_find;
static BYTE qp_data[4096];
static char qp_tree_path[3][MAX_PATH];
static char qp_tree_item[3][MAX_PATH];
static WIN32_FIND_DATAA qp_tree_find[3];
static char qp_keys[48][MAX_PATH];
static long qp_key_up[48];
static DWORD qp_key_depth[48];
static char qp_value_name[QP_TEXT];
static BYTE qp_value_data[1024];

static QpBox qp_boxes[QP_BOXES];
static QpKid qp_kids[QP_BOXES][QP_KIDS];
static volatile DWORD qp_box_count;
static volatile LONG qp_watch_stop;
static DWORD qp_watch_began;
static DWORD qp_main_tid;
static DWORD qp_watch_tid;
static int qp_watch_answer;

/* ---- helpers ------------------------------------------------------------------------- */

static DWORD qp_now(void)
{
    return qp_time_get != NULL ? qp_time_get() : GetTickCount();
}

static void qp_tick_field(void)
{
    if (qp_time_get == NULL) {
        probe_u32("tick", 1);
    }
}

static int qp_too_late(const char *what)
{
    if (GetTickCount() - qp_started < QP_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static DWORD qp_tenths(DWORD ms)
{
    return (ms + 50) / 100;
}

static void qp_pump(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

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

static DWORD qp_get16(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8);
}

static DWORD qp_get32(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8) | ((DWORD) from[2] << 16) |
           ((DWORD) from[3] << 24);
}

static void qp_put32(BYTE *to, DWORD value)
{
    to[0] = (BYTE) value;
    to[1] = (BYTE) (value >> 8);
    to[2] = (BYTE) (value >> 16);
    to[3] = (BYTE) (value >> 24);
}

static void qp_join(char *to, const char *directory, const char *name)
{
    lstrcpynA(to, directory, MAX_PATH);
    if (lstrlenA(to) + lstrlenA(name) + 2 <= MAX_PATH) {
        lstrcatA(to, "\\");
        lstrcatA(to, name);
    }
}

static int qp_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

static int qp_dots(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

static const char *qp_file_part(const char *path)
{
    const char *part = path;

    for (; *path != '\0'; path++) {
        if (*path == '\\') {
            part = path + 1;
        }
    }
    return part;
}

static int qp_write_text(const char *path, const char *text)
{
    HANDLE file =
        CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    DWORD size = (DWORD) lstrlenA(text);

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    WriteFile(file, text, size, &written, NULL);
    CloseHandle(file);
    return written == size;
}

static DWORD qp_read_file(const char *path, BYTE *to, DWORD cap)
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

/* Removes @p dir, what it holds and its folders' contents, two levels deep. */
static DWORD qp_remove_tree(const char *dir, DWORD depth)
{
    HANDLE search;
    DWORD removed = 0;

    if (depth >= 3) {
        return 0;
    }
    qp_join(qp_tree_path[depth], dir, "*.*");
    search = FindFirstFileA(qp_tree_path[depth], &qp_tree_find[depth]);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (qp_dots(qp_tree_find[depth].cFileName)) {
                continue;
            }
            qp_join(qp_tree_item[depth], dir, qp_tree_find[depth].cFileName);
            if (qp_tree_find[depth].dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                removed += qp_remove_tree(qp_tree_item[depth], depth + 1);
            } else {
                SetFileAttributesA(qp_tree_item[depth], FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileA(qp_tree_item[depth])) {
                    removed++;
                }
            }
        } while (FindNextFileA(search, &qp_tree_find[depth]));
        FindClose(search);
    }
    SetFileAttributesA(dir, FILE_ATTRIBUTE_NORMAL);
    if (RemoveDirectoryA(dir)) {
        removed++;
    }
    return removed;
}

/* A text in up to two 24-character fields, with its length. */
static void qp_fields(const char *text, DWORD length)
{
    static const char *const keys[2] = {"t0", "t1"};
    char piece[25];
    DWORD field;
    DWORD at;

    probe_u32("n", length);
    for (field = 0; field < 2; field++) {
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

/* A text of @p length characters, 48 a line in two fields, each line with its offset. */
static void qp_long_text(const char *tag, const char *c, DWORD index, const char *text,
                         DWORD length)
{
    DWORD offset = 0;

    do {
        probe_start(tag);
        probe_short_text("c", c);
        probe_u32("i", index);
        probe_u32("o", offset);
        qp_fields(text + offset, length - offset < 48 ? length - offset : 48);
        probe_end();
        offset += 48;
    } while (offset < length && offset < 384);
}

/* Bytes as rows of twelve in hexadecimal, each with its offset. */
static void qp_hex_rows(const char *tag, const char *c, const BYTE *data, DWORD size)
{
    static const char digits[] = "0123456789ABCDEF";
    char hex[28];
    DWORD offset;
    DWORD index;

    for (offset = 0; offset < size; offset += 12) {
        for (index = 0; index < 12 && offset + index < size; index++) {
            hex[2 * index] = digits[data[offset + index] >> 4];
            hex[2 * index + 1] = digits[data[offset + index] & 15];
        }
        hex[2 * index] = '\0';
        probe_start(tag);
        probe_short_text("c", c);
        probe_u32("at", offset);
        probe_str("b", hex);
        probe_end();
    }
}

static void qp_err(const char *key, DWORD error)
{
    if (error == QP_SENTINEL) {
        probe_str(key, "k");
    } else {
        probe_u32(key, error);
    }
}

static void qp_bind(void)
{
    DWORD index;
    DWORD missing = 0;

    for (index = 0; index < sizeof(qp_binds) / sizeof(qp_binds[0]); index++) {
        const QpBind *bind = &qp_binds[index];
        HMODULE module = LoadLibraryA(bind->module);
        FARPROC by_name = NULL;
        FARPROC by_ordinal = NULL;

        if (module != NULL && bind->name != NULL) {
            by_name = GetProcAddress(module, bind->name);
        }
        if (module != NULL && bind->ordinal != 0) {
            by_ordinal = GetProcAddress(module, (LPCSTR) (DWORD) bind->ordinal);
        }
        *bind->slot = by_name != NULL ? by_name : by_ordinal;
        if (*bind->slot == NULL) {
            probe_start("ord");
            probe_str("missing", bind->name != NULL ? bind->name : "#195");
            probe_end();
            missing++;
        }
    }
    probe_start("bind");
    probe_u32("miss", missing);
    probe_end();
}

/* A window of this program's own, in front of whatever the cases put behind it. */
static void qp_owner_make(void)
{
    WNDCLASSA wc;
    RECT rect;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = DefWindowProcA;
    wc.hInstance = qp_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = QP_OWNER_CLASS;
    RegisterClassA(&wc);
    /* Away from the screen's middle, so that a box centred on it is told from one on its owner. */
    qp_owner = CreateWindowExA(0, QP_OWNER_CLASS, "Q100 owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                               40, 300, 200, 100, NULL, NULL, qp_instance, NULL);
    probe_name_window(qp_owner, "ow");
    if (qp_owner != NULL) {
        SetForegroundWindow(qp_owner);
    }
    qp_pump(200);
    SetRect(&rect, 0, 0, 0, 0);
    if (qp_owner != NULL) {
        GetWindowRect(qp_owner, &rect);
    }
    probe_start("owner");
    probe_u32("w", (DWORD) (qp_owner != NULL));
    probe_rect("rc", &rect);
    probe_u32("fg", (DWORD) (GetForegroundWindow() == qp_owner));
    probe_end();
}

/* ---- DDEML --------------------------------------------------------------------------- */

static HDDEDATA CALLBACK qp_callback(UINT type, UINT format, HCONV conversation, HSZ one, HSZ two,
                                     HDDEDATA data, DWORD data1, DWORD data2)
{
    (void) type;
    (void) format;
    (void) conversation;
    (void) one;
    (void) two;
    (void) data;
    (void) data1;
    (void) data2;
    return 0;
}

/* A conversation with PROGMAN on topic PROGMAN, as setup programs open one. */
static int qp_open(void)
{
    UINT started;

    qp_dde = 0;
    qp_conversation = 0;
    if (qp_initialize == NULL || qp_create_string == NULL || qp_free_string == NULL ||
        qp_connect == NULL || qp_transaction == NULL || qp_disconnect == NULL ||
        qp_uninitialize == NULL || qp_get_data == NULL || qp_free_data == NULL ||
        qp_last_error == NULL) {
        probe_start("pm");
        probe_str("dde", "missing");
        probe_end();
        return 0;
    }
    started = qp_initialize(&qp_dde, qp_callback, APPCMD_CLIENTONLY, 0);
    if (started == DMLERR_NO_ERROR) {
        qp_service = qp_create_string(qp_dde, "PROGMAN", CP_WINANSI);
        qp_conversation = qp_connect(qp_dde, qp_service, qp_service, NULL);
    }
    probe_start("pm");
    probe_hex("init", started);
    probe_u32("conn", (DWORD) (qp_conversation != 0));
    probe_end();
    return qp_conversation != 0;
}

static void qp_close_dde(void)
{
    if (qp_conversation != 0) {
        qp_disconnect(qp_conversation);
        qp_conversation = 0;
    }
    if (qp_dde != 0) {
        qp_free_string(qp_dde, qp_service);
        qp_uninitialize(qp_dde);
        qp_dde = 0;
    }
}

/*
 * One XTYP_EXECUTE: its answer, DDEML's last error, the status word and the
 * time it took; @p settle ms pumped after it.
 */
static DWORD qp_execute(const char *c, const char *command, DWORD settle)
{
    HDDEDATA answer;
    DWORD result = 0x5A5A5A5AUL;
    DWORD start;
    DWORD error;

    lstrcpynA(qp_command, command, sizeof(qp_command));
    start = GetTickCount();
    answer = qp_transaction((LPBYTE) qp_command, (DWORD) lstrlenA(qp_command) + 1,
                            qp_conversation, 0, 0, XTYP_EXECUTE, QP_DDE_MS, &result);
    start = GetTickCount() - start;
    error = qp_last_error(qp_dde);
    probe_start("px");
    probe_str("c", c);
    probe_hex("r", (DWORD) answer);
    probe_hex("le", error);
    probe_hex("res", result);
    probe_u32("el", qp_tenths(start));
    probe_end();
    if (settle != 0) {
        qp_pump(settle);
    }
    return (DWORD) answer;
}

/* The answer's text, a line at a time (CR LF ends each). */
static void qp_text_block(const char *c, const BYTE *data, DWORD size)
{
    DWORD at = 0;
    DWORD line = 0;

    while (at < size && data[at] != 0 && line < 24) {
        DWORD length = 0;

        while (at + length < size && data[at + length] != 0 && data[at + length] != '\r' &&
               data[at + length] != '\n') {
            length++;
        }
        qp_long_text("rql", c, line, (const char *) data + at, length);
        at += length;
        if (at < size && data[at] == '\r') {
            at++;
        }
        if (at < size && data[at] == '\n') {
            at++;
        }
        line++;
    }
    probe_start("rqn");
    probe_str("c", c);
    probe_u32("lines", line);
    probe_end();
}

/* One XTYP_REQUEST of @p item as CF_TEXT, and the text it brings. */
static void qp_request(const char *c, const char *item)
{
    HSZ name = qp_create_string(qp_dde, item, CP_WINANSI);
    HDDEDATA answer;
    DWORD result = 0;
    DWORD size = 0;
    DWORD got = 0;
    DWORD error;

    answer = qp_transaction(NULL, 0, qp_conversation, name, CF_TEXT, XTYP_REQUEST, QP_DDE_MS,
                            &result);
    error = qp_last_error(qp_dde);
    if (answer != 0) {
        size = qp_get_data(answer, NULL, 0, 0);
        got = qp_get_data(answer, qp_data, sizeof(qp_data) - 1, 0);
        qp_data[got] = 0;
    }
    probe_start("rq");
    probe_str("c", c);
    probe_str("r", answer != 0 ? "s" : "0");
    probe_hex("le", error);
    probe_u32("sz", size);
    probe_end();
    if (answer != 0) {
        qp_text_block(c, qp_data, got);
        qp_free_data(answer);
    }
    qp_free_string(qp_dde, name);
}

/* ---- the group's folder and its shortcuts ---------------------------------------------- */

static void qp_group_paths(const char *group)
{
    qp_join(qp_group_dir, QP_PROGRAMS, group);
    qp_known_count = 0;
}

static int qp_known_has(const char *name)
{
    DWORD index;

    for (index = 0; index < qp_known_count; index++) {
        if (lstrcmpiA(qp_known[index], name) == 0) {
            return 1;
        }
    }
    return 0;
}

/*
 * A shortcut's item ID list: each item's kind, size and attributes, its name
 * and its short name (an 8.3 item keeps an empty one: run 11 C2 section 11).
 */
static void qp_link_items(const char *label, const BYTE *data, DWORD size)
{
    DWORD flags;
    DWORD at = 0x4C;
    DWORD item = 0;

    if (size < 0x4C + 2) {
        return;
    }
    flags = qp_get32(data + 0x14);
    probe_start("lkh");
    probe_short_text("c", label);
    probe_hex("fl", flags);
    probe_hex("fa", qp_get32(data + 0x18));
    probe_u32("sz", size);
    probe_end();
    if ((flags & 1) != 0) {
        DWORD list = qp_get16(data + at);
        DWORD in = at + 2;

        while (in + 2 <= size && in < at + 2 + list && item < 12) {
            DWORD cb = qp_get16(data + in);
            DWORD kind;

            if (cb < 3 || in + cb > size) {
                break;
            }
            kind = data[in + 2];
            probe_start("lki");
            probe_short_text("c", label);
            probe_u32("i", item);
            probe_u32("cb", cb);
            probe_hex("ty", kind);
            if ((kind == 0x31 || kind == 0x32) && cb > 14) {
                const char *name = (const char *) data + in + 14;
                DWORD length = 0;

                while (14 + length < cb && name[length] != '\0') {
                    length++;
                }
                probe_hex("at", qp_get16(data + in + 12));
                probe_end();
                qp_long_text("lkin", label, item, name, length);
                if (14 + length + 1 < cb) {
                    const char *alias = name + length + 1;
                    DWORD short_length = 0;

                    while (14 + length + 1 + short_length < cb && alias[short_length] != '\0') {
                        short_length++;
                    }
                    qp_long_text("lkis", label, item, alias, short_length);
                }
            } else {
                probe_end();
            }
            in += cb;
            item++;
        }
    }
}

/*
 * The group's folder now: each file with its size, and each shortcut not seen
 * before read: its item ID list, and every byte when @p bytes says so.
 */
static void qp_folder(const char *c, int bytes)
{
    static char names[16][QP_TEXT];
    char pattern[MAX_PATH];
    HANDLE search;
    DWORD count = 0;
    DWORD fresh = 0;
    DWORD index;

    qp_join(pattern, qp_group_dir, "*.*");
    search = FindFirstFileA(pattern, &qp_find);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (qp_dots(qp_find.cFileName)) {
                continue;
            }
            probe_start("gf");
            probe_str("c", c);
            probe_short_text("n", qp_find.cFileName);
            probe_u32("sz", qp_find.nFileSizeLow);
            probe_end();
            if (!qp_known_has(qp_find.cFileName) && fresh < 16) {
                lstrcpynA(names[fresh], qp_find.cFileName, QP_TEXT);
                fresh++;
            }
            count++;
        } while (FindNextFileA(search, &qp_find));
        FindClose(search);
    }
    probe_start("grp");
    probe_str("c", c);
    probe_u32("there", (DWORD) qp_exists(qp_group_dir));
    probe_u32("n", count);
    probe_u32("new", fresh);
    probe_end();
    for (index = 0; index < fresh; index++) {
        DWORD size;

        qp_join(qp_path, qp_group_dir, names[index]);
        size = qp_read_file(qp_path, qp_data, sizeof(qp_data));
        qp_link_items(names[index], qp_data, size);
        if (bytes) {
            qp_hex_rows("lnk", names[index], qp_data, size);
        }
        if (qp_known_count < 32) {
            lstrcpynA(qp_known[qp_known_count], names[index], QP_TEXT);
            qp_known_count++;
        }
    }
}

/* Waits for @p name to come into the group's folder, 2 s at most. */
static void qp_wait_file(const char *c, const char *name)
{
    DWORD start = GetTickCount();
    int there;

    qp_join(qp_path, qp_group_dir, name);
    there = qp_exists(qp_path);
    while (!there && GetTickCount() - start < QP_LINK_MS) {
        qp_pump(50);
        there = qp_exists(qp_path);
    }
    probe_start("pxw");
    probe_str("c", c);
    probe_u32("there", (DWORD) there);
    probe_u32("t", qp_tenths(GetTickCount() - start));
    probe_end();
}

/* Which of two windows is higher in the desktop's order: 1 the first, 0 the second, -1 neither. */
static int qp_above(HWND window, HWND other)
{
    HWND walk = GetTopWindow(NULL);
    DWORD guard = 0;

    while (walk != NULL && guard < 400) {
        if (walk == window) {
            return 1;
        }
        if (walk == other) {
            return 0;
        }
        walk = GetWindow(walk, GW_HWNDNEXT);
        guard++;
    }
    return -1;
}

/* The group's window, if one is there (shown or not), its state and its place. */
static HWND qp_window_line(const char *c, const char *title)
{
    HWND window = FindWindowA("CabinetWClass", title);
    RECT rect;

    SetRect(&rect, 0, 0, 0, 0);
    if (window != NULL) {
        GetWindowRect(window, &rect);
    }
    probe_start("gw");
    probe_str("c", c);
    probe_u32("w", (DWORD) (window != NULL));
    if (window != NULL) {
        probe_u32("v", (DWORD) (IsWindowVisible(window) != 0));
        probe_u32("ic", (DWORD) (IsIconic(window) != 0));
        probe_u32("zm", (DWORD) (IsZoomed(window) != 0));
        probe_u32("fg", (DWORD) (GetForegroundWindow() == window));
        probe_s32("up", (long) qp_above(window, qp_owner));
        probe_rect("rc", &rect);
    }
    probe_end();
    return window;
}

static void qp_window_close(const char *c, HWND window)
{
    DWORD start = GetTickCount();

    if (window == NULL) {
        return;
    }
    PostMessageA(window, WM_CLOSE, 0, 0);
    while (IsWindow(window) && GetTickCount() - start < 1500) {
        qp_pump(50);
    }
    probe_start("gwc");
    probe_str("c", c);
    probe_u32("left", (DWORD) (IsWindow(window) != 0));
    probe_end();
}

/* Removes whatever DeleteGroup left of a group; answers 1 when nothing is left. */
static int qp_group_gone(const char *c)
{
    DWORD removed = 0;
    int gone;

    if (qp_exists(qp_group_dir)) {
        removed = qp_remove_tree(qp_group_dir, 0);
    }
    gone = !qp_exists(qp_group_dir);
    probe_start("gone");
    probe_str("c", c);
    probe_u32("removed", removed);
    probe_u32("gone", (DWORD) gone);
    probe_end();
    probe_check(gone, "group_removed");
    return gone;
}

/* ---- Q100PGS: ShowGroup and CreateGroup with the group's window open --------------------- */

/* ShowGroup @p show behind our own window, then where the group's window is. */
static void qp_show_case(const char *c, int show, HWND window)
{
    char command[64];

    if (window != NULL && IsWindow(window) && (IsIconic(window) || IsZoomed(window))) {
        PostMessageA(window, WM_SYSCOMMAND, SC_RESTORE, 0);
        qp_pump(500);
    }
    SetForegroundWindow(qp_owner);
    qp_pump(300);
    probe_start("pre");
    probe_str("c", c);
    probe_u32("fg", (DWORD) (GetForegroundWindow() == qp_owner));
    probe_end();
    lstrcpyA(command, "[ShowGroup(" QP_SHOW_GROUP ",0)]");
    command[lstrlenA(command) - 3] = (char) ('0' + show);
    qp_execute(c, command, 0);
    qp_pump(700);
    qp_window_line(c, QP_SHOW_GROUP);
}

static void qp_pgs(void)
{
    static const int opened[4] = {1, 4, 5, 8};
    static const char *const opened_tags[4] = {"o1", "o4", "o5", "o8"};
    static const int closed[3] = {4, 5, 8};
    static const char *const closed_tags[3] = {"c4", "c5", "c8"};
    char command[64];
    HWND window;
    DWORD start;
    DWORD index;
    long first = -1;

    qp_group_paths(QP_SHOW_GROUP);
    if (qp_exists(qp_group_dir)) {
        /* A group this program did not make is never touched. */
        probe_start("skip");
        probe_str("group", "there");
        probe_end();
        return;
    }
    if (!qp_open()) {
        return;
    }
    qp_owner_make();
    /* The new group's window, looked for before anything is pumped: up at the answer? */
    qp_execute("cg", "[CreateGroup(" QP_SHOW_GROUP ")]", 0);
    start = GetTickCount();
    window = FindWindowA("CabinetWClass", QP_SHOW_GROUP);
    if (window != NULL) {
        first = 0;
    }
    while (window == NULL && GetTickCount() - start < 3000) {
        qp_pump(50);
        window = FindWindowA("CabinetWClass", QP_SHOW_GROUP);
        if (window != NULL) {
            first = (long) (GetTickCount() - start);
        }
    }
    probe_start("cgw");
    probe_u32("at0", (DWORD) (first == 0));
    probe_s32("t", first < 0 ? -1L : (long) qp_tenths((DWORD) first));
    probe_end();
    qp_pump(500);
    window = qp_window_line("cg", QP_SHOW_GROUP);
    for (index = 0; index < 4 && window != NULL; index++) {
        if (qp_too_late(opened_tags[index])) {
            break;
        }
        qp_show_case(opened_tags[index], opened[index], window);
        window = FindWindowA("CabinetWClass", QP_SHOW_GROUP);
    }
    /* CreateGroup on the group whose window is open. */
    if (window != NULL && !qp_too_late("cg2")) {
        if (IsIconic(window) || IsZoomed(window)) {
            PostMessageA(window, WM_SYSCOMMAND, SC_RESTORE, 0);
            qp_pump(500);
        }
        SetForegroundWindow(qp_owner);
        qp_pump(300);
        qp_execute("cg2", "[CreateGroup(" QP_SHOW_GROUP ")]", 0);
        qp_pump(700);
        window = qp_window_line("cg2", QP_SHOW_GROUP);
    }
    qp_window_close("open", window);
    for (index = 0; index < 3; index++) {
        if (qp_too_late(closed_tags[index])) {
            break;
        }
        SetForegroundWindow(qp_owner);
        qp_pump(200);
        lstrcpyA(command, "[ShowGroup(" QP_SHOW_GROUP ",0)]");
        command[lstrlenA(command) - 3] = (char) ('0' + closed[index]);
        qp_execute(closed_tags[index], command, 0);
        start = GetTickCount();
        while (FindWindowA("CabinetWClass", QP_SHOW_GROUP) == NULL &&
               GetTickCount() - start < 1500) {
            qp_pump(50);
        }
        window = qp_window_line(closed_tags[index], QP_SHOW_GROUP);
        qp_window_close(closed_tags[index], window);
    }
    qp_execute("dg", "[DeleteGroup(" QP_SHOW_GROUP ")]", QP_SETTLE_MS);
    window = qp_window_line("dg", QP_SHOW_GROUP);
    qp_window_close("dg", window);
    qp_close_dde();
    probe_start("end");
    probe_u32("restored", (DWORD) qp_group_gone("pgs"));
    probe_end();
}

/* ---- Q100PGX: several commands in one execute; documents; item ID lists ------------------ */

static void qp_has_line(const char *c, const char *const *names, DWORD count)
{
    DWORD index;

    probe_start("has");
    probe_str("c", c);
    for (index = 0; index < count; index++) {
        qp_join(qp_path, qp_group_dir, names[index]);
        probe_u32(index == 0 ? "a" : index == 1 ? "b" : "c", (DWORD) qp_exists(qp_path));
    }
    probe_end();
}

static void qp_pgx(void)
{
    static const char *const first[2] = {"Q100 One.lnk", "Q100 Two.lnk"};
    static const char *const second[3] = {"Q100 Three.lnk", "Q100 X.lnk", "Q100 Four.lnk"};
    static const char *const third[2] = {"Q100 Five.lnk", "Q100 Six.lnk"};
    int restored = 1;

    qp_group_paths(QP_MULTI_GROUP);
    CreateDirectoryA(QP_WORK, NULL);
    CreateDirectoryA(QP_WORK "\\MixDir", NULL);
    probe_start("setup");
    probe_u32("doc", (DWORD) qp_write_text(QP_WORK "\\Doc.txt", "Q100 document\r\n"));
    probe_u32("pic", (DWORD) qp_write_text(QP_WORK "\\Pic.bmp", "BM"));
    probe_u32("odd", (DWORD) qp_write_text(QP_WORK "\\Odd.q1z", "Q100 odd\r\n"));
    probe_u32("mix", (DWORD) qp_write_text(QP_WORK "\\MixDir\\Readme.txt", "Q100 mix\r\n"));
    probe_u32("group", (DWORD) qp_exists(qp_group_dir));
    probe_end();
    if (qp_exists(qp_group_dir)) {
        probe_start("skip");
        probe_str("group", "there");
        probe_end();
        return;
    }
    if (!qp_open()) {
        return;
    }
    /* An unknown command between CreateGroup with an AddItem, and an AddItem after it. */
    qp_execute("m1", "[CreateGroup(" QP_MULTI_GROUP ")][AddItem(C:\\WINDOWS\\NOTEPAD.EXE,Q100 One)]"
                     "[Q100NoSuch(1)][AddItem(C:\\WINDOWS\\CALC.EXE,Q100 Two)]",
               1000);
    qp_has_line("m1", first, 2);
    qp_window_close("m1", qp_window_line("m1", QP_MULTI_GROUP));
    qp_folder("m1", 0);
    /* An AddItem of ten arguments, which Explorer refuses whole, between two good ones. */
    qp_execute("m2", "[AddItem(C:\\WINDOWS\\NOTEPAD.EXE,Q100 Three)][AddItem(C:\\WINDOWS\\CALC.EXE,"
                     "Q100 X,C:\\WINDOWS\\CALC.EXE,0,40,50,C:\\WINDOWS,0,0,0)]"
                     "[AddItem(C:\\WINDOWS\\CALC.EXE,Q100 Four)]",
               1000);
    qp_has_line("m2", second, 3);
    qp_folder("m2", 0);
    qp_execute("m3", "[AddItem(C:\\WINDOWS\\CALC.EXE,Q100 Five)][AddItem(C:\\WINDOWS\\NOTEPAD.EXE,"
                     "Q100 Six)]",
               1000);
    qp_has_line("m3", third, 2);
    qp_folder("m3", 0);
    if (!qp_too_late("docs")) {
        qp_execute("doc", "[AddItem(" QP_WORK "\\Doc.txt,Q100 Doc)]", 0);
        qp_wait_file("doc", "Q100 Doc.lnk");
        qp_execute("pic", "[AddItem(" QP_WORK "\\Pic.bmp,Q100 Pic)]", 0);
        qp_wait_file("pic", "Q100 Pic.lnk");
        qp_execute("odd", "[AddItem(" QP_WORK "\\Odd.q1z,Q100 Odd)]", 0);
        qp_wait_file("odd", "Q100 Odd.lnk");
        qp_execute("mix", "[AddItem(" QP_WORK "\\MixDir\\Readme.txt,Q100 Mix)]", 0);
        qp_wait_file("mix", "Q100 Mix.lnk");
        qp_folder("docs", 1);
        qp_request("group", QP_MULTI_GROUP);
    }
    qp_execute("dg", "[DeleteGroup(" QP_MULTI_GROUP ")]", QP_SETTLE_MS);
    qp_window_close("dg", qp_window_line("dg", QP_MULTI_GROUP));
    qp_close_dde();
    restored &= qp_group_gone("pgx");
    qp_remove_tree(QP_WORK, 0);
    restored &= !qp_exists(QP_WORK);
    probe_start("end");
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

/* ---- Q100PGC: the shortcut classes, read only --------------------------------------------- */

/*
 * The key and every key under it, breadth first, 48 keys at most: each key's
 * place (index, its parent's index, depth), its name, then each value with its
 * data, strings as text and the rest as rows of bytes.
 */
static void qp_tree(const char *tag, const char *path)
{
    DWORD count = 1;
    DWORD key;

    lstrcpynA(qp_keys[0], path, MAX_PATH);
    qp_key_up[0] = -1;
    qp_key_depth[0] = 0;
    for (key = 0; key < count; key++) {
        HKEY handle = NULL;
        LONG opened = RegOpenKeyExA(HKEY_CLASSES_ROOT, qp_keys[key], 0, KEY_READ, &handle);
        DWORD values = 0;
        DWORD subkeys = 0;
        DWORD index;

        while (opened == ERROR_SUCCESS && values < 64) {
            DWORD name_size = sizeof(qp_value_name);
            DWORD data_size = sizeof(qp_value_data) - 2;
            DWORD type = 0;

            if (RegEnumValueA(handle, values, qp_value_name, &name_size, NULL, &type,
                              qp_value_data, &data_size) == ERROR_NO_MORE_ITEMS) {
                break;
            }
            values++;
        }
        while (opened == ERROR_SUCCESS && subkeys < 64 &&
               RegEnumKeyA(handle, subkeys, qp_text, sizeof(qp_text)) == ERROR_SUCCESS) {
            if (count < 48 && qp_key_depth[key] < 6) {
                qp_join(qp_keys[count], qp_keys[key], qp_text);
                qp_key_up[count] = (long) key;
                qp_key_depth[count] = qp_key_depth[key] + 1;
                count++;
            }
            subkeys++;
        }
        probe_start("rk");
        probe_str("f", tag);
        probe_u32("i", key);
        probe_s32("up", qp_key_up[key]);
        probe_u32("d", qp_key_depth[key]);
        probe_s32("r", opened);
        probe_u32("nv", values);
        probe_u32("nk", subkeys);
        probe_end();
        lstrcpynA(qp_path, key == 0 ? qp_keys[0] : qp_file_part(qp_keys[key]), MAX_PATH);
        qp_long_text("rkn", tag, key, qp_path, (DWORD) lstrlenA(qp_path));
        for (index = 0; opened == ERROR_SUCCESS && index < values; index++) {
            DWORD name_size = sizeof(qp_value_name);
            DWORD data_size = sizeof(qp_value_data) - 2;
            DWORD type = 0;
            LONG answer;

            qp_value_name[0] = '\0';
            probe_zero(qp_value_data, sizeof(qp_value_data));
            answer = RegEnumValueA(handle, index, qp_value_name, &name_size, NULL, &type,
                                   qp_value_data, &data_size);
            probe_start("rv");
            probe_str("f", tag);
            probe_u32("i", key);
            probe_u32("j", index);
            probe_short_text("v", qp_value_name[0] != '\0' ? qp_value_name : "(default)");
            probe_s32("r", answer);
            probe_u32("t", type);
            probe_u32("sz", data_size);
            probe_end();
            if (answer != ERROR_SUCCESS) {
                continue;
            }
            if (type == REG_SZ || type == REG_EXPAND_SZ) {
                qp_long_text("rvt", tag, index, (const char *) qp_value_data,
                             (DWORD) lstrlenA((const char *) qp_value_data));
            } else {
                qp_hex_rows("rvb", tag, qp_value_data, data_size < 96 ? data_size : 96);
            }
        }
        if (opened == ERROR_SUCCESS) {
            RegCloseKey(handle);
        }
    }
    probe_start("rks");
    probe_str("f", tag);
    probe_u32("n", count);
    probe_end();
}

static void qp_pgc(void)
{
    qp_tree("lnk", "lnkfile");
    qp_tree("exe", "exefile");
    qp_tree("xlnk", ".lnk");
    qp_tree("xexe", ".exe");
}

/* ---- the boxes' watcher --------------------------------------------------------------- */

static BOOL CALLBACK qp_kid_one(HWND window, LPARAM parameter)
{
    QpBox *box = (QpBox *) parameter;
    DWORD slot = (DWORD) (box - qp_boxes);
    QpKid *kid;

    if (box->kids >= QP_KIDS) {
        return FALSE;
    }
    kid = &qp_kids[slot][box->kids];
    kid->class_name[0] = '\0';
    GetClassNameA(window, kid->class_name, sizeof(kid->class_name));
    kid->id = (long) GetDlgCtrlID(window);
    kid->visible = IsWindowVisible(window) != 0;
    GetWindowRect(window, &kid->rect);
    kid->text[0] = '\0';
    GetWindowTextA(window, kid->text, sizeof(kid->text));
    box->kids++;
    return TRUE;
}

/* A box read once it is up: its caption and controls, and its owner. */
static void qp_box_read(QpBox *box)
{
    DWORD length = 0;

    GetWindowRect(box->window, &box->rect);
    GetWindowTextA(box->window, box->title, sizeof(box->title));
    box->kids = 0;
    EnumChildWindows(box->window, qp_kid_one, (LPARAM) box);
    if (box->owner != NULL) {
        box->owner_class[0] = '\0';
        GetClassNameA(box->owner, box->owner_class, sizeof(box->owner_class));
        box->owner_tid = GetWindowThreadProcessId(box->owner, &box->owner_pid);
        box->owner_visible = IsWindowVisible(box->owner) != 0;
        box->owner_owner = GetWindow(box->owner, GW_OWNER);
        GetWindowRect(box->owner, &box->owner_rect);
        box->owner_title[0] = '\0';
        SendMessageTimeoutA(box->owner, WM_GETTEXT, sizeof(box->owner_title),
                            (LPARAM) box->owner_title, SMTO_ABORTIFHUNG, 300, &length);
        box->owner_title[sizeof(box->owner_title) - 1] = '\0';
    }
    box->read = 1;
}

static BOOL CALLBACK qp_watch_one(HWND window, LPARAM parameter)
{
    DWORD pid = 0;
    DWORD index;
    QpBox *box;

    if (!IsWindowVisible(window) || window == qp_owner) {
        return TRUE;
    }
    GetWindowThreadProcessId(window, &pid);
    if (pid != GetCurrentProcessId()) {
        return TRUE;
    }
    for (index = 0; index < qp_box_count; index++) {
        if (qp_boxes[index].window == window) {
            return TRUE;
        }
    }
    if (qp_box_count >= QP_BOXES) {
        return TRUE;
    }
    box = &qp_boxes[qp_box_count];
    probe_zero(box, sizeof(*box));
    box->window = window;
    box->owner = GetWindow(window, GW_OWNER);
    box->first = (DWORD) parameter + 1;
    GetClassNameA(window, box->class_name, sizeof(box->class_name));
    qp_box_count++;
    return TRUE;
}

/*
 * Every 10 ms: each new visible window of this process is noted, read on its
 * third round and answered on its thirtieth (No or Yes, by the button's own
 * WM_COMMAND); one still up long after gets IDCANCEL.
 */
static DWORD WINAPI qp_watcher(LPVOID parameter)
{
    (void) parameter;
    qp_watch_tid = GetCurrentThreadId();
    while (!qp_watch_stop) {
        DWORD now = qp_now() - qp_watch_began;
        DWORD index;

        EnumWindows(qp_watch_one, (LPARAM) now);
        for (index = 0; index < qp_box_count; index++) {
            QpBox *box = &qp_boxes[index];

            if (box->gone != 0) {
                continue;
            }
            if (!IsWindow(box->window) || !IsWindowVisible(box->window)) {
                box->gone = now + 1;
                continue;
            }
            box->polls++;
            if (box->polls == QP_READ_POLLS) {
                qp_box_read(box);
            } else if (box->polls == QP_ANSWER_POLLS) {
                HWND button = GetDlgItem(box->window, qp_watch_answer);

                PostMessageA(box->window, WM_COMMAND,
                             (WPARAM) MAKELONG(qp_watch_answer, BN_CLICKED), (LPARAM) button);
                box->answered = now + 1;
            } else if (box->polls == QP_GIVE_UP_POLLS) {
                PostMessageA(box->window, WM_COMMAND, IDCANCEL, 0);
            }
        }
        Sleep(QP_POLL_MS);
    }
    return 0;
}

static HANDLE qp_watch_start(int answer)
{
    DWORD id;

    qp_watch_stop = 0;
    qp_box_count = 0;
    qp_watch_answer = answer;
    qp_watch_began = qp_now();
    return CreateThread(NULL, 0, qp_watcher, NULL, 0, &id);
}

static void qp_watch_stop_now(HANDLE thread)
{
    qp_watch_stop = 1;
    if (thread != NULL) {
        WaitForSingleObject(thread, 2000);
        CloseHandle(thread);
    }
}

/* Whose a window is: null, ours, one of the boxes, or another. */
static const char *qp_whose(HWND window, char *text)
{
    DWORD index;

    if (window == NULL) {
        return "null";
    }
    if (window == qp_owner) {
        return "ow";
    }
    for (index = 0; index < qp_box_count; index++) {
        if (qp_boxes[index].window == window) {
            text[0] = 'b';
            text[1] = (char) ('0' + index % 10);
            text[2] = '\0';
            return text;
        }
    }
    return "other";
}

/* What the watcher saw during case @p c, written once it has stopped. */
static void qp_watch_lines(const char *c, int kids)
{
    char owner[4];
    char other[4];
    DWORD index;
    DWORD kid;

    for (index = 0; index < qp_box_count; index++) {
        const QpBox *box = &qp_boxes[index];

        probe_start("box");
        probe_str("c", c);
        probe_u32("i", index);
        probe_short_text("cl", box->class_name);
        probe_str("own", qp_whose(box->owner, owner));
        probe_u32("t1", box->first - 1);
        probe_s32("ta", box->answered != 0 ? (long) (box->answered - 1) : -1L);
        probe_s32("t2", box->gone != 0 ? (long) (box->gone - 1) : -1L);
        qp_tick_field();
        probe_end();
        if (!box->read) {
            continue;
        }
        probe_start("boxr");
        probe_str("c", c);
        probe_u32("i", index);
        probe_rect("rc", &box->rect);
        probe_short_text("tt", box->title);
        probe_end();
        if (box->owner != NULL && box->owner != qp_owner) {
            probe_start("boxo");
            probe_str("c", c);
            probe_short_text("cl", box->owner_class);
            probe_str("pid", box->owner_pid == GetCurrentProcessId() ? "self" : "other");
            probe_str("tid", box->owner_tid == qp_main_tid    ? "main"
                             : box->owner_tid == qp_watch_tid ? "watch"
                                                              : "other");
            probe_u32("v", (DWORD) box->owner_visible);
            probe_str("oo", qp_whose(box->owner_owner, other));
            probe_end();
            probe_start("boxo2");
            probe_str("c", c);
            probe_rect("rc", &box->owner_rect);
            probe_short_text("tt", box->owner_title);
            probe_end();
        }
        for (kid = 0; kids && kid < box->kids; kid++) {
            const QpKid *one = &qp_kids[index][kid];

            probe_start("kid");
            probe_str("c", c);
            probe_u32("k", kid);
            probe_short_text("cl", one->class_name);
            probe_s32("id", one->id);
            probe_u32("v", (DWORD) one->visible);
            probe_rect("rc", &one->rect);
            probe_end();
            if (one->text[0] != '\0') {
                qp_long_text("kidt", c, kid, one->text, (DWORD) lstrlenA(one->text));
            }
        }
    }
    probe_start("boxes");
    probe_str("c", c);
    probe_u32("n", qp_box_count);
    probe_end();
}

/* ---- Q100RCY1: the delete box's owner ---------------------------------------------------- */

/* SHFileOperationA(FO_DELETE) of the list in qp_list, the watcher answering its boxes. */
static int qp_delete(const char *c, WORD flags, HWND owner, int answer)
{
    BYTE operation[32];
    HANDLE watch;
    DWORD start;
    DWORD error;
    int done;

    if (qp_file_op == NULL) {
        probe_start("bdel");
        probe_str("c", c);
        probe_str("op", "missing");
        probe_end();
        return -1;
    }
    probe_zero(operation, sizeof(operation));
    qp_put32(operation + QP_OP_OWNER, (DWORD) owner);
    qp_put32(operation + QP_OP_FUNC, QP_FO_DELETE);
    qp_put32(operation + QP_OP_FROM, (DWORD) qp_list);
    operation[QP_OP_FLAGS] = (BYTE) (flags & 0xFF);
    operation[QP_OP_FLAGS + 1] = (BYTE) (flags >> 8);
    qp_put32(operation + QP_OP_ABORTED, 0xC0DEC0DEUL);
    watch = qp_watch_start(answer);
    SetLastError(QP_SENTINEL);
    start = qp_now();
    done = qp_file_op(operation);
    error = GetLastError();
    start = qp_now() - start;
    qp_watch_stop_now(watch);
    probe_start("bdel");
    probe_str("c", c);
    probe_hex("fl", flags);
    probe_window("own", owner);
    probe_s32("r", (long) done);
    qp_err("e", error);
    probe_hex("ab", qp_get32(operation + QP_OP_ABORTED));
    probe_u32("el", start);
    qp_tick_field();
    probe_end();
    qp_watch_lines(c, 0);
    return done;
}

static void qp_rcy1(void)
{
    static const char *const cases[3] = {"own", "none", "none2"};
    DWORD index;
    int there = 1;

    CreateDirectoryA(QP_RWORK, NULL);
    probe_start("setup");
    probe_u32("one", (DWORD) qp_write_text(QP_RWORK "\\One.txt", "Q100 one\r\n"));
    probe_end();
    qp_owner_make();
    probe_zero(qp_list, sizeof(qp_list));
    lstrcpyA(qp_list, QP_RWORK "\\One.txt");
    for (index = 0; index < 3 && !qp_too_late(cases[index]); index++) {
        SetForegroundWindow(qp_owner);
        qp_pump(200);
        qp_delete(cases[index], QP_FOF_ALLOWUNDO, index == 0 ? qp_owner : NULL, IDNO);
        there &= qp_exists(QP_RWORK "\\One.txt");
        qp_pump(300);
    }
    probe_start("kept");
    probe_u32("one", (DWORD) there);
    probe_end();
    qp_remove_tree(QP_RWORK, 0);
    probe_start("end");
    probe_u32("restored", (DWORD) (!qp_exists(QP_RWORK) && there));
    probe_end();
}

/* ---- Q100RCY2: Empty's box, and desktop.ini ---------------------------------------------- */

/* The bin's own files on C: other than desktop.ini and INFO, and INFO's records. */
static DWORD qp_bin_items(DWORD *records)
{
    char pattern[MAX_PATH];
    HANDLE search;
    DWORD count = 0;
    DWORD size;

    qp_join(pattern, QP_BIN, "D*.*");
    search = FindFirstFileA(pattern, &qp_find);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (lstrcmpiA(qp_find.cFileName, "desktop.ini") != 0) {
                count++;
            }
        } while (FindNextFileA(search, &qp_find));
        FindClose(search);
    }
    size = qp_read_file(QP_BIN "\\INFO", qp_data, sizeof(qp_data));
    *records = size > 20 ? (size - 20) / 280 : 0;
    return count;
}

/* desktop.ini's state as one number: its attributes, size and CRC together. */
static DWORD qp_ini_sign(void)
{
    DWORD attributes = GetFileAttributesA(QP_INI);
    DWORD size = qp_read_file(QP_INI, qp_data, sizeof(qp_data));

    return probe_crc32(0, qp_data, size) ^ attributes ^ (size << 16);
}

/* desktop.ini's attributes, size and CRC, and with @p bytes every byte. */
static DWORD qp_ini_line(const char *at, int bytes)
{
    DWORD attributes = GetFileAttributesA(QP_INI);
    DWORD size = qp_read_file(QP_INI, qp_data, sizeof(qp_data));
    DWORD crc = probe_crc32(0, qp_data, size);

    probe_start("ini");
    probe_str("at", at);
    probe_hex("a", attributes);
    probe_u32("sz", size);
    probe_hex("crc", crc);
    probe_hex("bin", GetFileAttributesA(QP_BIN));
    probe_end();
    if (bytes) {
        qp_hex_rows("inib", at, qp_data, size);
    }
    return crc ^ attributes ^ (size << 16);
}

/* Empty Recycle Bin from the bin's own context menu, its box answered Yes and read whole. */
static void qp_empty(void)
{
    QpInvoke info;
    void *desktop = NULL;
    void *pidl = NULL;
    void *menu = NULL;
    HMENU popup;
    HANDLE watch;
    LONG answer = -1;
    DWORD start;
    UINT empty = 0;
    int count;
    int index;
    const char *step = "done";

    if (qp_desktop_folder == NULL || qp_special == NULL ||
        qp_desktop_folder(&desktop) != 0 || desktop == NULL) {
        step = "desktop";
        desktop = NULL;
    } else if (qp_special(qp_owner, QP_CSIDL_BITBUCKET, &pidl) != 0 || pidl == NULL) {
        step = "pidl";
    } else {
        void **methods = *(void ***) desktop;
        const void *items[1];

        items[0] = pidl;
        if (((QpUiObject) methods[10])(desktop, qp_owner, 1, items, &qp_iid_menu, NULL, &menu) !=
                0 ||
            menu == NULL) {
            step = "menu";
            menu = NULL;
        }
    }
    if (menu != NULL) {
        void **methods = *(void ***) menu;

        popup = CreatePopupMenu();
        ((QpQueryMenu) methods[3])(menu, popup, 0, 1, 0x7FFF, QP_CMF_NORMAL);
        count = GetMenuItemCount(popup);
        for (index = 0; index < count && index < 24 && empty == 0; index++) {
            char text[QP_TEXT];
            int at;

            text[0] = '\0';
            GetMenuStringA(popup, (UINT) index, text, sizeof(text), MF_BYPOSITION);
            for (at = 0; text[at] != '\0'; at++) {
                if (text[at] == 'E' && text[at + 1] == 'm' && text[at + 2] == 'p') {
                    empty = GetMenuItemID(popup, index);
                }
            }
        }
        if (empty == 0) {
            step = "noempty";
        } else {
            probe_zero(&info, sizeof(info));
            info.cbSize = sizeof(info);
            info.hwnd = qp_owner;
            info.lpVerb = (LPCSTR) (DWORD) (empty - 1);
            info.nShow = SW_SHOWNORMAL;
            watch = qp_watch_start(IDYES);
            start = qp_now();
            answer = ((QpInvokeCommand) methods[4])(menu, &info);
            start = qp_now() - start;
            qp_watch_stop_now(watch);
            probe_start("cmi");
            probe_u32("id", empty);
            probe_hex("hr", (DWORD) answer);
            probe_u32("el", start);
            qp_tick_field();
            probe_end();
            qp_watch_lines("empty", 1);
        }
        ((QpRelease) methods[2])(menu);
        DestroyMenu(popup);
    }
    if (pidl != NULL && qp_shfree != NULL) {
        qp_shfree(pidl);
    }
    if (desktop != NULL) {
        ((QpRelease) (*(void ***) desktop)[2])(desktop);
    }
    probe_start("cmx");
    probe_str("step", step);
    probe_end();
}

static void qp_rcy2(void)
{
    char name[16];
    DWORD records = 0;
    DWORD items = qp_bin_items(&records);
    DWORD index;
    DWORD at = 0;
    DWORD start;
    DWORD sign;
    DWORD now;
    HKEY key;
    DWORD size;
    int restored;

    probe_start("binpre");
    probe_u32("items", items);
    probe_u32("records", records);
    probe_end();
    if (qp_file_op == NULL || qp_desktop_folder == NULL || qp_special == NULL) {
        probe_start("skip");
        probe_str("shell32", "missing");
        probe_end();
        return;
    }
    if (items != 0 || records != 0) {
        /* Never another's items: this case empties the bin, so it runs only on an empty one. */
        probe_start("skip");
        probe_str("bin", "full");
        probe_end();
        return;
    }
    qp_ini_line("pre", 1);
    CreateDirectoryA(QP_RWORK, NULL);
    probe_zero(qp_list, sizeof(qp_list));
    for (index = 0; index < 12; index++) {
        lstrcpyA(name, "M00.TXT");
        name[1] = (char) ('0' + (index + 1) / 10);
        name[2] = (char) ('0' + (index + 1) % 10);
        qp_join(qp_path, QP_RWORK, name);
        qp_write_text(qp_path, "Q100 many\r\n");
        lstrcpyA(qp_list + at, qp_path);
        at += (DWORD) lstrlenA(qp_path) + 1;
    }
    qp_owner_make();
    qp_delete("send", QP_FOF_ALLOWUNDO | QP_FOF_NOCONFIRMATION, qp_owner, IDNO);
    qp_pump(1000);
    items = qp_bin_items(&records);
    probe_start("binmid");
    probe_u32("items", items);
    probe_u32("records", records);
    probe_end();
    qp_ini_line("sent", 1);
    qp_empty();
    /* desktop.ini as the Empty leaves it, then each change for 3 s, then after a flush. */
    sign = qp_ini_line("empty", 1);
    start = qp_now();
    while (qp_now() - start < 3000) {
        qp_pump(100);
        now = qp_ini_sign();
        if (now != sign) {
            probe_start("inich");
            probe_u32("t", qp_now() - start);
            qp_tick_field();
            probe_end();
            sign = qp_ini_line("later", 1);
        }
    }
    WritePrivateProfileStringA(NULL, NULL, NULL, QP_INI);
    qp_ini_line("flush", 1);
    items = qp_bin_items(&records);
    size = sizeof(qp_text);
    qp_text[0] = '\0';
    if (RegOpenKeyExA(HKEY_CLASSES_ROOT, QP_BIN_ICON, 0, KEY_READ, &key) == ERROR_SUCCESS) {
        RegQueryValueExA(key, "", NULL, NULL, (BYTE *) qp_text, &size);
        RegCloseKey(key);
    }
    probe_start("binend");
    probe_u32("items", items);
    probe_u32("records", records);
    probe_short_text("icon", qp_text + (lstrlenA(qp_text) > 24 ? lstrlenA(qp_text) - 24 : 0));
    probe_end();
    qp_remove_tree(QP_RWORK, 0);
    restored = !qp_exists(QP_RWORK) && items == 0;
    probe_start("end");
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

/* ---- the entry -------------------------------------------------------------------------- */

/* One mode a line: the first word the command line holds wins. */
/* clang-format off */
static const QpMode qp_modes[5] = {
    {"/pmshow", "Q100PGS", 1, qp_pgs},
    {"/pmmulti", "Q100PGX", 1, qp_pgx},
    {"/pmclass", "Q100PGC", 0, qp_pgc},
    {"/rcboxes", "Q100RCY1", 1, qp_rcy1},
    {"/rcempty", "Q100RCY2", 1, qp_rcy2},
};
/* clang-format on */

void w95t_entry(void)
{
    const QpMode *mode = &qp_modes[0];
    DWORD index;

    probe_no_fault_box();
    qp_started = GetTickCount();
    qp_instance = GetModuleHandleA(NULL);
    qp_main_tid = GetCurrentThreadId();
    for (index = 0; index < sizeof(qp_modes) / sizeof(qp_modes[0]); index++) {
        if (probe_has_argument(qp_modes[index].word)) {
            mode = &qp_modes[index];
            break;
        }
    }
    qp_id = mode->id;
    probe_begin(qp_id);
    probe_in_init(qp_id);
    probe_env("start");
    if (!mode->changes) {
        mode->run();
    } else if (FindWindowA("Shell_TrayWnd", NULL) == NULL) {
        /* Program Manager would carry out every command, ExitProgman ending Windows. */
        probe_start("tray");
        probe_str("found", "absent");
        probe_end();
    } else if (!qp_exists(QP_MARKER)) {
        /* Not the copy made for Explorer: the reference itself stays as it is. */
        probe_start("skip|nocopyb");
        probe_end();
    } else {
        qp_bind();
        qp_tmp_made = !qp_exists(QP_TMP);
        CreateDirectoryA(QP_TMP, NULL);
        mode->run();
        if (qp_owner != NULL) {
            DestroyWindow(qp_owner);
        }
        if (qp_tmp_made) {
            RemoveDirectoryA(QP_TMP);
        }
    }
    probe_env("end");
    probe_finish();
}
