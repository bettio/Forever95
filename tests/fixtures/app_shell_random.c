/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * One SHFileOperationA after another by chance: files and folders deleted,
 * copied, moved and renamed, onto one another too, and, with the word "bin", into
 * the Recycle Bin and back; each named in any way that means it, or spoilt so
 * that it means nothing. After every one of them all that was not asked for is
 * there, byte for byte, and nothing else; what went into the bin is in it under
 * the path it had, and comes back as it was. What is to be there is kept here as
 * who lies in whom, and is never taken from an answer.
 *
 * "rounds N" and "seed N" are its other words; it says how many rounds were
 * right, or what the first wrong one did.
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

typedef struct
{
    char path[260];
    DWORD drive;
    DWORD index;
    DWORD time_low;
    DWORD time_high;
    DWORD size;
} BinItem;

typedef struct
{
    DWORD owner;
    DWORD count;
    DWORD drive;
    DWORD index;
} BinRequest;

IMPORTED int __stdcall SHFileOperationA(SHFILEOPSTRUCTA *operation);

#define FO_MOVE 1U
#define FO_COPY 2U
#define FO_DELETE 3U
#define FO_RENAME 4U
#define FOF_SILENT 0x0004U
#define FOF_NOCONFIRMATION 0x0010U
#define FOF_ALLOWUNDO 0x0040U
#define FOF_NOCONFIRMMKDIR 0x0200U

/* The Recycle Bin's private calls (ADR-229). */
#define SHELL_BIN_LIST 0xF019UL
#define SHELL_BIN_RESTORE 0xF01AUL
#define SHELL_BIN_EMPTY 0xF01CUL

#define NODES 64
#define FILES_KEPT 16
#define FOLDERS_KEPT 9
#define BINNED 200
#define ROOT (-1)
#define NOTHING (-2)
#define PATH_SIZE 300
#define BYTES_MOST 6000UL

typedef struct
{
    int there;
    int folder;
    int in;
    char name[32];
    char alias[14];
    DWORD size;
    DWORD made_of;
} Node;

typedef struct
{
    int there;
    char path[PATH_SIZE];
    DWORD size;
    DWORD made_of;
} Binned;

static Node nodes[NODES];
static Binned binned[BINNED];
static BinItem items[BINNED];
static unsigned char bytes[BYTES_MOST];
static WIN32_FIND_DATAA found;
/* What the disk's root holds beside all this. */
static int strangers;
static DWORD chance;
/* Whether the Recycle Bin has a part in it. */
static int has_bin;
/* What a round did and what it was answered, for the line that says it was wrong. */
static const char *doing = "";
static int answered;
static char named[PATH_SIZE];
static char target_named[PATH_SIZE];

static DWORD any(DWORD below)
{
    chance = chance * 1103515245UL + 12345UL;

    return (chance >> 12) % below;
}

static int per_cent(DWORD part)
{
    return any(100) < part;
}

static DWORD private_call(DWORD id, DWORD first, DWORD second)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(first), "+d"(second) : : "memory");

    return id;
}

static char upper(char letter)
{
    return letter >= 'a' && letter <= 'z' ? (char) (letter - 32) : letter;
}

static int same_name(const char *one, const char *other)
{
    while (*one != '\0' && upper(*one) == upper(*other)) {
        one++;
        other++;
    }

    return *one == '\0' && *other == '\0';
}

static void copy_text(char *out, const char *text, DWORD size)
{
    DWORD at = 0;

    for (; text[at] != '\0' && at + 1 < size; at++) {
        out[at] = text[at];
    }
    out[at] = '\0';
}

static void add_text(char *out, const char *text)
{
    copy_text(out + app_strlen(out), text, PATH_SIZE - app_strlen(out));
}

static void add_letter(char *out, char letter)
{
    char text[2];

    text[0] = letter;
    text[1] = '\0';
    add_text(out, text);
}

static unsigned char byte_of(DWORD made_of, DWORD at)
{
    return (unsigned char) (made_of * 31 + at * 7 + (at >> 8) * 13);
}

