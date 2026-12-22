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
 * SHELL32's folders as the objects a program can list, and ShellExecuteExA.
 * VC++ 2.0's headers predate both, so the interfaces are declared here, as the
 * method tables a compiler would make of them.
 *
 *   - Q113FOLD (/fold): the desktop's folder object: its count, its
 *     interfaces, what it lists for each flag, and My Computer below it.
 *   - Q113PARS (/pars): ParseDisplayName for good and bad paths.
 *   - Q113LIST (/list): a folder on the disk made for it: what is listed and
 *     in what order, the list object's Next, Skip, Reset and Clone, names,
 *     attributes, SHGetDataFromIDListA and the comparison.
 *   - Q113EXEC (/exec): ShellExecuteExA's sizes, masks, answers and errors,
 *     this program its own child (/kid), and the box a missing file brings.
 *   - Q113EXPL (/expl): the same call with "properties" and "explore", and
 *     with an item list: which windows come.
 */

#include "PROBE.H"

#define Q113_MARK 0x5A5A5A5AUL
#define Q113_COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))
#define Q113_KID_CODE 0x2AUL

/* A COM result; VC++ 2.0 defines its name only with OLE's headers. */
typedef LONG Q113Result;
#define Q113_OK 0L

typedef struct Q113Guid
{
    DWORD first;
    WORD second;
    WORD third;
    BYTE rest[8];
} Q113Guid;

#define Q113_SHELL_IID(number)                                                                     \
    {                                                                                              \
        (number), 0, 0,                                                                            \
        {                                                                                          \
            0xC0, 0, 0, 0, 0, 0, 0, 0x46                                                           \
        }                                                                                          \
    }

typedef struct Q113Object
{
    void **methods;
} Q113Object;

/* A name as a folder answers it: where it lies depends on the kind. */
typedef struct Q113Name
{
    UINT kind;
    union
    {
        WCHAR *wide;
        UINT offset;
        char text[MAX_PATH];
    } at;
} Q113Name;

typedef struct Q113Execute
{
    DWORD size;
    ULONG mask;
    HWND window;
    const char *verb;
    const char *file;
    const char *parameters;
    const char *directory;
    int show;
    HINSTANCE instance;
    void *list;
    const char *class_name;
    HKEY class_key;
    DWORD hot_key;
    HANDLE icon;
    HANDLE process;
} Q113Execute;

typedef Q113Result(WINAPI *Q113Query)(void *, const Q113Guid *, void **);
typedef ULONG(WINAPI *Q113Count)(void *);
typedef Q113Result(WINAPI *Q113Parse)(void *, HWND, void *, WCHAR *, ULONG *, BYTE **, ULONG *);
typedef Q113Result(WINAPI *Q113Enum)(void *, HWND, DWORD, Q113Object **);
typedef Q113Result(WINAPI *Q113Bind)(void *, const BYTE *, void *, const Q113Guid *, void **);
typedef Q113Result(WINAPI *Q113Compare)(void *, LPARAM, const BYTE *, const BYTE *);
typedef Q113Result(WINAPI *Q113View)(void *, HWND, const Q113Guid *, void **);
typedef Q113Result(WINAPI *Q113Attributes)(void *, UINT, const BYTE **, ULONG *);
typedef Q113Result(WINAPI *Q113Ui)(void *, HWND, UINT, const BYTE **, const Q113Guid *, UINT *,
                                void **);
typedef Q113Result(WINAPI *Q113GetName)(void *, const BYTE *, DWORD, Q113Name *);
typedef Q113Result(WINAPI *Q113Next)(void *, ULONG, BYTE **, ULONG *);
typedef Q113Result(WINAPI *Q113Skip)(void *, ULONG);
typedef Q113Result(WINAPI *Q113Reset)(void *);
typedef Q113Result(WINAPI *Q113Clone)(void *, Q113Object **);
typedef void(WINAPI *Q113Free)(void *, void *);
typedef ULONG(WINAPI *Q113Size)(void *, void *);

typedef Q113Result(WINAPI *Q113DesktopFolder)(Q113Object **);
typedef Q113Result(WINAPI *Q113Malloc)(Q113Object **);
typedef Q113Result(WINAPI *Q113DataFromList)(void *, const BYTE *, int, void *, int);
typedef BOOL(WINAPI *Q113PathFromList)(const BYTE *, char *);
typedef BOOL(WINAPI *Q113ExecuteEx)(Q113Execute *);

#define Q113_METHOD(object, number, type) ((type) (object)->methods[number])
#define Q113_QUERY(object) Q113_METHOD(object, 0, Q113Query)
#define Q113_ADD(object) Q113_METHOD(object, 1, Q113Count)(object)
#define Q113_RELEASE(object) Q113_METHOD(object, 2, Q113Count)(object)
#define Q113_PARSE(object) Q113_METHOD(object, 3, Q113Parse)
#define Q113_ENUM(object) Q113_METHOD(object, 4, Q113Enum)
#define Q113_BIND(object) Q113_METHOD(object, 5, Q113Bind)
#define Q113_STORAGE(object) Q113_METHOD(object, 6, Q113Bind)
#define Q113_COMPARE(object) Q113_METHOD(object, 7, Q113Compare)
#define Q113_VIEW(object) Q113_METHOD(object, 8, Q113View)
#define Q113_ATTRIBUTES(object) Q113_METHOD(object, 9, Q113Attributes)
#define Q113_UI(object) Q113_METHOD(object, 10, Q113Ui)
#define Q113_NAME(object) Q113_METHOD(object, 11, Q113GetName)

typedef struct Q113Iid
{
    const char *name;
    Q113Guid iid;
} Q113Iid;

