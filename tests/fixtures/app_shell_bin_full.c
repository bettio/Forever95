/*
 * Copyright 2027 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Files thrown into the Recycle Bin when the disk is full: what the bin notes of
 * them asks for room of its own. A file that is in the bin's folder and that the
 * bin knows nothing of is as good as lost, so there is to be none. Sixty files
 * go, in one call, one by one and with their folder: none is gone, and as many
 * came into the bin's folder as into what it notes. Where the bin has no list yet,
 * they are in the bin before it can note them, and have to come out again. Then an
 * INI file that has to grow there, and both while another thread takes every
 * cluster that comes free. With the word "odd", a list of the bin's that is
 * damaged, held or gone; with "memory", a disk in memory, which is used up and
 * tells of plenty of room.
 *
 * Windows 95 takes every file and answers 0 (Q138BIN): it has the list in memory,
 * and writes it when there is room again. The INI file it has kept once and
 * emptied once; a new one is not there, as here. "numbers" says how many of each.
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
IMPORTED int __stdcall WritePrivateProfileStringA(const char *section, const char *key,
                                                  const char *value, const char *file);
IMPORTED DWORD __stdcall SetFilePointer(void *file, long distance, long *high, DWORD method);
IMPORTED int __stdcall SetEndOfFile(void *file);
IMPORTED int __stdcall SetFileAttributesA(const char *file, DWORD attributes);
IMPORTED int __stdcall GetDiskFreeSpaceA(const char *root, DWORD *sectors, DWORD *bytes,
                                         DWORD *free_clusters, DWORD *clusters);

#define FO_DELETE 3U
#define FOF_SILENT 0x0004U
#define FOF_NOCONFIRMATION 0x0010U
#define FOF_ALLOWUNDO 0x0040U
#define NO_ATTRIBUTES 0xFFFFFFFFUL
#define FILES 60
#define RECORD_SIZE 280UL
#define HEADER_SIZE 20UL
#define FILLERS 8

static char names[FILES * 24 + 1];
static WIN32_FIND_DATAA found;

static char *path_of(char *out, const char *folder, DWORD number)
{
    while (*folder != '\0') {
        *out++ = *folder++;
    }
    *out++ = (char) ('0' + number / 10);
    *out++ = (char) ('0' + number % 10);
    *out++ = '.';
    *out++ = 'T';
    *out = '\0';

    return out;
}

static void make(const char *path)
{
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_ARCHIVE, 0);
    DWORD done;

    if (file != NO_HANDLE) {
        WriteFile(file, "one", 4, &done, 0);
        CloseHandle(file);
    }
}

static DWORD count_in(const char *pattern)
{
    DWORD count = 0;
    void *search = FindFirstFileA(pattern, &found);

    if (search == NO_HANDLE) {
        return 0;
    }
    do {
        count += found.cFileName[0] != '.';
    } while (FindNextFileA(search, &found));
    FindClose(search);

    return count;
}

static const char info[] = "C:\\RECYCLED\\INFO";

/* The list's length as the file itself has it: its entry on the disk may not know it yet. */
static DWORD info_size(void)
{
    void *file = CreateFileA(info, GENERIC_READ, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);
    DWORD size = 0;

    if (file != NO_HANDLE) {
        size = SetFilePointer(file, 0, 0, 2);
        CloseHandle(file);
    }

    return size;
}

/* How many files the bin notes: INFO's records. */
static DWORD noted(void)
{
    DWORD size = info_size();

    return size < HEADER_SIZE ? 0 : (size - HEADER_SIZE) / RECORD_SIZE;
}

static char block[0x8000];
static void *filler;
/*
 * The disk is one in memory: it takes what is written until it is used up, never
 * says how much that is, and has no room again after that, whatever is deleted.
 */
static int in_memory;
static int is_used_up;
/* Whether another thread writes on into the filler, and that it does not any more. */
static volatile int is_hungry;
static volatile int is_still;

static void write_on(DWORD size)
{
    DWORD done = size;

    while (done == size) {
        done = 0;
        WriteFile(filler, block, size, &done, 0);
    }
}

