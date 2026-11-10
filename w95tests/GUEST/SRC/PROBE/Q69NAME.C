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
 * Files III: names on a FAT disk, beyond what Q56DIR measured: the wildcard
 * matcher, the aliases Windows 95 makes, where a directory's entries go, a
 * search while its directory changes, the root, one file under many names,
 * the path limits of each call, and the DOS device names.
 *
 * A console program with no window. It works only inside C:\W95T\TMP\Q69,
 * which it empties and makes first and removes last, and it puts the current
 * directory back as it found it. Every call is made with the last error set
 * to a sentinel, and a line says "err=keep" when the call left it alone.
 *
 *   - wild: fourteen names, then FindFirstFileA and FindNextFileA over 30
 *     patterns, each listing printed as one letter per entry in the order
 *     the entries came ('.' and ':' for "." and "..");
 *   - alias: aliases past ~9, the number a name takes after a deletion, an
 *     alias that would clash with a short name, names whose base comes out
 *     empty, leading and trailing blanks and dots, the characters only a long
 *     name may hold, the ones no name may hold (through CreateFileA and
 *     MoveFileA), and high-ANSI names, each in a directory of its own;
 *   - slots: which free entries a new name takes, what a rename does to an
 *     entry's place, and case-only renames;
 *   - enum: a search whose directory loses, gains and renames entries, and
 *     one whose directory is removed;
 *   - root: what C:'s root listing holds, in counts, and the root and the
 *     work directory with "." and ".." through three calls;
 *   - ident: a file held exclusively, opened again by its alias, through
 *     "..", in capitals, with slashes and relative to the current directory;
 *   - maxpath: the longest path CreateDirectoryA, SetCurrentDirectoryA,
 *     FindFirstFileA and GetFullPathNameA take, and a 255-character name;
 *   - dev: CON, NUL, AUX, PRN, COM1, LPT1, COM5, LPT4 and CLOCK$ in five
 *     spellings through GetFileAttributesA, FindFirstFileA and CreateFileA
 *     asking for no access at all, then CREATE_ALWAYS on NUL.txt.
 *
 * A name that is not plain printable ASCII (or holds a bracket, '|', ';' or
 * an outer blank) is printed in a field ending in "x", as the hex of its
 * first twelve bytes. Machine-dependent values (the root's contents) are
 * printed on lines of their own. GetShortPathNameA is taken by name, so the
 * probe runs where it does not exist and says so.
 */

#include "PROBE.H"

#define Q69_ID "Q69NAME"
#define Q69_TMP "C:\\W95T\\TMP"
#define Q69_WORK "C:\\W95T\\TMP\\Q69"
#define Q69_SENTINEL 0xDEADUL
#define Q69_RW (GENERIC_READ | GENERIC_WRITE)
#define Q69_SHARE_ALL (FILE_SHARE_READ | FILE_SHARE_WRITE)
#define Q69_LONG 600
#define Q69_CODES 24
#define Q69_WILD_NAMES 14
#define Q69_WILD_PATTERNS 30

typedef DWORD(WINAPI *Q69ShortPath)(LPCSTR path, LPSTR buffer, DWORD size);

static Q69ShortPath q69_short_path;
static char q69_paths[3][MAX_PATH];
static char q69_dir[MAX_PATH];
static char q69_file[Q69_LONG];
static char q69_text[Q69_LONG];
static char q69_original[MAX_PATH];
static char q69_field[32];
static char q69_got[Q69_CODES + 1];

/* ---- helpers --------------------------------------------------------------- */

/* Three buffers, so that a call taking two paths can name both. */
static const char *q69_at(DWORD slot, const char *name)
{
    lstrcpyA(q69_paths[slot], Q69_WORK "\\");
    lstrcatA(q69_paths[slot], name);
    return q69_paths[slot];
}

static int q69_same(const char *one, const char *two)
{
    DWORD index = 0;

    while (one[index] != '\0' && one[index] == two[index]) {
        index++;
    }
    return one[index] == two[index];
}

static void q69_arm(void)
{
    SetLastError(Q69_SENTINEL);
}

static void q69_err_as(const char *key, DWORD error)
{
    if (error == Q69_SENTINEL) {
        probe_str(key, "keep");
    } else {
        probe_u32(key, error);
    }
}

/* The answer of the call just made and the last error it left. The caller
 * arms the sentinel first and passes the call as the argument, so the error
 * is read before anything else runs. */
static void q69_answer(const char *label, long result)
{
    DWORD error = GetLastError();

    probe_start("ans");
    probe_str("f", label);
    probe_s32("r", result);
    q69_err_as("err", error);
    probe_end();
}

/* Plain: printable ASCII, no bracket, '|' or ';', no outer blank. A plain
 * name longer than a field shows its first 24 characters. */
static int q69_plain(const char *name)
{
    DWORD index;

    for (index = 0; name[index] != '\0'; index++) {
        BYTE value = (BYTE) name[index];

        if (value < 0x20 || value > 0x7E || value == '[' || value == ']' || value == '|' ||
            value == ';') {
            return 0;
        }
    }
    if (index == 0) {
        return 1;
    }
    return name[0] != ' ' && name[index - 1] != ' ';
}

/* The hex of a name's first twelve bytes, in q69_field. */
static const char *q69_hex(const char *name)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD index;
    DWORD used = 0;

    for (index = 0; name[index] != '\0' && index < 12; index++) {
        BYTE value = (BYTE) name[index];

        q69_field[used++] = table[value >> 4];
        q69_field[used++] = table[value & 0xF];
    }
    q69_field[used] = '\0';
    return q69_field;
}

/* A name as text under @p key, or as hex under @p hex_key. */
static void q69_name_field(const char *key, const char *hex_key, const char *name)
{
    if (q69_plain(name)) {
        probe_str(key, name[0] != '\0' ? name : "-");
    } else {
        probe_str(hex_key, q69_hex(name));
    }
}

/* What follows the last backslash of a path. */
static const char *q69_tail(const char *path)
{
    const char *tail = path;
    DWORD index;

    for (index = 0; path[index] != '\0'; index++) {
        if (path[index] == '\\') {
            tail = path + index + 1;
        }
    }
    return tail;
}

