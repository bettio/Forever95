/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * ShellExecuteExA (ADR-664), where Q113EXEC's and Q113EXPL's traces say
 * nothing: a class given by its name, its CLSID or a key; the verb a class
 * puts first; an item's menu, which hands out no handle; environment names;
 * directories that are not there; lists; and the words of the boxes. Every
 * program it starts is this one again, a copy in C:\WINDOWS, which writes what
 * it was given and where it started.
 */

#include "app_support.h"

#define CHILD "C:\\WINDOWS\\EXKID.EXE"
#define DOCUMENT "C:\\FOLD\\DOC.EX1"
#define UNTAKEN "C:\\FOLD\\DATA.QQQ"
#define JUNK "C:\\FOLD\\JUNK.EXE"
#define CLASS_ID "{6A7F0E10-1111-2222-3333-444455556666}"
#define DONE "ExKidDone"

#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define GENERIC_READ 0x80000000UL
#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define OPEN_EXISTING 3UL
#define HKEY_CLASSES_ROOT ((void *) 0x80000000UL)
#define REG_SZ 1UL
#define SW_SHOWNORMAL 1
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WM_CLOSE 0x0010U
#define GW_CHILD 5U
#define GW_HWNDNEXT 2U
#define GW_OWNER 4U
#define WAIT_MS 8000UL

/* What a field the call must leave alone, or overwrite, holds before it. */
#define KEPT 77UL

/* The masks by their bits: 1 a class's name, 3 its key, 4 a list, 0Ch the item's menu. */
#define BY_NAME 0x001UL
#define BY_KEY 0x003UL
#define BY_LIST 0x004UL
#define BY_MENU 0x00CUL
#define WITH_HANDLE 0x040UL
#define WITH_NAMES 0x200UL
#define NO_BOX 0x400UL

typedef struct
{
    unsigned long size;
    unsigned long mask;
    void *window;
    const char *verb;
    const char *file;
    const char *parameters;
    const char *directory;
    int show;
    unsigned long instance;
    const void *list;
    const char *class_name;
    void *class_key;
    unsigned long hot_key;
    void *icon;
    void *process;
} Request;

typedef struct
{
    unsigned int style;
    void *procedure;
    int class_extra;
    int window_extra;
    void *instance;
    void *icon;
    void *cursor;
    void *background;
    const char *menu;
    const char *name;
} WindowClass;

__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpAttributes, int bManual, int bInitial,
                                                   const char *lpName);
__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName, unsigned long dwAccess,
                                                  unsigned long dwShareMode, void *lpAttributes,
                                                  unsigned long dwDisposition,
                                                  unsigned long dwFlags, void *hTemplateFile);
__declspec(dllimport) void *__stdcall CreateThread(void *lpAttributes, unsigned long dwStackSize,
                                                   void *lpStart, void *lpParameter,
                                                   unsigned long dwFlags, unsigned long *lpId);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentDirectoryA(unsigned long nSize,
                                                                   char *lpBuffer);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpCode);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpName);
__declspec(dllimport) void *__stdcall OpenEventA(unsigned long dwAccess, int bInherit,
                                                 const char *lpName);
__declspec(dllimport) int __stdcall SetCurrentDirectoryA(const char *lpPathName);
__declspec(dllimport) int __stdcall SetEnvironmentVariableA(const char *lpName,
                                                            const char *lpValue);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hObject,
                                                                  unsigned long dwMilliseconds);

__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle, const char *lpClass,
                                                      const char *lpTitle, unsigned long dwStyle,
                                                      int x, int y, int width, int height,
                                                      void *hParent, void *hMenu, void *hInstance,
                                                      void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int message,
                                                    unsigned long wParam, long lParam);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClass, const char *lpTitle);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpName, int nMaxCount);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall GetWindowTextA(void *hWnd, char *lpText, int nMaxCount);
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int message,
                                                 unsigned long wParam, long lParam);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WindowClass *lpClass);

__declspec(dllimport) long __stdcall RegCloseKey(void *hKey);
__declspec(dllimport) long __stdcall RegOpenKeyA(void *hKey, const char *lpSubKey, void **phkResult);
__declspec(dllimport) long __stdcall RegSetValueA(void *hKey, const char *lpSubKey,
                                                  unsigned long dwType, const char *lpData,
                                                  unsigned long cbData);

__declspec(dllimport) void *__stdcall ILCreateFromPath(const char *pszPath);
__declspec(dllimport) void __stdcall SHFree(void *pv);
__declspec(dllimport) int __stdcall ShellExecuteExA(void *lpExecInfo);

static char line[120];
static unsigned long used;