static const Q113Iid q113_iids[] = {
    {"unknown", Q113_SHELL_IID(0)},
    {"folder", Q113_SHELL_IID(0x000214E6UL)},
    {"persist", Q113_SHELL_IID(0x0000010CUL)},
    {"persist_folder", Q113_SHELL_IID(0x000214EAUL)},
    {"enum", Q113_SHELL_IID(0x000214F2UL)},
    {"menu", Q113_SHELL_IID(0x000214E4UL)},
    {"icon", Q113_SHELL_IID(0x000214EBUL)},
    {"view", Q113_SHELL_IID(0x000214E3UL)},
    {"data", Q113_SHELL_IID(0x0000010EUL)},
    {"drop", Q113_SHELL_IID(0x00000122UL)},
    {"made_up", {0x12345678UL, 1, 2, {3, 4, 5, 6, 7, 8, 9, 10}}},
};

#define Q113_IID_FOLDER (&q113_iids[1].iid)

static HMODULE q113_shell;
static Q113DesktopFolder q113_desktop_folder;
static Q113Malloc q113_get_malloc;
static Q113DataFromList q113_data;
static Q113PathFromList q113_path;
static Q113ExecuteEx q113_execute;
static Q113Object *q113_malloc;
static char q113_directory[MAX_PATH];

static void q113_arm(void)
{
    SetLastError(Q113_MARK);
}

static void q113_error(DWORD error)
{
    if (error == Q113_MARK) {
        probe_str("err", "keep");
    } else {
        probe_u32("err", error);
    }
}

static void q113_line(const char *tag, const char *name, DWORD answer)
{
    DWORD error = GetLastError();

    probe_start(tag);
    probe_str("f", name);
    probe_hex("r", answer);
    q113_error(error);
}

static void q113_answer(const char *tag, const char *name, DWORD answer)
{
    q113_line(tag, name, answer);
    probe_end();
}

/* At most 40 characters, with the trace's own separator taken out. */
static void q113_text(const char *key, const char *text)
{
    char seen[41];
    DWORD index;

    for (index = 0; index < 40 && text[index] != '\0'; index++) {
        seen[index] = (char) (text[index] == '|' || text[index] < ' ' ? '_' : text[index]);
    }
    seen[index] = '\0';
    probe_str(key, seen);
}

static FARPROC q113_find(const char *name, DWORD ordinal)
{
    FARPROC found = GetProcAddress(q113_shell, name);

    probe_start("proc");
    probe_str("f", name);
    probe_u32("r", found != NULL);
    probe_u32("ord", found == GetProcAddress(q113_shell, (LPCSTR) ordinal));
    probe_end();

    return found;
}

static int q113_get(void)
{
    q113_shell = LoadLibraryA("SHELL32");
    q113_desktop_folder = (Q113DesktopFolder) q113_find("SHGetDesktopFolder", 216);
    q113_get_malloc = (Q113Malloc) q113_find("SHGetMalloc", 220);
    q113_data = (Q113DataFromList) q113_find("SHGetDataFromIDListA", 215);
    q113_path = (Q113PathFromList) q113_find("SHGetPathFromIDListA", 221);
    q113_execute = (Q113ExecuteEx) q113_find("ShellExecuteExA", 247);

    return q113_desktop_folder != NULL && q113_get_malloc != NULL && q113_data != NULL &&
           q113_path != NULL && q113_execute != NULL &&
           q113_get_malloc(&q113_malloc) == Q113_OK;
}

static void q113_free(void *memory)
{
    if (memory != NULL) {
        Q113_METHOD(q113_malloc, 5, Q113Free)(q113_malloc, memory);
    }
}

/* What the allocator says of a block a folder made. */
static ULONG q113_block(void *memory)
{
    return Q113_METHOD(q113_malloc, 6, Q113Size)(q113_malloc, memory);
}

static DWORD q113_list_size(const BYTE *list)
{
    DWORD size = 0;

    while (*(const WORD *) (list + size) != 0) {
        size += *(const WORD *) (list + size);
    }

    return size + 2;
}

static const char *q113_name_of(Q113Object *folder, const BYTE *item, DWORD flags, DWORD *kind,
                                Q113Result *result)
{
    static char text[2 * MAX_PATH];
    Q113Name name;

    probe_zero(&name, sizeof(name));
    name.kind = 0x77;
    *result = Q113_NAME(folder)(folder, item, flags, &name);
    *kind = name.kind;
    text[0] = '\0';
    if (*result != Q113_OK) {
        return text;
    }
    if (name.kind == 0) {
        WideCharToMultiByte(CP_ACP, 0, name.at.wide, -1, text, sizeof(text), NULL, NULL);
        q113_free(name.at.wide);
    } else if (name.kind == 1) {
        lstrcpynA(text, (const char *) item + name.at.offset, sizeof(text));
    } else if (name.kind == 2) {
        lstrcpynA(text, name.at.text, sizeof(text));
    }

    return text;
}

static void q113_item(Q113Object *folder, const char *label, DWORD number, const BYTE *item)
{
    ULONG attributes = 0xFFFFFFFFUL;
    Q113Result result;
    DWORD kind;
    const char *text = q113_name_of(folder, item, 0, &kind, &result);

    probe_start("item");
    probe_str("f", label);
    probe_u32("i", number);
    probe_u32("cb", *(const WORD *) item);
    probe_hex("t", item[2]);
    probe_u32("k", kind);
    q113_text("n", text);
    Q113_ATTRIBUTES(folder)(folder, 1, &item, &attributes);
    probe_hex("a", attributes);
    probe_end();
}