static int node_in(int folder, const char *name)
{
    for (int at = 0; at < NODES; at++) {
        if (nodes[at].there && nodes[at].in == folder &&
            (same_name(nodes[at].name, name) ||
             (nodes[at].alias[0] != '\0' && same_name(nodes[at].alias, name)))) {
            return at;
        }
    }

    return NOTHING;
}

static int lies_in(int node, int folder)
{
    for (; node >= 0; node = nodes[node].in) {
        if (node == folder) {
            return 1;
        }
    }

    return 0;
}

static int any_node(int files, int folders)
{
    int pick = NOTHING;
    DWORD seen = 0;

    for (int at = 0; at < NODES; at++) {
        if (nodes[at].there && (nodes[at].folder ? folders : files) && any(++seen) == 0) {
            pick = at;
        }
    }

    return pick;
}

/* "C:\Folder\File", each by its own name. */
static void path_of(int node, char *out)
{
    int way[NODES];
    int length = 0;

    for (; node >= 0; node = nodes[node].in) {
        way[length++] = node;
    }
    copy_text(out, length != 0 ? "C:" : "C:\\", PATH_SIZE);
    while (length != 0) {
        add_letter(out, '\\');
        add_text(out, nodes[way[--length]].name);
    }
}

static int new_node(int in, const char *name, int folder)
{
    int at = 0;

    while (at < NODES && nodes[at].there) {
        at++;
    }
    if (at == NODES) {
        return NOTHING;
    }
    nodes[at].there = 1;
    nodes[at].folder = folder;
    nodes[at].in = in;
    nodes[at].alias[0] = '\0';
    nodes[at].size = 0;
    nodes[at].made_of = 0;
    copy_text(nodes[at].name, name, sizeof(nodes[at].name));

    return at;
}

/* Its short name, which the disk chose. */
static void learn_alias(int node)
{
    char path[PATH_SIZE];
    void *search;

    path_of(node, path);
    search = FindFirstFileA(path, &found);
    if (search != NO_HANDLE) {
        copy_text(nodes[node].alias, found.cAlternateFileName, sizeof(nodes[node].alias));
        FindClose(search);
    }
}

static int write_node(int node)
{
    char path[PATH_SIZE];
    DWORD count;
    void *file;
    int right;

    path_of(node, path);
    if (nodes[node].folder) {
        right = CreateDirectoryA(path, 0);
    } else {
        for (DWORD at = 0; at < nodes[node].size; at++) {
            bytes[at] = byte_of(nodes[node].made_of, at);
        }
        file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0);
        right = file != NO_HANDLE && WriteFile(file, bytes, nodes[node].size, &count, 0) &&
                count == nodes[node].size;
        right = file != NO_HANDLE && CloseHandle(file) && right;
        if (per_cent(10)) {
            SetFileAttributesA(path, FILE_ATTRIBUTE_READONLY);
        }
    }
    learn_alias(node);

    return right;
}

static const char *const file_names[] = {"A",        "AB",      "FILE.TXT",      "file two.txt",
                                         "FO.TXT",   "NOEXT",   "x.y.z",         "Long name of a file.txt",
                                         "Mixed.Txt", "SUB.TXT", "Long name of a folder.txt", "D"};
static const char *const folder_names[] = {"FO", "FOLD", "SUB", "B", "Long name of a folder",
                                           "low", "DEEP.DIR", "Long name of another"};

static void new_name(int in, int folder, char *out)
{
    do {
        out[0] = '\0';
        if (per_cent(50)) {
            add_letter(out, (char) ('0' + any(10)));
            add_letter(out, (char) ('a' + any(26)));
        }
        add_text(out, folder ? folder_names[any(sizeof(folder_names) / sizeof(folder_names[0]))]
                             : file_names[any(sizeof(file_names) / sizeof(file_names[0]))]);
    } while (node_in(in, out) != NOTHING);
}

