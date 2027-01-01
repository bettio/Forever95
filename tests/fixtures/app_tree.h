/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is Windows program code, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A small tree on C: for the fixtures that delete, copy and move files by every
 * spelling of a name. Each file holds its own letter four times, so that it is
 * known wherever it turns up, and beside what a call names there is always
 * something that it does not: a call that takes more than it was given shows.
 * With it, what such a fixture needs to say a line for each call and to answer
 * the boxes a call shows.
 */

#ifndef APP_TREE_H
#define APP_TREE_H

#include "app_support.h"

typedef unsigned long DWORD;
typedef unsigned int UINT;

typedef struct
{
    DWORD dwFileAttributes;
    DWORD times[6];
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved[2];
    char cFileName[260];
    char cAlternateFileName[14];
} WIN32_FIND_DATAA;

#define IMPORTED __declspec(dllimport)

IMPORTED void *__stdcall CreateFileA(const char *name, DWORD access, DWORD share, void *security,
                                     DWORD disposition, DWORD flags, void *template_file);
IMPORTED int __stdcall ReadFile(void *file, void *bytes, DWORD count, DWORD *done,
                                void *overlapped);
IMPORTED int __stdcall CloseHandle(void *handle);
IMPORTED int __stdcall CreateDirectoryA(const char *name, void *security);
IMPORTED int __stdcall RemoveDirectoryA(const char *name);
IMPORTED int __stdcall DeleteFileA(const char *name);
IMPORTED DWORD __stdcall GetFileAttributesA(const char *name);
IMPORTED int __stdcall SetFileAttributesA(const char *name, DWORD attributes);
IMPORTED int __stdcall SetCurrentDirectoryA(const char *name);
IMPORTED void *__stdcall FindFirstFileA(const char *name, WIN32_FIND_DATAA *data);
IMPORTED int __stdcall FindNextFileA(void *search, WIN32_FIND_DATAA *data);
IMPORTED int __stdcall FindClose(void *search);
IMPORTED DWORD __stdcall GetLastError(void);
IMPORTED void __stdcall SetLastError(DWORD error);
IMPORTED const char *__stdcall GetCommandLineA(void);

#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define SHARE_ALL 3UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define FILE_ATTRIBUTE_READONLY 0x01UL
#define FILE_ATTRIBUTE_DIRECTORY 0x10UL
#define FILE_ATTRIBUTE_ARCHIVE 0x20UL
#define NO_ATTRIBUTES 0xFFFFFFFFUL
#define NO_HANDLE ((void *) (-1L))

/* A line of what was found, said whole: the kernel's log keeps the first 128 characters of one. */
static char tree_line[512];
static DWORD tree_line_length;

static void put(const char *text)
{
    while (*text != '\0' && tree_line_length + 1 < sizeof(tree_line)) {
        tree_line[tree_line_length++] = *text++;
    }
    tree_line[tree_line_length] = '\0';
}

static void put_letter(char letter)
{
    char text[2];

    text[0] = letter;
    text[1] = '\0';
    put(text);
}

static void put_number(DWORD number)
{
    char digits[11];

    app_dec(number, digits);
    put(digits);
}

/* A name as it was given, a control character as ^ and its letter. */
static void put_name(const char *name)
{
    for (; *name != '\0'; name++) {
        if ((unsigned char) *name < ' ') {
            put_letter('^');
            put_letter((char) (*name + '@'));
        } else {
            put_letter(*name);
        }
    }
}

/* A list of names, each ended by its NUL and the list by one more. */
static void put_names(const char *names)
{
    const char *between = "";

    do {
        put(between);
        put_letter('"');
        put_name(names);
        put_letter('"');
        names += app_strlen(names) + 1;
        between = ", ";
    } while (*names != '\0');
}

static void say_line(void)
{
    /* One that is too long is cut, but it ends. */
    if (tree_line_length + 1 == sizeof(tree_line)) {
        tree_line_length--;
    }
    put("\n");
    app_write_text(GetStdHandle(STD_OUTPUT_HANDLE), tree_line);
    tree_line_length = 0;
    tree_line[0] = '\0';
}

typedef struct
{
    char letter;
    const char *path;
} TreeEntry;

/* One without a '.' in its path is a folder. */
static const TreeEntry tree[] = {
    {'F', "C:\\FO"},
    {'1', "C:\\FO\\ONE.TXT"},
    {'S', "C:\\FO\\SUB"},
    {'2', "C:\\FO\\SUB\\TWO.TXT"},
    {'L', "C:\\Long Folder"},
    {'N', "C:\\Long Folder\\A Long Name.txt"},
    {'O', "C:\\OTHER"},
    {'K', "C:\\OTHER\\KEEP.TXT"},
    {'D', "C:\\OTHER\\DEEP"},
    {'k', "C:\\OTHER\\DEEP\\KEEP2.TXT"},
    {'R', "C:\\ROOT.TXT"},
};

#define TREE_ENTRIES (sizeof(tree) / sizeof(tree[0]))

static int is_folder_entry(const TreeEntry *entry)
{
    for (const char *at = entry->path; *at != '\0'; at++) {
        if (*at == '.') {
            return 0;
        }
    }

    return 1;
}

/* A file's letter, '!' for one that holds anything else, '-' for none. */
static char letter_in(const char *path)
{
    char bytes[8];
    DWORD count = 0;
    void *file = CreateFileA(path, GENERIC_READ, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);

    if (file == NO_HANDLE) {
        return '-';
    }
    if (!ReadFile(file, bytes, sizeof(bytes), &count, 0)) {
        count = 0;
    }
    CloseHandle(file);

    return count == 4 && bytes[1] == bytes[0] && bytes[2] == bytes[0] && bytes[3] == bytes[0]
               ? bytes[0]
               : '!';
}