/* Everything the folder lists for these flags, an item a line when asked. */
static void q113_list(Q113Object *folder, const char *label, DWORD flags, int lines)
{
    Q113Object *list = (Q113Object *) Q113_MARK;
    BYTE *item;
    ULONG got;
    DWORD count = 0;
    Q113Result result;

    q113_arm();
    result = Q113_ENUM(folder)(folder, NULL, flags, &list);
    q113_line("enum", label, (DWORD) result);
    probe_hex("flags", flags);
    probe_u32("obj", list != NULL && list != (Q113Object *) Q113_MARK);
    probe_end();
    if (result != Q113_OK || list == NULL) {
        return;
    }
    for (;;) {
        item = (BYTE *) Q113_MARK;
        got = 9;
        result = Q113_METHOD(list, 3, Q113Next)(list, 1, &item, &got);
        if (result != Q113_OK || count >= 40) {
            break;
        }
        if (lines) {
            q113_item(folder, label, count, item);
        }
        count++;
        q113_free(item);
    }
    probe_start("end");
    probe_str("f", label);
    probe_u32("n", count);
    probe_hex("r", (DWORD) result);
    probe_u32("got", got);
    probe_u32("item", item == NULL ? 0 : item == (BYTE *) Q113_MARK ? 1 : 2);
    probe_u32("ref", Q113_RELEASE(list));
    probe_end();
}

static void q113_interfaces(Q113Object *folder, const char *label)
{
    DWORD index;

    for (index = 0; index < Q113_COUNT_OF(q113_iids); index++) {
        Q113Object *found = (Q113Object *) Q113_MARK;
        Q113Result result = Q113_QUERY(folder)(folder, &q113_iids[index].iid, (void **) &found);

        probe_start("qi");
        probe_str("f", label);
        probe_str("i", q113_iids[index].name);
        probe_hex("r", (DWORD) result);
        probe_u32("p", found == NULL ? 0 : found == (Q113Object *) Q113_MARK ? 1 : 2);
        probe_u32("same", found == folder);
        probe_end();
        if (result == Q113_OK && found != NULL) {
            Q113_RELEASE(found);
        }
    }
}

static BYTE *q113_parse(Q113Object *folder, const char *path, Q113Result *result, ULONG *eaten,
                        ULONG *attributes)
{
    WCHAR wide[MAX_PATH];
    BYTE *list = (BYTE *) Q113_MARK;

    MultiByteToWideChar(CP_ACP, 0, path, -1, wide, MAX_PATH);
    *result = Q113_PARSE(folder)(folder, NULL, NULL, wide, eaten, &list, attributes);

    return list == (BYTE *) Q113_MARK ? NULL : list;
}

/* ---- /fold ------------------------------------------------------------ */

static void q113_fold_entry(void)
{
    static const BYTE empty[2] = {0, 0};
    const BYTE *none = empty;
    Q113Object *desktop = NULL;
    Q113Object *again = NULL;
    Q113Object *computer = NULL;
    Q113Object *list;
    BYTE *item = NULL;
    ULONG attributes;
    ULONG got = 0;
    Q113Result result;
    DWORD kind;
    const char *text;

    if (!q113_get()) {
        return;
    }
    probe_phase("object");
    q113_arm();
    result = q113_desktop_folder(&desktop);
    q113_answer("desk", "first", (DWORD) result);
    q113_answer("desk", "second", (DWORD) q113_desktop_folder(&again));
    probe_start("ref");
    probe_u32("same", desktop == again);
    probe_u32("add", Q113_ADD(desktop));
    probe_u32("rel", Q113_RELEASE(desktop));
    probe_u32("rel2", Q113_RELEASE(again));
    probe_end();
    q113_interfaces(desktop, "desktop");
    probe_phase("desktop");
    q113_list(desktop, "folders", 0x20, 1);
    q113_list(desktop, "files", 0x40, 1);
    q113_list(desktop, "both", 0x60, 1);
    q113_list(desktop, "hidden", 0xE0, 1);
    q113_list(desktop, "thirty", 0x30, 0);
    q113_list(desktop, "none", 0, 0);
    probe_phase("computer");
    if (Q113_ENUM(desktop)(desktop, NULL, 0x20, &list) == Q113_OK) {
        Q113_METHOD(list, 3, Q113Next)(list, 1, &item, &got);
        Q113_RELEASE(list);
    }
    if (item == NULL || got == 0) {
        return;
    }
    q113_arm();
    result = Q113_BIND(desktop)(desktop, item, NULL, Q113_IID_FOLDER, (void **) &computer);
    q113_answer("bind", "computer", (DWORD) result);
    if (result != Q113_OK) {
        return;
    }
    q113_interfaces(computer, "computer");
    q113_list(computer, "folders", 0x20, 1);
    q113_list(computer, "files", 0x40, 1);
    q113_list(computer, "both", 0x60, 0);
    probe_phase("names");
    for (kind = 0; kind < 6; kind++) {
        static const DWORD flags[6] = {0, 1, 0x1000, 0x4000, 0x8000, 0x8001};
        DWORD how;

        text = q113_name_of(desktop, item, flags[kind], &how, &result);
        q113_line("name", "computer", (DWORD) result);
        probe_hex("flags", flags[kind]);
        probe_u32("k", how);
        q113_text("n", text);
        probe_end();
    }
    text = q113_name_of(desktop, empty, 0, &kind, &result);
    q113_line("name", "empty", (DWORD) result);
    probe_u32("k", kind);
    q113_text("n", text);
    probe_end();
    attributes = 0xFFFFFFFFUL;
    result = Q113_ATTRIBUTES(desktop)(desktop, 0, NULL, &attributes);
    q113_line("attr", "no_items", (DWORD) result);
    probe_hex("a", attributes);
    probe_end();
    attributes = 0xFFFFFFFFUL;
    result = Q113_ATTRIBUTES(desktop)(desktop, 1, &none, &attributes);
    q113_line("attr", "empty", (DWORD) result);
    probe_hex("a", attributes);
    probe_end();
    q113_free(item);
    Q113_RELEASE(computer);
    Q113_RELEASE(desktop);
}

/* ---- /pars ------------------------------------------------------------ */

