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
 * HKEY_CURRENT_USER against HKEY_USERS\.Default on the reference machine, and
 * what REGEDIT /e writes for a long binary value.
 *
 * Q42SYS and Q58REG read RemoteAccess under HKEY_USERS\.Default, and Q58REG
 * found a value written under HKEY_CURRENT_USER there too; SHOTSR's R03 then
 * showed the Registry Editor's HKEY_CURRENT_USER with Environment and without
 * RemoteAccess. So, read only: each of HKEY_USERS, HKEY_CURRENT_USER and
 * HKEY_USERS\.Default with every subkey in order and each one's own counts,
 * whether the two lists agree, and whether this machine keeps user profiles
 * (HKLM\Network\Logon's UserProfiles, HKLM's ProfileList, the user's name's
 * length; GetUserNameA is taken by name, as this project's ADVAPI32 lacks it).
 *
 * Then a key of its own, HKEY_CURRENT_USER\Q100HKEY: a 100-byte REG_BINARY
 * value (bytes 0 to 99), a string holding a quote and a backslash, a DWORD,
 * an expandable string, an empty binary value, the key's default value and a
 * subkey with one value. Whether HKEY_USERS\.Default\Q100HKEY shows it; then
 * REGEDIT /e of the key by HKEY_CURRENT_USER's path and by HKEY_USERS's, each
 * waited for, each file's size, CRC and bytes in pieces (where REGEDIT wraps
 * the long hex line, and how it writes each type). The key, both files and
 * anything REGEDIT changed in its own Applets\Regedit key are put back.
 *
 * Lines: root sk same (the roots and their subkeys), prof (profiles), made
 * vis (the key written and seen), run file ft (each export), keep, restore.
 */

#include "PROBEPX.H"

#define Q100_ID "Q100HKEY"
#define Q100_KEY "Q100HKEY"
#define Q100_DEFAULT_KEY ".Default\\Q100HKEY"
#define Q100_REGEDIT "C:\\WINDOWS\\REGEDIT.EXE"
#define Q100_FILE1 "C:\\W95T\\Q100HK1.REG"
#define Q100_FILE2 "C:\\W95T\\Q100HK2.REG"
/* REGEDIT /e always with a key: without one it writes the whole registry. */
#define Q100_EXPORT1 Q100_REGEDIT " /e " Q100_FILE1 " HKEY_CURRENT_USER\\Q100HKEY"
#define Q100_EXPORT2 Q100_REGEDIT " /e " Q100_FILE2 " HKEY_USERS\\.Default\\Q100HKEY"
#define Q100_APPLETS "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit"
#define Q100_PROFILES "Software\\Microsoft\\Windows\\CurrentVersion\\ProfileList"
#define Q100_RUN_MS 8000
#define Q100_SUBKEYS 40
#define Q100_NAME 64
#define Q100_FILE_MAX 4096
#define Q100_KEEP_MAX 24
#define Q100_KEEP_DATA 600

/* GetUserNameA, taken by name: this project's ADVAPI32 does not export it. */
typedef BOOL(WINAPI *Q100UserFn)(LPSTR name, LPDWORD size);

/* One root's subkeys as read: names and their own counts. */
typedef struct Q100Root
{
    DWORD count;
    char names[Q100_SUBKEYS][Q100_NAME];
    DWORD subkeys[Q100_SUBKEYS];
    DWORD values[Q100_SUBKEYS];
} Q100Root;

typedef struct Q100Saved
{
    char name[Q100_NAME];
    DWORD type;
    DWORD size;
    BYTE data[Q100_KEEP_DATA];
} Q100Saved;

static Q100Root q100_current;
static Q100Root q100_default;
static Q100Saved q100_saved[Q100_KEEP_MAX];
static DWORD q100_saved_count;
static int q100_saved_had;
static int q100_saved_over;
static BYTE q100_text[Q100_FILE_MAX];
static char q100_line[160];

/* ---- the roots --------------------------------------------------------------------------- */