/* As many files and folders as there are to be, new ones for those that went. */
static int grow(void)
{
    char name[PATH_SIZE];
    int files = 0;
    int folders = 0;

    for (int at = 0; at < NODES; at++) {
        files += nodes[at].there && !nodes[at].folder;
        folders += nodes[at].there && nodes[at].folder;
    }
    while (files < FILES_KEPT || folders < FOLDERS_KEPT) {
        int folder = folders < FOLDERS_KEPT && (files >= FILES_KEPT || per_cent(40));
        int in = per_cent(25) ? ROOT : any_node(0, 1);
        int node;

        in = in == NOTHING ? ROOT : in;
        path_of(in, name);
        if (app_strlen(name) > 120) {
            continue;
        }
        new_name(in, folder, name);
        node = new_node(in, name, folder);
        if (node == NOTHING) {
            return 1;
        }
        nodes[node].size = folder ? 0 : per_cent(20) ? 0 : any(per_cent(30) ? BYTES_MOST : 700);
        nodes[node].made_of = any(60000);
        if (!write_node(node)) {
            doing = "growing";
            path_of(node, named);
            return 0;
        }
        files += !folder;
        folders += folder;
    }

    return 1;
}

static void wrong(const char *what, const char *path)
{
    put("=wrong: ");
    put(what);
    put(" ");
    put_name(path);
    say_line();
}

static int holds_bytes(const char *path, DWORD size, DWORD made_of)
{
    DWORD count = 0;
    void *file = CreateFileA(path, GENERIC_READ, SHARE_ALL, 0, OPEN_EXISTING, 0, 0);
    int right = file != NO_HANDLE && ReadFile(file, bytes, sizeof(bytes), &count, 0);

    if (file != NO_HANDLE) {
        CloseHandle(file);
    }
    for (DWORD at = 0; right && at < count; at++) {
        right = bytes[at] == byte_of(made_of, at);
    }

    return right && count == size;
}

/* How many lie in a folder on the disk, but for the bin. */
static int count_in(const char *folder)
{
    char pattern[PATH_SIZE];
    void *search;
    int count = 0;

    join(pattern, folder, "*.*");
    search = FindFirstFileA(pattern, &found);
    if (search == NO_HANDLE) {
        return 0;
    }
    do {
        count += !is_dots(found.cFileName) && !same_name(found.cFileName, "RECYCLED");
    } while (FindNextFileA(search, &found));
    FindClose(search);

    return count;
}

static int children_of(int folder)
{
    int count = 0;

    for (int at = 0; at < NODES; at++) {
        count += nodes[at].there && nodes[at].in == folder;
    }

    return count;
}

static int bin_is_right(void)
{
    DWORD total = private_call(SHELL_BIN_LIST, (DWORD) items, sizeof(items));
    DWORD wanted = 0;

    for (int at = 0; at < BINNED; at++) {
        int is = 0;
        int is_to_be = 0;

        if (!binned[at].there) {
            continue;
        }
        wanted++;
        for (int other = 0; other < BINNED; other++) {
            is += (DWORD) other < total && same_name(items[other].path, binned[at].path);
            is_to_be += binned[other].there && same_name(binned[other].path, binned[at].path);
        }
        if (is != is_to_be) {
            wrong("not in the bin as it is to be:", binned[at].path);
            return 0;
        }
    }
    if (total != wanted) {
        wrong("the bin holds another number of files than", "");
        return 0;
    }

    return 1;
}