static void q113_parsed(Q113Object *folder, const char *label, const char *path, ULONG ask)
{
    ULONG eaten = 0x77;
    ULONG attributes = ask;
    Q113Result result;
    BYTE *list;
    char back[MAX_PATH];

    q113_arm();
    list = q113_parse(folder, path, &result, &eaten, ask != 0 ? &attributes : NULL);
    q113_line("parse", label, (DWORD) result);
    probe_u32("eaten", eaten);
    probe_hex("a", attributes);
    probe_u32("size", list != NULL ? q113_list_size(list) : 0);
    probe_end();
    if (list == NULL) {
        return;
    }
    back[0] = '\0';
    q113_answer("path", label, (DWORD) q113_path(list, back));
    probe_start("back");
    q113_text("n", back);
    probe_u32("block", q113_block(list) >= q113_list_size(list));
    probe_end();
    q113_free(list);
}

static void q113_pars_entry(void)
{
    Q113Object *desktop = NULL;
    Q113Object *folder = NULL;
    Q113Result result;
    BYTE *list;
    ULONG eaten;

    if (!q113_get() || q113_desktop_folder(&desktop) != Q113_OK) {
        return;
    }
    probe_phase("desktop");
    q113_parsed(desktop, "root", "C:\\", 0);
    q113_parsed(desktop, "root_all", "C:\\", 0xFFFFFFFFUL);
    q113_parsed(desktop, "root_bare", "C:", 0);
    q113_parsed(desktop, "windows", "C:\\WINDOWS", 0xFFFFFFFFUL);
    q113_parsed(desktop, "windows_ask", "C:\\WINDOWS", 0x20000000UL);
    q113_parsed(desktop, "windows_lower", "c:\\windows", 0);
    q113_parsed(desktop, "windows_slash", "C:\\WINDOWS\\", 0);
    q113_parsed(desktop, "file", "C:\\WINDOWS\\WIN.INI", 0xFFFFFFFFUL);
    q113_parsed(desktop, "no_file", "C:\\WINDOWS\\Q113NONE.TXT", 0);
    q113_parsed(desktop, "no_folder", "C:\\Q113NONE\\A.TXT", 0);
    q113_parsed(desktop, "wild", "C:\\WINDOWS\\*.INI", 0);
    q113_parsed(desktop, "no_drive", "Q:\\", 0);
    q113_parsed(desktop, "relative", "WINDOWS", 0);
    q113_parsed(desktop, "empty", "", 0);
    q113_parsed(desktop, "forward", "C:/WINDOWS", 0);
    probe_phase("folder");
    list = q113_parse(desktop, "C:\\", &result, &eaten, NULL);
    if (list != NULL) {
        q113_arm();
        result = Q113_BIND(desktop)(desktop, list, NULL, Q113_IID_FOLDER, (void **) &folder);
        q113_answer("bind", "root", (DWORD) result);
        if (result == Q113_OK) {
            q113_parsed(folder, "child", "WINDOWS", 0);
            q113_parsed(folder, "grandchild", "WINDOWS\\WIN.INI", 0);
            q113_parsed(folder, "full", "C:\\WINDOWS", 0);
            q113_parsed(folder, "no_child", "Q113NONE", 0);
            Q113_RELEASE(folder);
        }
        q113_free(list);
    }
    Q113_RELEASE(desktop);
}

/* ---- /list ------------------------------------------------------------ */

static void q113_make_file(const char *name, const char *text, DWORD attributes)
{
    char path[MAX_PATH];
    HANDLE file;
    DWORD written;
    FILETIME time;

    lstrcpyA(path, q113_directory);
    lstrcatA(path, name);
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    WriteFile(file, text, (DWORD) lstrlenA(text), &written, NULL);
    /* 1996-02-03 04:05:06 UTC. */
    time.dwLowDateTime = 0xCCFFC500UL;
    time.dwHighDateTime = 0x01BAF1ECUL;
    SetFileTime(file, &time, &time, &time);
    CloseHandle(file);
    SetFileAttributesA(path, attributes);
}

static void q113_make_folder(const char *name, DWORD attributes)
{
    char path[MAX_PATH];

    lstrcpyA(path, q113_directory);
    lstrcatA(path, name);
    CreateDirectoryA(path, NULL);
    SetFileAttributesA(path, attributes);
}

static const char *const q113_files[] = {"zeta.txt", "Alpha beta gamma.dat", "HIDE.TXT",
                                         "BETA.EXE", "noext"};
static const char *const q113_folders[] = {"Sub\\Deep", "Sub", "Empty", "Hidden"};

static void q113_clean(void)
{
    char path[MAX_PATH];
    DWORD index;

    for (index = 0; index < Q113_COUNT_OF(q113_files); index++) {
        lstrcpyA(path, q113_directory);
        lstrcatA(path, q113_files[index]);
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        DeleteFileA(path);
    }
    for (index = 0; index < Q113_COUNT_OF(q113_folders); index++) {
        lstrcpyA(path, q113_directory);
        lstrcatA(path, q113_folders[index]);
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        RemoveDirectoryA(path);
    }
    lstrcpyA(path, q113_directory);
    path[lstrlenA(path) - 1] = '\0';
    RemoveDirectoryA(path);
}