static void q100_counts(HKEY key, DWORD *subkeys, DWORD *values)
{
    *subkeys = 0xFFFFFFFFUL;
    *values = 0xFFFFFFFFUL;
    if (RegQueryInfoKeyA(key, NULL, NULL, NULL, subkeys, NULL, NULL, values, NULL, NULL, NULL,
                         NULL) != ERROR_SUCCESS) {
        *subkeys = 0xFFFFFFFFUL;
        *values = 0xFFFFFFFFUL;
    }
}

/* A root's subkeys in RegEnumKeyA's order, each line with the subkey's own counts. */
static void q100_root(const char *tag, HKEY root, const char *path, Q100Root *read)
{
    HKEY key = NULL;
    HKEY sub;
    LONG opened = ERROR_SUCCESS;
    DWORD subkeys;
    DWORD values;
    DWORD index;

    if (read != NULL) {
        read->count = 0;
    }
    if (path != NULL) {
        opened = RegOpenKeyExA(root, path, 0, KEY_READ, &key);
    } else {
        key = root;
    }
    if (opened != ERROR_SUCCESS) {
        probe_start("root");
        probe_str("k", tag);
        probe_s32("r", opened);
        probe_end();
        return;
    }
    q100_counts(key, &subkeys, &values);
    probe_start("root");
    probe_str("k", tag);
    probe_s32("r", opened);
    probe_s32("sub", (long) subkeys);
    probe_s32("val", (long) values);
    probe_end();
    for (index = 0; index < Q100_SUBKEYS; index++) {
        char name[Q100_NAME];
        DWORD own_subkeys = 0xFFFFFFFFUL;
        DWORD own_values = 0xFFFFFFFFUL;

        if (RegEnumKeyA(key, index, name, sizeof(name)) != ERROR_SUCCESS) {
            break;
        }
        if (RegOpenKeyExA(key, name, 0, KEY_READ, &sub) == ERROR_SUCCESS) {
            q100_counts(sub, &own_subkeys, &own_values);
            RegCloseKey(sub);
        }
        if (read != NULL) {
            lstrcpyA(read->names[index], name);
            read->subkeys[index] = own_subkeys;
            read->values[index] = own_values;
            read->count++;
        }
        probe_start("sk");
        probe_str("k", tag);
        probe_u32("i", index);
        probe_str("n", name);
        probe_s32("sub", (long) own_subkeys);
        probe_s32("val", (long) own_values);
        probe_end();
    }
    if (path != NULL) {
        RegCloseKey(key);
    }
}

/* Whether HKEY_CURRENT_USER's subkeys are HKEY_USERS\.Default's, name and counts alike. */
static void q100_same(void)
{
    DWORD index;
    long first = -1;

    for (index = 0; first < 0 && index < q100_current.count && index < q100_default.count;
         index++) {
        if (lstrcmpiA(q100_current.names[index], q100_default.names[index]) != 0 ||
            q100_current.subkeys[index] != q100_default.subkeys[index] ||
            q100_current.values[index] != q100_default.values[index]) {
            first = (long) index;
        }
    }
    probe_start("same");
    probe_u32("n1", q100_current.count);
    probe_u32("n2", q100_default.count);
    probe_u32("same", (DWORD) (first < 0 && q100_current.count == q100_default.count));
    probe_s32("first", first);
    probe_end();
}

/* Whether this machine keeps a profile per user, and the user's name's length. */
static void q100_profiles(void)
{
    char name[64];
    DWORD size = sizeof(name);
    DWORD type = 0;
    DWORD value = 0;
    DWORD value_size = sizeof(value);
    HKEY key;
    LONG logon;
    BOOL named;
    Q100UserFn user;

    logon = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "Network\\Logon", 0, KEY_READ, &key);
    if (logon == ERROR_SUCCESS) {
        logon = RegQueryValueExA(key, "UserProfiles", NULL, &type, (BYTE *) &value, &value_size);
        RegCloseKey(key);
    }
    name[0] = '\0';
    named = FALSE;
    user = (Q100UserFn) GetProcAddress(GetModuleHandleA("ADVAPI32.DLL"), "GetUserNameA");
    if (user != NULL) {
        named = user(name, &size);
    }
    probe_start("prof");
    probe_s32("r", logon);
    probe_u32("t", type);
    probe_u32("v", value);
    probe_u32("bound", (DWORD) (user != NULL));
    probe_u32("named", (DWORD) (named != 0));
    probe_u32("len", (DWORD) lstrlenA(name));
    probe_end();
    q100_root("prof", HKEY_LOCAL_MACHINE, Q100_PROFILES, NULL);
}