static int all_is_right(void)
{
    char path[PATH_SIZE];

    for (int at = 0; at < NODES; at++) {
        DWORD attributes;

        if (!nodes[at].there) {
            continue;
        }
        path_of(at, path);
        attributes = GetFileAttributesA(path);
        if (attributes == NO_ATTRIBUTES) {
            wrong("gone:", path);
            return 0;
        }
        if (((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) != nodes[at].folder ||
            (!nodes[at].folder && !holds_bytes(path, nodes[at].size, nodes[at].made_of))) {
            wrong("not what it was:", path);
            return 0;
        }
        if (nodes[at].folder && count_in(path) != children_of(at)) {
            wrong("something more or less in", path);
            return 0;
        }
    }
    if (count_in("C:\\") != strangers + children_of(ROOT)) {
        wrong("something more or less in", "C:\\");
        return 0;
    }

    return bin_is_right();
}

/*
 * A name in one of the ways that mean it, and where the program is then: with
 * the drive or from the root, from a folder on the way, its letters in any case,
 * short names, '/' and doubled '\', blanks and dots that are left out. What the
 * bin is to call it is the same without all that.
 */
static void spell(int node, char *out, char *noted)
{
    int way[NODES];
    int length = 0;
    int from = 0;
    char here[PATH_SIZE];

    for (int at = node; at >= 0; at = nodes[at].in) {
        length++;
    }
    for (int at = node, place = length; at >= 0; at = nodes[at].in) {
        way[--place] = at;
    }
    copy_text(here, "C:\\", sizeof(here));
    copy_text(noted, "C:", PATH_SIZE);
    out[0] = '\0';
    if (per_cent(35)) {
        /* From the root, or from a folder that what is named lies in. */
        from = (int) any((DWORD) length);
        if (from != 0) {
            path_of(way[from - 1], here);
            copy_text(noted, here, PATH_SIZE);
        }
        if (per_cent(30)) {
            add_text(out, "C:");
        }
    } else {
        add_text(out, per_cent(20) ? "" : per_cent(50) ? "C:" : "c:");
        add_letter(out, per_cent(15) ? '/' : '\\');
    }
    SetCurrentDirectoryA(here);
    for (int place = from; place < length; place++) {
        const Node *part = &nodes[way[place]];
        const char *name = part->alias[0] != '\0' && per_cent(30) ? part->alias : part->name;
        DWORD cases = any(3);

        if (per_cent(8)) {
            add_text(out, per_cent(50) ? ".\\" : "NONE\\..\\");
        }
        add_letter(noted, '\\');
        add_text(noted, name);
        for (; *name != '\0'; name++) {
            add_letter(out, cases == 1 || (cases == 2 && per_cent(50)) ? upper(*name) : *name);
        }
        if (per_cent(4)) {
            add_letter(out, per_cent(50) ? '.' : ' ');
        }
        if (place + 1 < length) {
            add_letter(out, per_cent(12) ? '/' : '\\');
            if (per_cent(10)) {
                add_letter(out, '\\');
            }
        }
    }
}

/* So that it names nothing that is there. */
static void spoil(char *name)
{
    static const char *const ends[] = {"\\", "/", "\\\\", "\t", "\n", "\001X", "\\NONE", "\\*.*", "?"};

    add_text(name, ends[any(sizeof(ends) / sizeof(ends[0]))]);
}

/* With no question asked but those the answer is given for. */
static int operate_on(UINT function, UINT flags, char names[][PATH_SIZE], DWORD count)
{
    static char from[3 * PATH_SIZE + 1];
    static char to[PATH_SIZE + 1];
    SHFILEOPSTRUCTA operation;
    DWORD length = 0;

    /* A list's end is an empty name. */
    app_fill(from, 0, sizeof(from));
    app_fill(to, 0, sizeof(to));
    for (DWORD number = 0; number < count; number++) {
        copy_text(from + length, names[number], PATH_SIZE);
        length += app_strlen(names[number]) + 1;
    }
    copy_text(to, target_named, PATH_SIZE);
    operation.hwnd = 0;
    operation.wFunc = function;
    operation.pFrom = from;
    operation.pTo = function == FO_DELETE ? 0 : to;
    operation.fFlags = (unsigned short) (flags | FOF_SILENT);
    operation.fAnyOperationsAborted = 0;
    operation.hNameMappings = 0;
    operation.lpszProgressTitle = 0;
    watch_begin();
    answered = SHFileOperationA(&operation);
    watch_end();
    SetCurrentDirectoryA("C:\\");

    return answered;
}

static int operate(UINT function, UINT flags)
{
    return operate_on(function, flags, &named, 1);
}

static int bin_add(const char *path, const Node *node)
{
    for (int at = 0; at < BINNED; at++) {
        if (!binned[at].there) {
            binned[at].there = 1;
            binned[at].size = node->size;
            binned[at].made_of = node->made_of;
            copy_text(binned[at].path, path, PATH_SIZE);
            return 1;
        }
    }

    return 0;
}

static int bin_room(void)
{
    int room = 0;

    for (int at = 0; at < BINNED; at++) {
        room += !binned[at].there;
    }

    return room;
}

static int delete_one(void)
{
    int node = any_node(per_cent(45), 1);
    int into_bin = has_bin && per_cent(60) && bin_room() > NODES;
    int spoilt = per_cent(25);
    char noted[PATH_SIZE];
    char own[PATH_SIZE];
    char path[PATH_SIZE];
    DWORD own_length;
    int answer;

    doing = into_bin ? "into the bin" : "for good";
    target_named[0] = '\0';
    if (node == NOTHING) {
        return 1;
    }
    spell(node, named, noted);
    if (spoilt) {
        spoil(named);
    }
    path_of(node, own);
    own_length = app_strlen(own);
    answer = operate(FO_DELETE, FOF_NOCONFIRMATION | (into_bin ? FOF_ALLOWUNDO : 0));
    if (spoilt) {
        return 1;
    }
    if (answer != 0) {
        wrong("it was not deleted:", own);
        return 0;
    }
    for (int at = 0; at < NODES; at++) {
        if (nodes[at].there && !nodes[at].folder && lies_in(at, node) && into_bin) {
            path_of(at, path);
            copy_text(own, noted, PATH_SIZE);
            add_text(own, path + own_length);
            bin_add(own, &nodes[at]);
        }
    }
    for (int at = 0; at < NODES; at++) {
        if (nodes[at].there && at != node && lies_in(at, node)) {
            nodes[at].there = -1;
        }
    }
    nodes[node].there = -1;
    for (int at = 0; at < NODES; at++) {
        nodes[at].there = nodes[at].there > 0;
    }

    return 1;
}

#define SOURCES 3

/* Where a transfer's names go: a name of its own, or into a folder that is there or is made for them. */
typedef struct
{
    int in;
    /* The one name, "" for each its own. */
    char name[PATH_SIZE];
    /* A folder that is to be made in it first, which then is the one they go into. */
    char made[PATH_SIZE];
} Place;

/* Another free node is there for all that a call may add. */
static int nodes_free(void)
{
    int count = 0;

    for (int at = 0; at < NODES; at++) {
        count += !nodes[at].there;
    }

    return count;
}

/* What is written for the target, and what it means: a rename goes into no folder. */
static void pick_place(UINT function, int several, int folders, Place *place)
{
    int there = per_cent(60) ? any_node(!several, 1) : NOTHING;

    place->made[0] = '\0';
    place->name[0] = '\0';
    if (there != NOTHING && nodes[there].folder && function != FO_RENAME) {
        path_of(there, target_named);
        place->in = there;
        return;
    }
    if (there != NOTHING) {
        path_of(there, target_named);
        place->in = nodes[there].in;
        copy_text(place->name, nodes[there].name, PATH_SIZE);
        return;
    }
    place->in = per_cent(30) ? ROOT : any_node(0, 1);
    place->in = place->in == NOTHING ? ROOT : place->in;
    path_of(place->in, target_named);
    if (several || per_cent(20)) {
        new_name(place->in, 1, place->made);
        add_text(target_named, place->in == ROOT ? "" : "\\");
        add_text(target_named, place->made);
    }
    if (!several) {
        new_name(place->made[0] != '\0' ? NOTHING : place->in, folders, place->name);
        add_text(target_named, place->in == ROOT && place->made[0] == '\0' ? "" : "\\");
        add_text(target_named, place->name);
    }
}

/* One of a transfer's names, in the order of the list; 0 when the list ends with it. */
static int transfer_node(int node, const char *own, UINT function, Place *place, int keeps)
{
    const char *name = place->name[0] != '\0' ? place->name : own;
    int over;

    if (nodes[node].folder && lies_in(place->in, node)) {
        return 0;
    }
    if (place->made[0] != '\0') {
        place->in = new_node(place->in, place->made, 1);
        place->made[0] = '\0';
    }
    over = node_in(place->in, name);
    if (over != NOTHING) {
        if (over == node || nodes[node].folder || nodes[over].folder || function == FO_RENAME) {
            return 0;
        }
        if (keeps) {
            return 1;
        }
    }
    if (function == FO_COPY) {
        if (over == NOTHING) {
            over = new_node(place->in, name, 0);
        }
        nodes[over].size = nodes[node].size;
        nodes[over].made_of = nodes[node].made_of;
        return 1;
    }
    if (over != NOTHING) {
        nodes[over].there = 0;
    }
    nodes[node].in = place->in;
    copy_text(nodes[node].name, name, sizeof(nodes[node].name));
    nodes[node].alias[0] = '\0';

    return 1;
}

/*
 * Files copied, files and folders moved, one of them renamed: to a new name,
 * onto another, asked about or not, into a folder, or into one that is not there
 * yet. The list ends with the first that cannot be done.
 */
static int transfer_one(void)
{
    static char lists[SOURCES][PATH_SIZE];
    static char owns[SOURCES][PATH_SIZE];
    DWORD kind = any(10);
    UINT function = kind < 4 ? FO_COPY : kind < 8 ? FO_MOVE : FO_RENAME;
    DWORD count = function != FO_RENAME && per_cent(30) ? 2 + any(SOURCES - 1) : 1;
    int sources[SOURCES];
    int asks = per_cent(40);
    int agrees = !asks || per_cent(60);
    int spoilt = per_cent(20);
    int goes_on = 1;
    int answer;
    int moved_from[SOURCES];
    Place place;

    doing = function == FO_COPY ? "copy" : function == FO_MOVE ? "move" : "rename";
    if (nodes_free() < 2 * SOURCES + 2) {
        return 1;
    }
    for (DWORD number = 0; number < count; number++) {
        sources[number] = any_node(1, function != FO_COPY && per_cent(40));
        for (DWORD other = 0; other < number; other++) {
            if (sources[number] == sources[other]) {
                return 1;
            }
        }
        if (sources[number] == NOTHING) {
            return 1;
        }
    }
    pick_place(function, count > 1, nodes[sources[0]].folder, &place);
    for (DWORD number = 0; number < count; number++) {
        char noted[PATH_SIZE];
        DWORD at;

        /* Several are written from the root, for they share the folder the program is in. */
        if (count == 1) {
            spell(sources[number], lists[number], noted);
        } else {
            path_of(sources[number], lists[number]);
            copy_text(noted, lists[number], PATH_SIZE);
        }
        at = app_strlen(noted);
        while (noted[at - 1] != '\\') {
            at--;
        }
        /* It keeps the name it was given by: its short one, if it was that. */
        copy_text(owns[number], noted + at, PATH_SIZE);
        moved_from[number] = nodes[sources[number]].in;
    }
    if (spoilt) {
        spoil(lists[0]);
    }
    copy_text(named, lists[0], PATH_SIZE);
    watched.answer = agrees ? IDYES : IDNO;
    answer = operate_on(function, FOF_NOCONFIRMMKDIR | (asks ? 0 : FOF_NOCONFIRMATION), lists, count);
    watched.answer = IDYES;

    for (DWORD number = 0; number < count && goes_on; number++) {
        int is_there = !(spoilt && number == 0);

        /* One that lay in a folder that has gone by then is not found by the name it had. */
        for (DWORD other = 0; other < number; other++) {
            is_there = is_there && !(function == FO_MOVE && nodes[sources[other]].folder &&
                                     sources[number] != sources[other] &&
                                     lies_in(moved_from[number], sources[other]));
        }
        goes_on = is_there && transfer_node(sources[number], owns[number], function, &place,
                                            asks && !agrees);
    }
    for (int node = 0; node < NODES; node++) {
        if (nodes[node].there && nodes[node].alias[0] == '\0') {
            learn_alias(node);
        }
    }
    if (goes_on && answer != 0) {
        wrong("it did not get to", target_named);
        return 0;
    }

    return 1;
}

/* One file back from the bin, its folders with it where they are gone. */
static int restore_one(void)
{
    DWORD total = private_call(SHELL_BIN_LIST, (DWORD) items, sizeof(items));
    BinRequest request;
    const char *path;
    char part[PATH_SIZE];
    DWORD at = 3;
    int in = ROOT;
    int over;
    int blocked = 0;
    int which = NOTHING;

    doing = "restore";
    target_named[0] = '\0';
    if (total == 0) {
        return 1;
    }
    which = (int) any(total);
    path = items[which].path;
    copy_text(named, path, PATH_SIZE);
    request.owner = 0;
    request.count = 1;
    request.drive = items[which].drive;
    request.index = items[which].index;

    /* The folders on its way: those that are gone are made, one that is a file now is in the way. */
    for (;;) {
        DWORD length = 0;

        while (path[at] != '\0' && path[at] != '\\') {
            part[length++] = path[at++];
        }
        part[length] = '\0';
        if (path[at] == '\0') {
            break;
        }
        at++;
        over = node_in(in, part);
        if (over != NOTHING && !nodes[over].folder) {
            blocked = 1;
            break;
        }
        if (over == NOTHING) {
            over = new_node(in, part, 1);
            if (over == NOTHING) {
                return 1;
            }
            nodes[over].there = 2;
        }
        in = over;
    }
    over = blocked ? NOTHING : node_in(in, part);
    watched.answer = per_cent(50) ? IDYES : IDNO;
    watch_begin();
    private_call(SHELL_BIN_RESTORE, (DWORD) &request, 0);
    watch_end();

    for (int node = 0; node < NODES; node++) {
        if (nodes[node].there == 2) {
            nodes[node].there = 1;
            learn_alias(node);
        }
    }
    if (blocked || (over != NOTHING && (nodes[over].folder || watched.answer == IDNO))) {
        watched.answer = IDYES;
        return 1;
    }
    watched.answer = IDYES;
    if (over == NOTHING) {
        over = new_node(in, part, 0);
        if (over == NOTHING) {
            return 1;
        }
    }
    /* It is one of those that were noted by this path. */
    path_of(over, part);
    for (int number = 0; number < BINNED; number++) {
        if (binned[number].there && same_name(binned[number].path, named) &&
            holds_bytes(part, binned[number].size, binned[number].made_of)) {
            binned[number].there = 0;
            nodes[over].size = binned[number].size;
            nodes[over].made_of = binned[number].made_of;
            learn_alias(over);
            return 1;
        }
    }
    wrong("what came back is not what went:", named);

    return 0;
}

static int empty_all(void)
{
    doing = "empty";
    named[0] = '\0';
    target_named[0] = '\0';
    watch_begin();
    private_call(SHELL_BIN_EMPTY, 0, 0);
    watch_end();
    for (int at = 0; at < BINNED; at++) {
        binned[at].there = 0;
    }

    return 1;
}

static int one_round(void)
{
    DWORD what = any(has_bin ? 100 : 80);

    if (!grow()) {
        wrong("it was not made:", named);
        return 0;
    }

    return (what < 35   ? delete_one()
            : what < 80 ? transfer_one()
            : what < 95 ? restore_one()
                        : empty_all()) &&
           all_is_right();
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
    DWORD rounds = number_after("rounds ", 60);
    DWORD seed = number_after("seed ", 1);

    SetCurrentDirectoryA("C:\\");
    chance = seed * 2654435761UL;
    has_bin = is_told("bin");
    strangers = count_in("C:\\");
    watch_start(IDYES);
    for (DWORD number = 1; number <= rounds; number++) {
        if (!one_round()) {
            put("=in round ");
            put_number(number);
            put(", ");
            put(doing);
            put(": \"");
            put_name(named);
            put("\" \"");
            put_name(target_named);
            put("\", answered ");
            put_number((DWORD) answered);
            put(watched.boxes);
            say_line();
            ExitProcess(1);
        }
    }
    put("=");
    put_number(rounds);
    put(" rounds, and everything that was not asked for is there");
    say_line();

    ExitProcess(0);
}