static void end_line(void);

/*
 * A line break in the text is written as '/', and a long line goes on in the
 * next at a word, short of where the log would break it.
 */
static void put(const char *text)
{
    for (; *text != '\0'; text++) {
        if (*text != '\r' && used < sizeof(line) - 2) {
            line[used++] = *text == '\n' ? '/' : *text;
        }
        if (*text == ' ' && used > 80) {
            end_line();
        }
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

    line[used++] = '\r';
    line[used++] = '\n';
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
    used = 0;
}

/* What the command line holds after its program's name. */
static const char *arguments(void)
{
    const char *at = GetCommandLineA();
    char end = ' ';

    if (*at == '"') {
        end = '"';
        at++;
    }
    while (*at != '\0' && *at != end) {
        at++;
    }
    if (*at == '"') {
        at++;
    }
    while (*at == ' ') {
        at++;
    }

    return at;
}

/* "/child 20 ...": the line it writes, and its exit code, the number. */
static void run_child(const char *given)
{
    static char directory[260];
    const char *at = given + 7;
    unsigned long number = 0;
    void *done;

    while (*at >= '0' && *at <= '9') {
        number = number * 10 + (unsigned long) (*at++ - '0');
    }
    GetCurrentDirectoryA(sizeof(directory), directory);
    put("child ");
    put_number(number);
    put(": <");
    put(*at == ' ' ? at + 1 : at);
    put("> in ");
    put(directory);
    end_line();
    done = OpenEventA(2, 0, DONE);
    if (done != 0) {
        SetEvent(done);
        CloseHandle(done);
    }
    ExitProcess(number);
}

static void make_file(const char *path, const char *text, unsigned long size)
{
    unsigned long written;
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);

    if (file == (void *) -1) {
        put("not made: ");
        put(path);
        end_line();
        return;
    }
    if (size != 0) {
        WriteFile(file, text, size, &written, 0);
    }
    CloseHandle(file);
}

static void set_class(const char *key, const char *value)
{
    unsigned long length = 0;

    while (value[length] != '\0') {
        length++;
    }
    if (RegSetValueA(HKEY_CLASSES_ROOT, key, REG_SZ, value, length) != 0) {
        put("not set: ");
        put(key);
        end_line();
    }
}

static void blank(Request *how, unsigned long mask, const char *verb, const char *file)
{
    how->size = sizeof(*how);
    how->mask = mask;
    how->window = 0;
    how->verb = verb;
    how->file = file;
    how->parameters = 0;
    how->directory = 0;
    how->show = SW_SHOWNORMAL;
    how->instance = KEPT;
    how->list = 0;
    how->class_name = 0;
    how->class_key = 0;
    how->hot_key = 0;
    how->icon = 0;
    how->process = (void *) KEPT;
}

static void *child_done;

/* The request made: its answer, its error, its instance and its handle's child's exit code. */
static void ask(const char *label, Request *how)
{
    unsigned long code = 0;
    unsigned long mask = how->mask;
    int answer;

    SetLastError(KEPT);
    answer = ShellExecuteExA(how);

    unsigned long error = GetLastError();

    put(label);
    put(": ");
    put_number((unsigned long) answer);
    put(" error ");
    put_number(error);
    put(" instance ");
    put_number(how->instance);
    if (how->process == (void *) KEPT) {
        put(" process kept");
    } else if (how->process == 0) {
        put(" no process");
    } else {
        WaitForSingleObject(how->process, WAIT_MS);
        GetExitCodeProcess(how->process, &code);
        CloseHandle(how->process);
        put(" its child ended with ");
        put_number(code);
    }
    if (how->mask != mask) {
        put(" mask changed");
    }
    end_line();
    /* A child's own line comes before the next request's. */
    if (answer && WaitForSingleObject(child_done, WAIT_MS) != 0) {
        put(label);
        put(": no child came");
        end_line();
    }
}

