/*
 * Copyright 2027 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SHFileOperationA with long lists by chance: 40 to 300 of the 300 files of a
 * folder, by their whole paths, from the folder itself, or some so and some so,
 * deleted for good or into the Recycle Bin, copied or moved into another folder or
 * to names of their own; a third of the lists end with the name in which a room
 * of 4,096 bytes does. 0 means that all of it is done, as on Windows 95. Whatever
 * else is answered, a copy or a move has done nothing, a deletion has taken the
 * files from the list's beginning on and none behind them; and every file that
 * was not named, or not taken, is there with what it held, in the folder the
 * program is in and in the drive's root too.
 *
 * "rounds N" and "seed N" are its words; it says how many rounds were right, or
 * what the first wrong one did.
 */

#include "app_box_watch.h"

typedef struct __attribute__((packed))
{
    void *hwnd;
    UINT wFunc;
    const char *pFrom;
    const char *pTo;
    unsigned short fFlags;
    int fAnyOperationsAborted;
    void *hNameMappings;
    const char *lpszProgressTitle;
} SHFILEOPSTRUCTA;

IMPORTED int __stdcall SHFileOperationA(SHFILEOPSTRUCTA *operation);

#define FO_MOVE 1U
#define FO_COPY 2U
#define FO_DELETE 3U
#define FOF_MULTIDESTFILES 0x0001U
#define FOF_SILENT 0x0004U
#define FOF_NOCONFIRMATION 0x0010U
#define FOF_ALLOWUNDO 0x0040U

#define FILES 300
#define NAMES_FEWEST 40
/* What a list had room for once, its end included. */
#define ROOM 4096UL
/* How many of them are read through after each call. */
#define READ_THROUGH 12
/* The bin takes its time. */
#define BIN_ROUNDS 2

static const char folder[] = "C:\\A folder with a name so long that fifty of its files fill\\";
static const char taken[] = "C:\\Taken\\";
static const char witness[] = "C:\\WITNESS.TXT";

typedef struct
{
    const char *said;
    UINT function;
    UINT flags;
} Way;

static const Way ways[] = {
    {"deleted", FO_DELETE, 0},
    {"into the bin", FO_DELETE, FOF_ALLOWUNDO},
    {"copied into a folder", FO_COPY, 0},
    {"moved into a folder", FO_MOVE, 0},
    {"copied to other names", FO_COPY, FOF_MULTIDESTFILES},
    {"moved to other names", FO_MOVE, FOF_MULTIDESTFILES},
};
#define WAYS (sizeof(ways) / sizeof(ways[0]))
#define INTO_BIN 1

static char from[FILES * 100 + 1];
static char to[FILES * 100 + 1];
static WIN32_FIND_DATAA found;
/* The files that are to be in each of the two folders. */
static char is_here[FILES];
static char is_taken[FILES];
/* Those that are. */
static char seen_here[FILES];
static char seen_taken[FILES];
static char bytes[FILES + 2];
static DWORD chance;
/* What lies in the root beside all this. */
static DWORD strangers;

static DWORD any(DWORD below)
{
    chance = chance * 1103515245UL + 12345UL;

    return (chance >> 12) % below;
}

static char *add(char *out, const char *text)
{
    while (*text != '\0') {
        *out++ = *text++;
    }
    *out = '\0';

    return out;
}

static char *add_digits(char *out, DWORD number)
{
    *out++ = (char) ('0' + number / 100);
    *out++ = (char) ('0' + number / 10 % 10);
    *out++ = (char) ('0' + number % 10);
    *out = '\0';

    return out;
}

/* A file's path in the one folder or in the other, where it may have another name. */
static char *path_of(char *out, const char *in, DWORD number, int other)
{
    out = add(out, in);
    out = add(out, other ? "Other " : "File ");
    out = add_digits(out, number);

    return add(out, " of many.txt");
}