/* Every cluster that comes free is taken at once. */
static DWORD __stdcall eat(void *nothing)
{
    (void) nothing;
    for (;;) {
        if (is_hungry) {
            is_still = 0;
            write_on(512);
        } else {
            is_still = 1;
            Sleep(5);
        }
    }

    return 0;
}

static void stop_eating(void)
{
    is_hungry = 0;
    while (!is_still) {
        Sleep(5);
    }
}

/*
 * The whole disk, in files that are as long as they have to be: what is left is
 * less than the cluster GetDiskFreeSpaceA tells of, and is written full. Then one
 * of its clusters is free again, if it is to be.
 */
static void fill(int one_is_free, int while_it_writes)
{
    char path[] = "C:\\FILLER0.BIN";

    if (is_used_up) {
        return;
    }
    make("C:\\FILLER9.BIN");
    filler = CreateFileA("C:\\FILLER8.BIN", GENERIC_WRITE, 0, 0, CREATE_ALWAYS,
                         FILE_ATTRIBUTE_ARCHIVE, 0);
    for (DWORD number = 0; number < FILLERS && !in_memory; number++) {
        DWORD sectors;
        DWORD bytes;
        DWORD free_clusters;
        DWORD clusters;
        DWORD most;
        void *file;

        path[9] = (char) ('0' + number);
        file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_ARCHIVE, 0);
        GetDiskFreeSpaceA("C:\\", &sectors, &bytes, &free_clusters, &clusters);
        most = 0x40000000UL / (sectors * bytes);
        free_clusters = free_clusters < most ? free_clusters : most;
        SetFilePointer(file, (long) (free_clusters * sectors * bytes), 0, 0);
        SetEndOfFile(file);
        CloseHandle(file);
    }
    write_on(sizeof(block));
    write_on(512);
    if (one_is_free) {
        DeleteFileA("C:\\FILLER9.BIN");
    }
    is_hungry = while_it_writes;
    is_used_up = in_memory;
}

static void empty(void)
{
    char path[] = "C:\\FILLER0.BIN";

    stop_eating();
    if (is_used_up) {
        return;
    }
    CloseHandle(filler);
    for (DWORD number = 0; number < 10; number++) {
        path[9] = (char) ('0' + number);
        DeleteFileA(path);
    }
}

static int throw_away(const char *list)
{
    SHFILEOPSTRUCTA operation;
    int answer;

    operation.hwnd = 0;
    operation.wFunc = FO_DELETE;
    operation.pFrom = list;
    operation.pTo = 0;
    operation.fFlags = FOF_SILENT | FOF_NOCONFIRMATION | FOF_ALLOWUNDO;
    operation.fAnyOperationsAborted = 0;
    operation.hNameMappings = 0;
    operation.lpszProgressTitle = 0;
    watch_begin();
    answer = SHFileOperationA(&operation);
    watch_end();

    return answer;
}

static void mark_files(DWORD attributes)
{
    for (DWORD number = 0; number < FILES; number++) {
        path_of(names, "C:\\MANY\\F", number);
        SetFileAttributesA(names, attributes);
    }
}

static void make_files(void)
{
    for (DWORD number = 0; number < FILES; number++) {
        path_of(names, "C:\\MANY\\F", number);
        make(names);
    }
}

static DWORD count_read_only(void)
{
    DWORD count = 0;
    void *search = FindFirstFileA("C:\\MANY\\F*.*", &found);

    if (search == NO_HANDLE) {
        return 0;
    }
    do {
        count += (found.dwFileAttributes & FILE_ATTRIBUTE_READONLY) != 0;
    } while (FindNextFileA(search, &found));
    FindClose(search);

    return count;
}

enum
{
    AtOnce = 0,
    OneByOne = 1,
    /* The folder that has them all. */
    TheFolder = 2,
    HowMask = 3,
    /* One of the disk's clusters is free. */
    OneIsFree = 4,
    /* Another thread takes each cluster that comes free. */
    WhileItWrites = 8,
    /* INFO is gone. */
    NoList = 16,
    ReadOnly = 32,
};