static void classes(void)
{
    static Request how;

    blank(&how, 0, 0, DOCUMENT);
    ask("first verb", &how);
    blank(&how, 0, "", DOCUMENT);
    ask("first verb, empty", &how);
    blank(&how, WITH_HANDLE, 0, DOCUMENT);
    ask("open, with a handle", &how);
    blank(&how, BY_MENU | WITH_HANDLE, "LOOK", DOCUMENT);
    ask("its menu, no handle", &how);
    blank(&how, BY_MENU | NO_BOX, "nothing", DOCUMENT);
    ask("its menu, no such verb", &how);
    blank(&how, NO_BOX, "print", CHILD);
    ask("a program, no such verb", &how);
    blank(&how, NO_BOX, "print", "C:\\WINDOWS\\NONE.EXE");
    ask("no program, no such verb", &how);

    blank(&how, BY_NAME | WITH_HANDLE, 0, "C:\\NOWHERE.ABC");
    how.class_name = "ExTwo";
    ask("a class's name", &how);
    blank(&how, BY_NAME, "open", DOCUMENT);
    how.class_name = CLASS_ID;
    ask("a class's identifier", &how);
    blank(&how, BY_NAME | WITH_HANDLE, "open", DOCUMENT);
    ask("a name of none", &how);
    blank(&how, BY_KEY | WITH_HANDLE, 0, "NOWHERE.ABC");
    if (RegOpenKeyA(HKEY_CLASSES_ROOT, "ExTwo", &how.class_key) == 0) {
        ask("a class's key", &how);
        RegCloseKey(how.class_key);
    }
    blank(&how, BY_KEY | BY_MENU, 0, DOCUMENT);
    how.class_key = (void *) KEPT;
    ask("the menu before a class", &how);
}

static void places(void)
{
    static Request how;
    static char longest[250];

    for (unsigned long at = 0; at < sizeof(longest) - 1; at++) {
        longest[at] = 'x';
    }
    SetEnvironmentVariableA("EXDIR", "C:\\WINDOWS");
    SetEnvironmentVariableA("EXFOLD", "C:\\FOLD\\%EXDIR%");
    SetEnvironmentVariableA("EXSUB", "C:\\FOLD\\Sub Folder");
    SetEnvironmentVariableA("EXLONG", longest);

    blank(&how, WITH_NAMES | WITH_HANDLE, 0, "%exdir%\\EXKID.EXE");
    how.parameters = "/child 30 %EXDIR%";
    how.directory = "%EXSUB%";
    ask("names replaced", &how);
    blank(&how, WITH_NAMES | NO_BOX, 0, "%EXFOLD%\\EXKID.EXE");
    ask("a value not looked through", &how);
    blank(&how, WITH_NAMES | WITH_HANDLE, 0, CHILD);
    how.parameters = "/child 31";
    how.directory = "C:\\FOLD\\%EXLONG%";
    ask("too long a directory", &how);
    blank(&how, WITH_HANDLE, 0, CHILD);
    how.parameters = "/child 32";
    how.directory = "C:\\FOLD\\NONE";
    ask("a directory not there", &how);
    blank(&how, WITH_HANDLE, 0, CHILD);
    how.parameters = "/child 33";
    how.directory = "NONE";
    ask("a name not there", &how);
    blank(&how, WITH_HANDLE, "open", DOCUMENT);
    how.directory = "C:\\FOLD\\NONE";
    ask("a document's directory", &how);
    blank(&how, WITH_HANDLE | NO_BOX, 0, CHILD);
    how.directory = "Q:\\NONE";
    ask("a drive not there", &how);

    void *held = CreateFileA(CHILD, GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);

    blank(&how, WITH_HANDLE | NO_BOX, 0, CHILD);
    ask("a program another has", &how);
    CloseHandle(held);
}

static void lists(void)
{
    static Request how;
    void *program = ILCreateFromPath(CHILD);
    void *document = ILCreateFromPath(DOCUMENT);

    blank(&how, BY_MENU | WITH_HANDLE, 0, 0);
    how.list = program;
    how.parameters = "/child 40";
    ask("a program's list", &how);
    blank(&how, BY_MENU, "open", "C:\\NOWHERE.EXE");
    how.list = document;
    ask("a document's list", &how);
    blank(&how, BY_LIST | WITH_HANDLE, 0, CHILD);
    how.list = document;
    how.parameters = "/child 41";
    ask("a file before a list", &how);
    blank(&how, BY_MENU | NO_BOX, "print", 0);
    how.list = program;
    ask("a verb its list lacks", &how);
    blank(&how, BY_LIST | NO_BOX, 0, 0);
    how.list = (void *) 0x10;
    ask("no list", &how);
    SHFree(document);
    SHFree(program);
}

static int box_count;
static int watching;
static void *owner;

