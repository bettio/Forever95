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
 * The registry calls Q42SYS left open: what an HKEY is, the limits, and the
 * calls a registry needs past creating, reading and enumerating values.
 *
 * A console program with no window. Everything it writes is under
 * HKEY_CURRENT_USER\Software\W95T\Q58, deleted first and last with a walk of
 * its own. Every answer is printed with the last error the call left, after
 * the error was set to 0xF00D. Handle values are printed raw ("h="), for a
 * test to mask, beside flags that say what they mean. The cases that may
 * leave a process's keys broken run in children of their own (the program
 * started again with /case N, Q17BAD's way), whose exit codes the parent
 * records; each works on a key nobody else opens.
 *
 *   - reopen: one key opened seven ways, whether each open gives the first
 *     one's value, then each closed in turn while the first is used; opens
 *     of HKEY_CURRENT_USER itself; children 1 (closes counted against
 *     opens) and 2 (NULL and unknown roots);
 *   - handles: four keys opened in a row (values, steps), closed and opened
 *     again (which values come back); child 3 (CloseHandle on an HKEY);
 *   - alias: HKEY_CLASSES_ROOT against HKLM\SOFTWARE\Classes, HKEY_CURRENT_USER
 *     against HKEY_USERS\.Default, and HKEY_CURRENT_CONFIG and HKEY_DYN_DATA
 *     one level deep;
 *   - limits: child 4, value sizes around 16300 and 64 KiB, the total per
 *     key, value and key names of 255, 256 and 260 characters, a path 20
 *     keys deep and one 327 characters long, NULL against empty value names,
 *     a query with neither data nor size, RegSetValueA's types and lengths;
 *   - enumkey: RegEnumKeyExA's order, short buffers, classes and times, and
 *     RegEnumKeyA;
 *   - flush: RegFlushKey on a key, the roots and a closed key;
 *   - notify: RegNotifyChangeKeyValue, only asynchronous with an event, and
 *     the event looked at without waiting;
 *   - misc: big-endian, multi-string and expandable values read back, an
 *     empty REG_SZ, sizes without data, RegQueryMultipleValuesA, the default
 *     value deleted;
 *   - process: children 5 (the parent's HKEY used in another process) and 6
 *     (keys left open at a process's end).
 *
 * RegNotifyChangeKeyValue and RegQueryMultipleValuesA are taken by
 * GetProcAddress: VC2's ADVAPI32.LIB lacks the second, and the first would
 * stop the probe from loading on a system without it.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"

/* VC2's WINREG.H predates the two Windows 95 roots and VALENT. */
#define Q58_HKCC ((HKEY) 0x80000005)
#define Q58_HKDD ((HKEY) 0x80000006)

typedef struct Q58Valent
{
    LPSTR ve_valuename;
    DWORD ve_valuelen;
    DWORD ve_valueptr;
    DWORD ve_type;
} Q58Valent;

typedef LONG(WINAPI *Q58Multiple)(HKEY key, Q58Valent *list, DWORD count, LPSTR buffer,
                                  LPDWORD total);
typedef LONG(WINAPI *Q58Notify)(HKEY key, BOOL subtree, DWORD filter, HANDLE event,
                                BOOL asynchronous);

#define Q58_ID "Q58REG"
#define Q58_PARENT "Software\\W95T"
#define Q58_KEY "Software\\W95T\\Q58"
#define Q58_SENTINEL 0xF00D
#define Q58_WAIT_MS 5000
#define Q58_BIG (66 * 1024)
#define Q58_TEXT 300
#define Q58_PATH 400
#define Q58_WIPE_DEPTH 40
#define Q58_WIPE_ROUNDS 64

static HKEY q58_key;
static BYTE q58_big[Q58_BIG];
static BYTE q58_back[Q58_BIG + 4];
static char q58_text[Q58_TEXT];
static char q58_path[Q58_PATH];

/* ---- helpers --------------------------------------------------------------- */

static void q58_answer(const char *name, long result, DWORD error)
{
    probe_start("ans");
    probe_str("f", name);
    probe_s32("r", result);
    probe_u32("err", error);
    probe_end();
}

/* Call, read the last error, then print: the error belongs to the call. */
#define Q58_CALL(name, expression)                                                                \
    do {                                                                                          \
        long q58_r;                                                                               \
        DWORD q58_e;                                                                              \
        SetLastError(Q58_SENTINEL);                                                               \
        q58_r = (long) (expression);                                                              \
        q58_e = GetLastError();                                                                   \
        q58_answer((name), q58_r, q58_e);                                                         \
    } while (0)

static void q58_key_line(const char *name, long answer, DWORD error, HKEY key, HKEY first)
{
    probe_start("open");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_hex("h", (DWORD) key);
    probe_str("same", key == first ? "yes" : "no");
    probe_end();
}

/* An open, its answer and the value it gave, and whether that is @p first. */
#define Q58_OPEN(name, key, first, expression)                                                    \
    do {                                                                                          \
        long q58_r;                                                                               \
        DWORD q58_e;                                                                              \
        (key) = NULL;                                                                             \
        SetLastError(Q58_SENTINEL);                                                               \
        q58_r = (long) (expression);                                                              \
        q58_e = GetLastError();                                                                   \
        q58_key_line((name), q58_r, q58_e, (key), (first));                                       \
    } while (0)

/* A key the probe needed could not be made: the lines that depend on it are missing. */
static void q58_no_key(const char *name)
{
    probe_start("nokey");
    probe_str("f", name);
    probe_end();
}

static int q58_predefined(HKEY key)
{
    return (DWORD) key >= 0x80000000 && (DWORD) key <= 0x800000FF;
}

/* Closes what an open gave, unless it is a root, which closing could break. */
static void q58_close_opened(const char *name, HKEY key)
{
    if (key == NULL) {
        return;
    }
    if (q58_predefined(key)) {
        probe_start("close");
        probe_str("f", name);
        probe_str("skip", "root");
        probe_end();
        return;
    }
    Q58_CALL(name, RegCloseKey(key));
}

static const char *q58_kind(HKEY key)
{
    DWORD value = (DWORD) key;

    if (value < 0x10000) {
        return "small";
    }
    if (value >= 0x80000000) {
        return "high";
    }
    return "mid";
}

static DWORD q58_le32(const BYTE *bytes)
{
    return ((DWORD) bytes[0]) | ((DWORD) bytes[1] << 8) | ((DWORD) bytes[2] << 16) |
           ((DWORD) bytes[3] << 24);
}

static LONG q58_set_sz(HKEY key, const char *name, const char *text)
{
    return RegSetValueExA(key, name, 0, REG_SZ, (const BYTE *) text, (DWORD) lstrlenA(text) + 1);
}

/* @p count letters, then a NUL; the length. */
static DWORD q58_fill(char *text, char letter, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        text[index] = letter;
    }
    text[count] = '\0';
    return count;
}

/* A path of @p levels names of @p width: a letter, two digits, then x. */
static DWORD q58_deep(char *text, DWORD levels, DWORD width, char letter)
{
    DWORD at = 0;
    DWORD level;
    DWORD index;

    for (level = 1; level <= levels; level++) {
        if (level > 1) {
            text[at++] = '\\';
        }
        text[at++] = letter;
        text[at++] = (char) ('0' + level / 10);
        text[at++] = (char) ('0' + level % 10);
        for (index = 3; index < width; index++) {
            text[at++] = 'x';
        }
    }
    text[at] = '\0';
    return at;
}

/*
 * Deletes a key and everything under it, children first. Windows 95's own
 * RegDeleteKeyA deletes a tree, but the probe does not rely on what it
 * measures elsewhere. The bounds keep a key that cannot be deleted from
 * looping.
 */
static LONG q58_wipe(HKEY parent, const char *name, DWORD depth)
{
    HKEY key = NULL;
    char child[Q58_TEXT];
    DWORD round;
    LONG answer;

    if (depth > Q58_WIPE_DEPTH) {
        return -1;
    }
    answer = RegOpenKeyA(parent, name, &key);
    if (answer != ERROR_SUCCESS) {
        return answer;
    }
    for (round = 0; round < Q58_WIPE_ROUNDS; round++) {
        child[0] = '\0';
        if (RegEnumKeyA(key, 0, child, sizeof(child)) != ERROR_SUCCESS) {
            break;
        }
        if (q58_wipe(key, child, depth + 1) != ERROR_SUCCESS) {
            break;
        }
    }
    RegCloseKey(key);
    return RegDeleteKeyA(parent, name);
}

static void q58_info(const char *name, HKEY key)
{
    DWORD subkeys = 0xFFFF;
    DWORD longest_subkey = 0xFFFF;
    DWORD longest_class = 0xFFFF;
    DWORD values = 0xFFFF;
    DWORD longest_name = 0xFFFF;
    DWORD longest_data = 0xFFFF;
    LONG answer;
    DWORD error;

    SetLastError(Q58_SENTINEL);
    answer = RegQueryInfoKeyA(key, NULL, NULL, NULL, &subkeys, &longest_subkey, &longest_class,
                              &values, &longest_name, &longest_data, NULL, NULL);
    error = GetLastError();
    probe_start("info");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_u32("sub", subkeys);
    probe_u32("val", values);
    probe_end();
    probe_start("info2");
    probe_str("f", name);
    probe_u32("msub", longest_subkey);
    probe_u32("mcls", longest_class);
    probe_u32("mname", longest_name);
    probe_u32("mdata", longest_data);
    probe_end();
}

/* A value read with RegQueryValueExA into @p capacity bytes (0: no buffer). */
static void q58_query(const char *name, HKEY key, const char *value, DWORD capacity)
{
    DWORD type = 0xFFFF;
    DWORD size = capacity;
    DWORD index;
    LONG answer;
    DWORD error;

    for (index = 0; index < 64; index++) {
        q58_back[index] = 0xEE;
    }
    q58_back[64] = 0;
    SetLastError(Q58_SENTINEL);
    answer = RegQueryValueExA(key, (LPSTR) value, NULL, &type, capacity != 0 ? q58_back : NULL,
                              &size);
    error = GetLastError();
    probe_start("query");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_u32("type", type);
    probe_u32("size", size);
    probe_end();
    if (answer == ERROR_SUCCESS && capacity != 0) {
        probe_start("qdata");
        probe_str("f", name);
        probe_hex("b0", q58_le32(q58_back));
        if (type == REG_SZ || type == REG_EXPAND_SZ) {
            probe_str("s", (const char *) q58_back);
        } else {
            probe_hex("b4", q58_le32(q58_back + 4));
        }
        probe_end();
    }
}

/* A value read with the Windows 3.1 call RegQueryValueA. */
static void q58_query_old(const char *name, HKEY key, const char *subkey)
{
    char text[40];
    LONG size = sizeof(text) - 1;
    LONG answer;
    DWORD error;

    q58_fill(text, '#', sizeof(text) - 1);
    SetLastError(Q58_SENTINEL);
    answer = RegQueryValueA(key, subkey, text, &size);
    error = GetLastError();
    probe_start("queryold");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_s32("size", size);
    probe_str("s", text[0] != '\0' ? text : "-");
    probe_end();
}

/* The first @p count subkeys' names, with RegEnumKeyA. */
static void q58_names(const char *name, HKEY key, DWORD count)
{
    DWORD index;
    LONG answer;

    for (index = 0; index < count; index++) {
        q58_text[0] = '\0';
        answer = RegEnumKeyA(key, index, q58_text, Q58_TEXT);
        probe_start("sub");
        probe_str("f", name);
        probe_u32("i", index);
        probe_s32("r", answer);
        probe_str("n", q58_text[0] != '\0' ? q58_text : "-");
        probe_end();
        if (answer != ERROR_SUCCESS) {
            break;
        }
    }
}

/* Close one key, then write through another. */
static void q58_close_use(const char *name, HKEY closing, HKEY user)
{
    LONG answer;
    DWORD error;
    LONG used;
    DWORD used_error;

    SetLastError(Q58_SENTINEL);
    answer = RegCloseKey(closing);
    error = GetLastError();
    SetLastError(Q58_SENTINEL);
    used = q58_set_sz(user, "u", "1");
    used_error = GetLastError();
    probe_start("closeuse");
    probe_str("f", name);
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_s32("use", used);
    probe_u32("uerr", used_error);
    probe_end();
}

/* ---- children ---------------------------------------------------------------- */

/* Found 5 of the architecture notes: closes counted against opens. */
static void q58_child_closes(void)
{
    HKEY first;
    HKEY second;
    HKEY third;
    HKEY again;
    DWORD disposition = 0;
    DWORD round;

    Q58_OPEN("createex", first, NULL,
             RegCreateKeyExA(HKEY_CURRENT_USER, Q58_KEY "\\c1", 0, "", REG_OPTION_NON_VOLATILE,
                             KEY_ALL_ACCESS, NULL, &first, &disposition));
    Q58_OPEN("openex", second, first,
             RegOpenKeyExA(HKEY_CURRENT_USER, Q58_KEY "\\c1", 0, KEY_ALL_ACCESS, &second));
    Q58_OPEN("open", third, first, RegOpenKeyA(HKEY_CURRENT_USER, Q58_KEY "\\c1", &third));
    for (round = 1; round <= 5; round++) {
        probe_start("round");
        probe_u32("n", round);
        probe_end();
        q58_close_use("first", first, first);
    }
    Q58_CALL("close_second", RegCloseKey(second));
    Q58_CALL("close_third", RegCloseKey(third));
    Q58_OPEN("again", again, first, RegOpenKeyA(HKEY_CURRENT_USER, Q58_KEY "\\c1", &again));
    Q58_CALL("use_again", q58_set_sz(again, "u", "2"));
    Q58_CALL("close_again", RegCloseKey(again));
}

/*
 * NULL and roots Windows 95 lacks. No root is closed: Windows 95 may keep one
 * table of keys for every process, and should closing a root reach past this
 * one, every program after it in the run would lose the root's keys.
 */
static void q58_child_roots(void)
{
    HKEY key;

    Q58_OPEN("hkcu_sw", key, NULL, RegOpenKeyA(HKEY_CURRENT_USER, "Software", &key));
    q58_close_opened("close_sw", key);
    Q58_OPEN("hkcr_txt", key, NULL, RegOpenKeyA(HKEY_CLASSES_ROOT, ".txt", &key));
    q58_close_opened("close_txt", key);
    Q58_CALL("close_null", RegCloseKey(NULL));
    Q58_CALL("flush_null", RegFlushKey(NULL));
    Q58_CALL("close_8007", RegCloseKey((HKEY) 0x80000007));
    Q58_OPEN("open_8007", key, (HKEY) 0x80000007, RegOpenKeyA((HKEY) 0x80000007, NULL, &key));
    q58_close_opened("close_o8007", key);
    Q58_OPEN("open_pd", key, HKEY_PERFORMANCE_DATA,
             RegOpenKeyA(HKEY_PERFORMANCE_DATA, NULL, &key));
    q58_close_opened("close_pd", key);
}

/* CloseHandle on an HKEY, unless the value is one of the standard handles. */
static void q58_child_handle(void)
{
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    HANDLE error = GetStdHandle(STD_ERROR_HANDLE);
    HKEY key;
    int clash;

    Q58_OPEN("c3", key, NULL, RegCreateKeyA(HKEY_CURRENT_USER, Q58_KEY "\\c3", &key));
    clash = (HANDLE) key == input || (HANDLE) key == output || (HANDLE) key == error;
    probe_start("std");
    probe_hex("in", (DWORD) input);
    probe_hex("out", (DWORD) output);
    probe_hex("err", (DWORD) error);
    probe_str("kind", q58_kind(key));
    probe_str("clash", clash ? "yes" : "no");
    probe_end();
    if (key != NULL && !clash) {
        Q58_CALL("closehandle", CloseHandle((HANDLE) key));
        Q58_CALL("use", q58_set_sz(key, "u", "1"));
        Q58_CALL("regclose", RegCloseKey(key));
        Q58_CALL("regclose2", RegCloseKey(key));
    }
    Q58_OPEN("after_cu", key, NULL, RegOpenKeyA(HKEY_CURRENT_USER, "Software", &key));
    q58_close_opened("close_sw", key);
}

static void q58_limit_data(HKEY base)
{
    static const DWORD sizes[7] = {1024, 16300, 16301, 16384, 65535, 65536, 65537};
    DWORD which;

    for (which = 0; which < 7; which++) {
        char name[3];
        HKEY key = NULL;
        LONG answer;
        DWORD error;
        LONG sized;
        DWORD size = 0;
        LONG read;
        DWORD read_size = Q58_BIG;
        DWORD type = 0xFFFF;
        DWORD index;
        DWORD match = 0;

        name[0] = 's';
        name[1] = (char) ('0' + which);
        name[2] = '\0';
        if (RegCreateKeyA(base, name, &key) != ERROR_SUCCESS) {
            q58_no_key("data_key");
            continue;
        }
        SetLastError(Q58_SENTINEL);
        answer = RegSetValueExA(key, "b", 0, REG_BINARY, q58_big, sizes[which]);
        error = GetLastError();
        sized = RegQueryValueExA(key, "b", NULL, &type, NULL, &size);
        probe_zero(q58_back, Q58_BIG);
        read = RegQueryValueExA(key, "b", NULL, &type, q58_back, &read_size);
        if (read == ERROR_SUCCESS && read_size <= Q58_BIG) {
            match = 1;
            for (index = 0; index < read_size; index++) {
                if (q58_back[index] != q58_big[index]) {
                    match = 0;
                    break;
                }
            }
        }
        probe_start("data");
        probe_u32("n", sizes[which]);
        probe_s32("r", answer);
        probe_u32("err", error);
        probe_s32("qr", sized);
        probe_u32("qsize", size);
        probe_s32("rr", read);
        probe_u32("rsize", read_size);
        probe_u32("match", match);
        probe_end();
        RegCloseKey(key);
        Q58_CALL("data_wipe", q58_wipe(base, name, 0));
    }
}

static void q58_limit_total(HKEY base)
{
    HKEY key = NULL;
    DWORD count;
    LONG answer = ERROR_SUCCESS;
    DWORD error = 0;
    char name[3];

    if (RegCreateKeyA(base, "tot", &key) != ERROR_SUCCESS) {
        q58_no_key("total_key");
        return;
    }
    name[0] = 'v';
    name[2] = '\0';
    for (count = 0; count < 8; count++) {
        name[1] = (char) ('0' + count);
        SetLastError(Q58_SENTINEL);
        answer = RegSetValueExA(key, name, 0, REG_BINARY, q58_big, 16000);
        error = GetLastError();
        if (answer != ERROR_SUCCESS) {
            break;
        }
    }
    probe_start("total");
    probe_u32("each", 16000);
    probe_u32("ok", count);
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_end();
    q58_info("tot", key);
    RegCloseKey(key);
    Q58_CALL("total_wipe", q58_wipe(base, "tot", 0));
}

static void q58_limit_names(HKEY base)
{
    static const DWORD lengths[3] = {255, 256, 260};
    DWORD which;

    for (which = 0; which < 3; which++) {
        char name[3];
        HKEY key = NULL;
        LONG answer;
        DWORD error;
        LONG queried;
        LONG listed;
        DWORD size = 0;
        DWORD listed_size = Q58_PATH;
        DWORD type = 0xFFFF;

        name[0] = 'n';
        name[1] = (char) ('0' + which);
        name[2] = '\0';
        if (RegCreateKeyA(base, name, &key) != ERROR_SUCCESS) {
            q58_no_key("vname_key");
            continue;
        }
        q58_fill(q58_text, 'v', lengths[which]);
        SetLastError(Q58_SENTINEL);
        answer = RegSetValueExA(key, q58_text, 0, REG_SZ, (const BYTE *) "x", 2);
        error = GetLastError();
        queried = RegQueryValueExA(key, q58_text, NULL, &type, NULL, &size);
        q58_path[0] = '\0';
        listed = RegEnumValueA(key, 0, q58_path, &listed_size, NULL, NULL, NULL, NULL);
        probe_start("vname");
        probe_u32("n", lengths[which]);
        probe_s32("r", answer);
        probe_u32("err", error);
        probe_s32("qr", queried);
        probe_s32("er", listed);
        probe_u32("elen", listed_size);
        probe_u32("slen", (DWORD) lstrlenA(q58_path));
        probe_end();
        RegCloseKey(key);
        Q58_CALL("vname_wipe", q58_wipe(base, name, 0));
    }
    for (which = 0; which < 3; which++) {
        HKEY key = NULL;
        HKEY opened = NULL;
        DWORD disposition = 0;
        LONG answer;
        DWORD error;
        LONG reopened;
        LONG listed;
        LONG wiped = -1;

        q58_fill(q58_text, 'k', lengths[which]);
        SetLastError(Q58_SENTINEL);
        answer = RegCreateKeyExA(base, q58_text, 0, "", REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS,
                                 NULL, &key, &disposition);
        error = GetLastError();
        if (answer == ERROR_SUCCESS) {
            RegCloseKey(key);
        }
        reopened = RegOpenKeyA(base, q58_text, &opened);
        if (reopened == ERROR_SUCCESS) {
            RegCloseKey(opened);
        }
        q58_path[0] = '\0';
        listed = RegEnumKeyA(base, 0, q58_path, Q58_PATH);
        if (listed == ERROR_SUCCESS) {
            wiped = q58_wipe(base, q58_path, 0);
        }
        probe_start("kname");
        probe_u32("n", lengths[which]);
        probe_s32("r", answer);
        probe_u32("err", error);
        probe_u32("disp", disposition);
        probe_s32("or", reopened);
        probe_s32("er", listed);
        probe_u32("elen", (DWORD) lstrlenA(q58_path));
        probe_s32("wr", wiped);
        probe_end();
    }
}

static void q58_limit_path(HKEY base, DWORD levels, DWORD width, char letter)
{
    HKEY key = NULL;
    HKEY opened = NULL;
    DWORD disposition = 0;
    DWORD length;
    LONG answer;
    DWORD error;
    LONG reopened;
    LONG wiped;

    length = q58_deep(q58_path, levels, width, letter);
    SetLastError(Q58_SENTINEL);
    answer = RegCreateKeyExA(base, q58_path, 0, "", REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, NULL,
                             &key, &disposition);
    error = GetLastError();
    if (answer == ERROR_SUCCESS) {
        RegCloseKey(key);
    }
    reopened = RegOpenKeyA(base, q58_path, &opened);
    if (reopened == ERROR_SUCCESS) {
        RegCloseKey(opened);
    }
    q58_deep(q58_text, 1, width, letter);
    wiped = q58_wipe(base, q58_text, 0);
    probe_start("deep");
    probe_u32("lv", levels);
    probe_u32("len", length);
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_s32("or", reopened);
    probe_s32("wr", wiped);
    probe_end();
}

static void q58_limit_null_name(HKEY base)
{
    HKEY key = NULL;
    DWORD index;
    DWORD bin_type = 0xFFFF;
    LONG bin_answer;
    DWORD bin_error;

    if (RegCreateKeyA(base, "nm", &key) != ERROR_SUCCESS) {
        q58_no_key("nm_key");
        return;
    }
    Q58_CALL("set_null", RegSetValueExA(key, NULL, 0, REG_SZ, (const BYTE *) "a", 2));
    q58_query("q_empty", key, "", 16);
    Q58_CALL("set_empty", RegSetValueExA(key, "", 0, REG_SZ, (const BYTE *) "b", 2));
    q58_query("q_null", key, NULL, 16);
    q58_info("nm", key);
    for (index = 0; index < 3; index++) {
        DWORD name_size = Q58_TEXT;
        DWORD type = 0xFFFF;
        LONG answer;

        q58_text[0] = '\0';
        answer = RegEnumValueA(key, index, q58_text, &name_size, NULL, &type, NULL, NULL);
        probe_start("ev");
        probe_u32("i", index);
        probe_s32("r", answer);
        probe_str("n", q58_text[0] != '\0' ? q58_text : "-");
        probe_u32("nlen", name_size);
        probe_u32("type", type);
        probe_end();
        if (answer != ERROR_SUCCESS) {
            break;
        }
    }
    /* Neither data nor size: only whether the value is there and its type. */
    Q58_CALL("set_bin", RegSetValueExA(key, "bin", 0, REG_BINARY, (const BYTE *) "xyzzy", 5));
    SetLastError(Q58_SENTINEL);
    bin_answer = RegQueryValueExA(key, "bin", NULL, &bin_type, NULL, NULL);
    bin_error = GetLastError();
    probe_start("qnull");
    probe_s32("r", bin_answer);
    probe_u32("err", bin_error);
    probe_u32("type", bin_type);
    probe_end();
    RegCloseKey(key);
}

static void q58_limit_old_set(HKEY base)
{
    Q58_CALL("sv_binary", RegSetValueA(base, NULL, REG_BINARY, "x", 1));
    Q58_CALL("sv_dword", RegSetValueA(base, NULL, REG_DWORD, "xyzw", 4));
    Q58_CALL("sv_sz", RegSetValueA(base, "sv", REG_SZ, "abc", 3));
    q58_query_old("qv_sv", base, "sv");
    Q58_CALL("sv_sz0", RegSetValueA(base, "sv0", REG_SZ, "abc", 0));
    q58_query_old("qv_sv0", base, "sv0");
    Q58_CALL("sv_sz1", RegSetValueA(base, "sv1", REG_SZ, "abc", 1));
    q58_query_old("qv_sv1", base, "sv1");
    q58_query_old("qv_base", base, NULL);
}

static void q58_child_limits(void)
{
    HKEY base;

    Q58_OPEN("lim", base, NULL, RegCreateKeyA(HKEY_CURRENT_USER, Q58_KEY "\\lim", &base));
    if (base == NULL) {
        return;
    }
    q58_limit_data(base);
    q58_limit_total(base);
    q58_limit_names(base);
    q58_limit_path(base, 20, 3, 'd');
    q58_limit_path(base, 8, 40, 'p');
    q58_limit_null_name(base);
    q58_limit_old_set(base);
    RegCloseKey(base);
}

/* The parent's HKEY value used here before this process opens anything. */
static void q58_child_foreign(HKEY parent)
{
    HKEY own;
    DWORD values = 0xFFFF;
    DWORD size = 0;
    LONG answer;
    DWORD error;

    SetLastError(Q58_SENTINEL);
    answer = RegQueryInfoKeyA(parent, NULL, NULL, NULL, NULL, NULL, NULL, &values, NULL, NULL,
                              NULL, NULL);
    error = GetLastError();
    probe_start("foreign");
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_u32("val", values);
    probe_end();
    /* Written only where the parent's three values are, so no other key is touched. */
    if (answer == ERROR_SUCCESS && values == 3 &&
        RegQueryValueExA(parent, "v2", NULL, NULL, NULL, &size) == ERROR_SUCCESS) {
        Q58_CALL("foreign_set", q58_set_sz(parent, "fromchild", "c5"));
    }
    Q58_OPEN("own", own, parent, RegOpenKeyA(HKEY_CURRENT_USER, Q58_KEY "\\x5", &own));
    Q58_CALL("close_own", RegCloseKey(own));
}

/* Two opens left open when the process ends. */
static void q58_child_leak(HKEY parent)
{
    HKEY first;
    HKEY second;

    Q58_OPEN("leak1", first, parent, RegOpenKeyA(HKEY_CURRENT_USER, Q58_KEY "\\x6", &first));
    Q58_OPEN("leak2", second, parent, RegOpenKeyA(HKEY_CURRENT_USER, Q58_KEY "\\x6", &second));
}

static void q58_child(DWORD which, HKEY parent)
{
    probe_start("case");
    probe_u32("n", which);
    probe_end();
    if (which == 1) {
        q58_child_closes();
    } else if (which == 2) {
        q58_child_roots();
    } else if (which == 3) {
        q58_child_handle();
    } else if (which == 4) {
        q58_child_limits();
    } else if (which == 5) {
        q58_child_foreign(parent);
    } else if (which == 6) {
        q58_child_leak(parent);
    }
    probe_start("case_end");
    probe_u32("n", which);
    probe_end();
    probe_exit(0);
}

static void q58_spawn(DWORD which, HKEY parent)
{
    PROCESS_INFORMATION process;
    char arguments[40];
    DWORD length;
    DWORD code = 0xFFFFFFFF;
    DWORD waited;

    lstrcpyA(arguments, "/case ");
    length = probe_format_hex(arguments, 6, which);
    lstrcpyA(arguments + length, " /hkey ");
    probe_format_hex(arguments, length + 7, (DWORD) parent);
    if (!probe_spawn_self(arguments, &process)) {
        probe_start("ended");
        probe_u32("n", which);
        probe_str("spawn", "failed");
        probe_end();
        return;
    }
    waited = WaitForSingleObject(process.hProcess, Q58_WAIT_MS);
    if (waited != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 0xDEADDEAD);
        WaitForSingleObject(process.hProcess, Q58_WAIT_MS);
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    probe_start("ended");
    probe_u32("n", which);
    probe_u32("stopped", waited != WAIT_OBJECT_0);
    probe_hex("code", code);
    probe_end();
}

/* ---- setup ------------------------------------------------------------------- */

static int q58_setup(void)
{
    DWORD disposition = 0;
    DWORD index;
    LONG answer;
    DWORD error;

    probe_phase("setup");
    for (index = 0; index < Q58_BIG; index++) {
        q58_big[index] = (BYTE) (index * 7 + 1);
    }
    Q58_CALL("wipe_old", q58_wipe(HKEY_CURRENT_USER, Q58_KEY, 0));
    SetLastError(Q58_SENTINEL);
    answer = RegCreateKeyExA(HKEY_CURRENT_USER, Q58_KEY, 0, "", REG_OPTION_NON_VOLATILE,
                             KEY_ALL_ACCESS, NULL, &q58_key, &disposition);
    error = GetLastError();
    probe_start("base");
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_u32("disp", disposition);
    probe_hex("h", (DWORD) q58_key);
    probe_str("kind", q58_kind(q58_key));
    probe_end();
    probe_check(answer == ERROR_SUCCESS, "base key");
    return answer == ERROR_SUCCESS;
}

/* ---- reopen ------------------------------------------------------------------ */

static void q58_reopen(void)
{
    HKEY first;
    HKEY openex;
    HKEY readonly;
    HKEY opened;
    HKEY created;
    HKEY relative;
    HKEY relative_created;
    HKEY root1;
    HKEY root2;
    HKEY root3;
    HKEY root4;
    HKEY soft1;
    HKEY soft2;
    DWORD disposition = 0;

    probe_phase("reopen");
    Q58_OPEN("createex", first, NULL,
             RegCreateKeyExA(HKEY_CURRENT_USER, Q58_KEY "\\r", 0, "", REG_OPTION_NON_VOLATILE,
                             KEY_ALL_ACCESS, NULL, &first, &disposition));
    Q58_OPEN("openex", openex, first,
             RegOpenKeyExA(HKEY_CURRENT_USER, Q58_KEY "\\r", 0, KEY_ALL_ACCESS, &openex));
    Q58_OPEN("openex_rd", readonly, first,
             RegOpenKeyExA(HKEY_CURRENT_USER, Q58_KEY "\\r", 0, KEY_READ, &readonly));
    Q58_OPEN("open", opened, first, RegOpenKeyA(HKEY_CURRENT_USER, Q58_KEY "\\r", &opened));
    Q58_OPEN("createex2", created, first,
             RegCreateKeyExA(HKEY_CURRENT_USER, Q58_KEY "\\r", 0, "", REG_OPTION_NON_VOLATILE,
                             KEY_ALL_ACCESS, NULL, &created, &disposition));
    Q58_OPEN("rel_open", relative, first, RegOpenKeyA(q58_key, "r", &relative));
    Q58_OPEN("rel_create", relative_created, first, RegCreateKeyA(q58_key, "r", &relative_created));
    Q58_CALL("write_rd", q58_set_sz(readonly, "w", "rd"));

    /* As many closes as opens, the first last, the first used after each. */
    q58_close_use("rel_create", relative_created, first);
    q58_close_use("rel_open", relative, first);
    q58_close_use("createex2", created, first);
    q58_close_use("open", opened, first);
    q58_close_use("openex_rd", readonly, first);
    q58_close_use("openex", openex, first);
    q58_close_use("createex", first, first);
    q58_close_use("createex_2", first, first);

    Q58_OPEN("cu_null", root1, HKEY_CURRENT_USER, RegOpenKeyA(HKEY_CURRENT_USER, NULL, &root1));
    Q58_OPEN("cu_null2", root2, root1, RegOpenKeyA(HKEY_CURRENT_USER, NULL, &root2));
    Q58_OPEN("cu_empty", root3, HKEY_CURRENT_USER, RegOpenKeyA(HKEY_CURRENT_USER, "", &root3));
    Q58_OPEN("cu_ex", root4, HKEY_CURRENT_USER,
             RegOpenKeyExA(HKEY_CURRENT_USER, NULL, 0, KEY_READ, &root4));
    Q58_OPEN("software", soft1, NULL, RegOpenKeyA(HKEY_CURRENT_USER, "Software", &soft1));
    Q58_OPEN("software2", soft2, soft1, RegOpenKeyA(HKEY_CURRENT_USER, "Software", &soft2));
    q58_close_opened("close_null", root1);
    q58_close_opened("close_null2", root2);
    q58_close_opened("close_empty", root3);
    q58_close_opened("close_ex", root4);
    q58_close_opened("close_sw2", soft2);
    q58_close_opened("close_sw", soft1);

    q58_spawn(1, NULL);
    q58_spawn(2, NULL);
}

/* ---- handles ----------------------------------------------------------------- */

static void q58_handles(void)
{
    HKEY first_round[4];
    HKEY second_round[4];
    char name[3];
    DWORD index;
    DWORD earlier;

    probe_phase("handles");
    name[0] = 'h';
    name[2] = '\0';
    for (index = 0; index < 4; index++) {
        HKEY key = NULL;

        name[1] = (char) ('0' + index);
        if (RegCreateKeyA(q58_key, name, &key) == ERROR_SUCCESS) {
            RegCloseKey(key);
        }
    }
    for (index = 0; index < 4; index++) {
        LONG answer;
        DWORD error;

        name[1] = (char) ('0' + index);
        first_round[index] = NULL;
        SetLastError(Q58_SENTINEL);
        answer = RegOpenKeyA(q58_key, name, &first_round[index]);
        error = GetLastError();
        probe_start("h");
        probe_u32("round", 1);
        probe_u32("i", index);
        probe_s32("r", answer);
        probe_u32("err", error);
        probe_hex("h", (DWORD) first_round[index]);
        probe_s32("d", (long) ((DWORD) first_round[index] -
                                (DWORD) (index == 0 ? q58_key : first_round[index - 1])));
        probe_str("kind", q58_kind(first_round[index]));
        probe_end();
    }
    for (index = 0; index < 4; index++) {
        Q58_CALL("close_h", RegCloseKey(first_round[index]));
    }
    for (index = 4; index-- > 0;) {
        LONG answer;

        name[1] = (char) ('0' + index);
        second_round[index] = NULL;
        answer = RegOpenKeyA(q58_key, name, &second_round[index]);
        probe_start("h");
        probe_u32("round", 2);
        probe_u32("i", index);
        probe_s32("r", answer);
        probe_hex("h", (DWORD) second_round[index]);
        for (earlier = 0; earlier < 4; earlier++) {
            if (first_round[earlier] == second_round[index]) {
                break;
            }
        }
        probe_u32("was", earlier);
        probe_end();
    }
    for (index = 0; index < 4; index++) {
        Q58_CALL("close_h2", RegCloseKey(second_round[index]));
    }
    q58_spawn(3, NULL);
}

/* ---- alias --------------------------------------------------------------------- */

static void q58_alias(void)
{
    char root_text[40];
    char machine_text[40];
    LONG root_size = sizeof(root_text);
    LONG machine_size = sizeof(machine_text);
    LONG root_answer;
    LONG machine_answer = -1;
    HKEY classes;
    HKEY users;
    HKEY fallback;
    HKEY config;

    probe_phase("alias");
    root_text[0] = '\0';
    machine_text[0] = '\0';
    root_answer = RegQueryValueA(HKEY_CLASSES_ROOT, ".txt", root_text, &root_size);
    Q58_OPEN("lm_classes", classes, HKEY_CLASSES_ROOT,
             RegOpenKeyA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Classes", &classes));
    if (classes != NULL) {
        machine_answer = RegQueryValueA(classes, ".txt", machine_text, &machine_size);
    }
    probe_start("txt");
    probe_s32("r1", root_answer);
    probe_s32("s1", root_size);
    probe_s32("r2", machine_answer);
    probe_s32("s2", machine_size);
    probe_str("same", lstrcmpA(root_text, machine_text) == 0 ? "yes" : "no");
    probe_str("v", root_text[0] != '\0' ? root_text : "-");
    probe_end();
    q58_info("hkcr", HKEY_CLASSES_ROOT);
    if (classes != NULL) {
        q58_info("lm_classes", classes);
    }
    q58_close_opened("close_cls", classes);

    Q58_CALL("set_alias", q58_set_sz(q58_key, "alias", "q58"));
    Q58_OPEN("hku_q58", users, q58_key,
             RegOpenKeyExA(HKEY_USERS, ".Default\\" Q58_KEY, 0, KEY_READ, &users));
    if (users != NULL) {
        q58_query("hku_alias", users, "alias", 16);
    }
    q58_close_opened("close_hku", users);
    q58_info("hku", HKEY_USERS);
    q58_names("hku", HKEY_USERS, 4);
    Q58_OPEN("hku_def", fallback, HKEY_CURRENT_USER,
             RegOpenKeyA(HKEY_USERS, ".Default", &fallback));
    q58_info("hkcu", HKEY_CURRENT_USER);
    if (fallback != NULL) {
        q58_info("hku_def", fallback);
    }
    q58_close_opened("close_def", fallback);
    Q58_CALL("del_alias", RegDeleteValueA(q58_key, "alias"));

    q58_info("hkcc", Q58_HKCC);
    q58_names("hkcc", Q58_HKCC, 4);
    Q58_OPEN("hkcc_null", config, Q58_HKCC, RegOpenKeyA(Q58_HKCC, NULL, &config));
    q58_close_opened("close_cc", config);
    q58_info("hkdd", Q58_HKDD);
    q58_names("hkdd", Q58_HKDD, 4);
}

/* ---- limits -------------------------------------------------------------------- */

static void q58_limits(void)
{
    probe_phase("limits");
    q58_spawn(4, NULL);
}

/* ---- enumkey ------------------------------------------------------------------- */

static void q58_enum_ex(HKEY key, DWORD index, DWORD name_capacity, DWORD class_capacity)
{
    char name[40];
    char key_class[40];
    DWORD name_size = name_capacity;
    DWORD class_size = class_capacity;
    FILETIME time;
    LONG answer;
    DWORD error;

    q58_fill(name, '#', sizeof(name) - 1);
    q58_fill(key_class, '#', sizeof(key_class) - 1);
    time.dwLowDateTime = 0xEEEEEEEE;
    time.dwHighDateTime = 0xEEEEEEEE;
    SetLastError(Q58_SENTINEL);
    answer = RegEnumKeyExA(key, index, name, &name_size, NULL, key_class, &class_size, &time);
    error = GetLastError();
    probe_start("ekx");
    probe_u32("i", index);
    probe_u32("cap", name_capacity);
    probe_u32("ccap", class_capacity);
    probe_s32("r", answer);
    probe_u32("err", error);
    probe_str("n", name[0] != '\0' ? name : "-");
    probe_u32("nlen", name_size);
    probe_end();
    probe_start("ekxc");
    probe_u32("i", index);
    probe_str("c", key_class[0] != '\0' ? key_class : "-");
    probe_u32("clen", class_size);
    probe_str("set", time.dwLowDateTime == 0xEEEEEEEE && time.dwHighDateTime == 0xEEEEEEEE
                         ? "no"
                         : (time.dwLowDateTime == 0 && time.dwHighDateTime == 0 ? "zero" : "yes"));
    probe_hex("hi", time.dwHighDateTime);
    probe_hex("lo", time.dwLowDateTime);
    probe_end();
}

static void q58_enumkey(void)
{
    static const char *const names[4] = {"b", "a", "C", "aa"};
    static const char *const labels[4] = {"mk_b", "mk_a", "mk_C", "mk_aa"};
    HKEY base = NULL;
    HKEY classed = NULL;
    DWORD disposition = 0;
    DWORD index;
    DWORD index_aa = 0;
    DWORD with_class = 0;
    char name[40];
    char key_class[40];
    DWORD class_size;
    LONG answer;
    DWORD error;

    probe_phase("enumkey");
    if (RegCreateKeyA(q58_key, "e", &base) != ERROR_SUCCESS) {
        q58_no_key("e_key");
        return;
    }
    for (index = 0; index < 4; index++) {
        HKEY key = NULL;

        Q58_CALL(labels[index], RegCreateKeyA(base, names[index], &key));
        if (key != NULL) {
            RegCloseKey(key);
        }
    }
    Q58_CALL("mk_cls", RegCreateKeyExA(base, "cls", 0, "MyClass", REG_OPTION_NON_VOLATILE,
                                    KEY_ALL_ACCESS, NULL, &classed, &disposition));
    for (index = 0; index < 7; index++) {
        DWORD name_size = sizeof(name);
        DWORD found_class_size = sizeof(key_class);
        FILETIME time;

        name[0] = '\0';
        answer = RegEnumKeyExA(base, index, name, &name_size, NULL, key_class, &found_class_size,
                               &time);
        if (answer != ERROR_SUCCESS) {
            break;
        }
        if (lstrcmpA(name, "aa") == 0) {
            index_aa = index;
        }
        if (lstrcmpA(name, "cls") == 0) {
            with_class = index;
        }
        q58_enum_ex(base, index, sizeof(name), sizeof(key_class));
    }
    q58_enum_ex(base, index, sizeof(name), sizeof(key_class));
    q58_enum_ex(base, index_aa, 2, sizeof(key_class));
    q58_enum_ex(base, index_aa, 3, sizeof(key_class));
    q58_enum_ex(base, 0, 1, sizeof(key_class));
    q58_enum_ex(base, 0, 0, sizeof(key_class));
    q58_enum_ex(base, with_class, sizeof(name), 3);
    q58_enum_ex(base, with_class, sizeof(name), 0);
    for (index = 0; index < 7; index++) {
        q58_fill(name, '#', sizeof(name) - 1);
        answer = RegEnumKeyA(base, index, name, sizeof(name));
        probe_start("ek");
        probe_u32("i", index);
        probe_s32("r", answer);
        probe_str("n", name[0] != '\0' ? name : "-");
        probe_end();
        if (answer != ERROR_SUCCESS) {
            break;
        }
    }
    q58_fill(name, '#', sizeof(name) - 1);
    Q58_CALL("ek_short2", RegEnumKeyA(base, index_aa, name, 2));
    probe_start("ekshort");
    probe_str("n", name[0] != '\0' ? name : "-");
    probe_end();
    q58_fill(name, '#', sizeof(name) - 1);
    Q58_CALL("ek_short1", RegEnumKeyA(base, index_aa, name, 1));
    probe_start("ekshort");
    probe_str("n", name[0] != '\0' ? name : "-");
    probe_end();
    if (classed != NULL) {
        class_size = sizeof(key_class);
        q58_fill(key_class, '#', sizeof(key_class) - 1);
        SetLastError(Q58_SENTINEL);
        answer = RegQueryInfoKeyA(classed, key_class, &class_size, NULL, NULL, NULL, NULL, NULL,
                                  NULL, NULL, NULL, NULL);
        error = GetLastError();
        probe_start("qclass");
        probe_s32("r", answer);
        probe_u32("err", error);
        probe_str("c", key_class[0] != '\0' ? key_class : "-");
        probe_u32("clen", class_size);
        probe_end();
        RegCloseKey(classed);
    }
    q58_info("e", base);
    RegCloseKey(base);
}

/* ---- flush --------------------------------------------------------------------- */

static void q58_flush(void)
{
    HKEY key = NULL;

    probe_phase("flush");
    Q58_CALL("flush_key", RegFlushKey(q58_key));
    Q58_CALL("flush_hkcu", RegFlushKey(HKEY_CURRENT_USER));
    Q58_CALL("flush_hklm", RegFlushKey(HKEY_LOCAL_MACHINE));
    if (RegCreateKeyA(q58_key, "f", &key) == ERROR_SUCCESS) {
        RegCloseKey(key);
        Q58_CALL("flush_closed", RegFlushKey(key));
    }
    Q58_CALL("flush_bad", RegFlushKey((HKEY) 0x00012345));
}

/* ---- notify -------------------------------------------------------------------- */

static void q58_notify(void)
{
    Q58Notify notify = (Q58Notify) GetProcAddress(GetModuleHandleA("ADVAPI32.DLL"),
                                                  "RegNotifyChangeKeyValue");
    HANDLE event;
    DWORD error;

    probe_phase("notify");
    SetLastError(Q58_SENTINEL);
    event = CreateEventA(NULL, TRUE, FALSE, NULL);
    error = GetLastError();
    probe_start("notify_fn");
    probe_u32("found", notify != NULL);
    probe_set("event", event);
    probe_u32("err", error);
    probe_end();
    if (notify == NULL || event == NULL) {
        if (event != NULL) {
            CloseHandle(event);
        }
        return;
    }
    /* Only asynchronous, with an event: a synchronous call would wait for a change. */
    Q58_CALL("notify", notify(q58_key, TRUE, REG_NOTIFY_CHANGE_NAME | REG_NOTIFY_CHANGE_LAST_SET,
                              event, TRUE));
    Q58_CALL("notify_bad", notify((HKEY) 0x00012345, TRUE, REG_NOTIFY_CHANGE_LAST_SET, event,
                                  TRUE));
    Q58_CALL("change", q58_set_sz(q58_key, "n", "1"));
    Q58_CALL("signalled", WaitForSingleObject(event, 0));
    Q58_CALL("del_n", RegDeleteValueA(q58_key, "n"));
    CloseHandle(event);
}

/* ---- misc ---------------------------------------------------------------------- */

static void q58_multiple_entries(const Q58Valent *list, DWORD count)
{
    DWORD index;

    for (index = 0; index < count; index++) {
        probe_start("ment");
        probe_u32("i", index);
        probe_u32("len", list[index].ve_valuelen);
        probe_u32("type", list[index].ve_type);
        if (list[index].ve_valueptr >= (DWORD) q58_back &&
            list[index].ve_valueptr < (DWORD) q58_back + 64) {
            probe_u32("off", list[index].ve_valueptr - (DWORD) q58_back);
        } else {
            probe_hex("ptr", list[index].ve_valueptr);
        }
        probe_end();
    }
}

static void q58_multiple(HKEY key)
{
    Q58Multiple multiple = (Q58Multiple) GetProcAddress(GetModuleHandleA("ADVAPI32.DLL"),
                                                        "RegQueryMultipleValuesA");
    Q58Valent list[2];
    DWORD total;
    DWORD round;
    LONG answer;
    DWORD error;

    probe_start("multi_fn");
    probe_u32("found", multiple != NULL);
    probe_end();
    if (multiple == NULL) {
        return;
    }
    for (round = 0; round < 3; round++) {
        list[0].ve_valuename = "be";
        list[1].ve_valuename = round == 2 ? "missing" : "multi";
        list[0].ve_valuelen = 0x1111;
        list[1].ve_valuelen = 0x1111;
        list[0].ve_valueptr = 0x1111;
        list[1].ve_valueptr = 0x1111;
        list[0].ve_type = 0x1111;
        list[1].ve_type = 0x1111;
        total = round == 1 ? 4 : 64;
        probe_zero(q58_back, 64);
        SetLastError(Q58_SENTINEL);
        answer = multiple(key, list, 2, (LPSTR) q58_back, &total);
        error = GetLastError();
        probe_start("multi");
        probe_u32("round", round);
        probe_s32("r", answer);
        probe_u32("err", error);
        probe_u32("total", total);
        probe_hex("b0", q58_le32(q58_back));
        probe_hex("b4", q58_le32(q58_back + 4));
        probe_end();
        q58_multiple_entries(list, 2);
    }
}

static void q58_misc(void)
{
    static const BYTE big_endian[4] = {0x12, 0x34, 0x56, 0x78};
    static const BYTE multi[6] = {'a', 0, 'b', 'c', 0, 0};
    static const BYTE binary[5] = {1, 2, 3, 4, 5};
    HKEY key = NULL;
    HKEY empty = NULL;

    probe_phase("misc");
    if (RegCreateKeyA(q58_key, "m", &key) != ERROR_SUCCESS) {
        q58_no_key("m_key");
        return;
    }
    Q58_CALL("set_be", RegSetValueExA(key, "be", 0, REG_DWORD_BIG_ENDIAN, big_endian, 4));
    q58_query("be", key, "be", 16);
    Q58_CALL("set_multi", RegSetValueExA(key, "multi", 0, REG_MULTI_SZ, multi, 6));
    q58_query("multi", key, "multi", 16);
    Q58_CALL("set_expand", RegSetValueExA(key, "ex", 0, REG_EXPAND_SZ,
                                          (const BYTE *) "%WINDIR%\\x", 11));
    q58_query("ex", key, "ex", 32);
    Q58_CALL("set_sz0", RegSetValueExA(key, "z0", 0, REG_SZ, (const BYTE *) "xyz", 0));
    q58_query("z0", key, "z0", 16);
    q58_query("z0_size", key, "z0", 0);
    Q58_CALL("set_bin", RegSetValueExA(key, "bin", 0, REG_BINARY, binary, 5));
    q58_query("bin_size", key, "bin", 0);
    q58_multiple(key);

    Q58_CALL("set_def", RegSetValueExA(key, "", 0, REG_SZ, (const BYTE *) "d", 2));
    Q58_CALL("del_def", RegDeleteValueA(key, ""));
    q58_query("q_def", key, "", 16);
    q58_query_old("qv_def", key, NULL);
    Q58_CALL("del_def2", RegDeleteValueA(key, ""));
    Q58_CALL("del_defnull", RegDeleteValueA(key, NULL));
    if (RegCreateKeyA(key, "nodef", &empty) == ERROR_SUCCESS) {
        q58_query("q_nodef", empty, "", 16);
        RegCloseKey(empty);
    }
    q58_query_old("qv_nodef", key, "nodef");
    RegCloseKey(key);
}

/* ---- process ------------------------------------------------------------------- */

static void q58_process(void)
{
    HKEY shared;
    HKEY leaked;
    HKEY again;

    probe_phase("process");
    Q58_OPEN("x5", shared, NULL, RegCreateKeyA(q58_key, "x5", &shared));
    if (shared != NULL) {
        q58_set_sz(shared, "v0", "0");
        q58_set_sz(shared, "v1", "1");
        q58_set_sz(shared, "v2", "2");
        q58_spawn(5, shared);
        q58_query("fromchild", shared, "fromchild", 16);
        Q58_CALL("x5_use", q58_set_sz(shared, "after", "1"));
        Q58_CALL("x5_close", RegCloseKey(shared));
    }
    Q58_OPEN("x6", leaked, NULL, RegCreateKeyA(q58_key, "x6", &leaked));
    if (leaked != NULL) {
        q58_spawn(6, leaked);
        Q58_CALL("x6_close", RegCloseKey(leaked));
        Q58_CALL("x6_use", q58_set_sz(leaked, "after", "1"));
        Q58_CALL("x6_close2", RegCloseKey(leaked));
        Q58_OPEN("x6_again", again, leaked, RegOpenKeyA(q58_key, "x6", &again));
        q58_close_opened("x6_close3", again);
    }
}

/* ---- cleanup ------------------------------------------------------------------- */

static void q58_cleanup(void)
{
    HKEY key = NULL;
    DWORD subkeys = 0xFFFF;
    DWORD values = 0xFFFF;

    probe_phase("cleanup");
    Q58_CALL("close_base", RegCloseKey(q58_key));
    Q58_CALL("wipe", q58_wipe(HKEY_CURRENT_USER, Q58_KEY, 0));
    Q58_OPEN("gone", key, NULL, RegOpenKeyA(HKEY_CURRENT_USER, Q58_KEY, &key));
    q58_close_opened("close_gone", key);

    /* Software\W95T goes too, but only while nothing else is in it. */
    key = NULL;
    if (RegOpenKeyA(HKEY_CURRENT_USER, Q58_PARENT, &key) != ERROR_SUCCESS) {
        return;
    }
    RegQueryInfoKeyA(key, NULL, NULL, NULL, &subkeys, NULL, NULL, &values, NULL, NULL, NULL, NULL);
    RegCloseKey(key);
    probe_start("parent");
    probe_u32("sub", subkeys);
    probe_u32("val", values);
    probe_end();
    if (subkeys == 0 && values == 0) {
        Q58_CALL("del_parent", RegDeleteKeyA(HKEY_CURRENT_USER, Q58_PARENT));
    }
}

void w95t_entry(void)
{
    probe_no_fault_box();
    probe_begin(Q58_ID);
    if (probe_has_argument("/case")) {
        q58_child(probe_argument_hex("/case"), (HKEY) probe_argument_hex("/hkey"));
    }
    probe_in_init(Q58_ID);
    probe_env("start");
    if (q58_setup()) {
        q58_reopen();
        q58_handles();
        q58_alias();
        q58_limits();
        q58_enumkey();
        q58_flush();
        q58_notify();
        q58_misc();
        q58_process();
        q58_cleanup();
    }
    probe_env("end");
    probe_finish();
}