/* A file as long as its number and one more, each of its bytes the number's last eight bits. */
static int write_file(const char *path, DWORD number)
{
    DWORD done = 0;
    void *file;

    for (DWORD at = 0; at <= number; at++) {
        bytes[at] = (char) number;
    }
    file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_ARCHIVE, 0);
    if (file == NO_HANDLE) {
        return 0;
    }
    WriteFile(file, bytes, number + 1, &done, 0);
    CloseHandle(file);

    return done == number + 1;
}

static int holds_its_own(const char *path, DWORD number)
{
    DWORD done = 0;
    void *file = CreateFileA(path, GENERIC_READ, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);

    if (file == NO_HANDLE) {
        return 0;
    }
    ReadFile(file, bytes, sizeof(bytes), &done, 0);
    CloseHandle(file);
    for (DWORD at = 0; at < done; at++) {
        if (bytes[at] != (char) number) {
            return 0;
        }
    }

    return done == number + 1;
}

static int wrong(const char *what, DWORD number)
{
    put("=wrong: ");
    put(what);
    put(" ");
    put_number(number);
    put(", ");

    return 0;
}

/*
 * Which files a folder has, by one look through it: each is known by its name, and
 * is as long as its number says. false for anything else that is there.
 */
static int look_through(const char *in, int other, char seen[FILES])
{
    char pattern[120];
    void *search;
    int right = 1;

    for (DWORD number = 0; number < FILES; number++) {
        seen[number] = 0;
    }
    add(add(pattern, in), "*.*");
    search = FindFirstFileA(pattern, &found);
    if (search == NO_HANDLE) {
        return 0;
    }
    do {
        const char *name = found.cFileName;
        DWORD first = other ? 6 : 5;
        DWORD number;

        if (name[0] == '.') {
            continue;
        }
        number = app_strlen(name) == first + 3 + 12
                     ? (DWORD) ((name[first] - '0') * 100 + (name[first + 1] - '0') * 10 +
                                (name[first + 2] - '0'))
                     : FILES;
        if (number >= FILES || seen[number] || found.nFileSizeLow != number + 1) {
            right = 0;
        } else {
            seen[number] = 1;
        }
    } while (FindNextFileA(search, &found));
    FindClose(search);

    return right;
}

static DWORD count_in_root(void)
{
    DWORD count = 0;
    void *search = FindFirstFileA("C:\\*.*", &found);

    if (search == NO_HANDLE) {
        return 0;
    }
    do {
        count++;
    } while (FindNextFileA(search, &found));
    FindClose(search);

    return count;
}

/* What was seen is what is to be; a few of them are read through. */
static int all_is_right(int other)
{
    char path[120];

    for (DWORD number = 0; number < FILES; number++) {
        if (seen_here[number] != is_here[number]) {
            return wrong("not as it was, number", number);
        }
        if (seen_taken[number] != is_taken[number]) {
            return wrong("not as it came, number", number);
        }
    }
    for (int times = 0; times < READ_THROUGH; times++) {
        DWORD number = any(FILES);

        path_of(path, is_here[number] ? folder : taken, number, is_here[number] ? 0 : other);
        if ((is_here[number] || is_taken[number]) && !holds_its_own(path, number)) {
            return wrong("it holds something else, number", number);
        }
    }
    if (!holds_its_own(witness, 0) || count_in_root() != strangers) {
        return wrong("something else in the root, of", strangers);
    }

    return 1;
}