/* Those of the sixty that are there, or the folder they are in. */
static int throw_all(unsigned how, DWORD *done_out)
{
    char *at = names;
    int answer = 0;

    *done_out = 0;
    if ((how & HowMask) == TheFolder) {
        for (const char *folder = "C:\\MANY"; *folder != '\0'; folder++) {
            *at++ = *folder;
        }
        at[0] = '\0';
        at[1] = '\0';
        answer = throw_away(names);
        *done_out = answer == 0;
        return answer;
    }
    for (DWORD number = 0; number < FILES; number++) {
        char *end = path_of(at, "C:\\MANY\\F", number);

        if (GetFileAttributesA(at) == NO_ATTRIBUTES) {
            *at = '\0';
            continue;
        }
        at = end + 1;
        *at = '\0';
        if ((how & HowMask) == OneByOne) {
            int answered = throw_away(names);

            *done_out += answered == 0;
            answer = answer != 0 ? answer : answered;
            at = names;
        }
    }
    if ((how & HowMask) == AtOnce) {
        answer = throw_away(names);
        *done_out = answer == 0;
    }

    return answer;
}

static void ask(const char *said, unsigned how)
{
    DWORD there;
    DWORD files_before;
    DWORD noted_before;
    DWORD files;
    DWORD records;
    DWORD stayed;
    DWORD done;
    int answer;

    if (!is_used_up) {
        make_files();
    }
    if ((how & ReadOnly) != 0) {
        mark_files(FILE_ATTRIBUTE_READONLY | FILE_ATTRIBUTE_ARCHIVE);
    }
    if ((how & NoList) != 0) {
        DeleteFileA(info);
    }
    there = count_in("C:\\MANY\\F*.*");
    files_before = count_in("C:\\RECYCLED\\DC*.*");
    noted_before = noted();
    fill((how & OneIsFree) != 0, (how & WhileItWrites) != 0);
    answer = throw_all(how, &done);
    stop_eating();
    /* One that stays keeps its mark. */
    stayed = (how & ReadOnly) != 0 ? count_read_only() : count_in("C:\\MANY\\F*.*");
    files = count_in("C:\\RECYCLED\\DC*.*") - files_before;
    records = noted() - noted_before;
    empty();
    if ((how & ReadOnly) != 0) {
        mark_files(FILE_ATTRIBUTE_ARCHIVE);
    }
    put("=");
    put(said);
    put(": ");
    if (is_told("numbers")) {
        put("answered ");
        put_number((DWORD) answer);
        put(", ");
        put_number(done);
        put(" done, ");
        put_number(stayed);
        put(" stayed, ");
        put_number(files);
        put(" in the bin, ");
        put_number(records);
        put(" noted");
    } else {
        put(stayed + files == there ? "none is gone" : "some are gone");
        put(files == records ? ", and the bin knows all it has"
                             : ", and the bin does not know all it has");
        put((answer == 0) == (stayed == 0) ? "" : ", but it says otherwise");
    }
    say_line();
}

/* A list of 300 files, as Windows 95 may have left one; none of them is there. */
static void make_longer(void)
{
    static DWORD words[RECORD_SIZE / 4];
    void *file = CreateFileA(info, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_ARCHIVE, 0);
    DWORD done;

    words[1] = 300;
    words[2] = 1300;
    words[3] = RECORD_SIZE;
    WriteFile(file, words, HEADER_SIZE, &done, 0);
    for (DWORD at = 0; at < RECORD_SIZE / 4; at++) {
        words[at] = 0;
    }
    path_of((char *) words, "C:\\MANY\\OLD", 1);
    words[66] = 2;
    for (DWORD number = 0; number < 300; number++) {
        words[65] = 1000 + number;
        WriteFile(file, words, RECORD_SIZE, &done, 0);
    }
    CloseHandle(file);
}

/* The list changed by hand: its first bytes, or its length, or it is gone. */
static void spoil(const char *how)
{
    void *file;
    DWORD done;

    if (how[0] == 'g' || how[0] == 'l') {
        DeleteFileA(info);
        if (how[0] == 'l') {
            make_longer();
        }
        return;
    }
    file = CreateFileA(info, GENERIC_READ | GENERIC_WRITE, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);
    if (how[0] == 's' || how[0] == 'e' || how[0] == 'r') {
        SetFilePointer(file,
                       how[0] == 's'   ? 10
                       : how[0] == 'r' ? (long) (HEADER_SIZE + 2 * RECORD_SIZE)
                                       : -100,
                       0, how[0] == 'e' ? 2 : 0);
        SetEndOfFile(file);
    } else {
        WriteFile(file, how[0] == 'v' ? "\004\0\0" : "\356\356\356\356", 4, &done, 0);
    }
    CloseHandle(file);
    if (how[0] == 'r') {
        SetFileAttributesA(info, FILE_ATTRIBUTE_READONLY);
    }
}