static void q113_make(void)
{
    char path[MAX_PATH];
    DWORD length = GetTempPathA(MAX_PATH, q113_directory);

    if (length == 0 || length >= MAX_PATH - 16) {
        lstrcpyA(q113_directory, "C:\\");
    }
    lstrcatA(q113_directory, "Q113F\\");
    q113_clean();
    lstrcpyA(path, q113_directory);
    path[lstrlenA(path) - 1] = '\0';
    CreateDirectoryA(path, NULL);
    q113_make_file("zeta.txt", "hello", FILE_ATTRIBUTE_ARCHIVE);
    q113_make_folder("Sub", FILE_ATTRIBUTE_NORMAL);
    q113_make_folder("Sub\\Deep", FILE_ATTRIBUTE_NORMAL);
    q113_make_file("Alpha beta gamma.dat", "0123456789", FILE_ATTRIBUTE_READONLY);
    q113_make_folder("Empty", FILE_ATTRIBUTE_NORMAL);
    q113_make_file("HIDE.TXT", "h", FILE_ATTRIBUTE_HIDDEN);
    q113_make_folder("Hidden", FILE_ATTRIBUTE_HIDDEN);
    q113_make_file("BETA.EXE", "MZ", FILE_ATTRIBUTE_NORMAL);
    q113_make_file("noext", "", FILE_ATTRIBUTE_NORMAL);
}

static Q113Object *q113_open_folder(Q113Object *desktop)
{
    char path[MAX_PATH];
    Q113Object *folder = NULL;
    Q113Result result;
    ULONG eaten;
    BYTE *list;

    lstrcpyA(path, q113_directory);
    path[lstrlenA(path) - 1] = '\0';
    list = q113_parse(desktop, path, &result, &eaten, NULL);
    if (list == NULL) {
        q113_answer("open", "parse", (DWORD) result);
        return NULL;
    }
    result = Q113_BIND(desktop)(desktop, list, NULL, Q113_IID_FOLDER, (void **) &folder);
    q113_answer("open", "bind", (DWORD) result);
    q113_free(list);

    return result == Q113_OK ? folder : NULL;
}

static void q113_fetch(Q113Object *list, const char *label, ULONG wanted, int count_it)
{
    BYTE *items[8];
    ULONG got = 9;
    Q113Result result;
    DWORD index;
    DWORD set = 0;

    for (index = 0; index < 8; index++) {
        items[index] = NULL;
    }
    result = Q113_METHOD(list, 3, Q113Next)(list, wanted, items, count_it ? &got : NULL);
    for (index = 0; index < 8; index++) {
        set += items[index] != NULL;
    }
    probe_start("next");
    probe_str("f", label);
    probe_hex("r", (DWORD) result);
    probe_u32("got", got);
    probe_u32("set", set);
    probe_end();
    for (index = 0; index < 8; index++) {
        q113_free(items[index]);
    }
}

static void q113_walk(Q113Object *folder)
{
    Q113Object *list = NULL;
    Q113Object *copy = (Q113Object *) Q113_MARK;
    Q113Result result;

    if (Q113_ENUM(folder)(folder, NULL, 0x60, &list) != Q113_OK) {
        return;
    }
    probe_start("lref");
    probe_u32("add", Q113_ADD(list));
    probe_u32("rel", Q113_RELEASE(list));
    probe_end();
    q113_interfaces(list, "list");
    q113_fetch(list, "none", 0, 1);
    q113_fetch(list, "one", 1, 1);
    q113_fetch(list, "one_uncounted", 1, 0);
    q113_fetch(list, "two", 2, 1);
    q113_fetch(list, "many", 8, 1);
    q113_fetch(list, "past", 1, 1);
    q113_answer("step", "reset", (DWORD) Q113_METHOD(list, 5, Q113Reset)(list));
    q113_fetch(list, "after_reset", 1, 1);
    q113_answer("step", "skip", (DWORD) Q113_METHOD(list, 4, Q113Skip)(list, 2));
    q113_fetch(list, "after_skip", 8, 1);
    result = Q113_METHOD(list, 6, Q113Clone)(list, &copy);
    q113_line("step", "clone", (DWORD) result);
    probe_u32("p", copy == NULL ? 0 : copy == (Q113Object *) Q113_MARK ? 1 : 2);
    probe_end();
    if (result == Q113_OK && copy != NULL) {
        Q113_RELEASE(copy);
    }
    Q113_RELEASE(list);
}

static void q113_data_of(Q113Object *folder, const char *label, const BYTE *item, int format,
                         int size)
{
    static BYTE room[600];
    WIN32_FIND_DATAA *found = (WIN32_FIND_DATAA *) room;
    Q113Result result;
    DWORD index;
    DWORD last = 0;

    for (index = 0; index < sizeof(room); index++) {
        room[index] = 0xAA;
    }
    q113_arm();
    result = q113_data(folder, item, format, room, size);
    for (index = 0; index < sizeof(room); index++) {
        last = room[index] != 0xAA ? index + 1 : last;
    }
    q113_line("data", label, (DWORD) result);
    probe_u32("fmt", (DWORD) format);
    probe_u32("cb", (DWORD) size);
    probe_u32("last", last);
    probe_end();
    if (result != Q113_OK || format != 1) {
        return;
    }
    probe_start("find");
    probe_hex("a", found->dwFileAttributes);
    probe_u32("size", found->nFileSizeLow);
    probe_u32("high", found->nFileSizeHigh);
    q113_text("n", found->cFileName);
    q113_text("s", found->cAlternateFileName);
    probe_end();
    probe_start("time");
    probe_hex("c", found->ftCreationTime.dwLowDateTime);
    probe_hex("a", found->ftLastAccessTime.dwLowDateTime);
    probe_hex("w", found->ftLastWriteTime.dwLowDateTime);
    probe_hex("wh", found->ftLastWriteTime.dwHighDateTime);
    probe_hex("r0", found->dwReserved0);
    probe_hex("r1", found->dwReserved1);
    probe_end();
}

static BYTE *q113_child(Q113Object *folder, const char *name)
{
    Q113Result result;
    ULONG eaten;

    return q113_parse(folder, name, &result, &eaten, NULL);
}