/* A path in q69_text with the work directory written "@"; its length. */
static DWORD q69_subst(const char *path)
{
    DWORD prefix = (DWORD) lstrlenA(Q69_WORK);
    DWORD used = 0;
    DWORD index = 0;

    while (index < prefix && path[index] == Q69_WORK[index]) {
        index++;
    }
    if (index == prefix && (path[index] == '\\' || path[index] == '\0')) {
        q69_text[used++] = '@';
    } else {
        index = 0;
    }
    while (path[index] != '\0' && used + 1 < Q69_LONG) {
        q69_text[used++] = path[index++];
    }
    q69_text[used] = '\0';
    return used;
}

/* A path after q69_subst, on a line of its own: its first 48 characters and
 * its length. */
static void q69_path_line(const char *label, DWORD length)
{
    char chunk[25];
    DWORD index;

    for (index = 0; index < 24 && 24 + index < length; index++) {
        chunk[index] = q69_text[24 + index];
    }
    chunk[index] = '\0';
    probe_start("path");
    probe_str("c", label);
    probe_u32("len", length);
    probe_str("p1", q69_text);
    probe_str("p2", chunk[0] != '\0' ? chunk : "-");
    probe_end();
}

/* A file made whole and closed, the last error kept as the create left it. */
static BOOL q69_create(const char *path)
{
    HANDLE file;
    DWORD error;

    file = CreateFileA(path, Q69_RW, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    CloseHandle(file);
    SetLastError(error);
    return TRUE;
}

/* q69_dir becomes the work directory's @p parent\<kind><nn>, made. */
static void q69_case_dir(const char *parent, const char *kind, DWORD number)
{
    DWORD used;

    lstrcpyA(q69_dir, Q69_WORK "\\");
    lstrcatA(q69_dir, parent);
    lstrcatA(q69_dir, "\\");
    lstrcatA(q69_dir, kind);
    used = (DWORD) lstrlenA(q69_dir);
    q69_dir[used++] = (char) ('0' + number / 10 % 10);
    q69_dir[used++] = (char) ('0' + number % 10);
    q69_dir[used] = '\0';
    CreateDirectoryA(q69_dir, NULL);
}

/* Removes everything under @p directory, then the directory itself. A name
 * that does not answer to its long spelling is tried by its alias. */
static void q69_wipe(const char *directory, DWORD depth)
{
    char pattern[Q69_LONG];
    char child[Q69_LONG];
    char alias[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD length = (DWORD) lstrlenA(directory);

    if (depth > 4 || length + 5 >= Q69_LONG) {
        return;
    }
    lstrcpyA(pattern, directory);
    lstrcatA(pattern, "\\*.*");
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(pattern, &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (q69_same(found.cFileName, ".") || q69_same(found.cFileName, "..") ||
                length + (DWORD) lstrlenA(found.cFileName) + 2 >= Q69_LONG) {
                continue;
            }
            lstrcpyA(child, directory);
            lstrcatA(child, "\\");
            lstrcatA(child, found.cFileName);
            alias[0] = '\0';
            if (found.cAlternateFileName[0] != '\0' && length + 15 < MAX_PATH) {
                lstrcpyA(alias, directory);
                lstrcatA(alias, "\\");
                lstrcatA(alias, found.cAlternateFileName);
            }
            SetFileAttributesA(child, FILE_ATTRIBUTE_NORMAL);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                q69_wipe(child, depth + 1);
                if (GetFileAttributesA(child) != 0xFFFFFFFF && alias[0] != '\0') {
                    q69_wipe(alias, depth + 1);
                }
            } else if (!DeleteFileA(child) && alias[0] != '\0') {
                SetFileAttributesA(alias, FILE_ATTRIBUTE_NORMAL);
                DeleteFileA(alias);
            }
            probe_zero(&found, sizeof(found));
        } while (FindNextFileA(find, &found));
        FindClose(find);
    }
    SetFileAttributesA(directory, FILE_ATTRIBUTE_NORMAL);
    RemoveDirectoryA(directory);
}

/* One entry of a listing, by its long name and alias. */
static void q69_entry(const char *label, DWORD number, const WIN32_FIND_DATAA *found)
{
    probe_start("ent");
    probe_str("c", label);
    probe_u32("i", number);
    q69_name_field("n", "nx", found->cFileName);
    if (found->cAlternateFileName[0] != '\0') {
        q69_name_field("alt", "altx", found->cAlternateFileName);
    } else {
        probe_str("alt", "-");
    }
    probe_hex("a", found->dwFileAttributes);
    probe_end();
}

/* Every entry of a directory but "." and "..", or a line saying there is none. */
static void q69_entries(const char *label, DWORD number, const char *directory)
{
    char pattern[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD count = 0;

    lstrcpyA(pattern, directory);
    lstrcatA(pattern, "\\*.*");
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(pattern, &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (!q69_same(found.cFileName, ".") && !q69_same(found.cFileName, "..")) {
                q69_entry(label, number, &found);
                count++;
            }
            probe_zero(&found, sizeof(found));
        } while (count < 8 && FindNextFileA(find, &found));
        FindClose(find);
    }
    if (count == 0) {
        probe_start("ent");
        probe_str("c", label);
        probe_u32("i", number);
        probe_str("n", "none");
        probe_end();
    }
}

/* The entry an exact name finds, or a line saying it found none. */
static void q69_find_entry(const char *label, DWORD number, const char *path)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD error;

    probe_zero(&found, sizeof(found));
    q69_arm();
    find = FindFirstFileA(path, &found);
    error = GetLastError();
    if (find != INVALID_HANDLE_VALUE) {
        q69_entry(label, number, &found);
        FindClose(find);
        return;
    }
    probe_start("ent");
    probe_str("c", label);
    probe_u32("i", number);
    probe_str("n", "none");
    q69_err_as("err", error);
    probe_end();
}

/*
 * A listing as one letter per entry in q69_got, in the order returned: '.'
 * and ':' for "." and "..", 'A' onwards for @p names, '?' for any other name.
 * Returns how many entries came; @p error is the last error of the call that
 * ended the search.
 */