/* One file thrown away while the list is not as it should be; with its folder, where nobody can
 * write the list. */
static void ask_odd(const char *said, const char *how)
{
    void *held = NO_HANDLE;
    DWORD files_before;
    DWORD size_before;
    DWORD stayed;
    DWORD files;
    DWORD size;
    int answer;

    path_of(names, "C:\\MANY\\F", 1);
    names[app_strlen(names) + 1] = '\0';
    make(names);
    if (how[0] == 'r') {
        names[app_strlen("C:\\MANY")] = '\0';
        names[app_strlen("C:\\MANY") + 1] = '\0';
    }
    files_before = count_in("C:\\RECYCLED\\DC*.*");
    size_before = info_size();
    if (how[0] == 'h') {
        held = CreateFileA(info, GENERIC_READ, 0, 0, OPEN_EXISTING, 0, 0);
    } else {
        spoil(how);
        size_before = info_size();
    }
    answer = throw_away(names);
    if (held != NO_HANDLE) {
        CloseHandle(held);
    }
    stayed = count_in("C:\\MANY\\*.*");
    files = count_in("C:\\RECYCLED\\DC*.*") - files_before;
    size = info_size();
    put("=");
    put(said);
    put(": ");
    if (is_told("numbers")) {
        put(how[0] == 'h' && held == NO_HANDLE ? "not held, " : "");
        put("answered ");
        put_number((DWORD) answer);
        put(", ");
        put_number(stayed);
        put(" stayed, ");
        put_number(files);
        put(" in the bin, the list has ");
        put_number(size_before);
        put(" bytes, then ");
        put_number(size);
    } else {
        put(stayed == 1 && files == 0   ? "the file stays"
            : stayed == 0 && files == 1 ? "the file is in the bin"
                                        : "the file is gone");
        put((answer == 0) == (stayed == 0) ? "" : ", but it says otherwise");
        put(size == size_before ? ", the list is what it was"
            : size_before < HEADER_SIZE && size == HEADER_SIZE + RECORD_SIZE
                ? ", the list begins anew"
            : size == size_before - size_before % RECORD_SIZE + HEADER_SIZE + RECORD_SIZE
                ? ", with one more in the list"
                : ", the list is another");
    }
    say_line();
}

static const char ini[] = "C:\\MANY\\SET.INI";
static const char begins[] = "[a]\r\nk=kept\r\n";

/* An INI file as long as its cluster: a key more needs another one. */
static DWORD make_ini(void)
{
    static const char line_of_it[] =
        ";1234567890123456789012345678901234567890123456789012345678901\r\n";
    DWORD sectors;
    DWORD bytes;
    DWORD free_clusters;
    DWORD clusters;
    DWORD done;
    DWORD size = sizeof(begins) - 1;
    void *file = CreateFileA(ini, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_ARCHIVE, 0);

    GetDiskFreeSpaceA("C:\\", &sectors, &bytes, &free_clusters, &clusters);
    WriteFile(file, begins, size, &done, 0);
    for (; size + 64 <= sectors * bytes; size += 64) {
        WriteFile(file, line_of_it, 64, &done, 0);
    }
    CloseHandle(file);

    return size;
}

