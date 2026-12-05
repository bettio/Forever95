/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A drag within one process through our OLE32.DLL's DoDragDrop (ADR-258), as
 * RichEdit drags WordPad's selected words: the left button held over one
 * window and let go over another whose drop target takes the data, then a
 * drag Escape ends, then one let go where no target is. A second thread moves
 * the pointer and lets the button go, as a person would, while DoDragDrop
 * runs. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long Data1;
    unsigned short Data2;
    unsigned short Data3;
    unsigned char Data4[8];
} GUID;

typedef struct
{
    long x;
    long y;
} POINTL;

typedef struct
{
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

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

typedef struct Object Object;

typedef struct
{
    void *QueryInterface;
    void *AddRef;
    void *Release;
    void *methods[9];
} Table;

struct Object
{
    const Table *lpVtbl;
};

__declspec(dllimport) long __stdcall OleInitialize(void *pvReserved);
__declspec(dllimport) void __stdcall OleUninitialize(void);
__declspec(dllimport) long __stdcall RegisterDragDrop(void *hwnd, void *pDropTarget);
__declspec(dllimport) long __stdcall RevokeDragDrop(void *hwnd);
__declspec(dllimport) long __stdcall DoDragDrop(void *pDataObj, void *pDropSource,
                                                unsigned long dwOKEffects, unsigned long *pdwEffect);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) int __stdcall CreateProcessA(const char *lpApplicationName,
                                                   char *lpCommandLine, void *lpProcessAttributes,
                                                   void *lpThreadAttributes, int bInheritHandles,
                                                   unsigned long dwCreationFlags,
                                                   void *lpEnvironment,
                                                   const char *lpCurrentDirectory,
                                                   void *lpStartupInfo,
                                                   void *lpProcessInformation);
__declspec(dllimport) int __stdcall GetExitCodeProcess(void *hProcess, unsigned long *lpExitCode);
__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) void *__stdcall FindWindowA(const char *lpClassName,
                                                 const char *lpWindowName);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall PostMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) void *__stdcall CreateThread(void *lpThreadAttributes,
                                                  unsigned long dwStackSize, void *lpStartAddress,
                                                  void *lpParameter, unsigned long dwCreationFlags,
                                                  unsigned long *lpThreadId);
__declspec(dllimport) unsigned long __stdcall WaitForSingleObject(void *hHandle,
                                                                  unsigned long dwMilliseconds);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                 unsigned int max, unsigned int remove);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void __stdcall mouse_event(unsigned long dwFlags, unsigned long dx,
                                                 unsigned long dy, unsigned long dwData,
                                                 unsigned long dwExtraInfo);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);
__declspec(dllimport) short __stdcall GetKeyState(int nVirtKey);

#define WS_POPUP 0x80000000UL
#define WM_CLOSE 0x0010
#define WS_VISIBLE 0x10000000UL
#define WS_BORDER 0x00800000UL
#define WM_LBUTTONDOWN 0x0201
#define PM_REMOVE 1
#define MOUSEEVENTF_MOVE 0x0001UL
#define MOUSEEVENTF_LEFTDOWN 0x0002UL
#define MOUSEEVENTF_LEFTUP 0x0004UL
#define MOUSEEVENTF_ABSOLUTE 0x8000UL
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_LBUTTON 0x01
#define VK_ESCAPE 0x1B
#define S_OK 0L
#define E_NOTIMPL ((long) 0x80004001UL)
#define DRAGDROP_S_DROP 0x00040100L
#define DRAGDROP_S_CANCEL 0x00040101L
#define DRAGDROP_S_USEDEFAULTCURSORS 0x00040102L
#define DROPEFFECT_NONE 0UL
#define DROPEFFECT_COPY 1UL
#define DROPEFFECT_MOVE 2UL
#define MK_LBUTTON 0x0001UL

/* Where the two windows are, and the point between them where no target is. */
#define SOURCE_X 100
#define TARGET_X 380
#define NOWHERE_X 260
#define MIDDLE_Y 90
/* The window of a second copy of this program, below the target. */
#define OTHER_Y 300

static unsigned long checks;

/* What the target was told. */
static int entered;
static int left;
static int dropped;
static void *dropped_data;
static long dropped_x;

/* What the helper thread does: 1 drops on the target, 2 presses Escape over it, 3 drops nowhere. */
static int plan;

static long __stdcall query_interface(Object *self, const GUID *riid, void **ppv)
{
    (void) self;
    (void) riid;
    *ppv = 0;

    return E_NOTIMPL;
}

static unsigned long __stdcall add_ref(Object *self)
{
    (void) self;

    return 2;
}

static unsigned long __stdcall release(Object *self)
{
    (void) self;

    return 1;
}