static DWORD q69_list(const char *pattern, const char *const *names, DWORD count, DWORD *error,
                      BOOL *ok)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD used = 0;
    DWORD index;
    char code;

    q69_got[0] = '\0';
    probe_zero(&found, sizeof(found));
    q69_arm();
    find = FindFirstFileA(pattern, &found);
    *error = GetLastError();
    *ok = find != INVALID_HANDLE_VALUE;
    if (find == INVALID_HANDLE_VALUE) {
        return 0;
    }
    for (;;) {
        code = '?';
        if (q69_same(found.cFileName, ".")) {
            code = '.';
        } else if (q69_same(found.cFileName, "..")) {
            code = ':';
        } else {
            for (index = 0; index < count; index++) {
                if (q69_same(found.cFileName, names[index])) {
                    code = (char) ('A' + index);
                    break;
                }
            }
        }
        if (used < Q69_CODES) {
            q69_got[used] = code;
        }
        used++;
        probe_zero(&found, sizeof(found));
        q69_arm();
        if (used >= 64 || !FindNextFileA(find, &found)) {
            break;
        }
    }
    *error = GetLastError();
    FindClose(find);
    q69_got[used < Q69_CODES ? used : Q69_CODES] = '\0';
    return used;
}

static void q69_listing(const char *label, const char *pattern, const char *const *names,
                        DWORD count)
{
    DWORD error;
    BOOL ok;
    DWORD found;

    found = q69_list(pattern, names, count, &error, &ok);
    probe_start("lst");
    probe_str("c", label);
    probe_u32("ok", ok != 0);
    q69_err_as("err", error);
    probe_u32("n", found);
    probe_str("got", found != 0 ? q69_got : "-");
    probe_end();
}

static void q69_short_line(const char *label, DWORD number, const char *path)
{
    char buffer[MAX_PATH];
    DWORD answer;
    DWORD error;

    if (q69_short_path == NULL) {
        return;
    }
    buffer[0] = '\0';
    q69_arm();
    answer = q69_short_path(path, buffer, MAX_PATH);
    error = GetLastError();
    probe_start("sp");
    probe_str("c", label);
    probe_u32("i", number);
    probe_u32("r", answer);
    q69_err_as("err", error);
    q69_name_field("t", "tx", answer != 0 && answer < MAX_PATH ? q69_tail(buffer) : "-");
    probe_end();
}

/* ---- wild ------------------------------------------------------------------ */

static const char *const q69_wild_names[Q69_WILD_NAMES] = {
    "short.txt", "S.TXT",     "ab.txt",    "abc",       "short.t",
    "short",     "text.tst",  "Long Name.txt", "file1.txt", "page.html",
    "a.b.c.txt", "verylongbasename.text", "Some Long.txt", ".txt",
};

/* The three ending in a blank are printed as hex. */
static const char *const q69_patterns[Q69_WILD_PATTERNS] = {
    "*.*",       "*1*",       "*~*",       "*.t?t",      "s*.txt",   "*t",
    "?.txt",     "short.???", "short.?",   "*.*.*",      "a*b*",     "*.htm",
    "????????.???", "short.", "*.txt.",    "abc.",       "short.txt ", "*.txt ",
    "short ",    "*.?",       "*.??",      "????",       "*.tex",    "*ext",
    "s*",        "*.",        "*",         "*~1*",       "?????.*",  "*.txt",
};

static void q69_wild(void)
{
    DWORD index;
    DWORD error;
    DWORD found;
    BOOL ok;

    probe_phase("wild");
    CreateDirectoryA(q69_at(0, "w"), NULL);
    for (index = 0; index < Q69_WILD_NAMES; index++) {
        lstrcpyA(q69_file, Q69_WORK "\\w\\");
        lstrcatA(q69_file, q69_wild_names[index]);
        q69_arm();
        q69_answer("mk", (long) q69_create(q69_file));
        q69_find_entry("w", index, q69_file);
    }
    for (index = 0; index < Q69_WILD_PATTERNS; index++) {
        lstrcpyA(q69_file, Q69_WORK "\\w\\");
        lstrcatA(q69_file, q69_patterns[index]);
        found = q69_list(q69_file, q69_wild_names, Q69_WILD_NAMES, &error, &ok);
        probe_start("wild");
        q69_name_field("p", "px", q69_patterns[index]);
        probe_u32("ok", ok != 0);
        q69_err_as("err", error);
        probe_u32("n", found);
        probe_str("got", found != 0 ? q69_got : "-");
        probe_end();
    }
}

/* ---- alias ----------------------------------------------------------------- */

static const char *const q69_edges[20] = {
    "+++.txt",  "...x",     "x...",    " lead.txt", "trail.txt ", "mid .txt", "....",
    "   ",      ". txt",    "a..b.txt", "c,d.txt",  "e;f.txt",    "g=h.txt",  "i[j].txt",
    "k+l.txt",  "[].txt",   "a.b c.d e", "Abc.Defg", "x.y.z",     "~.txt",
};

static const char *const q69_forbidden[9] = {
    "a|b.txt", "a\"b.txt", "a<b.txt", "a>b.txt", "a:b.txt",
    "a/b.txt", "a\001b.txt", "a\177b.txt", "a?b.txt",
};

static const char *const q69_high[8] = {
    "Caf\351.txt", "\351.txt", "\200.txt",    "\300\340.txt",
    "\377.txt",    "na\357ve.txt", "\351T\351.TXT", "\311T\311.TXT",
};

/* "<stem>NN<tail>" in @p out. */
static void q69_numbered(char *out, const char *stem, DWORD number, const char *tail)
{
    DWORD used;

    lstrcpyA(out, stem);
    used = (DWORD) lstrlenA(out);
    out[used++] = (char) ('0' + number / 10 % 10);
    out[used++] = (char) ('0' + number % 10);
    out[used] = '\0';
    lstrcatA(out, tail);
}

/* Make a file and print the alias it was given. */
static void q69_make_alias(const char *label, DWORD number, const char *path)
{
    WIN32_FIND_DATAA found;
    HANDLE find = INVALID_HANDLE_VALUE;
    DWORD error;
    BOOL made;

    q69_arm();
    made = q69_create(path);
    error = GetLastError();
    probe_zero(&found, sizeof(found));
    if (made) {
        find = FindFirstFileA(path, &found);
    }
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
    }
    probe_start("al");
    probe_str("c", label);
    probe_u32("i", number);
    probe_u32("ok", made != 0);
    q69_err_as("err", error);
    if (find != INVALID_HANDLE_VALUE && found.cAlternateFileName[0] != '\0') {
        q69_name_field("alt", "altx", found.cAlternateFileName);
    } else {
        probe_str("alt", "-");
    }
    probe_end();
}

