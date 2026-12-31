/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Three thousand window classes in one program, about as many as Windows 95
 * gives; then half of them, and four more programs beside it that register
 * hundreds under the same names. Each class is found by its name and by its
 * atom, makes windows, and goes when it is told to or when its program ends,
 * and no other goes with it. The program leaves the rest for its own end. It
 * reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    unsigned long cb;
    void *words[8];
    unsigned long numbers[5];
    void *more[4];
} STARTUPINFOA;

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *hModule, char *lpFilename,
                                                                 unsigned long nSize);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) void *__stdcall CreateSemaphoreA(void *lpSemaphoreAttributes,
                                                       long lInitialCount, long lMaximumCount,
                                                       const char *lpName);
__declspec(dllimport) int __stdcall ReleaseSemaphore(void *hSemaphore, long lReleaseCount,
                                                     long *lpPreviousCount);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) int __stdcall UnregisterClassA(const char *lpClassName, void *hInstance);
__declspec(dllimport) int __stdcall GetClassInfoA(void *hInstance, const char *lpClassName,
                                                  WNDCLASSA *lpWndClass);
__declspec(dllimport) int __stdcall GetClassNameA(void *hWnd, char *lpClassName, int nMaxCount);
__declspec(dllimport) unsigned long __stdcall GetClassLongA(void *hWnd, int nIndex);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);

#define WS_POPUP 0x80000000UL
#define GCL_MENUNAME (-8)
#define GCW_ATOM (-32)
#define PATIENCE 20000UL

#define CLASSES 3000
#define PROGRAMS 4
/* What each of the other programs registers, under the first names; then one of its own. */
#define OTHERS_CLASSES 300
#define OTHERS_ALL_RIGHT 0x600DUL

static unsigned short atoms[CLASSES];
static char name[] = "Many00000";
static char own_name[] = "Own0";

static const char *name_of(int index, char first)
{
    int at;

    name[0] = first;
    for (at = 8; at > 3; at--) {
        name[at] = (char) ('0' + index % 10);
        index /= 10;
    }

    return name;
}

static const char *by_atom(unsigned short atom)
{
    return (const char *) (unsigned long) atom;
}

/* A class says which it is, and whose, by the number of its menu, which there is not. */
static const char *menu_of(int which)
{
    return (const char *) (unsigned long) (which + 1);
}

static unsigned short register_class(const char *class_name, int which)
{
    WNDCLASSA wc;

    app_fill(&wc, 0, sizeof(wc));
    wc.lpfnWndProc = (void *) DefWindowProcA;
    wc.hInstance = GetModuleHandleA(0);
    wc.lpszMenuName = menu_of(which);
    wc.lpszClassName = class_name;

    return RegisterClassA(&wc);
}

static int is_class(const char *class_name, int which)
{
    WNDCLASSA wc;

    app_fill(&wc, 0, sizeof(wc));

    return GetClassInfoA(GetModuleHandleA(0), class_name, &wc) != 0 &&
           wc.lpszMenuName == menu_of(which);
}

static int has_class(const char *class_name)
{
    WNDCLASSA wc;

    return GetClassInfoA(GetModuleHandleA(0), class_name, &wc) != 0;
}

/* Each name has an atom, and no other class has it: else the last of the two would be found. */
static int all_registered(void)
{
    int good = 1;
    int index;

    for (index = 0; index < CLASSES; index++) {
        atoms[index] = register_class(name_of(index, 'M'), index);
        good = good && atoms[index] != 0;
    }

    return good && register_class(name_of(0, 'M'), 0) == 0 &&
           register_class(name_of(CLASSES - 1, 'm'), 0) == 0;
}

static int all_found(void)
{
    int good = 1;
    int index;

    for (index = 0; index < CLASSES; index++) {
        good = good && is_class(name_of(index, 'm'), index) && is_class(by_atom(atoms[index]), index);
    }

    return good;
}

/* Every other one goes, by its name or by its atom. */
static int half_dropped(void)
{
    void *instance = GetModuleHandleA(0);
    int good = 1;
    int index;

    for (index = 0; index < CLASSES; index += 2) {
        const char *named = index % 4 == 0 ? name_of(index, 'm') : by_atom(atoms[index]);

        good = good && UnregisterClassA(named, instance) && !UnregisterClassA(named, instance);
    }

    return good;
}

static int other_half_found(void)
{
    int good = 1;
    int index;

    for (index = 0; index < CLASSES; index++) {
        good = good && (index % 2 == 0 ? !has_class(name_of(index, 'M'))
                                       : is_class(name_of(index, 'M'), index));
    }

    return good;
}