static void q113_compared(Q113Object *folder, const char *label, const BYTE *first,
                          const BYTE *second)
{
    Q113Result result = Q113_COMPARE(folder)(folder, 0, first, second);

    probe_start("cmp");
    probe_str("f", label);
    probe_u32("ok", (LONG) result >= 0);
    probe_s32("sign", (short) LOWORD((DWORD) result) < 0   ? -1
                      : (short) LOWORD((DWORD) result) > 0 ? 1
                                                           : 0);
    probe_end();
}

static void q113_ui(Q113Object *folder, const char *label, const BYTE *item)
{
    DWORD index;

    for (index = 5; index < Q113_COUNT_OF(q113_iids); index++) {
        Q113Object *found = NULL;
        Q113Result result = Q113_UI(folder)(folder, NULL, 1, &item, &q113_iids[index].iid, NULL,
                                         (void **) &found);

        probe_start("ui");
        probe_str("f", label);
        probe_str("i", q113_iids[index].name);
        probe_hex("r", (DWORD) result);
        probe_u32("p", found != NULL);
        probe_end();
        if (result == Q113_OK && found != NULL) {
            Q113_RELEASE(found);
        }
    }
}

static void q113_list_entry(void)
{
    static const DWORD flags[4] = {0, 1, 0x8000, 0x8001};
    Q113Object *desktop = NULL;
    Q113Object *folder;
    Q113Object *view = NULL;
    BYTE *file;
    BYTE *sub;
    BYTE *exe;
    DWORD index;
    Q113Result result;

    if (!q113_get() || q113_desktop_folder(&desktop) != Q113_OK) {
        return;
    }
    q113_make();
    folder = q113_open_folder(desktop);
    if (folder == NULL) {
        q113_clean();
        return;
    }
    probe_phase("listed");
    q113_list(folder, "folders", 0x20, 1);
    q113_list(folder, "files", 0x40, 1);
    q113_list(folder, "both", 0x60, 1);
    q113_list(folder, "all", 0xE0, 1);
    q113_list(folder, "hidden_only", 0x80, 0);
    q113_list(folder, "thirty", 0x30, 0);
    probe_phase("walk");
    q113_walk(folder);
    file = q113_child(folder, "Alpha beta gamma.dat");
    sub = q113_child(folder, "Sub");
    exe = q113_child(folder, "BETA.EXE");
    if (file != NULL && sub != NULL && exe != NULL) {
        probe_phase("names");
        for (index = 0; index < 4; index++) {
            DWORD kind;
            const char *start = q113_name_of(folder, file, flags[index], &kind, &result);
            const char *tail = start;
            const char *text;

            for (text = start; *text != '\0'; text++) {
                tail = *text == '\\' ? text + 1 : tail;
            }
            q113_line("name", "file", (DWORD) result);
            probe_hex("flags", flags[index]);
            probe_u32("k", kind);
            q113_text("tail", tail);
            probe_u32("path", tail != start);
            probe_end();
        }
        probe_phase("data");
        q113_data_of(folder, "file", file, 1, sizeof(WIN32_FIND_DATAA));
        q113_data_of(folder, "file_318", file, 1, 318);
        q113_data_of(folder, "file_317", file, 1, 317);
        q113_data_of(folder, "file_600", file, 1, 600);
        q113_data_of(folder, "sub", sub, 1, sizeof(WIN32_FIND_DATAA));
        q113_data_of(folder, "exe", exe, 1, sizeof(WIN32_FIND_DATAA));
        q113_data_of(folder, "net", file, 2, 600);
        q113_data_of(folder, "described", file, 3, 600);
        q113_data_of(folder, "zero", file, 0, 600);
        probe_phase("compare");
        q113_compared(folder, "same", file, file);
        q113_compared(folder, "file_exe", file, exe);
        q113_compared(folder, "exe_file", exe, file);
        q113_compared(folder, "sub_file", sub, file);
        q113_compared(folder, "file_sub", file, sub);
        probe_phase("objects");
        q113_ui(folder, "file", file);
        q113_ui(folder, "sub", sub);
        /* A folder's view asked for without a window ends the program on Windows 95. */
        q113_arm();
        view = NULL;
        result = Q113_BIND(folder)(folder, file, NULL, Q113_IID_FOLDER, (void **) &view);
        q113_answer("bind", "file", (DWORD) result);
        if (result == Q113_OK && view != NULL) {
            Q113_RELEASE(view);
        }
        view = NULL;
        result = Q113_BIND(folder)(folder, sub, NULL, &q113_iids[5].iid, (void **) &view);
        q113_answer("bind", "sub_menu", (DWORD) result);
        if (result == Q113_OK && view != NULL) {
            Q113_RELEASE(view);
        }
        view = NULL;
        result = Q113_STORAGE(folder)(folder, sub, NULL, Q113_IID_FOLDER, (void **) &view);
        q113_answer("bind", "storage", (DWORD) result);
        if (result == Q113_OK && view != NULL) {
            Q113_RELEASE(view);
        }
    }
    q113_free(file);
    q113_free(sub);
    q113_free(exe);
    Q113_RELEASE(folder);
    q113_clean();
    Q113_RELEASE(desktop);
}

/* ---- /exec ------------------------------------------------------------ */

static char q113_self[MAX_PATH];
static volatile LONG q113_boxes;
static volatile LONG q113_watching;

/* Another thread's eyes: a box this process shows is written down, then closed. */
static BOOL CALLBACK q113_kid_text(HWND window, LPARAM parameter)
{
    char *text = (char *) parameter;

    if (lstrlenA(text) == 0) {
        char class_name[16];

        GetClassNameA(window, class_name, sizeof(class_name));
        if (lstrcmpiA(class_name, "Static") == 0) {
            GetWindowTextA(window, text, 200);
        }
    }

    return TRUE;
}

