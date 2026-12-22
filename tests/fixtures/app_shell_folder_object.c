/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The shell's folders as objects (ADR-663), where Q113's traces say nothing:
 * the desktop's own files after My Computer and the Recycle Bin, and its
 * folder left out of C:\WINDOWS's list; a folder bound to over several levels
 * at once; the names of lists of more than one item; attributes that items
 * have in common; the orders CompareIDs knows; what is no folder's object or
 * no list; and searches and memory that come back.
 */

#include "app_support.h"

#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL

typedef struct Object
{
    void **methods;
} Object;

typedef struct
{
    unsigned long kind;
    union
    {
        unsigned long offset;
        char text[260];
    } name;
} StrRet;

typedef unsigned long Answer;
typedef const unsigned char *List;

typedef unsigned long(__stdcall *CountMethod)(Object *);
typedef Answer(__stdcall *ParseMethod)(Object *, void *, void *, const unsigned short *,
                                       unsigned long *, unsigned char **, unsigned long *);
typedef Answer(__stdcall *EnumMethod)(Object *, void *, unsigned long, Object **);
typedef Answer(__stdcall *BindMethod)(Object *, List, void *, const unsigned char *, Object **);
typedef Answer(__stdcall *CompareMethod)(Object *, long, List, List);
typedef Answer(__stdcall *AttributesMethod)(Object *, unsigned int, const List *, unsigned long *);
typedef Answer(__stdcall *UiMethod)(Object *, void *, unsigned int, const List *,
                                    const unsigned char *, unsigned int *, Object **);
typedef Answer(__stdcall *NameMethod)(Object *, List, unsigned long, StrRet *);
typedef Answer(__stdcall *NextMethod)(Object *, unsigned long, unsigned char **, unsigned long *);

enum
{
    ADD_REF = 1,
    RELEASE = 2,
    LIST_NEXT = 3,
    PARSE = 3,
    ENUM = 4,
    BIND = 5,
    COMPARE = 7,
    ATTRIBUTES = 9,
    UI_OBJECT = 10,
    NAME = 11
};

#define METHOD(object, number, type) ((type) (object)->methods[number])

__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName, void *lpAttributes);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName, unsigned long dwAccess,
                                                  unsigned long dwShareMode, void *lpAttributes,
                                                  unsigned long dwDisposition,
                                                  unsigned long dwFlags, void *hTemplateFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) unsigned char *__stdcall ILCreateFromPath(const char *pszPath);
__declspec(dllimport) void __stdcall SHFree(void *pv);
__declspec(dllimport) Answer __stdcall SHGetDesktopFolder(Object **ppshf);
__declspec(dllimport) Answer __stdcall SHGetDataFromIDListA(Object *psf, List pidl, int nFormat,
                                                            void *pv, int cb);

static const unsigned char iid_folder[16] = {0xE6, 0x14, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
                                             0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46};
static const unsigned char iid_menu[16] = {0xE4, 0x14, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,
                                           0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46};
static const unsigned char empty_list[2] = {0, 0};

static char line[1024];
static unsigned long used;

/* A character past ASCII is written as its code in braces, so that the log is plain text. */
static void put(const char *text)
{
    for (; *text != '\0' && used < sizeof(line) - 6; text++) {
        unsigned char character = (unsigned char) *text;

        if (character < 0x80) {
            line[used++] = *text;
        } else {
            line[used++] = '{';
            line[used++] = "0123456789ABCDEF"[character >> 4];
            line[used++] = "0123456789ABCDEF"[character & 15];
            line[used++] = '}';
        }
    }
}

static void put_hex(unsigned long value)
{
    char digits[2] = {0, 0};

    for (int shift = 28; shift >= 0; shift -= 4) {
        digits[0] = "0123456789ABCDEF"[value >> shift & 15];
        put(digits);
    }
}

