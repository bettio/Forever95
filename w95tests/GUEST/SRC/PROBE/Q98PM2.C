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
 * Program Manager's DDE as Windows 95's Explorer answers it, past Q94PM's
 * CreateGroup, AddItem, ShowGroup and DeleteGroup, for the PROGMAN server of
 * this project's shell and the shortcuts its disks carry. Three entries share
 * this program, each with its own trace, all for a copy of the reference that
 * runs Explorer: each passes with "absent" where there is no taskbar (Program
 * Manager itself would act on every command, ExitProgman ending Windows), and
 * refuses to run ("skip|nocopyb") where C:\W95T\COPYB.TXT is not:
 *
 *   Q98PM2 (/pm2): XTYP_REQUEST for "Groups", for a group with items and for
 *     a group of its own; CreateGroup on a new group and on the same group
 *     again; AddItem with every one of its ten arguments; AddItem of a
 *     document behind a long folder and file name, quoted and not; DeleteItem;
 *     ReplaceItem and the AddItem after it; Reload; a command Program Manager
 *     never had. After each command the group's folder is listed and each new
 *     shortcut read: its header, each IDList item's names, LinkInfo's local
 *     path, its strings, and every byte. Then DeleteGroup, and the folder
 *     removed should anything be left.
 *   Q98PM3 (/pm3): ShowGroup with each show command but 1 (Q94PM's): the
 *     folder window it opens, its state (visible, minimized, maximized, in
 *     front) and place; each window closed before the next.
 *   Q98PMX (/pmexit), the last entry of all: ExitProgman(1): its answer, then
 *     the taskbar, the desktop and Explorer's other windows each second for
 *     5 s.
 *
 * Every DDEML call is taken with GetProcAddress, so the program starts where
 * they are missing and says so. Only this thread writes lines.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBESH.H"
#include <dde.h>
#include <ddeml.h>

#define Q98P_PM2_ID "Q98PM2"
#define Q98P_PM3_ID "Q98PM3"
#define Q98P_PMX_ID "Q98PMX"
#define Q98P_PM3_WORD "/pm3"
#define Q98P_PMX_WORD "/pmexit"
#define Q98P_DEPTH "Q98PDEPTH"
#define Q98P_CODE 0x98F00000UL
#define Q98P_MARKER "C:\\W95T\\COPYB.TXT"
#define Q98P_TMP "C:\\W95T\\TMP"
#define Q98P_WORK "C:\\W95T\\TMP\\Q98P"
#define Q98P_LONG_DIR "C:\\W95T\\TMP\\Q98P\\Long Folder Name"
#define Q98P_LONG_FILE "C:\\W95T\\TMP\\Q98P\\Long Folder Name\\A long target name.txt"
#define Q98P_PROGRAMS "C:\\WINDOWS\\Start Menu\\Programs"
#define Q98P_GROUP "W95T Q98"
#define Q98P_SHOW_GROUP "W95T Q98S"
#define Q98P_TEXT 64
#define Q98P_COMMAND 320

/* Past this a case is skipped with a "late" line: TSTRUNW ends an entry at 60 s. */
#define Q98P_LATE_MS 28000
#define Q98P_DDE_MS 5000
#define Q98P_SETTLE_MS 400
#define Q98P_LINK_MS 2000
#define Q98P_WINDOW_MS 1500

typedef UINT(WINAPI *Q98pInitialize)(LPDWORD instance, PFNCALLBACK callback, DWORD flags,
                                     DWORD reserved);
typedef HSZ(WINAPI *Q98pCreateString)(DWORD instance, LPCSTR text, int code_page);
typedef BOOL(WINAPI *Q98pFreeString)(DWORD instance, HSZ string);
typedef HCONV(WINAPI *Q98pConnect)(DWORD instance, HSZ service, HSZ topic, PCONVCONTEXT context);
typedef HDDEDATA(WINAPI *Q98pTransaction)(LPBYTE data, DWORD size, HCONV conversation, HSZ item,
                                          UINT format, UINT type, DWORD timeout, LPDWORD result);
typedef BOOL(WINAPI *Q98pDisconnect)(HCONV conversation);
typedef BOOL(WINAPI *Q98pUninitialize)(DWORD instance);
typedef DWORD(WINAPI *Q98pGetData)(HDDEDATA data, LPBYTE to, DWORD size, DWORD offset);
typedef BOOL(WINAPI *Q98pFreeData)(HDDEDATA data);
typedef UINT(WINAPI *Q98pLastError)(DWORD instance);

typedef struct Q98pBind
{
    FARPROC *slot;
    const char *name;
} Q98pBind;

/* A ShowGroup case: the show command and its tag. */
typedef struct Q98pShow
{
    const char *tag;
    int command;
} Q98pShow;

/* ---- tables ------------------------------------------------------------------------- */

static Q98pInitialize q98p_initialize;
static Q98pCreateString q98p_create_string;
static Q98pFreeString q98p_free_string;
static Q98pConnect q98p_connect;
static Q98pTransaction q98p_transaction;
static Q98pDisconnect q98p_disconnect;
static Q98pUninitialize q98p_uninitialize;
static Q98pGetData q98p_get_data;
static Q98pFreeData q98p_free_data;
static Q98pLastError q98p_last_error;

static const Q98pBind q98p_binds[10] = {
    {(FARPROC *) &q98p_initialize, "DdeInitializeA"},
    {(FARPROC *) &q98p_create_string, "DdeCreateStringHandleA"},
    {(FARPROC *) &q98p_free_string, "DdeFreeStringHandle"},
    {(FARPROC *) &q98p_connect, "DdeConnect"},
    {(FARPROC *) &q98p_transaction, "DdeClientTransaction"},
    {(FARPROC *) &q98p_disconnect, "DdeDisconnect"},
    {(FARPROC *) &q98p_uninitialize, "DdeUninitialize"},
    {(FARPROC *) &q98p_get_data, "DdeGetData"},
    {(FARPROC *) &q98p_free_data, "DdeFreeDataHandle"},
    {(FARPROC *) &q98p_last_error, "DdeGetLastError"},
};

/* Program Manager's show commands, 1 being Q94PM's: hidden, minimized, maximized, and the rest. */
static const Q98pShow q98p_shows[8] = {
    {"s0", 0}, {"s2", 2}, {"s3", 3}, {"s4", 4}, {"s5", 5}, {"s6", 6}, {"s7", 7}, {"s8", 8},
};

/* ---- state -------------------------------------------------------------------------- */

static const char *q98p_id = Q98P_PM2_ID;
static DWORD q98p_started;
static DWORD q98p_instance;
static HSZ q98p_service;
static HCONV q98p_conversation;
static char q98p_command[Q98P_COMMAND];
static char q98p_group_dir[MAX_PATH];
static char q98p_path[MAX_PATH];
static char q98p_known[32][Q98P_TEXT];
static DWORD q98p_known_count;
static WIN32_FIND_DATAA q98p_find;
static BYTE q98p_data[4096];
static char q98p_tree_path[3][MAX_PATH];
static char q98p_tree_item[3][MAX_PATH];
static WIN32_FIND_DATAA q98p_tree_find[3];
static int q98p_tmp_made;

/* ---- helpers -------------------------------------------------------------------------- */

static DWORD q98p_length(const char *text)
{
    DWORD length = 0;

    while (text[length] != '\0') {
        length++;
    }
    return length;
}

/* @p from into @p to, which holds @p cap bytes, always terminated. */
static void q98p_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

static void q98p_join(char *to, const char *directory, const char *name)
{
    DWORD length;

    q98p_copy(to, directory, MAX_PATH);
    length = q98p_length(to);
    if (length > 0 && to[length - 1] != '\\' && length + 1 < MAX_PATH) {
        to[length] = '\\';
        to[length + 1] = '\0';
    }
    length = q98p_length(to);
    q98p_copy(to + length, name, MAX_PATH - length);
}

static int q98p_exists(const char *path)
{
    return GetFileAttributesA(path) != 0xFFFFFFFFUL;
}

static int q98p_dots(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

static int q98p_too_late(const char *what)
{
    if (GetTickCount() - q98p_started < Q98P_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

/* Tenths of a second, rounded. */
static DWORD q98p_tenths(DWORD ms)
{
    return (ms + 50) / 100;
}

static void q98p_pump(DWORD ms)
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

static DWORD q98p_get16(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8);
}

static DWORD q98p_get32(const BYTE *from)
{
    return (DWORD) from[0] | ((DWORD) from[1] << 8) | ((DWORD) from[2] << 16) |
           ((DWORD) from[3] << 24);
}

/* A text in up to two 24-character fields, with its length. */
static void q98p_fields(const char *text, DWORD length)
{
    char piece[25];
    DWORD field;
    DWORD at;
    static const char *const keys[2] = {"t0", "t1"};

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

/*
 * A text of @p length characters, 48 a line in two fields, each line with its
 * offset, so that no line passes 120 characters whatever its label.
 */
static void q98p_long_text(const char *tag, const char *c, DWORD index, const char *text,
                           DWORD length)
{
    DWORD offset = 0;

    do {
        probe_start(tag);
        probe_short_text("c", c);
        probe_u32("i", index);
        probe_u32("o", offset);
        q98p_fields(text + offset, length - offset < 48 ? length - offset : 48);
        probe_end();
        offset += 48;
    } while (offset < length && offset < 384);
}

static int q98p_write_text(const char *path, const char *text)
{
    HANDLE file =
        CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    DWORD size = q98p_length(text);

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    WriteFile(file, text, size, &written, NULL);
    CloseHandle(file);
    return written == size;
}

static DWORD q98p_read_file(const char *path, BYTE *to, DWORD cap)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, NULL);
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
static DWORD q98p_remove_tree(const char *dir, DWORD depth)
{
    HANDLE search;
    DWORD removed = 0;

    if (depth >= 3) {
        return 0;
    }
    q98p_join(q98p_tree_path[depth], dir, "*.*");
    search = FindFirstFileA(q98p_tree_path[depth], &q98p_tree_find[depth]);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (q98p_dots(q98p_tree_find[depth].cFileName)) {
                continue;
            }
            q98p_join(q98p_tree_item[depth], dir, q98p_tree_find[depth].cFileName);
            if (q98p_tree_find[depth].dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                removed += q98p_remove_tree(q98p_tree_item[depth], depth + 1);
            } else {
                SetFileAttributesA(q98p_tree_item[depth], FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileA(q98p_tree_item[depth])) {
                    removed++;
                }
            }
        } while (FindNextFileA(search, &q98p_tree_find[depth]));
        FindClose(search);
    }
    SetFileAttributesA(dir, FILE_ATTRIBUTE_NORMAL);
    if (RemoveDirectoryA(dir)) {
        removed++;
    }
    return removed;
}

/* ---- DDEML ---------------------------------------------------------------------------- */

static HDDEDATA CALLBACK q98p_callback(UINT type, UINT format, HCONV conversation, HSZ one, HSZ two,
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

static int q98p_bind(void)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    DWORD index;
    DWORD missing = 0;

    for (index = 0; index < sizeof(q98p_binds) / sizeof(q98p_binds[0]); index++) {
        *q98p_binds[index].slot =
            user != NULL ? GetProcAddress(user, q98p_binds[index].name) : NULL;
        if (*q98p_binds[index].slot == NULL) {
            probe_start("ord");
            probe_str("missing", q98p_binds[index].name);
            probe_end();
            missing++;
        }
    }
    return missing == 0;
}

/* A conversation with PROGMAN on topic PROGMAN, as setup programs open one. */
static int q98p_open(void)
{
    UINT started;

    q98p_instance = 0;
    q98p_conversation = 0;
    started = q98p_initialize(&q98p_instance, q98p_callback, APPCMD_CLIENTONLY, 0);
    if (started == DMLERR_NO_ERROR) {
        q98p_service = q98p_create_string(q98p_instance, "PROGMAN", CP_WINANSI);
        q98p_conversation = q98p_connect(q98p_instance, q98p_service, q98p_service, NULL);
    }
    probe_start("pm");
    probe_hex("init", started);
    probe_u32("conn", (DWORD) (q98p_conversation != 0));
    if (q98p_conversation == 0 && started == DMLERR_NO_ERROR) {
        probe_hex("le", q98p_last_error(q98p_instance));
    }
    probe_end();
    return q98p_conversation != 0;
}

static void q98p_close(void)
{
    if (q98p_conversation != 0) {
        q98p_disconnect(q98p_conversation);
        q98p_conversation = 0;
    }
    if (q98p_instance != 0) {
        q98p_free_string(q98p_instance, q98p_service);
        q98p_uninitialize(q98p_instance);
        q98p_instance = 0;
    }
}

/* One XTYP_EXECUTE: its answer, DDEML's last error, the status word and the time it took. */
static DWORD q98p_execute(const char *c, const char *command)
{
    HDDEDATA answer;
    DWORD result = 0x5A5A5A5AUL;
    DWORD start;
    DWORD error;

    q98p_copy(q98p_command, command, sizeof(q98p_command));
    start = GetTickCount();
    answer = q98p_transaction((LPBYTE) q98p_command, q98p_length(q98p_command) + 1,
                              q98p_conversation, 0, 0, XTYP_EXECUTE, Q98P_DDE_MS, &result);
    start = GetTickCount() - start;
    error = q98p_last_error(q98p_instance);
    probe_start("px");
    probe_str("c", c);
    probe_hex("r", (DWORD) answer);
    probe_hex("le", error);
    probe_hex("res", result);
    probe_u32("el", q98p_tenths(start));
    probe_end();
    q98p_pump(Q98P_SETTLE_MS);
    return (DWORD) answer;
}

/* The answer's text, a line at a time (CR LF ends each), 72 characters a line. */
static void q98p_text_block(const char *c, const BYTE *data, DWORD size)
{
    DWORD at = 0;
    DWORD line = 0;

    while (at < size && data[at] != 0 && line < 24) {
        DWORD length = 0;

        while (at + length < size && data[at + length] != 0 && data[at + length] != '\r' &&
               data[at + length] != '\n') {
            length++;
        }
        q98p_long_text("rql", c, line, (const char *) data + at, length);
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
static void q98p_request(const char *c, const char *item)
{
    HSZ name = q98p_create_string(q98p_instance, item, CP_WINANSI);
    HDDEDATA answer;
    DWORD result = 0;
    DWORD size = 0;
    DWORD got = 0;
    DWORD error;

    answer = q98p_transaction(NULL, 0, q98p_conversation, name, CF_TEXT, XTYP_REQUEST, Q98P_DDE_MS,
                              &result);
    error = q98p_last_error(q98p_instance);
    if (answer != 0) {
        size = q98p_get_data(answer, NULL, 0, 0);
        got = q98p_get_data(answer, q98p_data, sizeof(q98p_data) - 1, 0);
        q98p_data[got] = 0;
    }
    probe_start("rq");
    probe_str("c", c);
    probe_str("r", answer != 0 ? "s" : "0");
    probe_hex("le", error);
    probe_u32("sz", size);
    probe_hex("crc", probe_crc32(0, q98p_data, answer != 0 ? got : 0));
    probe_end();
    if (answer != 0) {
        q98p_text_block(c, q98p_data, got);
        q98p_free_data(answer);
    }
    q98p_free_string(q98p_instance, name);
}

/* ---- the group's folder and its shortcuts ----------------------------------------------- */

static int q98p_known_has(const char *name)
{
    DWORD index;

    for (index = 0; index < q98p_known_count; index++) {
        if (lstrcmpiA(q98p_known[index], name) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Every byte of a shortcut, twelve a line, as Q94PM wrote them. */
static void q98p_dump(const char *label, const BYTE *data, DWORD size)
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
        probe_start("lnk");
        probe_short_text("c", label);
        probe_u32("at", offset);
        probe_str("b", hex);
        probe_end();
    }
}

/*
 * A shortcut's parts: the header's fields; each IDList item's kind, size, name
 * and short name; LinkInfo's local path; then the counted strings in their
 * order, each "lks" line's i saying which: 0 the description, 1 the relative
 * path, 2 the working directory, 3 the arguments, 4 the icon's file.
 */
static void q98p_link_parts(const char *label, const BYTE *data, DWORD size)
{
    DWORD flags;
    DWORD at = 0x4C;
    DWORD item = 0;
    DWORD index;

    if (size < 0x4C) {
        return;
    }
    flags = q98p_get32(data + 0x14);
    probe_start("lkh");
    probe_short_text("c", label);
    probe_hex("fl", flags);
    probe_hex("fa", q98p_get32(data + 0x18));
    probe_u32("fs", q98p_get32(data + 0x34));
    probe_end();
    probe_start("lkh2");
    probe_short_text("c", label);
    probe_s32("ic", (long) q98p_get32(data + 0x38));
    probe_u32("sw", q98p_get32(data + 0x3C));
    probe_hex("hk", q98p_get16(data + 0x40));
    probe_end();
    if ((flags & 1) && at + 2 <= size) {
        DWORD list = q98p_get16(data + at);
        DWORD in = at + 2;

        while (in + 2 <= size && in < at + 2 + list && item < 12) {
            DWORD cb = q98p_get16(data + in);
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
                probe_hex("at", q98p_get16(data + in + 12));
                probe_end();
                q98p_long_text("lkin", label, item, name, length);
                if (14 + length + 1 < cb) {
                    const char *alias = name + length + 1;
                    DWORD short_length = 0;

                    while (14 + length + 1 + short_length < cb && alias[short_length] != '\0') {
                        short_length++;
                    }
                    q98p_long_text("lkis", label, item, alias, short_length);
                }
            } else {
                probe_end();
            }
            in += cb;
            item++;
        }
        at += 2 + list;
    }
    if ((flags & 2) && at + 28 <= size) {
        DWORD info = q98p_get32(data + at);
        DWORD local = q98p_get32(data + at + 16);

        if (local != 0 && at + local < size) {
            const char *path = (const char *) data + at + local;
            DWORD length = 0;

            while (at + local + length < size && path[length] != '\0') {
                length++;
            }
            q98p_long_text("lkl", label, 0, path, length);
        }
        at += info;
    }
    for (index = 0; index < 5; index++) {
        DWORD count;

        if ((flags & (4UL << index)) == 0) {
            continue;
        }
        if (at + 2 > size) {
            break;
        }
        count = q98p_get16(data + at);
        if (at + 2 + count > size) {
            break;
        }
        q98p_long_text("lks", label, index, (const char *) data + at + 2, count);
        at += 2 + count;
    }
    probe_start("lke");
    probe_short_text("c", label);
    probe_u32("rest", at <= size ? size - at : 0);
    probe_end();
}

/*
 * The group's folder now: each file with its size and attributes, and each
 * shortcut not seen before read in full.
 */
static void q98p_folder(const char *c)
{
    HANDLE search;
    DWORD count = 0;
    DWORD fresh = 0;
    char pattern[MAX_PATH];
    static char names[16][Q98P_TEXT];
    DWORD index;

    q98p_join(pattern, q98p_group_dir, "*.*");
    search = FindFirstFileA(pattern, &q98p_find);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (q98p_dots(q98p_find.cFileName)) {
                continue;
            }
            probe_start("gf");
            probe_str("c", c);
            probe_short_text("n", q98p_find.cFileName);
            probe_u32("sz", q98p_find.nFileSizeLow);
            probe_hex("a", q98p_find.dwFileAttributes);
            probe_end();
            if (!q98p_known_has(q98p_find.cFileName) && fresh < 16) {
                q98p_copy(names[fresh], q98p_find.cFileName, Q98P_TEXT);
                fresh++;
            }
            count++;
        } while (FindNextFileA(search, &q98p_find));
        FindClose(search);
    }
    probe_start("grp");
    probe_str("c", c);
    probe_u32("there", (DWORD) q98p_exists(q98p_group_dir));
    probe_u32("n", count);
    probe_u32("new", fresh);
    probe_end();
    for (index = 0; index < fresh; index++) {
        DWORD size;

        q98p_join(q98p_path, q98p_group_dir, names[index]);
        size = q98p_read_file(q98p_path, q98p_data, sizeof(q98p_data));
        q98p_link_parts(names[index], q98p_data, size);
        q98p_dump(names[index], q98p_data, size);
        if (q98p_known_count < 32) {
            q98p_copy(q98p_known[q98p_known_count], names[index], Q98P_TEXT);
            q98p_known_count++;
        }
    }
}

/* Waits for @p name to come into the group's folder (or go, with @p gone), 2 s at most. */
static void q98p_wait_file(const char *c, const char *name, int gone)
{
    DWORD start = GetTickCount();
    int there;

    q98p_join(q98p_path, q98p_group_dir, name);
    there = q98p_exists(q98p_path);
    while (there == gone && GetTickCount() - start < Q98P_LINK_MS) {
        q98p_pump(50);
        there = q98p_exists(q98p_path);
    }
    probe_start("pxw");
    probe_str("c", c);
    probe_u32("there", (DWORD) there);
    probe_u32("t", q98p_tenths(GetTickCount() - start));
    probe_end();
}

/*
 * C:\RECYCLED's attributes and INFO's size and record count, so that a command
 * which removes something shows whether it went into the Recycle Bin.
 */
static void q98p_bin_line(const char *c)
{
    DWORD size;

    size = q98p_read_file("C:\\RECYCLED\\INFO", q98p_data, sizeof(q98p_data));
    probe_start("bin");
    probe_str("c", c);
    probe_hex("at", GetFileAttributesA("C:\\RECYCLED"));
    probe_u32("sz", size);
    probe_u32("n", size >= 20 ? (size - 20) / 280 : 0);
    probe_end();
}

/* The folder window titled @p title, if one is there (shown or not). */
static void q98p_window_line(const char *c, const char *title, int close)
{
    HWND window = FindWindowA("CabinetWClass", title);
    RECT rect;
    DWORD start;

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
        probe_rect("rc", &rect);
    }
    probe_end();
    if (window != NULL && close) {
        PostMessageA(window, WM_CLOSE, 0, 0);
        start = GetTickCount();
        while (IsWindow(window) && GetTickCount() - start < 1000) {
            q98p_pump(50);
        }
        probe_start("gwc");
        probe_str("c", c);
        probe_u32("left", (DWORD) (IsWindow(window) != 0));
        probe_end();
    }
}

