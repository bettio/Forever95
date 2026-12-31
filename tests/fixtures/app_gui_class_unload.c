/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What a DLL leaves in the window system when it is unloaded: nothing. The
 * program loads CLSMOD.DLL, which registers a class for itself, and one for
 * everybody is registered in its name; both go with it, and so do the windows
 * made from them, each told as DestroyWindow tells it, so that it can register
 * them the next time it is loaded. What the program registered and made itself
 * stays, and what another of its threads made, and what another program has of
 * the same DLL: the program starts itself with "/other" for that. Each line
 * says what is looked at, and 1 where it is so; Windows 95 says the same, but
 * does not come back from the last, a hook that lets no window be destroyed.
 */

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

typedef unsigned short(__stdcall *Register)(void);
typedef void *(__stdcall *Window)(void);

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) unsigned long __stdcall GetModuleFileNameA(void *hModule, char *lpFilename,
                                                                 unsigned long nSize);
__declspec(dllimport) int __stdcall CreateProcessA(
    const char *lpApplicationName, char *lpCommandLine, void *lpProcessAttributes,
    void *lpThreadAttributes, int bInheritHandles, unsigned long dwCreationFlags,
    void *lpEnvironment, const char *lpCurrentDirectory, STARTUPINFOA *lpStartupInfo,
    PROCESS_INFORMATION *lpProcessInformation);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                   unsigned long dwStackSize, void *lpStartAddress,
                                                   void *lpParameter, unsigned long dwCreationFlags,
                                                   unsigned long *lpThreadId);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                 unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);
__declspec(dllimport) int __stdcall FreeLibrary(void *hLibModule);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) int __stdcall GetClassInfoA(void *hInstance, const char *lpClassName,
                                                  WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);
__declspec(dllimport) unsigned long __stdcall GetCurrentThreadId(void);
__declspec(dllimport) void *__stdcall SetWindowsHookExA(int idHook, void *lpfn, void *hmod,
                                                        unsigned long dwThreadId);
__declspec(dllimport) int __stdcall UnhookWindowsHookEx(void *hhk);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);

#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CAPTION 0x00C00000UL
#define CS_GLOBALCLASS 0x4000UL
#define WM_NCDESTROY 0x0082U
#define WH_CBT 5
#define HCBT_DESTROYWND 4
#define PATIENCE 10000UL
#define OTHER_ALL_RIGHT 0x600DUL

/* The class CLSMOD.DLL registers for itself, and the program for itself too. */
#define SAME "SAMECLASS"
#define FOR_ALL "CLSMOD_FOR_ALL"
#define OURS "CLSMOD_NOT"

static void *library;
static int told;
/* Set once another thread, or another program, is ready; and when it may end. */
static void *ready;
static void *enough;
static void *threads_window;

/* The windows of the class for everybody count what they are told last. */
static long __stdcall counting(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    told += message == WM_NCDESTROY;

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static long __stdcall refusing(int code, unsigned int wparam, long lparam)
{
    (void) wparam;
    (void) lparam;

    return code == HCBT_DESTROYWND;
}

static void say(const char *what, int so)
{
    static const char end[2][4] = {" 0\r\n", " 1\r\n"};
    unsigned long written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), what, app_strlen(what), &written, 0);
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), end[so != 0], sizeof(end[0]), &written, 0);
}

static int register_class(void *instance, const char *name, unsigned long style)
{
    WNDCLASSA wc = {0};

    wc.style = style;
    wc.lpfnWndProc = (void *) counting;
    wc.hInstance = instance;
    wc.lpszClassName = name;

    return RegisterClassA(&wc) != 0;
}

static int has_class(void *instance, const char *name)
{
    WNDCLASSA wc;

    return GetClassInfoA(instance, name, &wc) != 0;
}

static void *make(const char *name, void *parent, unsigned long style)
{
    return CreateWindowExA(0, name, "", style, 20, 20, 120, 90, parent, 0, GetModuleHandleA(0), 0);
}

/* The DLL loaded, and its two classes registered: what it does each time it is needed. */
static int loaded(void)
{
    library = LoadLibraryA("CLSMOD.DLL");

    return library != 0 && ((Register) GetProcAddress(library, "ClassModuleRegister"))() != 0 &&
           register_class(library, FOR_ALL, CS_GLOBALCLASS);
}

/* Loaded twice and freed once it is still there, and its classes with it; freed again it is not. */
static void classes_go(void)
{
    say("registered", loaded() && register_class(GetModuleHandleA(0), SAME, 0) &&
                          register_class(GetModuleHandleA(0), OURS, 0));
    LoadLibraryA("CLSMOD.DLL");
    FreeLibrary(library);
    say("freed once, its classes stay", has_class(library, SAME) && has_class(0, FOR_ALL));
    FreeLibrary(library);
    say("freed again, its own class is gone", !has_class(library, SAME));
    say("and the one it registered for everybody", !has_class(0, FOR_ALL));
    say("the program's stay", has_class(GetModuleHandleA(0), SAME) &&
                                  has_class(GetModuleHandleA(0), OURS));
}