static BOOL CALLBACK q113_box_seen(HWND window, LPARAM parameter)
{
    static char title[80];
    static char text[204];
    char class_name[32];

    (void) parameter;
    GetClassNameA(window, class_name, sizeof(class_name));
    if (!IsWindowVisible(window) || lstrcmpA(class_name, "#32770") != 0) {
        return TRUE;
    }
    title[0] = '\0';
    text[0] = '\0';
    GetWindowTextA(window, title, sizeof(title));
    EnumChildWindows(window, q113_kid_text, (LPARAM) text);
    InterlockedIncrement((LONG *) &q113_boxes);
    probe_start("box");
    q113_text("title", title);
    q113_text("text", text);
    probe_u32("len", (DWORD) lstrlenA(text));
    probe_u32("owned", GetWindow(window, GW_OWNER) != NULL);
    probe_end();
    PostMessageA(window, WM_CLOSE, 0, 0);

    return TRUE;
}

static DWORD WINAPI q113_watcher(LPVOID argument)
{
    DWORD tid = (DWORD) argument;

    while (q113_watching) {
        Sleep(300);
        EnumThreadWindows(tid, q113_box_seen, 0);
    }

    return 0;
}

static void q113_blank(Q113Execute *how, ULONG mask, const char *verb, const char *file)
{
    probe_zero(how, sizeof(*how));
    how->size = sizeof(*how);
    how->mask = mask;
    how->verb = verb;
    how->file = file;
    how->show = SW_SHOWNORMAL;
    how->instance = (HINSTANCE) 0x77;
    how->process = (HANDLE) 0x77;
}

/* The answer, then the child's exit code when a handle came back. */
static void q113_run(const char *label, Q113Execute *how)
{
    LONG before = q113_boxes;
    DWORD code = Q113_MARK;
    BOOL answer;
    DWORD error;

    q113_arm();
    answer = q113_execute(how);
    error = GetLastError();
    probe_start("exec");
    probe_str("f", label);
    probe_u32("r", (DWORD) answer);
    q113_error(error);
    /* Above 32 the value says only that it worked; which one it is differs. */
    if ((DWORD) how->instance > 32 && how->instance != (HINSTANCE) 0x77) {
        probe_str("inst", "ran");
        probe_u32("i42", how->instance == (HINSTANCE) 42);
        probe_u32("i33", how->instance == (HINSTANCE) 33);
    } else {
        probe_hex("inst", (DWORD) how->instance);
    }
    probe_str("proc", how->process == NULL                 ? "null"
                      : how->process == (HANDLE) 0x77 ? "kept"
                                                           : "set");
    if (how->process != NULL && how->process != (HANDLE) 0x77) {
        WaitForSingleObject(how->process, 8000);
        GetExitCodeProcess(how->process, &code);
        probe_hex("code", code);
        CloseHandle(how->process);
    }
    probe_hex("mask", how->mask);
    probe_u32("box", (DWORD) (q113_boxes - before));
    probe_end();
}

static void q113_exec_entry(void)
{
    static const DWORD sizes[] = {0, 0x38, 0x3B, 0x3D, 0x40};
    static const DWORD masks[] = {0x10, 0x20, 0x80, 0x100, 0x200, 0x4000, 0x8000, 0x100000};
    Q113Execute how;
    HANDLE watcher;
    DWORD tid;
    DWORD index;
    char label[16];
    char bare[MAX_PATH];
    char folder[MAX_PATH];
    char *tail;

    if (!q113_get()) {
        return;
    }
    GetModuleFileNameA(NULL, q113_self, MAX_PATH);
    lstrcpyA(folder, q113_self);
    for (tail = folder + lstrlenA(folder); tail > folder && *tail != '\\'; tail--) {
        ;
    }
    *tail = '\0';
    lstrcpyA(bare, tail + 1);
    q113_watching = 1;
    watcher = CreateThread(NULL, 0, q113_watcher, (LPVOID) GetCurrentThreadId(), 0, &tid);

    probe_phase("size");
    for (index = 0; index < Q113_COUNT_OF(sizes); index++) {
        q113_blank(&how, 0x440, NULL, q113_self);
        how.parameters = "/kid";
        how.size = sizes[index];
        wsprintfA(label, "size_%02lX", sizes[index]);
        q113_run(label, &how);
    }
    probe_phase("run");
    q113_blank(&how, 0, NULL, q113_self);
    how.parameters = "/kid";
    q113_run("plain", &how);
    q113_blank(&how, 0x40, NULL, q113_self);
    how.parameters = "/kid";
    q113_run("process", &how);
    q113_blank(&how, 0x40, "open", q113_self);
    how.parameters = "/kid";
    q113_run("open", &how);
    q113_blank(&how, 0x40, "OPEN", q113_self);
    how.parameters = "/kid";
    q113_run("open_upper", &how);
    q113_blank(&how, 0x40, "", q113_self);
    how.parameters = "/kid";
    q113_run("empty_verb", &how);
    q113_blank(&how, 0x40, NULL, bare);
    how.parameters = "/kid";
    how.directory = folder;
    q113_run("directory", &how);
    q113_blank(&how, 0x40, NULL, q113_self);
    how.parameters = "/kid";
    how.directory = "C:\\Q113NONE";
    q113_run("no_directory", &how);
    for (index = 0; index < Q113_COUNT_OF(masks); index++) {
        q113_blank(&how, 0x440 | masks[index], NULL, q113_self);
        how.parameters = "/kid";
        wsprintfA(label, "mask_%lX", masks[index]);
        q113_run(label, &how);
    }
    SetEnvironmentVariableA("Q113DIR", folder);
    lstrcpyA(bare, "%Q113DIR%\\");
    lstrcatA(bare, tail + 1);
    q113_blank(&how, 0x440, NULL, bare);
    how.parameters = "/kid";
    q113_run("env_plain", &how);
    q113_blank(&how, 0x640, NULL, bare);
    how.parameters = "/kid";
    q113_run("env_subst", &how);

    probe_phase("fail");
    q113_blank(&how, 0x440, NULL, "C:\\Q113NONE.EXE");
    q113_run("no_file", &how);
    q113_blank(&how, 0x440, NULL, "C:\\Q113NONE\\A.EXE");
    q113_run("no_path", &how);
    q113_blank(&how, 0x440, "frobnicate", q113_self);
    q113_run("no_verb", &how);
    q113_blank(&how, 0x440, "print", q113_self);
    q113_run("print_exe", &how);
    q113_blank(&how, 0x440, NULL, NULL);
    q113_run("null_file", &how);
    q113_blank(&how, 0x440, NULL, "");
    q113_run("empty_file", &how);
    q113_blank(&how, 0x441, "open", "C:\\Q113NONE.QQQ");
    how.class_name = "Q113class";
    q113_run("no_class", &how);

    probe_phase("box");
    q113_blank(&how, 0, NULL, "C:\\Q113NONE.EXE");
    q113_run("no_file", &how);
    q113_blank(&how, 0x40, "frobnicate", q113_self);
    q113_run("no_verb", &how);
    q113_watching = 0;
    WaitForSingleObject(watcher, 2000);
    CloseHandle(watcher);
}

