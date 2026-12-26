/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The exclusive-end program (ADR-415): a window of its own takes the screen and sets
 * 800x600 at 16 bits through DDRAW.DLL's private calls, then the program ends
 * with the mode still set, as one that crashes would. The suite holds that the
 * desktop's mode came back and nothing of the bigger screen stayed. Started by
 * its watcher, it waits at two points for the watcher's own calls: the screen
 * is the program's alone. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned int style;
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetForegroundWindow(void *hWnd);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   void *lpStartupInfo,
                                                   void *lpProcessInformation);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) void *__stdcall CreateEventA(void *lpEventAttributes, int bManualReset,
                                                   int bInitialState, const char *lpName);
__declspec(dllimport) int __stdcall SetEvent(void *hEvent);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                  const char *lpWindowName);

#define EXCLUSIVE_CALL 0xF044UL
#define MODE_CALL 0xF045UL
#define PRESENT_CALL 0xF047UL
#define DONE 0UL
#define NOT_OWNER 2UL
#define DDSCL_FULLSCREEN 0x0001UL
#define DDSCL_EXCLUSIVE 0x0010UL
#define WS_POPUP 0x80000000UL
#define WS_VISIBLE 0x10000000UL
#define SM_CXSCREEN 0
#define SM_CYSCREEN 1
#define WAIT_OBJECT_0 0UL

typedef struct
{
    void *hProcess;
    void *hThread;
    unsigned long dwProcessId;
    unsigned long dwThreadId;
} PROCESS_INFORMATION;

static unsigned long private_call(unsigned long id, unsigned long ecx, unsigned long edx,
                                  unsigned long ebx)
{
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(ecx), "+d"(edx), "+b"(ebx) : : "memory", "cc");

    return id;
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wParam, long lParam)
{
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static int has_word(const char *line, const char *word)
{
    for (; *line != '\0'; line++) {
        const char *a = line;
        const char *b = word;

        while (*b != '\0' && *a == *b) {
            a++;
            b++;
        }
        if (*b == '\0') {
            return 1;
        }
    }

    return 0;
}

/* The points where /crash waits for its watcher, and the watcher for it. */
static void *made;
static void *go;
static void *taken;
static void *checked;

static void meet(void)
{
    made = CreateEventA(0, 1, 0, "ExclusiveEndMade");
    go = CreateEventA(0, 1, 0, "ExclusiveEndGo");
    taken = CreateEventA(0, 1, 0, "ExclusiveEndTaken");
    checked = CreateEventA(0, 1, 0, "ExclusiveEndChecked");
}

/*
 * /watch: this program again, with /crash, which faults with its mode set;
 * this one's next call after its end finds the desktop's size again. Before
 * the child takes the screen, its window cannot be this program's to take it
 * with; while the child has it, no present of this program's is shown.
 */
static void watch(void)
{
    char line[] = "APP.EXE /crash";
    unsigned long startup[17] = {68};
    PROCESS_INFORMATION child;
    unsigned long checks = 0;

    meet();
    if (CreateProcessA(0, line, 0, 0, 0, 0, 0, 0, startup, &child)) {
        if (WaitForSingleObject(made, 10000) == WAIT_OBJECT_0 &&
            private_call(EXCLUSIVE_CALL, (unsigned long) FindWindowA("ExclusiveEnd", 0),
                         DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN, 0) == NOT_OWNER) {
            checks |= APP_EXCLEND_FOREIGN;
        }
        SetEvent(go);
        if (WaitForSingleObject(taken, 10000) == WAIT_OBJECT_0 &&
            private_call(PRESENT_CALL, 0, 0, 0) == NOT_OWNER) {
            checks |= APP_EXCLEND_NOT_OWNER;
        }
        SetEvent(checked);
        if (WaitForSingleObject(child.hProcess, 10000) == WAIT_OBJECT_0 &&
            GetSystemMetrics(SM_CXSCREEN) == 640 && GetSystemMetrics(SM_CYSCREEN) == 480) {
            checks |= APP_EXCLEND_CRASH_BACK;
        }
        CloseHandle(child.hThread);
        CloseHandle(child.hProcess);
    }
    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    WNDCLASSA wc = {0};
    void *window;

    if (has_word(GetCommandLineA(), "/watch")) {
        watch();
    }

    wc.lpfnWndProc = (void *) procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.lpszClassName = "ExclusiveEnd";
    RegisterClassA(&wc);
    window = CreateWindowExA(0, "ExclusiveEnd", "", WS_POPUP | WS_VISIBLE, 0, 0, 640, 480, 0, 0,
                             wc.hInstance, 0);
    SetForegroundWindow(window);
    if (has_word(GetCommandLineA(), "/crash")) {
        meet();
        SetEvent(made);
        WaitForSingleObject(go, 10000);
    }
    if (private_call(EXCLUSIVE_CALL, (unsigned long) window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN,
                     0) == DONE &&
        private_call(MODE_CALL, 800, 600, 16) == DONE) {
        checks |= APP_EXCLEND_SET;
    }
    if (has_word(GetCommandLineA(), "/crash")) {
        SetEvent(taken);
        WaitForSingleObject(checked, 10000);
        *(volatile unsigned long *) 0 = checks;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