/* Every box that comes is written down, and closed. */
static unsigned long __stdcall watcher(void *unused)
{
    static char text[800];

    (void) unused;
    while (watching) {
        void *box = FindWindowA("#32770", 0);

        if (box == 0 || !IsWindowVisible(box)) {
            Sleep(20);
            continue;
        }
        put("box <");
        GetWindowTextA(box, text, sizeof(text));
        put(text);
        put(">");
        for (void *child = GetWindow(box, GW_CHILD); child != 0;
             child = GetWindow(child, GW_HWNDNEXT)) {
            GetClassNameA(child, text, sizeof(text));
            put(text[0] == 'S' ? " text <" : " button <");
            GetWindowTextA(child, text, sizeof(text));
            /* An icon's text is its number, after a byte no letter is. */
            put((unsigned char) text[0] == 0xFF ? "icon" : text);
            put(">");
        }
        put(GetWindow(box, GW_OWNER) == 0       ? " owned by none"
            : GetWindow(box, GW_OWNER) == owner ? " owned"
                                                : " owned by another");
        end_line();
        box_count++;
        PostMessageA(box, WM_CLOSE, 0, 0);
        while (FindWindowA("#32770", 0) == box) {
            Sleep(20);
        }
    }

    return 0;
}

static void ask_boxes(const char *label, Request *how)
{
    box_count = 0;
    ask(label, how);
    put(label);
    put(": boxes ");
    put_number((unsigned long) box_count);
    end_line();
}

static void boxes(void)
{
    static const WindowClass class_info = {0, (void *) DefWindowProcA, 0, 0, 0, 0, 0, 0, 0, "Owner"};
    static Request how;
    unsigned long tid;
    void *thread;
    void *other;
    void *held;

    RegisterClassA(&class_info);
    owner = CreateWindowExA(0, "Owner", "Owner", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 200, 100,
                            0, 0, GetModuleHandleA(0), 0);
    other = CreateWindowExA(0, "Owner", "Other", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 60, 60, 200, 100,
                            0, 0, GetModuleHandleA(0), 0);
    watching = 1;
    thread = CreateThread(0, 0, (void *) watcher, 0, 0, &tid);

    blank(&how, 0, 0, "none.txt");
    ask_boxes("not there", &how);
    blank(&how, 0, 0, UNTAKEN);
    ask_boxes("no class", &how);
    blank(&how, WITH_NAMES, 0, "%EXDIR%\\NONE.EXE");
    ask_boxes("a name in it", &how);
    blank(&how, 0, 0, JUNK);
    ask_boxes("no program", &how);
    held = CreateFileA(CHILD, GENERIC_READ, 0, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
    blank(&how, 0, 0, CHILD);
    ask_boxes("another's", &how);
    CloseHandle(held);
    put(GetActiveWindow() == other ? "the other window is active" : "another is active");
    end_line();
    blank(&how, 0, 0, "C:\\WINDOWS\\LACKS.EXE");
    ask_boxes("a library not there", &how);
    blank(&how, WITH_HANDLE, 0, CHILD);
    how.directory = "Q:\\";
    ask_boxes("the system's words", &how);
    blank(&how, NO_BOX, 0, "none.txt");
    how.window = owner;
    ask_boxes("none asked", &how);
    put(GetActiveWindow() == other ? "the other is active still" : "another is active");
    end_line();
    blank(&how, 0, 0, "none.txt");
    how.window = owner;
    ask_boxes("an owner's", &how);
    put(GetActiveWindow() == owner ? "the owner is active" : "another is active");
    end_line();

    watching = 0;
    WaitForSingleObject(thread, WAIT_MS);
    CloseHandle(thread);
}

void mainCRTStartup(void)
{
    static Request how;
    const char *given = arguments();

    if (given[0] == '/' && given[1] == 'c') {
        run_child(given);
    }
    child_done = CreateEventA(0, 0, 0, DONE);
    SetCurrentDirectoryA("C:\\FOLD");
    make_file(DOCUMENT, "", 0);
    make_file(UNTAKEN, "", 0);
    make_file(JUNK, "This is no program.", 19);
    set_class(".ex1", "ExOne");
    set_class("ExOne\\shell", "look, open");
    set_class("ExOne\\shell\\look\\command", CHILD " /child 20 %1");
    set_class("ExOne\\shell\\open\\command", CHILD " /child 21 %1");
    set_class("ExTwo\\shell\\open\\command", CHILD " /child 22");
    set_class("CLSID\\" CLASS_ID "\\shell\\open\\command", CHILD " /child 23 \"%1\" there");

    classes();
    places();
    lists();
    boxes();

    SetLastError(KEPT);
    put("no request: ");
    put_number((unsigned long) ShellExecuteExA((void *) 0x10));
    put(" error ");
    put_number(GetLastError());
    end_line();
    blank(&how, NO_BOX, 0, (const char *) 0x10);
    ask("no file's name", &how);
    blank(&how, NO_BOX, (const char *) 0x10, DOCUMENT);
    ask("no verb's name", &how);

    CloseHandle(child_done);
    ExitProcess(0);
}