static void put_number(unsigned long value)
{
    char digits[11];
    unsigned long at = sizeof(digits) - 1;

    digits[at] = '\0';
    do {
        digits[--at] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    put(&digits[at]);
}

static void end_line(void)
{
    unsigned long written;

    put("\r\n");
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
    used = 0;
}

static unsigned long item_size(List item)
{
    return item[0] | (unsigned long) item[1] << 8;
}

static unsigned long list_size(List list)
{
    unsigned long size = 0;

    while (item_size(list + size) != 0) {
        size += item_size(list + size);
    }

    return size + 2;
}

static void release(Object *object)
{
    if (object != 0) {
        METHOD(object, RELEASE, CountMethod)(object);
    }
}

static void make_file(const char *path)
{
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);

    if (file == (void *) -1) {
        put("not made: ");
        put(path);
        end_line();
        return;
    }
    CloseHandle(file);
}

/* A list from ParseDisplayName, NULL when it answers none. */
static unsigned char *parse(Object *folder, const char *name, Answer *answer_out)
{
    static unsigned short wide[260];
    unsigned char *list = 0;
    int at = 0;

    do {
        wide[at] = (unsigned char) name[at];
    } while (name[at++] != '\0');
    *answer_out = METHOD(folder, PARSE, ParseMethod)(folder, 0, 0, wide, 0, &list, 0);

    return list;
}

static void put_name(Object *folder, List item, unsigned long flags)
{
    static StrRet name;
    Answer answer = METHOD(folder, NAME, NameMethod)(folder, item, flags, &name);

    if (answer != 0) {
        put_hex(answer);
    } else {
        put(name.kind == 1 ? (const char *) item + name.name.offset : name.name.text);
    }
}

/* What a folder holds, by the names it gives. */
static void show_items(const char *what, Object *folder, unsigned long flags)
{
    Object *items = 0;
    unsigned char *item = 0;
    Answer answer = METHOD(folder, ENUM, EnumMethod)(folder, 0, flags, &items);

    put(what);
    put(":");
    if (answer != 0) {
        put(" ");
        put_hex(answer);
        put(items == 0 ? " none" : " some");
    }
    while (items != 0 && METHOD(items, LIST_NEXT, NextMethod)(items, 1, &item, 0) == 0) {
        put(" [");
        put_name(folder, item, 0);
        put("]");
        SHFree(item);
    }
    release(items);
    end_line();
}

static Object *bind(Object *folder, List list, Answer *answer_out)
{
    Object *bound = (Object *) 1;

    *answer_out = METHOD(folder, BIND, BindMethod)(folder, list, 0, iid_folder, &bound);

    return bound;
}

static void show_bind(const char *what, Object *folder, List list)
{
    Answer answer;
    Object *bound = bind(folder, list, &answer);

    put(what);
    put(": ");
    put_hex(answer);
    put(bound == 0 ? " none" : " some");
    end_line();
    release(bound);
}

static void show_name(const char *what, Object *folder, List list)
{
    static const unsigned long flags[] = {0, 0x8000, 0x8001};

    put(what);
    put(":");
    for (int i = 0; i < 3; i++) {
        put(" <");
        put_name(folder, list, flags[i]);
        put(">");
    }
    end_line();
}

static void show_attributes(const char *what, Object *folder, List first, List second,
                            unsigned long asked)
{
    List lists[2];
    unsigned long attributes = asked;
    unsigned long error;
    Answer answer;

    lists[0] = first;
    lists[1] = second;
    SetLastError(77);
    answer = METHOD(folder, ATTRIBUTES, AttributesMethod)(folder, second != 0 ? 2 : 1, lists,
                                                          &attributes);
    error = GetLastError();
    put(what);
    put(": ");
    put_hex(answer);
    put(" ");
    put_hex(attributes);
    put(" error ");
    put_number(error);
    end_line();
}

static void show_order(const char *what, Object *folder, List first, List second)
{
    put(what);
    put(":");
    for (long by = 0; by < 5; by++) {
        put(" ");
        put_hex(METHOD(folder, COMPARE, CompareMethod)(folder, by, first, second));
    }
    end_line();
}

static void show_parse(const char *what, Object *folder, const char *name)
{
    Answer answer;
    unsigned char *list = parse(folder, name, &answer);

    put(what);
    put(": ");
    put_hex(answer);
    if (list != 0) {
        put(" ");
        put_number(list_size(list));
        put(" bytes <");
        put_name(folder, list, 0x8000);
        put(">");
        SHFree(list);
    }
    end_line();
}

/* What a list starts with left out. */
static List after(List list, int items)
{
    while (items-- > 0) {
        list += item_size(list);
    }

    return list;
}