static void write_letter(const char *path, char letter)
{
    char bytes[4];
    DWORD count;
    void *file;

    for (int at = 0; at < 4; at++) {
        bytes[at] = letter;
    }
    SetFileAttributesA(path, FILE_ATTRIBUTE_ARCHIVE);
    file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
    if (file != NO_HANDLE) {
        WriteFile(file, bytes, sizeof(bytes), &count, 0);
        CloseHandle(file);
    }
}

static int is_dots(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

static void join(char *out, const char *folder, const char *name)
{
    DWORD length = 0;

    while (*folder != '\0') {
        out[length++] = *folder++;
    }
    if (out[length - 1] != '\\') {
        out[length++] = '\\';
    }
    while (*name != '\0') {
        out[length++] = *name++;
    }
    out[length] = '\0';
}

/* The same for a name in other letters, which a file made anew may have from one that was there before. */
static DWORD name_hash(const char *name)
{
    DWORD hash = 2166136261UL;

    for (; *name != '\0'; name++) {
        unsigned char letter = (unsigned char) *name;

        hash = (hash ^ (letter >= 'a' && letter <= 'z' ? letter - 0x20 : letter)) * 16777619UL;
    }

    return hash;
}

/* What C:\ held when the program began, each by its path's hash, and the bin: none of it is the fixture's. */
static DWORD root_was[128];
static DWORD root_count;

static void note_root(void)
{
    static WIN32_FIND_DATAA found;
    char path[300];
    void *search = FindFirstFileA("C:\\*.*", &found);

    root_was[root_count++] = name_hash("C:\\RECYCLED");
    if (search == NO_HANDLE) {
        return;
    }
    do {
        join(path, "C:\\", found.cFileName);
        if (root_count < sizeof(root_was) / sizeof(root_was[0])) {
            root_was[root_count++] = name_hash(path);
        }
    } while (FindNextFileA(search, &found));
    FindClose(search);
}

static int is_known(const char *path)
{
    DWORD hash = name_hash(path);

    for (DWORD at = 0; at < TREE_ENTRIES; at++) {
        if (name_hash(tree[at].path) == hash) {
            return 1;
        }
    }
    for (DWORD at = 0; at < root_count; at++) {
        if (root_was[at] == hash) {
            return 1;
        }
    }

    return 0;
}

/*
 * What a folder holds beside the tree's own: each with its letter, '/' for a
 * folder, whose own are then said too; or all of it taken away again.
 */
static void each_other(const char *folder, int away)
{
    static WIN32_FIND_DATAA found;
    char names[8][80];
    int count = 0;
    char path[300];
    void *search;

    join(path, folder, "*.*");
    search = FindFirstFileA(path, &found);
    if (search == NO_HANDLE) {
        return;
    }
    do {
        join(path, folder, found.cFileName);
        if (!is_dots(found.cFileName) && !is_known(path) && count < 8 &&
            app_strlen(found.cFileName) < 80) {
            DWORD at = 0;

            while ((names[count][at] = found.cFileName[at]) != '\0') {
                at++;
            }
            count++;
        }
    } while (FindNextFileA(search, &found));
    FindClose(search);

    for (int number = 0; number < count; number++) {
        int is_folder;

        join(path, folder, names[number]);
        is_folder = (GetFileAttributesA(path) & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (!away) {
            put(" +");
            put_name(path + 3);
            put(is_folder ? "/" : "=");
            if (!is_folder) {
                put_letter(letter_in(path));
            }
        }
        if (is_folder) {
            each_other(path, away);
        }
        if (away) {
            SetFileAttributesA(path, FILE_ATTRIBUTE_ARCHIVE);
            if (is_folder) {
                RemoveDirectoryA(path);
            } else {
                DeleteFileA(path);
            }
        }
    }
}

static void each_beside(int away)
{
    each_other("C:\\", away);
    for (DWORD at = 0; at < TREE_ENTRIES; at++) {
        if (is_folder_entry(&tree[at])) {
            each_other(tree[at].path, away);
        }
    }
}

/* The tree as it is to be before a call: nothing beside it, each file with its own letter. */
static void make_tree(void)
{
    SetCurrentDirectoryA("C:\\");
    if (root_count == 0) {
        note_root();
    }
    each_beside(1);
    for (DWORD at = 0; at < TREE_ENTRIES; at++) {
        if (is_folder_entry(&tree[at])) {
            CreateDirectoryA(tree[at].path, 0);
        } else {
            write_letter(tree[at].path, tree[at].letter);
        }
    }
}

/* What is there: each folder's letter and the letter in each file, '-' for what is gone; the new. */
static void put_tree(void)
{
    put(" ");
    for (DWORD at = 0; at < TREE_ENTRIES; at++) {
        if (!is_folder_entry(&tree[at])) {
            put_letter(letter_in(tree[at].path));
        } else {
            put_letter(GetFileAttributesA(tree[at].path) == NO_ATTRIBUTES ? '-' : tree[at].letter);
        }
    }
    each_beside(0);
}

/* Whether the program was started with a word. */
static int is_told(const char *word)
{
    DWORD length = app_strlen(word);

    for (const char *at = GetCommandLineA(); *at != '\0'; at++) {
        if (app_strlen(at) >= length && app_bytes_equal(at, word, length)) {
            return 1;
        }
    }

    return 0;
}

#endif /* APP_TREE_H */