/*
 * The windows of its classes, whoever made them, and what is inside them; not
 * a window that only stands beside.
 */
static void windows_go(void)
{
    void *beside = make(OURS, 0, WS_POPUP | WS_CAPTION | WS_VISIBLE);
    void *own;
    void *of_all;
    void *inside;
    void *inside_ours;

    say("loaded again, it registers them again", loaded());
    own = ((Window) GetProcAddress(library, "ClassModuleWindow"))();
    inside_ours = make(FOR_ALL, beside, WS_CHILD | WS_VISIBLE);
    of_all = make(FOR_ALL, 0, WS_POPUP | WS_CAPTION | WS_VISIBLE);
    inside = make(OURS, of_all, WS_CHILD | WS_VISIBLE);
    say("windows made", own != 0 && of_all != 0 && inside != 0 && inside_ours != 0 &&
                            GetActiveWindow() == of_all);
    FreeLibrary(library);
    say("its window is gone", !IsWindow(own));
    say("and the program's of its class", !IsWindow(of_all) && !IsWindow(inside_ours));
    say("with the window inside it", !IsWindow(inside));
    say("each was told", told == 3);
    say("and the program's own is not", IsWindow(beside) && GetActiveWindow() == beside);
    DestroyWindow(beside);
}

static unsigned long __stdcall other_thread(void *unused)
{
    (void) unused;
    threads_window = make(FOR_ALL, 0, WS_POPUP);
    SetEvent(ready);
    WaitForSingleObject(enough, PATIENCE);

    return 0;
}

static void thread_keeps(void)
{
    unsigned long id;
    void *thread;
    void *own;

    say("a third time", loaded());
    own = make(FOR_ALL, 0, WS_POPUP);
    ready = CreateEventA(0, 0, 0, 0);
    enough = CreateEventA(0, 1, 0, 0);
    thread = CreateThread(0, 0, (void *) other_thread, 0, 0, &id);
    WaitForSingleObject(ready, PATIENCE);
    FreeLibrary(library);
    say("this thread's window is gone", !IsWindow(own));
    say("and another thread's is not", IsWindow(threads_window));
    SetEvent(enough);
    WaitForSingleObject(thread, PATIENCE);
    CloseHandle(thread);
    CloseHandle(ready);
    CloseHandle(enough);
}

static void open_events(void)
{
    ready = CreateEventA(0, 0, 0, "F95_CLASS_UNLOAD_READY");
    enough = CreateEventA(0, 1, 0, "F95_CLASS_UNLOAD_ENOUGH");
}

/* The other program, which has the DLL at the same place, until the first has let it go. */
static void other_program(void)
{
    int good = loaded();

    open_events();
    SetEvent(ready);
    good = WaitForSingleObject(enough, PATIENCE) == 0 && good;
    ExitProcess(good && has_class(library, SAME) && has_class(0, FOR_ALL) ? OTHER_ALL_RIGHT : 1);
}

static void program_keeps(void)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION started;
    char command[80];
    unsigned long length = GetModuleFileNameA(0, command, sizeof(command) - 8);
    unsigned long code = 0;
    int index;

    for (index = 0; index < 8; index++) {
        command[length + (unsigned long) index] = " /other"[index];
    }
    app_fill(&startup, 0, sizeof(startup));
    startup.cb = sizeof(startup);
    open_events();
    say("another program started",
        CreateProcessA(0, command, 0, 0, 0, 0, 0, 0, &startup, &started) != 0 && loaded());
    WaitForSingleObject(ready, PATIENCE);
    FreeLibrary(library);
    SetEvent(enough);
    WaitForSingleObject(started.hProcess, PATIENCE);
    GetExitCodeProcess(started.hProcess, &code);
    CloseHandle(started.hThread);
    CloseHandle(started.hProcess);
    CloseHandle(ready);
    CloseHandle(enough);
    say("the DLL's classes are gone here", !has_class(library, SAME) && !has_class(0, FOR_ALL));
    say("and are the other program's still", code == OTHER_ALL_RIGHT);
}

static void hook_refuses(void)
{
    void *kept;
    void *hook;

    say("a last time", loaded());
    kept = make(FOR_ALL, 0, WS_POPUP);
    hook = SetWindowsHookExA(WH_CBT, (void *) refusing, 0, GetCurrentThreadId());
    say("freed", FreeLibrary(library));
    UnhookWindowsHookEx(hook);
    say("a window that a hook keeps stays", IsWindow(kept) && !has_class(0, FOR_ALL));
}

void mainCRTStartup(void)
{
    const char *line = GetCommandLineA();
    unsigned long length = app_strlen(line);

    if (length > 6 && app_text_equal(line + length - 6, "/other")) {
        other_program();
    }
    classes_go();
    windows_go();
    thread_keeps();
    program_keeps();
    hook_refuses();
    ExitProcess(0);
}