/* ---- REGEDIT's own key, kept ------------------------------------------------------------- */

static void q100_keep(void)
{
    HKEY key;
    DWORD index;

    q100_saved_count = 0;
    q100_saved_over = 0;
    q100_saved_had = RegOpenKeyExA(HKEY_CURRENT_USER, Q100_APPLETS, 0, KEY_READ, &key) ==
                     ERROR_SUCCESS;
    if (q100_saved_had) {
        for (index = 0;; index++) {
            Q100Saved *saved = &q100_saved[q100_saved_count];
            DWORD name_size = sizeof(saved->name);
            LONG status;

            if (q100_saved_count >= Q100_KEEP_MAX) {
                q100_saved_over = 1;
                break;
            }
            saved->size = sizeof(saved->data);
            status = RegEnumValueA(key, index, saved->name, &name_size, NULL, &saved->type,
                                   saved->data, &saved->size);
            if (status == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (status != ERROR_SUCCESS) {
                q100_saved_over = 1;
                break;
            }
            q100_saved_count++;
        }
        RegCloseKey(key);
    }
    probe_start("keep");
    probe_str("w", "start");
    probe_u32("had", (DWORD) q100_saved_had);
    probe_u32("n", q100_saved_count);
    probe_u32("over", (DWORD) q100_saved_over);
    probe_end();
}

/* The key as it was found: added values go, changed ones come back. Answers 1 when it is so. */
static int q100_keep_restore(void)
{
    static char names[16][Q100_NAME];
    static BYTE data[Q100_KEEP_DATA];
    HKEY key;
    DWORD added = 0;
    DWORD changed = 0;
    DWORD index;
    DWORD saved;

    if (q100_saved_over) {
        return 0;
    }
    if (RegOpenKeyExA(HKEY_CURRENT_USER, Q100_APPLETS, 0, KEY_ALL_ACCESS, &key) != ERROR_SUCCESS) {
        return !q100_saved_had;
    }
    if (!q100_saved_had) {
        LONG deleted;

        RegCloseKey(key);
        deleted = RegDeleteKeyA(HKEY_CURRENT_USER, Q100_APPLETS);
        probe_start("keep");
        probe_str("w", "made");
        probe_u32("del", (DWORD) (deleted == ERROR_SUCCESS));
        probe_end();
        return deleted == ERROR_SUCCESS;
    }
    for (index = 0; added < 16; index++) {
        DWORD name_size = Q100_NAME;
        DWORD type;
        DWORD size = sizeof(data);
        int known = 0;

        if (RegEnumValueA(key, index, names[added], &name_size, NULL, &type, data, &size) !=
            ERROR_SUCCESS) {
            break;
        }
        for (saved = 0; saved < q100_saved_count; saved++) {
            known = known || lstrcmpiA(q100_saved[saved].name, names[added]) == 0;
        }
        if (!known) {
            added++;
        }
    }
    for (index = 0; index < added; index++) {
        RegDeleteValueA(key, names[index]);
    }
    for (saved = 0; saved < q100_saved_count; saved++) {
        const Q100Saved *value = &q100_saved[saved];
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
    probe_start("keep");
    probe_str("w", "end");
    probe_u32("added", added);
    probe_u32("chg", changed);
    probe_end();
    return 1;
}

/* ---- the key of its own ------------------------------------------------------------------ */

static LONG q100_set(HKEY key, const char *name, DWORD type, const void *data, DWORD size)
{
    return RegSetValueExA(key, name, 0, type, (const BYTE *) data, size);
}

/* HKCU\Q100HKEY with the values and the subkey REGEDIT is to write out; answers whether made. */
static int q100_make(void)
{
    static const char text[] = "a\"b\\c";
    static const char expand[] = "%WINDIR%\\x";
    static const char fallback[] = "default";
    BYTE blob[100];
    DWORD word = 0x12345678UL;
    DWORD one = 1;
    DWORD disposition = 0;
    DWORD index;
    HKEY key;
    HKEY sub;
    DWORD failed = 0;
    LONG made;

    for (index = 0; index < sizeof(blob); index++) {
        blob[index] = (BYTE) index;
    }
    made = RegCreateKeyExA(HKEY_CURRENT_USER, Q100_KEY, 0, "", 0, KEY_ALL_ACCESS, NULL, &key,
                           &disposition);
    if (made == ERROR_SUCCESS) {
        failed += q100_set(key, "Blob", REG_BINARY, blob, sizeof(blob)) != ERROR_SUCCESS;
        failed += q100_set(key, "Str", REG_SZ, text, sizeof(text)) != ERROR_SUCCESS;
        failed += q100_set(key, "Dw", REG_DWORD, &word, sizeof(word)) != ERROR_SUCCESS;
        failed += q100_set(key, "Exp", REG_EXPAND_SZ, expand, sizeof(expand)) != ERROR_SUCCESS;
        failed += q100_set(key, "Zero", REG_BINARY, blob, 0) != ERROR_SUCCESS;
        failed += q100_set(key, "", REG_SZ, fallback, sizeof(fallback)) != ERROR_SUCCESS;
        if (RegCreateKeyExA(key, "Sub", 0, "", 0, KEY_ALL_ACCESS, NULL, &sub, &disposition) ==
            ERROR_SUCCESS) {
            failed += q100_set(sub, "In", REG_DWORD, &one, sizeof(one)) != ERROR_SUCCESS;
            RegCloseKey(sub);
        } else {
            failed++;
        }
        RegCloseKey(key);
    }
    probe_start("made");
    probe_s32("r", made);
    probe_u32("disp", disposition);
    probe_u32("failed", failed);
    probe_end();
    return made == ERROR_SUCCESS;
}

/* Whether the key just made under HKEY_CURRENT_USER is HKEY_USERS\.Default's too. */
static void q100_visible(void)
{
    HKEY key;
    DWORD type = 0;
    DWORD word = 0;
    DWORD size = sizeof(word);
    LONG opened = RegOpenKeyExA(HKEY_USERS, Q100_DEFAULT_KEY, 0, KEY_READ, &key);
    LONG read = -1;

    if (opened == ERROR_SUCCESS) {
        read = RegQueryValueExA(key, "Dw", NULL, &type, (BYTE *) &word, &size);
        RegCloseKey(key);
    }
    probe_start("vis");
    probe_s32("open", opened);
    probe_s32("read", read);
    probe_u32("t", type);
    probe_hex("v", word);
    probe_end();
}

/* The key and its subkey gone again; answers whether nothing of it is left. */
static int q100_drop(void)
{
    HKEY key;
    LONG sub = RegDeleteKeyA(HKEY_CURRENT_USER, Q100_KEY "\\Sub");
    LONG top = RegDeleteKeyA(HKEY_CURRENT_USER, Q100_KEY);
    int gone = RegOpenKeyExA(HKEY_CURRENT_USER, Q100_KEY, 0, KEY_READ, &key) != ERROR_SUCCESS;

    if (!gone) {
        RegCloseKey(key);
    }
    probe_start("drop");
    probe_s32("sub", sub);
    probe_s32("top", top);
    probe_u32("gone", (DWORD) gone);
    probe_end();
    return gone;
}

/* ---- REGEDIT /e -------------------------------------------------------------------------- */

/*
 * A command line run from C:\WINDOWS and waited for: REGEDIT /e shows no
 * window, so WaitForInputIdle would only wait out its time.
 */
static void q100_run(const char *tag, const char *command)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;
    BOOL started;
    DWORD code = 0;
    DWORD start = GetTickCount();
    int ended = 0;

    lstrcpyA(q100_line, command);
    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    probe_zero(&process, sizeof(process));
    started = CreateProcessA(NULL, q100_line, NULL, NULL, FALSE, 0, NULL, "C:\\WINDOWS",
                             &startup, &process);
    if (started) {
        ended = WaitForSingleObject(process.hProcess, Q100_RUN_MS) == WAIT_OBJECT_0;
        if (!ended) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("run");
    probe_str("f", tag);
    probe_u32("ok", (DWORD) (started != 0));
    probe_u32("ended", (DWORD) ended);
    probe_hex("code", code);
    probe_u32("ms", GetTickCount() - start);
    probe_end();
}

/*
 * Bytes as pieces of at most 24 characters, each with its offset: '%' and what
 * a trace line cannot carry ('|', ';', control bytes, bytes past 0x7E) as %XX,
 * the rest as they are, so the file comes back byte for byte, CR LF included.
 */
static void q100_pieces(const char *tag, const BYTE *bytes, DWORD size)
{
    static const char digits[] = "0123456789ABCDEF";
    char piece[28];
    DWORD offset = 0;

    while (offset < size) {
        DWORD start = offset;
        DWORD used = 0;

        while (offset < size) {
            BYTE value = bytes[offset];
            int plain =
                value >= 0x20 && value <= 0x7E && value != '|' && value != ';' && value != '%';

            if (used + (plain ? 1 : 3) > 24) {
                break;
            }
            if (plain) {
                piece[used++] = (char) value;
            } else {
                piece[used++] = '%';
                piece[used++] = digits[value >> 4];
                piece[used++] = digits[value & 15];
            }
            offset++;
        }
        piece[used] = '\0';
        probe_start("ft");
        probe_str("f", tag);
        probe_u32("at", start);
        probe_str("s", piece);
        probe_end();
    }
}

/* An exported file read whole (4 KB at most): its size, its CRC, its bytes; then deleted. */
static int q100_file(const char *tag, const char *path)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    DWORD size = 0;
    DWORD got = 0;
    BOOL deleted;

    if (file != INVALID_HANDLE_VALUE) {
        size = GetFileSize(file, NULL);
        if (!ReadFile(file, q100_text, sizeof(q100_text), &got, NULL)) {
            got = 0;
        }
        CloseHandle(file);
    }
    probe_start("file");
    probe_str("f", tag);
    probe_u32("open", (DWORD) (file != INVALID_HANDLE_VALUE));
    probe_u32("sz", size);
    probe_u32("read", got);
    probe_hex("crc", probe_crc32(0, q100_text, got));
    probe_end();
    q100_pieces(tag, q100_text, got);
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    deleted = DeleteFileA(path);
    return deleted || GetFileAttributesA(path) == 0xFFFFFFFFUL;
}

void w95t_entry(void)
{
    int made;
    int files_gone = 1;
    int key_gone;
    int keep_back;

    probe_no_fault_box();
    probe_begin(Q100_ID);
    probe_env("start");
    q100_profiles();
    q100_root("hku", HKEY_USERS, NULL, NULL);
    q100_root("hkcu", HKEY_CURRENT_USER, NULL, &q100_current);
    q100_root("hkud", HKEY_USERS, ".Default", &q100_default);
    q100_same();
    q100_keep();
    SetFileAttributesA(Q100_FILE1, FILE_ATTRIBUTE_NORMAL);
    SetFileAttributesA(Q100_FILE2, FILE_ATTRIBUTE_NORMAL);
    DeleteFileA(Q100_FILE1);
    DeleteFileA(Q100_FILE2);
    made = q100_make();
    if (made) {
        q100_visible();
        q100_run("hkcu", Q100_EXPORT1);
        files_gone = q100_file("hkcu", Q100_FILE1);
        q100_run("hkud", Q100_EXPORT2);
        files_gone = q100_file("hkud", Q100_FILE2) && files_gone;
    }
    key_gone = q100_drop();
    keep_back = q100_keep_restore();
    probe_start("restore");
    probe_u32("restored", (DWORD) (key_gone && files_gone && keep_back));
    probe_u32("key", (DWORD) key_gone);
    probe_u32("files", (DWORD) files_gone);
    probe_u32("keep", (DWORD) keep_back);
    probe_end();
    probe_check(made, "made");
    probe_env("end");
    probe_finish();
}