static void q69_common(DWORD number)
{
    q69_numbered(q69_file, Q69_WORK "\\al\\commonprefix", number, ".txt");
    q69_make_alias("common", number, q69_file);
}

static void q69_drop_common(DWORD number)
{
    q69_numbered(q69_file, Q69_WORK "\\al\\commonprefix", number, ".txt");
    q69_arm();
    q69_answer("del", (long) DeleteFileA(q69_file));
}

/*
 * One name in a directory of its own: the answer making it (by CreateFileA,
 * or by MoveFileA from src.txt), what the directory then holds, and the
 * name's short path.
 */
static void q69_alone(const char *kind, DWORD number, const char *name, int by_move)
{
    HANDLE file;
    DWORD error;
    BOOL done;

    q69_case_dir("al", kind, number);
    lstrcpyA(q69_file, q69_dir);
    lstrcatA(q69_file, "\\");
    lstrcatA(q69_file, name);
    if (by_move) {
        lstrcpyA(q69_text, q69_dir);
        lstrcatA(q69_text, "\\src.txt");
        q69_create(q69_text);
        q69_arm();
        done = MoveFileA(q69_text, q69_file);
        error = GetLastError();
    } else {
        q69_arm();
        file = CreateFileA(q69_file, Q69_RW, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        error = GetLastError();
        done = file != INVALID_HANDLE_VALUE;
        if (done) {
            CloseHandle(file);
        }
    }
    probe_start("mk");
    probe_str("c", kind);
    probe_u32("i", number);
    probe_str("op", by_move ? "move" : "create");
    q69_name_field("n", "nx", name);
    probe_u32("ok", done != 0);
    q69_err_as("err", error);
    probe_end();
    q69_entries(kind, number, q69_dir);
    if (done) {
        q69_short_line(kind, number, q69_file);
    }
}

static void q69_alias(void)
{
    DWORD index;

    probe_phase("alias");
    CreateDirectoryA(q69_at(0, "al"), NULL);
    for (index = 1; index <= 12; index++) {
        q69_common(index);
    }
    q69_drop_common(2);
    q69_common(13);
    q69_drop_common(5);
    q69_drop_common(7);
    q69_common(14);
    q69_common(15);
    q69_common(16);
    q69_drop_common(13);
    q69_common(17);

    /* An alias that a short name already holds, and one a long name spells. */
    CreateDirectoryA(q69_at(0, "cl"), NULL);
    q69_make_alias("clash", 1, q69_at(0, "cl\\LONGNA~1.TXT"));
    q69_make_alias("clash", 2, q69_at(0, "cl\\Long Name A.txt"));
    q69_make_alias("clash", 3, q69_at(0, "cl\\LONGNA~2.TXT"));
    q69_make_alias("clash", 4, q69_at(0, "cl\\longna~3.txt"));
    q69_make_alias("clash", 5, q69_at(0, "cl\\Long Name B.txt"));
    q69_make_alias("clash", 6, q69_at(0, "cl\\LONGNA~4.TXT"));
    q69_entries("clash", 9, q69_at(0, "cl"));

    for (index = 0; index < 20; index++) {
        q69_alone("e", index, q69_edges[index], 0);
    }
    for (index = 0; index < 9; index++) {
        q69_alone("f", index, q69_forbidden[index], 0);
        q69_alone("m", index, q69_forbidden[index], 1);
    }
    for (index = 0; index < 8; index++) {
        q69_alone("h", index, q69_high[index], 0);
    }
}

/* ---- slots ----------------------------------------------------------------- */

static const char *const q69_slot_names[11] = {
    "Alpha Long Name.txt", "Bravo Long Name.txt", "Charlie Long Nam.txt", "Delta.txt",
    "Echo Long Name.txt",  "Foxtrot.txt",         "G.TXT",                "Hotel Long Name.txt",
    "Alpha Long Nama.txt", "Golf Long Name.txt",  "CHARLIE LONG NAM.TXT",
};

static const char *const q69_case_names[12] = {
    "short.txt", "MiXeD.Txt", "Long Name.txt", "UPPER.TXT", "Lower Two.txt", "MIXED2.TXT",
    "SHORT.TXT", "MIXED.TXT", "LONG NAME.TXT", "upper.txt", "lower two.txt", "Mixed2.txt",
};

static const char *q69_slot(DWORD slot, DWORD index)
{
    lstrcpyA(q69_paths[slot], Q69_WORK "\\sl\\");
    lstrcatA(q69_paths[slot], q69_slot_names[index]);
    return q69_paths[slot];
}

static const char *q69_cased(DWORD slot, DWORD index)
{
    lstrcpyA(q69_paths[slot], Q69_WORK "\\cs\\");
    lstrcatA(q69_paths[slot], q69_case_names[index]);
    return q69_paths[slot];
}

static void q69_slots(void)
{
    DWORD index;

    probe_phase("slots");
    CreateDirectoryA(q69_at(0, "sl"), NULL);
    /* Alpha, Bravo, Charlie and Echo take three entries, Delta two. */
    for (index = 0; index < 5; index++) {
        q69_arm();
        q69_answer("mk", (long) q69_create(q69_slot(0, index)));
    }
    q69_listing("made", q69_at(1, "sl\\*.*"), q69_slot_names, 11);
    q69_arm();
    q69_answer("del_b", (long) DeleteFileA(q69_slot(0, 1)));
    q69_arm();
    q69_answer("del_d", (long) DeleteFileA(q69_slot(0, 3)));
    q69_listing("holes", q69_at(1, "sl\\*.*"), q69_slot_names, 11);
    /* Two entries: the first hole (three) or the one that fits (two)? */
    q69_arm();
    q69_answer("mk_f", (long) q69_create(q69_slot(0, 5)));
    q69_listing("two", q69_at(1, "sl\\*.*"), q69_slot_names, 11);
    q69_arm();
    q69_answer("mk_g", (long) q69_create(q69_slot(0, 6)));
    q69_listing("one", q69_at(1, "sl\\*.*"), q69_slot_names, 11);
    q69_arm();
    q69_answer("mk_h", (long) q69_create(q69_slot(0, 7)));
    q69_listing("three", q69_at(1, "sl\\*.*"), q69_slot_names, 11);
    /* A rename to a name of as many entries, of more, and of another case. */
    q69_arm();
    q69_answer("mv_same", (long) MoveFileA(q69_slot(0, 0), q69_slot(1, 8)));
    q69_listing("mv_same", q69_at(2, "sl\\*.*"), q69_slot_names, 11);
    q69_arm();
    q69_answer("mv_grow", (long) MoveFileA(q69_slot(0, 6), q69_slot(1, 9)));
    q69_listing("mv_grow", q69_at(2, "sl\\*.*"), q69_slot_names, 11);
    q69_arm();
    q69_answer("mv_case", (long) MoveFileA(q69_slot(0, 2), q69_slot(1, 10)));
    q69_listing("mv_case", q69_at(2, "sl\\*.*"), q69_slot_names, 11);

    /* Case-only renames: the long name and alias each ends with. */
    CreateDirectoryA(q69_at(0, "cs"), NULL);
    for (index = 0; index < 6; index++) {
        q69_arm();
        q69_answer("mk", (long) q69_create(q69_cased(0, index)));
        q69_find_entry("before", index, q69_cased(0, index));
        q69_arm();
        q69_answer("mv", (long) MoveFileA(q69_cased(0, index), q69_cased(1, index + 6)));
        q69_find_entry("after", index, q69_cased(0, index + 6));
    }
    q69_listing("cased", q69_at(2, "cs\\*.*"), q69_case_names, 12);
}

/* ---- enum ------------------------------------------------------------------ */

static const char *const q69_enum_names[8] = {
    "E0.TXT", "E1.TXT", "E2.TXT", "E3.TXT", "E4.TXT", "E5.TXT", "E6.TXT", "E5 Renamed Long.txt",
};

static const char *q69_enumed(DWORD slot, DWORD index)
{
    lstrcpyA(q69_paths[slot], Q69_WORK "\\en\\");
    lstrcatA(q69_paths[slot], q69_enum_names[index]);
    return q69_paths[slot];
}

static void q69_step(DWORD number, BOOL more, DWORD error, const WIN32_FIND_DATAA *found)
{
    probe_start("it");
    probe_u32("i", number);
    probe_u32("ok", more != 0);
    q69_err_as("err", error);
    q69_name_field("n", "nx", more ? found->cFileName : "-");
    probe_end();
}

static BOOL q69_next(DWORD number, HANDLE find)
{
    WIN32_FIND_DATAA found;
    DWORD error;
    BOOL more;

    probe_zero(&found, sizeof(found));
    q69_arm();
    more = FindNextFileA(find, &found);
    error = GetLastError();
    q69_step(number, more, error, &found);
    return more;
}

static void q69_enum(void)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD error;
    DWORD index;

    probe_phase("enum");
    CreateDirectoryA(q69_at(0, "en"), NULL);
    for (index = 0; index < 6; index++) {
        q69_create(q69_enumed(0, index));
    }
    probe_zero(&found, sizeof(found));
    q69_arm();
    find = FindFirstFileA(q69_at(0, "en\\*.*"), &found);
    error = GetLastError();
    q69_step(0, find != INVALID_HANDLE_VALUE, error, &found);
    if (find != INVALID_HANDLE_VALUE) {
        q69_next(1, find);
        q69_next(2, find);
        /* The entry just returned, then one not reached yet. */
        q69_arm();
        q69_answer("del_e0", (long) DeleteFileA(q69_enumed(0, 0)));
        q69_next(3, find);
        q69_arm();
        q69_answer("del_e3", (long) DeleteFileA(q69_enumed(0, 3)));
        q69_next(4, find);
        q69_arm();
        q69_answer("mk_e6", (long) q69_create(q69_enumed(0, 6)));
        q69_arm();
        q69_answer("mv_e5", (long) MoveFileA(q69_enumed(0, 5), q69_enumed(1, 7)));
        for (index = 5; index < 12; index++) {
            if (!q69_next(index, find)) {
                break;
            }
        }
        q69_arm();
        q69_answer("close", (long) FindClose(find));
    }
    q69_listing("after", q69_at(0, "en\\*.*"), q69_enum_names, 8);

    /* A search whose directory is removed under it. */
    CreateDirectoryA(q69_at(0, "gone"), NULL);
    probe_zero(&found, sizeof(found));
    q69_arm();
    find = FindFirstFileA(q69_at(0, "gone\\*.*"), &found);
    error = GetLastError();
    q69_step(20, find != INVALID_HANDLE_VALUE, error, &found);
    q69_arm();
    q69_answer("rm_open", (long) RemoveDirectoryA(q69_at(0, "gone")));
    if (find != INVALID_HANDLE_VALUE) {
        q69_next(21, find);
        q69_next(22, find);
        q69_arm();
        q69_answer("close", (long) FindClose(find));
    }
    probe_start("exists");
    probe_str("f", "gone");
    probe_u32("e", GetFileAttributesA(q69_at(0, "gone")) != 0xFFFFFFFF);
    probe_end();
    RemoveDirectoryA(q69_at(0, "gone"));
}