/* ---- /expl ------------------------------------------------------------ */

typedef struct Q113Seen
{
    HWND known[64];
    DWORD count;
    int learning;
} Q113Seen;

static Q113Seen q113_seen;

static BOOL CALLBACK q113_top(HWND window, LPARAM parameter)
{
    char class_name[32];
    char title[64];
    DWORD index;
    DWORD pid = 0;

    if (!IsWindowVisible(window)) {
        return TRUE;
    }
    if (q113_seen.learning) {
        if (q113_seen.count < 64) {
            q113_seen.known[q113_seen.count++] = window;
        }
        return TRUE;
    }
    for (index = 0; index < q113_seen.count; index++) {
        if (q113_seen.known[index] == window) {
            return TRUE;
        }
    }
    GetClassNameA(window, class_name, sizeof(class_name));
    title[0] = '\0';
    GetWindowTextA(window, title, sizeof(title));
    GetWindowThreadProcessId(window, &pid);
    probe_start("top");
    probe_str("f", (const char *) parameter);
    q113_text("class", class_name);
    q113_text("title", title);
    probe_u32("mine", pid == GetCurrentProcessId());
    probe_u32("front", GetForegroundWindow() == window);
    probe_end();
    PostMessageA(window, WM_CLOSE, 0, 0);

    return TRUE;
}

static void q113_pump(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    while (GetTickCount() - start < ms) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(20);
    }
}

static void q113_window(const char *label, Q113Execute *how)
{
    q113_seen.count = 0;
    q113_seen.learning = 1;
    EnumWindows(q113_top, 0);
    q113_seen.learning = 0;
    q113_run(label, how);
    q113_pump(2500);
    EnumWindows(q113_top, (LPARAM) label);
    q113_pump(700);
}

static void q113_expl_entry(void)
{
    Q113Object *desktop = NULL;
    Q113Execute how;
    Q113Result result;
    ULONG eaten;
    BYTE *list;
    char folder[MAX_PATH];
    char file[MAX_PATH];

    if (!q113_get() || q113_desktop_folder(&desktop) != Q113_OK) {
        return;
    }
    q113_make();
    lstrcpyA(folder, q113_directory);
    folder[lstrlenA(folder) - 1] = '\0';
    lstrcpyA(file, q113_directory);
    lstrcatA(file, "zeta.txt");
    GetModuleFileNameA(NULL, q113_self, MAX_PATH);

    probe_phase("folder");
    q113_blank(&how, 0x440, NULL, folder);
    q113_window("open", &how);
    q113_blank(&how, 0x44C, "explore", folder);
    q113_window("explore", &how);
    probe_phase("properties");
    q113_blank(&how, 0x44C, "properties", file);
    q113_window("properties", &how);
    q113_blank(&how, 0x440, "properties", file);
    q113_window("plain", &how);
    q113_blank(&how, 0x44C, "properties", "C:\\Q113NONE.TXT");
    q113_window("no_file", &how);
    probe_phase("list");
    list = q113_parse(desktop, q113_self, &result, &eaten, NULL);
    if (list != NULL) {
        q113_blank(&how, 0x444, NULL, NULL);
        how.list = list;
        how.parameters = "/kid";
        q113_run("program", &how);
        q113_free(list);
    }
    list = q113_parse(desktop, folder, &result, &eaten, NULL);
    if (list != NULL) {
        q113_blank(&how, 0x444, NULL, NULL);
        how.list = list;
        q113_window("folder", &how);
        q113_free(list);
    }
    Q113_RELEASE(desktop);
    q113_clean();
}

typedef struct Q113Entry
{
    const char *argument;
    const char *id;
    void (*run)(void);
} Q113Entry;

static const Q113Entry q113_entries[] = {
    {"/fold", "Q113FOLD", q113_fold_entry}, {"/pars", "Q113PARS", q113_pars_entry},
    {"/list", "Q113LIST", q113_list_entry}, {"/exec", "Q113EXEC", q113_exec_entry},
    {"/expl", "Q113EXPL", q113_expl_entry},
};

void w95t_entry(void)
{
    DWORD index;

    if (probe_has_argument("/kid")) {
        ExitProcess(Q113_KID_CODE);
    }
    for (index = 0; index < Q113_COUNT_OF(q113_entries); index++) {
        if (probe_has_argument(q113_entries[index].argument)) {
            break;
        }
    }
    if (index == Q113_COUNT_OF(q113_entries)) {
        index = 0;
    }
    probe_begin(q113_entries[index].id);
    probe_no_fault_box();
    q113_entries[index].run();
    probe_finish();
}