static long __stdcall query_continue(Object *self, int escape, unsigned long keys)
{
    (void) self;
    if (escape) {
        return DRAGDROP_S_CANCEL;
    }

    return (keys & MK_LBUTTON) != 0 ? S_OK : DRAGDROP_S_DROP;
}

static long __stdcall give_feedback(Object *self, unsigned long effect)
{
    (void) self;
    (void) effect;

    return DRAGDROP_S_USEDEFAULTCURSORS;
}

static long __stdcall drag_enter(Object *self, void *data, unsigned long keys, POINTL at,
                                 unsigned long *effect)
{
    (void) self;
    (void) data;
    (void) keys;
    (void) at;
    entered++;
    *effect = DROPEFFECT_MOVE;

    return S_OK;
}

static long __stdcall drag_over(Object *self, unsigned long keys, POINTL at, unsigned long *effect)
{
    (void) self;
    (void) keys;
    (void) at;
    *effect = DROPEFFECT_MOVE;

    return S_OK;
}

static long __stdcall drag_leave(Object *self)
{
    (void) self;
    left++;

    return S_OK;
}

static long __stdcall drop(Object *self, void *data, unsigned long keys, POINTL at,
                           unsigned long *effect)
{
    (void) self;
    (void) keys;
    dropped++;
    dropped_data = data;
    dropped_x = at.x;
    *effect = DROPEFFECT_MOVE;

    return S_OK;
}

static const Table source_table = {(void *) query_interface,
                                   (void *) add_ref,
                                   (void *) release,
                                   {(void *) query_continue, (void *) give_feedback}};
static const Table target_table = {
    (void *) query_interface,
    (void *) add_ref,
    (void *) release,
    {(void *) drag_enter, (void *) drag_over, (void *) drag_leave, (void *) drop}};
static const Table data_table = {(void *) query_interface, (void *) add_ref, (void *) release, {0}};
static Object source = {&source_table};
static Object target = {&target_table};
static Object data = {&data_table};

static long __stdcall window_procedure(void *hwnd, unsigned int message, unsigned int wParam,
                                       long lParam)
{
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static void pointer_to(long x, long y, unsigned long buttons)
{
    unsigned long dx = ((unsigned long) x * 65536UL + 639UL) / 640UL;
    unsigned long dy = ((unsigned long) y * 65536UL + 479UL) / 480UL;

    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | buttons, dx, dy, 0, 0);
}

/* The person's hand while DoDragDrop runs: over the target or nowhere, then the button or Escape. */
static unsigned long __stdcall hand(void *parameter)
{
    (void) parameter;
    Sleep(300);
    pointer_to(plan == 3 ? NOWHERE_X : TARGET_X - 10, plan == 4 ? OTHER_Y : MIDDLE_Y, 0);
    Sleep(200);
    pointer_to(plan == 3 ? NOWHERE_X : TARGET_X, plan == 4 ? OTHER_Y : MIDDLE_Y, 0);
    Sleep(300);
    if (plan == 2) {
        keybd_event(VK_ESCAPE, 0x01, 0, 0);
        keybd_event(VK_ESCAPE, 0x01, KEYEVENTF_KEYUP, 0);
        Sleep(300);
    }
    pointer_to(plan == 3 ? NOWHERE_X : TARGET_X, plan == 4 ? OTHER_Y : MIDDLE_Y,
               MOUSEEVENTF_LEFTUP);

    return 0;
}

/* The left button pressed over the source, and the press taken, as RichEdit has it when it drags. */
static int pressed(void)
{
    MSG message;
    int round;

    pointer_to(SOURCE_X, MIDDLE_Y, 0);
    pointer_to(SOURCE_X, MIDDLE_Y, MOUSEEVENTF_LEFTDOWN);
    for (round = 0; round < 200; round++) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            int down = message.message == WM_LBUTTONDOWN;

            DispatchMessageA(&message);
            if (down) {
                return GetKeyState(VK_LBUTTON) < 0;
            }
        }
        Sleep(20);
    }

    return 0;
}

static long drag(int how, unsigned long *effect)
{
    unsigned long id;
    void *thread;
    long answer;

    plan = how;
    if (!pressed()) {
        return -1;
    }
    thread = CreateThread(0, 0, (void *) hand, 0, 0, &id);
    answer = DoDragDrop(&data, &source, DROPEFFECT_COPY | DROPEFFECT_MOVE, effect);
    WaitForSingleObject(thread, 5000);
    CloseHandle(thread);
    if (GetKeyState(VK_LBUTTON) < 0) {
        pointer_to(SOURCE_X, MIDDLE_Y, MOUSEEVENTF_LEFTUP);
    }

    return answer;
}