/* ---- root ------------------------------------------------------------------ */

static const char *const q69_dot_paths[7] = {
    "C:\\.", "C:\\..", "C:\\...", Q69_WORK "\\.", Q69_WORK "\\..", "C:\\W95T\\..", "C:.",
};

static const char *const q69_dot_names[7] = {
    "root_dot", "root_up", "root_3dot", "work_dot", "work_up", "w95t_up", "drive_dot",
};

static void q69_root(void)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    DWORD error;
    DWORD total = 0;
    DWORD dirs = 0;
    DWORD hidden = 0;
    DWORD system = 0;
    DWORD volume = 0;
    DWORD dots = 0;
    DWORD index;
    DWORD answer;
    DWORD length;
    char *part;
    char names[3][16];

    probe_phase("root");
    for (index = 0; index < 3; index++) {
        names[index][0] = '\0';
    }
    probe_zero(&found, sizeof(found));
    q69_arm();
    find = FindFirstFileA("C:\\*.*", &found);
    error = GetLastError();
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (total < 3) {
                lstrcpynA(names[total], found.cFileName, 13);
            }
            total++;
            dirs += (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            hidden += (found.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) != 0;
            system += (found.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM) != 0;
            volume += (found.dwFileAttributes & 0x00000008) != 0;
            dots += q69_same(found.cFileName, ".") || q69_same(found.cFileName, "..");
            probe_zero(&found, sizeof(found));
        } while (total < 1000 && FindNextFileA(find, &found));
        FindClose(find);
    }
    probe_start("root");
    probe_u32("ok", find != INVALID_HANDLE_VALUE);
    q69_err_as("err", error);
    probe_u32("dots", dots != 0);
    probe_u32("vol", volume != 0);
    probe_u32("hid", hidden != 0);
    probe_u32("sys", system != 0);
    probe_end();
    /* What C:\ holds belongs to this machine. */
    probe_start("rootm");
    probe_u32("n", total);
    probe_u32("dirs", dirs);
    probe_u32("hid", hidden);
    probe_u32("sys", system);
    probe_end();
    probe_start("rootn");
    q69_name_field("n1", "n1x", names[0]);
    q69_name_field("n2", "n2x", names[1]);
    q69_name_field("n3", "n3x", names[2]);
    probe_end();

    for (index = 0; index < 7; index++) {
        q69_arm();
        answer = GetFileAttributesA(q69_dot_paths[index]);
        error = GetLastError();
        probe_start("dga");
        probe_str("c", q69_dot_names[index]);
        probe_hex("a", answer);
        q69_err_as("err", error);
        probe_end();
        probe_zero(&found, sizeof(found));
        q69_arm();
        find = FindFirstFileA(q69_dot_paths[index], &found);
        error = GetLastError();
        probe_start("dff");
        probe_str("c", q69_dot_names[index]);
        probe_u32("ok", find != INVALID_HANDLE_VALUE);
        q69_err_as("err", error);
        if (find != INVALID_HANDLE_VALUE) {
            q69_name_field("n", "nx", found.cFileName);
            probe_hex("a", found.dwFileAttributes);
            FindClose(find);
        }
        probe_end();
        q69_dir[0] = '\0';
        part = (char *) 1;
        q69_arm();
        answer = GetFullPathNameA(q69_dot_paths[index], MAX_PATH, q69_dir, &part);
        error = GetLastError();
        length = answer != 0 && answer < MAX_PATH ? q69_subst(q69_dir) : 0;
        probe_start("dfp");
        probe_str("c", q69_dot_names[index]);
        probe_u32("r", answer);
        q69_err_as("err", error);
        if (part == (char *) 1) {
            probe_str("part", "unset");
        } else if (part == NULL) {
            probe_str("part", "null");
        } else if (part >= q69_dir && part < q69_dir + MAX_PATH) {
            probe_u32("part", (DWORD) (part - q69_dir));
        } else {
            probe_str("part", "other");
        }
        probe_str("p", length != 0 && length <= 24 ? q69_text : "-");
        probe_end();
        if (length > 24) {
            q69_path_line(q69_dot_names[index], length);
        }
    }
}