/* A key more for it on the full disk, and what the disk has of it then. */
static void ask_ini(const char *said, DWORD size, int while_it_writes)
{
    static char value[200];
    DWORD done = 0;
    void *file;

    for (DWORD at = 0; at + 1 < sizeof(value); at++) {
        value[at] = 'v';
    }
    fill(0, while_it_writes);
    WritePrivateProfileStringA("a", "long", value, ini);
    /* What is held of it in memory is written down. */
    WritePrivateProfileStringA(0, 0, 0, ini);
    for (DWORD at = 0; at < sizeof(value); at++) {
        value[at] = 0;
    }
    file = CreateFileA(ini, GENERIC_READ, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);
    if (file != NO_HANDLE) {
        ReadFile(file, value, sizeof(begins) - 1, &done, 0);
        done = SetFilePointer(file, 0, 0, 2);
        CloseHandle(file);
    }
    empty();
    put("=");
    put(said);
    put(": ");
    if (is_told("numbers")) {
        put_number(size);
        put(" bytes, then ");
        put_number(done);
        put(", ");
    }
    put(app_bytes_equal(value, begins, sizeof(begins) - 1) && done == size
            ? "it has what it had"
            : "it is not what it was");
    say_line();
    DeleteFileA(ini);
}

/* An INI file that a full disk has no room for: nothing of it is there. */
static void ask_new_ini(const char *said)
{
    static const char made[] = "C:\\MANY\\NEW.INI";

    fill(0, 0);
    WritePrivateProfileStringA("a", "k", "new", made);
    WritePrivateProfileStringA(0, 0, 0, made);
    empty();
    put("=");
    put(said);
    put(GetFileAttributesA(made) == NO_ATTRIBUTES ? ": it is not there" : ": it is there");
    say_line();
    DeleteFileA(made);
}

/* All of it is made while the disk in memory has room. */
static void ask_used_up(void)
{
    DWORD size = make_ini();

    in_memory = 1;
    make_files();
    fill(0, 0);
    ask("sixty at once", AtOnce);
    ask("the rest, one by one", OneByOne);
    ask_ini("an INI file with no room to grow", size, 0);
    ask_new_ini("an INI file that is new");
    ask("the rest at once, and the bin has no list", AtOnce | NoList);
    ask("their folder, and the bin has no list", TheFolder | NoList);
}

static void ask_full(void)
{
    ask("sixty at once", AtOnce);
    ask("sixty, one by one", OneByOne);
    ask("sixty at once, with a cluster left", AtOnce | OneIsFree);
    ask("sixty that are read-only, with a cluster left", AtOnce | OneIsFree | ReadOnly);
    ask("their folder, with a cluster left", TheFolder | OneIsFree);
    ask_ini("an INI file with no room to grow", make_ini(), 0);
    ask_new_ini("an INI file that is new");
    ask("sixty at once, while another one writes", AtOnce | OneIsFree | WhileItWrites);
    ask("sixty, one by one, while another one writes", OneByOne | OneIsFree | WhileItWrites);
    ask_ini("an INI file, while another one writes", make_ini(), 1);
    ask("sixty at once, with a cluster left and no list", AtOnce | OneIsFree | NoList);
    ask("their folder, with a cluster left and no list", TheFolder | OneIsFree | NoList);
}

static void throw_one_away(void)
{
    path_of(names, "C:\\MANY\\F", 0);
    names[app_strlen(names) + 1] = '\0';
    make(names);
    throw_away(names);
}

void mainCRTStartup(void)
{
    DWORD thread;

    watch_start(IDYES);
    CreateDirectoryA("C:\\MANY", 0);
    /* The bin is there, with a file in it, before the disk is full. */
    throw_one_away();
    CreateThread(0, 0, eat, 0, 0, &thread);
    if (is_told("memory")) {
        ask_used_up();
    } else {
        ask_full();
    }
    for (DWORD number = 0; number < FILES; number++) {
        path_of(names, "C:\\MANY\\F", number);
        DeleteFileA(names);
    }
    if (is_told("odd")) {
        throw_one_away();
        ask_odd("the list is open to nobody else", "held");
        ask_odd("it ends within a record", "ends");
        ask_odd("another version's", "version");
        ask_odd("its first bytes are others", "first");
        ask_odd("it is too short", "short");
        ask_odd("nobody can write it", "read-only");
        SetFileAttributesA(info, FILE_ATTRIBUTE_ARCHIVE);
        ask_odd("it is gone", "gone");
        ask_odd("it has 300 files", "longer");
    }
    path_of(names, "C:\\MANY\\F", 1);
    DeleteFileA(names);
    RemoveDirectoryA("C:\\MANY");

    ExitProcess(0);
}