static int one_round(void)
{
    static const DWORD steps[] = {1, 1, 7, 11, 13};
    static DWORD bins;
    SHFILEOPSTRUCTA operation;
    char path[120];
    char *source = from;
    char *target = to;
    DWORD which = any(WAYS);
    DWORD count = NAMES_FEWEST + any(FILES - NAMES_FEWEST + 1);
    DWORD first = any(FILES);
    DWORD step = steps[any(5)];
    int from_folder = any(2) == 0;
    /* Of a hundred names, how many are written from the folder. */
    DWORD part = from_folder ? 20 + any(5) * 20 : 0;
    int ends_in_a_name = any(3) == 0;
    int other;
    int answer;
    int ended = 0;
    DWORD done = 0;

    if (which == INTO_BIN && bins++ >= BIN_ROUNDS) {
        which = 0;
    }
    other = (ways[which].flags & FOF_MULTIDESTFILES) != 0;
    for (DWORD number = 0; number < FILES; number++) {
        path_of(path, folder, number, 0);
        if (!is_here[number] && !write_file(path, number)) {
            return wrong("not made, number", number);
        }
        is_here[number] = 1;
    }
    for (DWORD at = 0; at < count; at++) {
        DWORD number = (first + at * step) % FILES;

        source = path_of(source, any(100) < part ? "" : folder, number, 0) + 1;
        if (other) {
            target = path_of(target, taken, number, 1) + 1;
        }
        if (ends_in_a_name && source + 1 > from + ROOM) {
            count = at + 1;
        }
    }
    *source = '\0';
    if (!other) {
        target = add(target, "C:\\Taken") + 1;
    }
    *target = '\0';
    SetCurrentDirectoryA(from_folder ? folder : "C:\\");
    operation.hwnd = 0;
    operation.wFunc = ways[which].function;
    operation.pFrom = from;
    operation.pTo = operation.wFunc == FO_DELETE ? 0 : to;
    operation.fFlags = (unsigned short) (ways[which].flags | FOF_SILENT | FOF_NOCONFIRMATION);
    operation.fAnyOperationsAborted = 0;
    operation.hNameMappings = 0;
    operation.lpszProgressTitle = 0;
    watch_begin();
    answer = SHFileOperationA(&operation);
    watch_end();
    SetCurrentDirectoryA("C:\\");

    if (!look_through(folder, 0, seen_here) || !look_through(taken, other, seen_taken)) {
        return wrong("something that is none of the files, answered", (DWORD) answer);
    }
    /* What was done, from the list's beginning on. */
    for (DWORD at = 0; at < count; at++) {
        DWORD number = (first + at * step) % FILES;
        int is_done = operation.wFunc == FO_COPY ? seen_taken[number] : !seen_here[number];

        ended = ended || !is_done;
        if (!ended) {
            done++;
            is_here[number] = operation.wFunc == FO_COPY;
            is_taken[number] = operation.wFunc != FO_DELETE;
        }
    }
    answer = (answer == 0 ? done == count : operation.wFunc == FO_DELETE || done == 0) &&
             all_is_right(other);
    if (!answer) {
        put(ways[which].said);
        put(from_folder ? ", the program in the folder, " : ", ");
        put_number(count);
        put(" names, done ");
        put_number(done);
    }
    for (DWORD number = 0; number < FILES; number++) {
        if (is_taken[number]) {
            path_of(path, taken, number, other);
            DeleteFileA(path);
            is_taken[number] = 0;
        }
    }

    return answer;
}

/* The number after a word of the command line, or @p otherwise. */
static DWORD number_after(const char *word, DWORD otherwise)
{
    DWORD length = app_strlen(word);

    for (const char *at = GetCommandLineA(); *at != '\0'; at++) {
        if (app_strlen(at) > length && app_bytes_equal(at, word, length)) {
            DWORD number = 0;

            for (at += length; *at >= '0' && *at <= '9'; at++) {
                number = number * 10 + (DWORD) (*at - '0');
            }
            return number;
        }
    }

    return otherwise;
}

void mainCRTStartup(void)
{
    DWORD rounds = number_after("rounds ", 12);
    char path[120];

    chance = number_after("seed ", 1) * 2654435761UL;
    add(path, folder);
    path[app_strlen(path) - 1] = '\0';
    CreateDirectoryA(path, 0);
    CreateDirectoryA("C:\\Taken", 0);
    CreateDirectoryA("C:\\RECYCLED", 0);
    write_file(witness, 0);
    strangers = count_in_root();
    watch_start(IDYES);
    for (DWORD number = 1; number <= rounds; number++) {
        if (!one_round()) {
            put(", in round ");
            put_number(number);
            put(watched.boxes);
            say_line();
            ExitProcess(1);
        }
    }
    put("=");
    put_number(rounds);
    put(" rounds, and every file is where it is to be");
    say_line();

    ExitProcess(0);
}