/* ---- the entries ------------------------------------------------------------------------ */

static int q98p_marker(void)
{
    if (q98p_exists(Q98P_MARKER)) {
        return 1;
    }
    /* Not the copy made for Explorer: the reference itself stays as it is. */
    probe_start("skip|nocopyb");
    probe_end();
    return 0;
}

static void q98p_group_paths(const char *group)
{
    q98p_join(q98p_group_dir, Q98P_PROGRAMS, group);
    q98p_known_count = 0;
}

/* Removes whatever DeleteGroup left of a group; answers 1 when nothing is left. */
static int q98p_group_gone(const char *c)
{
    DWORD removed = 0;
    int gone;

    if (q98p_exists(q98p_group_dir)) {
        removed = q98p_remove_tree(q98p_group_dir, 0);
    }
    gone = !q98p_exists(q98p_group_dir);
    probe_start("gone");
    probe_str("c", c);
    probe_u32("removed", removed);
    probe_u32("gone", (DWORD) gone);
    probe_end();
    probe_check(gone, "group_removed");
    return gone;
}

static void q98p_pm2(void)
{
    int restored = 1;

    q98p_group_paths(Q98P_GROUP);
    q98p_tmp_made = !q98p_exists(Q98P_TMP);
    CreateDirectoryA(Q98P_TMP, NULL);
    q98p_remove_tree(Q98P_WORK, 0);
    CreateDirectoryA(Q98P_WORK, NULL);
    CreateDirectoryA(Q98P_LONG_DIR, NULL);
    probe_start("setup");
    probe_u32("doc", (DWORD) q98p_write_text(Q98P_WORK "\\Q98P.TXT", "Q98 document\r\n"));
    probe_u32("long", (DWORD) q98p_write_text(Q98P_LONG_FILE, "Q98 long target\r\n"));
    probe_u32("group", (DWORD) q98p_exists(q98p_group_dir));
    probe_end();
    if (q98p_exists(q98p_group_dir)) {
        /* A group this program did not make is never touched. */
        probe_start("skip");
        probe_str("group", "there");
        probe_end();
    } else if (q98p_open()) {
        q98p_bin_line("pre");
        probe_phase("request");
        q98p_request("groups", "Groups");
        q98p_request("acc", "Accessories");

        probe_phase("create");
        q98p_execute("cg", "[CreateGroup(" Q98P_GROUP ")]");
        q98p_window_line("cg", Q98P_GROUP, 1);
        q98p_folder("cg");
        q98p_execute("cg2", "[CreateGroup(" Q98P_GROUP ")]");
        q98p_window_line("cg2", Q98P_GROUP, 1);
        q98p_folder("cg2");

        probe_phase("additem");
        if (q98p_execute("every", "[AddItem(C:\\WINDOWS\\NOTEPAD.EXE " Q98P_WORK
                                  "\\Q98P.TXT,Q98 Every,C:\\WINDOWS\\SYSTEM\\SHELL32.DLL,3,40,"
                                  "50," Q98P_WORK ",1601,1,1)]") == 0) {
            /* Refused whole: once more without the tenth, fSeparateMemSpace. */
            q98p_execute("every9", "[AddItem(C:\\WINDOWS\\NOTEPAD.EXE " Q98P_WORK
                                   "\\Q98P.TXT,Q98 Every,C:\\WINDOWS\\SYSTEM\\SHELL32.DLL,3,40,"
                                   "50," Q98P_WORK ",1601,1)]");
        }
        q98p_wait_file("every", "Q98 Every.lnk", 0);
        q98p_folder("every");
        q98p_execute("long", "[AddItem(\"" Q98P_LONG_FILE "\",Q98 Long)]");
        q98p_wait_file("long", "Q98 Long.lnk", 0);
        q98p_folder("long");
        if (!q98p_too_late("long2")) {
            q98p_execute("long2", "[AddItem(" Q98P_LONG_FILE ",Q98 Long2)]");
            q98p_wait_file("long2", "Q98 Long2.lnk", 0);
            q98p_folder("long2");
        }
        q98p_request("group", Q98P_GROUP);

        if (!q98p_too_late("items")) {
            probe_phase("items");
            q98p_execute("del", "[DeleteItem(Q98 Every)]");
            q98p_wait_file("del", "Q98 Every.lnk", 1);
            q98p_folder("del");
            q98p_bin_line("del");
            q98p_execute("swap", "[AddItem(C:\\WINDOWS\\NOTEPAD.EXE,Q98 Swap)]");
            q98p_wait_file("swap", "Q98 Swap.lnk", 0);
            q98p_execute("repl", "[ReplaceItem(Q98 Swap)]");
            q98p_wait_file("repl", "Q98 Swap.lnk", 1);
            q98p_folder("repl");
            q98p_bin_line("repl");
            q98p_execute("calc", "[AddItem(C:\\WINDOWS\\CALC.EXE,Q98 Calc)]");
            q98p_wait_file("calc", "Q98 Calc.lnk", 0);
            q98p_folder("calc");
        }
        if (!q98p_too_late("other")) {
            probe_phase("other");
            q98p_execute("reload", "[Reload(" Q98P_GROUP ")]");
            q98p_window_line("reload", Q98P_GROUP, 1);
            q98p_execute("nosuch", "[Q98NoSuch(1)]");
            q98p_request("group2", Q98P_GROUP);
        }

        probe_phase("delete");
        q98p_execute("dg", "[DeleteGroup(" Q98P_GROUP ")]");
        q98p_window_line("dg", Q98P_GROUP, 1);
        q98p_pump(500);
        q98p_folder("dg");
        q98p_bin_line("dg");
        q98p_close();
        restored &= q98p_group_gone("pm2");
    }
    q98p_remove_tree(Q98P_WORK, 0);
    if (q98p_tmp_made) {
        RemoveDirectoryA(Q98P_TMP);
    }
    restored &= !q98p_exists(Q98P_WORK);
    probe_start("end");
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

/* ShowGroup with each show command: the window it brings, then closed. */
static void q98p_pm3(void)
{
    char command[64];
    DWORD index;
    DWORD start;
    int restored = 1;

    q98p_group_paths(Q98P_SHOW_GROUP);
    if (q98p_exists(q98p_group_dir)) {
        probe_start("skip");
        probe_str("group", "there");
        probe_end();
        return;
    }
    if (!q98p_open()) {
        return;
    }
    q98p_execute("cg", "[CreateGroup(" Q98P_SHOW_GROUP ")]");
    q98p_window_line("cg", Q98P_SHOW_GROUP, 1);
    q98p_execute("add", "[AddItem(C:\\WINDOWS\\NOTEPAD.EXE,Q98 Show)]");
    for (index = 0; index < sizeof(q98p_shows) / sizeof(q98p_shows[0]); index++) {
        if (q98p_too_late(q98p_shows[index].tag)) {
            break;
        }
        probe_phase(q98p_shows[index].tag);
        q98p_copy(command, "[ShowGroup(" Q98P_SHOW_GROUP ",0)]", sizeof(command));
        command[q98p_length(command) - 3] = (char) ('0' + q98p_shows[index].command);
        q98p_execute(q98p_shows[index].tag, command);
        /* The window comes a little after the answer. */
        start = GetTickCount();
        while (FindWindowA("CabinetWClass", Q98P_SHOW_GROUP) == NULL &&
               GetTickCount() - start < Q98P_WINDOW_MS) {
            q98p_pump(50);
        }
        q98p_pump(300);
        q98p_window_line(q98p_shows[index].tag, Q98P_SHOW_GROUP, 1);
    }
    q98p_execute("dg", "[DeleteGroup(" Q98P_SHOW_GROUP ")]");
    q98p_window_line("dg", Q98P_SHOW_GROUP, 1);
    q98p_close();
    restored &= q98p_group_gone("pm3");
    probe_start("end");
    probe_u32("restored", (DWORD) restored);
    probe_end();
}

/* Explorer's windows now: the taskbar, the desktop and how many others it shows. */
static DWORD q98p_shell_pid;
static DWORD q98p_shell_windows;

static BOOL CALLBACK q98p_count_one(HWND window, LPARAM parameter)
{
    DWORD pid = 0;

    (void) parameter;
    GetWindowThreadProcessId(window, &pid);
    if (pid == q98p_shell_pid && IsWindowVisible(window)) {
        q98p_shell_windows++;
    }
    return TRUE;
}

static void q98p_shell_line(const char *at)
{
    HWND tray = FindWindowA("Shell_TrayWnd", NULL);
    HWND desktop = FindWindowA("Progman", NULL);

    q98p_shell_windows = 0;
    if (q98p_shell_pid != 0) {
        EnumWindows((WNDENUMPROC) q98p_count_one, 0);
    }
    probe_start("sh");
    probe_str("at", at);
    probe_u32("tray", (DWORD) (tray != NULL));
    probe_u32("tv", (DWORD) (tray != NULL && IsWindowVisible(tray)));
    probe_u32("pm", (DWORD) (desktop != NULL));
    probe_u32("pv", (DWORD) (desktop != NULL && IsWindowVisible(desktop)));
    probe_u32("vis", q98p_shell_windows);
    probe_end();
}

static void q98p_pmx(void)
{
    static const char *const seconds[5] = {"1", "2", "3", "4", "5"};
    HWND tray = FindWindowA("Shell_TrayWnd", NULL);
    DWORD index;

    q98p_shell_pid = 0;
    if (tray != NULL) {
        GetWindowThreadProcessId(tray, &q98p_shell_pid);
    }
    q98p_shell_line("pre");
    if (!q98p_open()) {
        return;
    }
    q98p_execute("exit", "[ExitProgman(1)]");
    q98p_close();
    q98p_shell_line("0");
    for (index = 0; index < 5; index++) {
        q98p_pump(1000);
        q98p_shell_line(seconds[index]);
    }
}

void w95t_entry(void)
{
    char depth[8];
    int pm3;
    int pmx;

    probe_no_fault_box();
    q98p_started = GetTickCount();
    probe_zero(depth, sizeof(depth));
    /* Never one entry inside another, should a shell call start this program again. */
    if (GetEnvironmentVariableA(Q98P_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q98P_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q98P_DEPTH, "1");
    pmx = probe_has_argument(Q98P_PMX_WORD);
    pm3 = !pmx && probe_has_argument(Q98P_PM3_WORD);
    q98p_id = pmx ? Q98P_PMX_ID : pm3 ? Q98P_PM3_ID : Q98P_PM2_ID;
    probe_begin(q98p_id);
    probe_in_init(q98p_id);
    probe_env("start");
    if (FindWindowA("Shell_TrayWnd", NULL) == NULL) {
        /* Program Manager would carry out every command, ExitProgman ending Windows. */
        probe_start("tray");
        probe_str("found", "absent");
        probe_end();
    } else if (q98p_marker() && q98p_bind()) {
        if (pmx) {
            q98p_pmx();
        } else if (pm3) {
            q98p_pm3();
        } else {
            q98p_pm2();
        }
    }
    probe_env("end");
    probe_finish();
}