static void show_data(const char *what, void *folder, List item)
{
    static unsigned char found[320];

    put(what);
    put(": ");
    put_hex(SHGetDataFromIDListA(folder, item, 1, found, sizeof(found)));
    end_line();
}

/* Many searches, folders and items, each given back: the server keeps 32 searches. */
static void many_rounds(Object *desktop, List list)
{
    void *places[2] = {0, 0};
    int held = 0;

    for (int round = 0; round < 100; round++) {
        Answer answer;
        Object *folder = bind(desktop, list, &answer);
        Object *items = 0;
        unsigned char *item = 0;

        if (folder == 0) {
            break;
        }
        if (METHOD(folder, ENUM, EnumMethod)(folder, 0, 0x60, &items) == 0 &&
            METHOD(items, LIST_NEXT, NextMethod)(items, 1, &item, 0) == 0) {
            held++;
        }
        SHFree(item);
        release(items);
        release(folder);
        places[round != 0] = folder;
    }
    put("rounds: ");
    put_number((unsigned long) held);
    put(places[0] == places[1] ? " in one place" : " and memory gone");
    end_line();
}

void mainCRTStartup(void)
{
    static Object stranger;
    Object *desktop = 0;
    Object *again = 0;
    Object *windows;
    Object *fold;
    Object *deep;
    Object *drive;
    Object *computer;
    Object *items = 0;
    Object *ui = (Object *) 1;
    Answer answer;
    unsigned char *file = ILCreateFromPath("C:\\FOLD\\README.TXT");
    unsigned char *big = ILCreateFromPath("C:\\FOLD\\BIG.TXT");
    unsigned char *data = ILCreateFromPath("C:\\FOLD\\DATA.Q85");
    unsigned char *inner = ILCreateFromPath("C:\\FOLD\\Sub Folder\\INNER.TXT");
    unsigned char *directory = ILCreateFromPath("C:\\WINDOWS");
    unsigned char *sub = ILCreateFromPath("C:\\FOLD\\Sub Folder");
    unsigned char *root = ILCreateFromPath("C:\\");
    unsigned char *made;
    unsigned char *link;
    unsigned char *note;
    unsigned char *bin = 0;
    List list;

    make_file("C:\\WINDOWS\\Desktop\\Caf\xE9.txt");
    CreateDirectoryA("C:\\WINDOWS\\Desktop\\Box", 0);
    make_file("C:\\FOLD\\Late.lnk");
    make_file("C:\\FOLD\\Gone.txt");
    made = ILCreateFromPath("C:\\FOLD\\Gone.txt");
    link = ILCreateFromPath("C:\\FOLD\\Late.lnk");
    DeleteFileA("C:\\FOLD\\Gone.txt");

    if (SHGetDesktopFolder(&desktop) != 0) {
        put("no desktop");
        end_line();
        ExitProcess(1);
    }
    show_items("desktop", desktop, 0x60);
    show_items("desktop's files", desktop, 0x40);

    /* The Recycle Bin is the second the desktop lists. */
    if (METHOD(desktop, ENUM, EnumMethod)(desktop, 0, 0x20, &items) == 0) {
        METHOD(items, LIST_NEXT, NextMethod)(items, 1, &bin, 0);
        SHFree(bin);
        METHOD(items, LIST_NEXT, NextMethod)(items, 1, &bin, 0);
    }

    windows = bind(desktop, directory, &answer);
    show_items("windows", windows, 0x60);
    show_items("windows, hidden too", windows, 0xE0);

    deep = bind(desktop, sub, &answer);
    show_items("two folders down", deep, 0x60);
    show_name("its file", deep, after(inner, 4));

    computer = 0;
    {
        static unsigned char own[22];

        for (int i = 0; i < 20; i++) {
            own[i] = file[i];
        }
        computer = bind(desktop, own, &answer);
        show_name("my computer", desktop, own);
        show_attributes("both of the desktop's", desktop, own, bin, 0xFFFFFFFFUL);
        show_attributes("both, one asked", desktop, own, bin, 0x10000000UL);
        show_order("my computer, the bin", desktop, own, bin);
        show_order("the bin, a file", desktop, bin, after(file, 3));
    }
    show_items("my computer's", computer, 0x20);
    show_parse("my computer, a root", computer, "c:\\");
    show_parse("my computer, a folder", computer, "C:\\FOLD\\Sub Folder");
    show_parse("my computer, nothing", computer, "");
    show_parse("desktop, a file of its own", desktop, "Caf\xE9.txt");
    show_parse("desktop, a pattern on the way", desktop, "C:\\F*\\SUB*\\INN*");
    show_parse("desktop, through a file", desktop, "C:\\FOLD\\README.TXT\\X");
    show_parse("desktop, a backslash", desktop, "\\");

    drive = bind(desktop, root, &answer);
    show_name("drive from the desktop", desktop, root);
    show_name("drive from my computer", computer, after(root, 1));
    show_name("file from the desktop", desktop, file);
    show_name("file from my computer", computer, after(file, 1));
    show_name("file from the drive", drive, after(file, 2));

    release(windows);
    windows = bind(drive, after(directory, 2), &answer);
    show_items("windows from the drive", windows, 0x20);
    fold = bind(drive, after(sub, 2), &answer);
    show_items("two down from the drive", fold, 0x40);
    release(fold);

    /* C:\FOLD's own object, from the drive's. */
    note = parse(drive, "FOLD", &answer);
    fold = bind(drive, note, &answer);
    show_attributes("two files", fold, after(file, 3), after(big, 3), 0xFFFFFFFFUL);
    show_attributes("a file, one asked", fold, after(file, 3), 0, 0x10000000UL);
    show_attributes("a shortcut", fold, after(link, 3), 0, 0x00010000UL);
    show_attributes("a shortcut, not asked", fold, after(link, 3), 0, 0);
    show_attributes("a file gone", fold, after(made, 3), 0, 0x00000004UL);
    show_attributes("a file gone, looked for", fold, after(made, 3), 0, 0x01000000UL);
    show_attributes("a folder, not asked for its folders", fold, after(sub, 3), 0, 0x20000000UL);
    show_attributes("a folder, asked", fold, after(sub, 3), 0, 0x80000000UL);
    show_order("readme, big", fold, after(file, 3), after(big, 3));
    show_order("big, data", fold, after(big, 3), after(data, 3));
    show_order("late, big", fold, after(link, 3), after(big, 3));
    show_order("folder, file", fold, after(sub, 3), after(data, 3));
    show_order("folder, what is in it", fold, after(sub, 3), after(inner, 3));
    show_order("what is in it, folder", fold, after(inner, 3), after(sub, 3));
    show_order("a file, my computer", fold, after(file, 3), file);

    list = after(file, 3);
    show_data("a folder's data", fold, list);
    show_data("the desktop's data", desktop, list);
    show_data("my computer's data", computer, list);
    show_data("a list's data", items, list);
    show_data("a stranger's data", &stranger, list);
    show_data("nobody's data", 0, list);
    show_data("a drive's data", drive, after(root, 1));
    stranger.methods = desktop->methods + 1;
    put("a stranger's list: ");
    put_hex(METHOD(desktop, ENUM, EnumMethod)(&stranger, 0, 0x60, &ui));
    put(ui == 0 ? " none" : " some");
    end_line();

    show_bind("a file as a folder", desktop, file);
    show_bind("the bin as a folder", desktop, bin);
    show_bind("nothing as a folder", desktop, empty_list);
    show_bind("no list as a folder", desktop, 0);
    show_bind("a bad list as a folder", desktop, (List) 0x10);
    list = after(file, 3);
    ui = (Object *) 1;
    put("a menu: ");
    put_hex(METHOD(fold, UI_OBJECT, UiMethod)(fold, 0, 1, &list, iid_menu, 0, &ui));
    put(ui == 0 ? " none" : " some");
    end_line();

    many_rounds(desktop, sub);

    /* Past its last reference the desktop's object is still the one given next. */
    for (int i = 0; i < 6; i++) {
        release(desktop);
    }
    put("desktop again: ");
    put_hex(SHGetDesktopFolder(&again));
    put(again == desktop ? " the same " : " another ");
    put_number(METHOD(desktop, ADD_REF, CountMethod)(desktop));
    end_line();

    ExitProcess(0);
}