/* Whether the command line holds @p word: this program's second copy says so. */
static int asked(const char *word)
{
    const char *line;

    for (line = GetCommandLineA(); *line != 0; line++) {
        const char *at = line;
        const char *want = word;

        while (*want != 0 && *at == *want) {
            at++;
            want++;
        }
        if (*want == 0) {
            return 1;
        }
    }

    return 0;
}

/*
 * The second copy: a window below the target, with this copy's own drop
 * target registered on it, served until the first copy closes it; it ends
 * with how often its target was told anything.
 */
static void serve_other(void)
{
    void *window = CreateWindowExA(0, "F95_DRAG", "other", WS_POPUP | WS_VISIBLE | WS_BORDER,
                                   TARGET_X - 60, OTHER_Y - 40, 120, 80, 0, 0,
                                   GetModuleHandleA(0), 0);
    MSG message;

    if (window == 0 || RegisterDragDrop(window, &target) != S_OK) {
        ExitProcess(99);
    }
    while (IsWindow(window)) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            DispatchMessageA(&message);
        }
        Sleep(20);
    }
    OleUninitialize();
    ExitProcess((unsigned int) (entered + left + dropped));
}

/*
 * A drag let go over the second copy's window: its target is another
 * process's, so neither copy's target is told anything and nothing drops.
 */
static int other_right(void)
{
    static char command[] = "APP.EXE /other";
    unsigned long startup[17] = {68};
    void *started[4] = {0, 0, 0, 0};
    unsigned long effect = 7;
    unsigned long code = 1;
    void *other = 0;
    long answer;
    int round;
    int right;

    if (!CreateProcessA("C:\\APP.EXE", command, 0, 0, 0, 0, 0, 0, startup, started)) {
        return 0;
    }
    for (round = 0; round < 250 && other == 0; round++) {
        other = FindWindowA("F95_DRAG", "other");
        Sleep(20);
    }
    entered = 0;
    left = 0;
    dropped = 0;
    answer = drag(4, &effect);
    right = other != 0 && answer == DRAGDROP_S_DROP && effect == DROPEFFECT_NONE &&
            entered == 0 && dropped == 0;
    if (other != 0) {
        PostMessageA(other, WM_CLOSE, 0, 0);
    }
    right = right && WaitForSingleObject(started[0], 5000) == 0 &&
            GetExitCodeProcess(started[0], &code) && code == 0;
    CloseHandle(started[1]);
    CloseHandle(started[0]);

    return right;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long effect = 7;
    void *source_window;
    void *target_window;
    long answer;

    OleInitialize(0);
    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_procedure;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = 0;
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_DRAG";
    RegisterClassA(&window_class);
    if (asked("/other")) {
        serve_other();
    }
    source_window = CreateWindowExA(0, "F95_DRAG", "source", WS_POPUP | WS_VISIBLE | WS_BORDER,
                                    SOURCE_X - 60, MIDDLE_Y - 40, 120, 80, 0, 0,
                                    GetModuleHandleA(0), 0);
    target_window = CreateWindowExA(0, "F95_DRAG", "target", WS_POPUP | WS_VISIBLE | WS_BORDER,
                                    TARGET_X - 60, MIDDLE_Y - 40, 120, 80, 0, 0,
                                    GetModuleHandleA(0), 0);
    if (source_window == 0 || target_window == 0 ||
        RegisterDragDrop(target_window, &target) != S_OK) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }

    answer = drag(1, &effect);
    if (answer == DRAGDROP_S_DROP && effect == DROPEFFECT_MOVE && entered == 1 && dropped == 1 &&
        left == 0 && dropped_data == &data && dropped_x == TARGET_X) {
        checks |= APP_OLE_DRAG_DROPPED;
    }

    entered = 0;
    effect = 7;
    answer = drag(2, &effect);
    if (answer == DRAGDROP_S_CANCEL && effect == DROPEFFECT_NONE && entered == 1 && left == 1 &&
        dropped == 1) {
        checks |= APP_OLE_DRAG_CANCELLED;
    }

    entered = 0;
    left = 0;
    effect = 7;
    answer = drag(3, &effect);
    if (answer == DRAGDROP_S_DROP && effect == DROPEFFECT_NONE && entered == 0 && dropped == 1) {
        checks |= APP_OLE_DRAG_NOWHERE;
    }

    if (other_right()) {
        checks |= APP_OLE_DRAG_OTHER;
    }

    RevokeDragDrop(target_window);
    DestroyWindow(target_window);
    DestroyWindow(source_window);
    OleUninitialize();
    ExitProcess(APP_CHECKS_STATUS(checks));
}