/* A window of the class says its name, its atom and its menu, and the class stays with it. */
static int makes_window(int index)
{
    char told[16];
    void *instance = GetModuleHandleA(0);
    void *window = CreateWindowExA(0, name_of(index, 'M'), "", WS_POPUP, 0, 0, 40, 40, 0, 0, instance,
                                   0);
    int good = window != 0 && GetClassNameA(window, told, sizeof(told)) == 9 &&
               app_text_equal(told, name) && GetClassLongA(window, GCW_ATOM) == atoms[index] &&
               GetClassLongA(window, GCL_MENUNAME) == (unsigned long) menu_of(index) &&
               !UnregisterClassA(name, instance);

    return DestroyWindow(window) && good;
}

/* Another program: its classes have names that the first one's have, and are its own. */
static void other_program(int number)
{
    void *ready = CreateSemaphoreA(0, 0, PROGRAMS, "F95_MANY_CLASSES_READY");
    void *enough = CreateEventA(0, 1, 0, "F95_MANY_CLASSES_ENOUGH");
    int first = number * CLASSES;
    int good = !has_class(name_of(CLASSES - 1, 'M'));
    int index;

    for (index = 0; index < OTHERS_CLASSES; index++) {
        good = good && register_class(name_of(index, 'M'), first + index) != 0;
    }
    own_name[3] = (char) ('0' + number);
    good = good && register_class(own_name, first) != 0;
    ReleaseSemaphore(ready, 1, 0);
    good = good && WaitForSingleObject(enough, PATIENCE) == 0;
    for (index = 0; index < OTHERS_CLASSES; index++) {
        good = good && is_class(name_of(index, 'M'), first + index);
    }

    ExitProcess(good ? OTHERS_ALL_RIGHT : 1);
}

static void *start_other(int number)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    char command[80];
    unsigned long length = GetModuleFileNameA(0, command, sizeof(command) - 4);

    command[length] = ' ';
    command[length + 1] = '/';
    command[length + 2] = (char) ('0' + number);
    command[length + 3] = '\0';
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started)) {
        return 0;
    }
    CloseHandle(started.hThread);

    return started.hProcess;
}

/* All of them at once, with this program's own still what they were, by then and after. */
static int beside_others(void)
{
    void *ready = CreateSemaphoreA(0, 0, PROGRAMS, "F95_MANY_CLASSES_READY");
    void *enough = CreateEventA(0, 1, 0, "F95_MANY_CLASSES_ENOUGH");
    void *others[PROGRAMS];
    int good = 1;
    int index;

    for (index = 0; index < PROGRAMS; index++) {
        others[index] = start_other(index + 1);
    }
    for (index = 0; index < PROGRAMS; index++) {
        good = WaitForSingleObject(ready, PATIENCE) == 0 && good;
    }
    good = good && other_half_found() && !has_class("Own1") && !has_class("Own4");
    SetEvent(enough);
    for (index = 0; index < PROGRAMS; index++) {
        unsigned long code = 0;

        WaitForSingleObject(others[index], PATIENCE);
        GetExitCodeProcess(others[index], &code);
        CloseHandle(others[index]);
        good = good && code == OTHERS_ALL_RIGHT;
    }
    CloseHandle(ready);
    CloseHandle(enough);

    return good;
}

/* A name that went comes back with the atom it had, and is a class of its own. */
static int comes_back(void)
{
    return register_class(name_of(0, 'M'), CLASSES) == atoms[0] &&
           is_class(name_of(0, 'M'), CLASSES) && is_class(by_atom(atoms[1]), 1);
}

void __stdcall mainCRTStartup(void)
{
    const char *line = GetCommandLineA();
    unsigned long length = app_strlen(line);
    unsigned int status = 0;

    if (length > 2 && line[length - 2] == '/') {
        other_program(line[length - 1] - '0');
    }

    if (all_registered()) {
        status |= APP_GUI_MANY_CLASSES_REGISTERED;
    }
    if (all_found()) {
        status |= APP_GUI_MANY_CLASSES_FOUND;
    }
    if (makes_window(0) && makes_window(CLASSES / 2) && makes_window(CLASSES - 1)) {
        status |= APP_GUI_MANY_CLASSES_WINDOWS;
    }
    if (half_dropped() && other_half_found()) {
        status |= APP_GUI_MANY_CLASSES_GONE;
    }
    if (beside_others()) {
        status |= APP_GUI_MANY_CLASSES_PROGRAMS;
    }
    if (other_half_found() && comes_back()) {
        status |= APP_GUI_MANY_CLASSES_KEPT;
    }

    ExitProcess(APP_CHECKS_STATUS(status));
}