/* ---- ident ----------------------------------------------------------------- */

static void q69_reopen(const char *label, const char *path, DWORD access)
{
    HANDLE file;
    DWORD error;

    q69_arm();
    file = CreateFileA(path, access, Q69_SHARE_ALL, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    error = GetLastError();
    probe_start("id");
    probe_str("c", label);
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q69_err_as("err", error);
    probe_end();
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
}

static HANDLE q69_hold(const char *label, const char *path)
{
    HANDLE file;
    DWORD error;

    q69_arm();
    file = CreateFileA(path, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    probe_start("hold");
    probe_str("c", label);
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q69_err_as("err", error);
    probe_end();
    return file;
}

static void q69_ident(void)
{
    char short_path[MAX_PATH];
    HANDLE file;
    DWORD answer = 0;

    probe_phase("ident");
    CreateDirectoryA(q69_at(0, "id"), NULL);
    CreateDirectoryA(q69_at(0, "id\\sub"), NULL);
    q69_create(q69_at(0, "id\\Ident Long Name.txt"));
    short_path[0] = '\0';
    if (q69_short_path != NULL) {
        answer = q69_short_path(q69_at(0, "id\\Ident Long Name.txt"), short_path, MAX_PATH);
    }
    file = q69_hold("long", q69_at(0, "id\\Ident Long Name.txt"));
    q69_reopen("alias", q69_at(1, "id\\IDENTL~1.TXT"), GENERIC_READ);
    q69_reopen("dotdot", q69_at(1, "id\\sub\\..\\Ident Long Name.txt"), GENERIC_READ);
    q69_reopen("dot", q69_at(1, "id\\.\\Ident Long Name.txt"), GENERIC_READ);
    q69_reopen("caps", q69_at(1, "ID\\IDENT LONG NAME.TXT"), GENERIC_READ);
    q69_reopen("slash", "C:/W95T/TMP/Q69/id/Ident Long Name.txt", GENERIC_READ);
    q69_reopen("noaccess", q69_at(1, "id\\Ident Long Name.txt"), 0);
    if (answer != 0 && answer < MAX_PATH) {
        q69_reopen("short", short_path, GENERIC_READ);
    }
    SetCurrentDirectoryA(q69_at(1, "id"));
    q69_reopen("relative", "Ident Long Name.txt", GENERIC_READ);
    q69_reopen("rel_alias", "IDENTL~1.TXT", GENERIC_READ);
    q69_reopen("drive_rel", "C:Ident Long Name.txt", GENERIC_READ);
    SetCurrentDirectoryA(q69_original[0] != '\0' ? q69_original : "C:\\");
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
    /* The other way round: held by the alias, opened by the long name. */
    file = q69_hold("alias", q69_at(0, "id\\IDENTL~1.TXT"));
    q69_reopen("long", q69_at(1, "id\\Ident Long Name.txt"), GENERIC_READ);
    q69_reopen("alias", q69_at(1, "id\\identl~1.txt"), GENERIC_READ);
    if (file != INVALID_HANDLE_VALUE) {
        CloseHandle(file);
    }
}

/* ---- maxpath --------------------------------------------------------------- */

/* The work directory, a backslash, then @p letter up to @p total characters. */
static void q69_fill(char *out, DWORD total, char letter)
{
    DWORD used;

    lstrcpyA(out, Q69_WORK "\\");
    used = (DWORD) lstrlenA(out);
    while (used < total && used + 1 < Q69_LONG) {
        out[used++] = letter;
    }
    out[used] = '\0';
}

static const DWORD q69_dir_lengths[12] = {
    240, 244, 245, 246, 247, 248, 249, 250, 255, 258, 259, 260,
};
static const DWORD q69_find_lengths[5] = {257, 258, 259, 260, 261};
static const DWORD q69_full_lengths[6] = {258, 259, 260, 261, 300, 271};

static void q69_maxpath(void)
{
    char *part;
    DWORD index;
    DWORD error;
    DWORD answer;
    DWORD longest = 0;
    BOOL done;
    BOOL exists;
    HANDLE find;
    HANDLE file;
    WIN32_FIND_DATAA found;

    probe_phase("maxpath");
    for (index = 0; index < 12; index++) {
        q69_fill(q69_file, q69_dir_lengths[index], 'd');
        q69_arm();
        done = CreateDirectoryA(q69_file, NULL);
        error = GetLastError();
        exists = GetFileAttributesA(q69_file) != 0xFFFFFFFF;
        probe_start("md");
        probe_u32("len", (DWORD) lstrlenA(q69_file));
        probe_u32("ok", done != 0);
        q69_err_as("err", error);
        probe_u32("e", exists != 0);
        probe_end();
        if (done) {
            longest = q69_dir_lengths[index];
            q69_arm();
            q69_answer("rd", (long) RemoveDirectoryA(q69_file));
        }
    }
    if (longest != 0) {
        q69_fill(q69_file, longest, 'd');
        CreateDirectoryA(q69_file, NULL);
        q69_arm();
        done = SetCurrentDirectoryA(q69_file);
        error = GetLastError();
        probe_start("scd");
        probe_u32("len", longest);
        probe_u32("ok", done != 0);
        q69_err_as("err", error);
        probe_end();
        q69_text[0] = '\0';
        q69_arm();
        q69_answer("gcd", (long) GetCurrentDirectoryA(Q69_LONG, q69_text));
        q69_arm();
        file = CreateFileA("x.txt", Q69_RW, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        q69_answer("rel_mk", (long) (file != INVALID_HANDLE_VALUE));
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
            DeleteFileA("x.txt");
        }
        SetCurrentDirectoryA(Q69_WORK);
        lstrcatA(q69_file, "\\");
        q69_arm();
        done = SetCurrentDirectoryA(q69_file);
        error = GetLastError();
        probe_start("scd");
        probe_u32("len", longest + 1);
        probe_u32("ok", done != 0);
        q69_err_as("err", error);
        probe_end();
        SetCurrentDirectoryA(Q69_WORK);
        q69_fill(q69_file, longest, 'd');
        RemoveDirectoryA(q69_file);
    }
    for (index = 0; index < 3; index++) {
        q69_fill(q69_file, 259 + index, 's');
        q69_arm();
        done = SetCurrentDirectoryA(q69_file);
        error = GetLastError();
        probe_start("scd");
        probe_u32("len", 259 + index);
        probe_u32("ok", done != 0);
        q69_err_as("err", error);
        probe_end();
        SetCurrentDirectoryA(Q69_WORK);
    }
    for (index = 0; index < 5; index++) {
        q69_fill(q69_file, q69_find_lengths[index] - 1, 'p');
        lstrcatA(q69_file, "*");
        probe_zero(&found, sizeof(found));
        q69_arm();
        find = FindFirstFileA(q69_file, &found);
        error = GetLastError();
        probe_start("ffl");
        probe_u32("len", (DWORD) lstrlenA(q69_file));
        probe_u32("ok", find != INVALID_HANDLE_VALUE);
        q69_err_as("err", error);
        probe_end();
        if (find != INVALID_HANDLE_VALUE) {
            FindClose(find);
        }
    }
    /* Relative names, from the work directory, whose full paths are that long. */
    SetCurrentDirectoryA(Q69_WORK);
    for (index = 0; index < 6; index++) {
        q69_fill(q69_file, q69_full_lengths[index], 'g');
        q69_text[0] = '\0';
        part = NULL;
        q69_arm();
        answer = GetFullPathNameA(q69_file + 16, Q69_LONG, q69_text, &part);
        error = GetLastError();
        probe_start("gfl");
        probe_u32("len", q69_full_lengths[index]);
        probe_u32("cap", Q69_LONG);
        probe_u32("r", answer);
        q69_err_as("err", error);
        probe_u32("same", answer != 0 && q69_same(q69_text, q69_file));
        probe_end();
        q69_text[0] = '\0';
        q69_arm();
        answer = GetFullPathNameA(q69_file + 16, MAX_PATH, q69_text, &part);
        error = GetLastError();
        probe_start("gfl");
        probe_u32("len", q69_full_lengths[index]);
        probe_u32("cap", MAX_PATH);
        probe_u32("r", answer);
        q69_err_as("err", error);
        probe_end();
    }
    /* A name of 255 characters and one of 256, beside the work directory's 16. */
    for (index = 255; index <= 256; index++) {
        q69_fill(q69_file, 16 + index, 'c');
        q69_arm();
        file = CreateFileA(q69_file + 16, Q69_RW, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL,
                           NULL);
        error = GetLastError();
        probe_start("cmp");
        probe_u32("len", index);
        probe_u32("ok", file != INVALID_HANDLE_VALUE);
        q69_err_as("err", error);
        probe_end();
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
            DeleteFileA(q69_file + 16);
        }
    }
    SetCurrentDirectoryA(q69_original[0] != '\0' ? q69_original : "C:\\");
}

/* ---- dev ------------------------------------------------------------------- */

static const char *const q69_devices[9] = {
    "CON", "NUL", "AUX", "PRN", "COM1", "LPT1", "COM5", "LPT4", "CLOCK$",
};

static const char *const q69_forms[5] = {"bare", "txt", "colon", "dir", "dot"};

static void q69_device_name(char *out, const char *device, DWORD form)
{
    out[0] = '\0';
    if (form == 3) {
        lstrcpyA(out, Q69_WORK "\\");
    }
    lstrcatA(out, device);
    if (form == 1) {
        lstrcatA(out, ".txt");
    } else if (form == 2) {
        lstrcatA(out, ":");
    } else if (form == 4) {
        lstrcatA(out, ".");
    }
}

static void q69_device(DWORD device, DWORD form)
{
    WIN32_FIND_DATAA found;
    HANDLE find;
    HANDLE file;
    DWORD attributes;
    DWORD attribute_error;
    DWORD find_error;
    DWORD open_error;
    DWORD type = 0;

    q69_device_name(q69_file, q69_devices[device], form);
    q69_arm();
    attributes = GetFileAttributesA(q69_file);
    attribute_error = GetLastError();
    probe_zero(&found, sizeof(found));
    q69_arm();
    find = FindFirstFileA(q69_file, &found);
    find_error = GetLastError();
    if (find != INVALID_HANDLE_VALUE) {
        FindClose(find);
    }
    q69_arm();
    file = CreateFileA(q69_file, 0, Q69_SHARE_ALL, NULL, OPEN_EXISTING, 0, NULL);
    open_error = GetLastError();
    if (file != INVALID_HANDLE_VALUE) {
        type = GetFileType(file);
        CloseHandle(file);
    }
    probe_start("dv");
    probe_str("d", q69_devices[device]);
    probe_str("f", q69_forms[form]);
    probe_hex("a", attributes);
    q69_err_as("ae", attribute_error);
    probe_u32("fo", find != INVALID_HANDLE_VALUE);
    q69_err_as("fe", find_error);
    probe_u32("co", file != INVALID_HANDLE_VALUE);
    q69_err_as("ce", open_error);
    if (file != INVALID_HANDLE_VALUE) {
        probe_u32("ty", type);
    }
    probe_end();
    if (find != INVALID_HANDLE_VALUE) {
        probe_start("dvn");
        probe_str("d", q69_devices[device]);
        probe_str("f", q69_forms[form]);
        q69_name_field("n", "nx", found.cFileName);
        q69_name_field("alt", "altx", found.cAlternateFileName);
        probe_hex("a", found.dwFileAttributes);
        probe_u32("sz", found.nFileSizeLow);
        probe_end();
    }
}

static void q69_devices_phase(void)
{
    WIN32_FIND_DATAA found;
    HANDLE file;
    HANDLE find;
    DWORD device;
    DWORD form;
    DWORD written = 0;
    DWORD error;
    DWORD count = 0;
    BOOL done;

    probe_phase("dev");
    for (device = 0; device < 9; device++) {
        for (form = 0; form < 5; form++) {
            q69_device(device, form);
        }
    }
    /* CREATE_ALWAYS on a device name with an extension, in the work directory. */
    q69_arm();
    file = CreateFileA(q69_at(0, "NUL.txt"), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                       FILE_ATTRIBUTE_NORMAL, NULL);
    error = GetLastError();
    probe_start("nulmk");
    probe_u32("ok", file != INVALID_HANDLE_VALUE);
    q69_err_as("err", error);
    if (file != INVALID_HANDLE_VALUE) {
        probe_u32("ty", GetFileType(file));
    }
    probe_end();
    if (file != INVALID_HANDLE_VALUE) {
        q69_arm();
        done = WriteFile(file, "abc", 3, &written, NULL);
        error = GetLastError();
        probe_start("nulwr");
        probe_u32("ok", done != 0);
        probe_u32("n", written);
        q69_err_as("err", error);
        probe_s32("size", (long) GetFileSize(file, NULL));
        probe_end();
        CloseHandle(file);
    }
    /* Whatever appeared in the work directory, then its removal by the alias. */
    probe_zero(&found, sizeof(found));
    find = FindFirstFileA(q69_at(0, "NUL*"), &found);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            q69_entry("nul", count, &found);
            count++;
            if (found.cAlternateFileName[0] != '\0') {
                q69_arm();
                q69_answer("del_alias", (long) DeleteFileA(q69_at(1, found.cAlternateFileName)));
            } else {
                q69_arm();
                q69_answer("del_name", (long) DeleteFileA(q69_at(1, found.cFileName)));
            }
            probe_zero(&found, sizeof(found));
        } while (count < 4 && FindNextFileA(find, &found));
        FindClose(find);
    }
    probe_start("nulfound");
    probe_u32("n", count);
    probe_end();
}

void w95t_entry(void)
{
    BOOL made;
    DWORD error;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    probe_begin(Q69_ID);
    q69_short_path =
        (Q69ShortPath) GetProcAddress(GetModuleHandleA("KERNEL32.DLL"), "GetShortPathNameA");
    if (q69_short_path == NULL) {
        probe_start("sp");
        probe_str("missing", "GetShortPathNameA");
        probe_end();
    }
    q69_original[0] = '\0';
    GetCurrentDirectoryA(MAX_PATH, q69_original);
    CreateDirectoryA(Q69_TMP, NULL);
    q69_wipe(Q69_WORK, 0);
    q69_arm();
    made = CreateDirectoryA(Q69_WORK, NULL);
    error = GetLastError();
    probe_start("work");
    probe_u32("made", made != 0);
    q69_err_as("err", error);
    probe_end();
    probe_check(made, "work directory");
    if (made) {
        q69_wild();
        q69_alias();
        q69_slots();
        q69_enum();
        q69_root();
        q69_ident();
        q69_maxpath();
        q69_devices_phase();
        probe_phase("cleanup");
        if (q69_original[0] != '\0') {
            SetCurrentDirectoryA(q69_original);
        }
        q69_wipe(Q69_WORK, 0);
        probe_start("cleanup");
        probe_u32("gone", GetFileAttributesA(Q69_WORK) == 0xFFFFFFFF);
        probe_end();
        q69_text[0] = '\0';
        GetCurrentDirectoryA(MAX_PATH, q69_text);
        probe_start("cwd_back");
        probe_str("same", q69_same(q69_text, q69_original) ? "yes" : "no");
        probe_end();
        RemoveDirectoryA(Q69_TMP);
    }
    probe_finish();
}
