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
 * What a covered window is told when it is uncovered. Window a sits at
 * 40,40; window b overlaps it at 200,120. Each tick of a slow timer moves on:
 * destroy b, create it again, move it away, move it back, hide it, destroy it,
 * then start this program again as a child whose window takes b's place and
 * which exits without destroying it. Every message a and b get is traced, and
 * every paint prints its rcPaint and fErase, so the trace shows which part of
 * a is invalidated each time and whether its frame is repainted too.
 *
 * The timer is the last thing GetMessageA hands out, so a tick arrives only
 * after the previous step's paints are done.
 */

#include "PROBE.H"

#define Q09_CHILD_ARGUMENT "/child"
#define Q09_TICK_MS 400
#define Q09_CHILD_LIFE_MS 1200
#define Q09_TIMER 1
#define Q09_CHILD_TIMER 2
#define Q09_SETTLE_TICKS 2

static HWND q09_a;
static HWND q09_b;
static int q09_depth;
static int q09_dispatching;
static int q09_step;
static int q09_settle;
static PROCESS_INFORMATION q09_process;
static int q09_child;

static HWND q09_create(const char *title, int x, int y)
{
    return CreateWindowExA(0, "W95T_Q09", title, WS_OVERLAPPEDWINDOW, x, y, 320, 240, NULL, NULL,
                           GetModuleHandleA(NULL), NULL);
}

static void q09_show(HWND window, const char *name)
{
    probe_name_window(window, name);
    ShowWindow(window, SW_SHOW);
    UpdateWindow(window);
}

static void q09_top(void)
{
    probe_start("top");
    probe_window("window", GetTopWindow(NULL));
    probe_end();
}

static void q09_spawn(void)
{
    char arguments[16];
    DWORD length = 0;
    const char *word = Q09_CHILD_ARGUMENT;

    while (word[length] != '\0') {
        arguments[length] = word[length];
        length++;
    }
    arguments[length] = '\0';
    probe_check(probe_spawn_self(arguments, &q09_process), "spawned");
}

static void q09_tick(void)
{
    q09_step++;
    switch (q09_step) {
        case 1:
            q09_top();
            probe_phase("destroy_b");
            DestroyWindow(q09_b);
            break;

        case 2:
            probe_phase("recreate_b");
            q09_b = q09_create("Q09B", 200, 120);
            q09_show(q09_b, "b2");
            break;

        case 3:
            probe_phase("move_away");
            MoveWindow(q09_b, 320, 240, 240, 160, TRUE);
            break;

        case 4:
            probe_phase("move_back");
            MoveWindow(q09_b, 200, 120, 320, 240, TRUE);
            break;

        case 5:
            probe_phase("hide_b");
            ShowWindow(q09_b, SW_HIDE);
            break;

        case 6:
            probe_phase("destroy_hidden_b");
            DestroyWindow(q09_b);
            break;

        case 7:
            probe_phase("child_runs");
            q09_spawn();
            break;

        default:
            if (q09_process.hProcess == NULL) {
                q09_step = 100;
            } else if (WaitForSingleObject(q09_process.hProcess, 0) == WAIT_OBJECT_0) {
                if (q09_settle == 0) {
                    probe_phase("child_gone");
                }
                q09_settle++;
                if (q09_settle > Q09_SETTLE_TICKS) {
                    q09_step = 100;
                }
            }
            if (q09_step >= 100) {
                probe_phase("end_a");
                KillTimer(q09_a, Q09_TIMER);
                DestroyWindow(q09_a);
            }
            break;
    }
}

static LRESULT CALLBACK q09_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    LRESULT result;

    q09_depth++;
    probe_trace(q09_dispatching && q09_depth == 1 ? 'D' : 'S', window, message, wparam, lparam);
    if (message == WM_PAINT) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        probe_start("paint");
        probe_window("window", window);
        probe_u32("erase", (DWORD) paint.fErase);
        probe_rect("rc", &paint.rcPaint);
        probe_end();
        EndPaint(window, &paint);
        result = 0;
    } else if (message == WM_TIMER && wparam == Q09_TIMER && !q09_child) {
        q09_tick();
        result = 0;
    } else if (message == WM_TIMER && wparam == Q09_CHILD_TIMER && q09_child) {
        probe_start("child_exit");
        probe_str("destroyed_own", "no");
        probe_end();
        probe_exit(0);
        result = 0;
    } else if (message == WM_DESTROY && window == q09_a) {
        PostQuitMessage(0);
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    q09_depth--;
    return result;
}

static void q09_loop(void)
{
    MSG message;

    while (GetMessageA(&message, NULL, 0, 0) > 0) {
        probe_trace('G', message.hwnd, message.message, message.wParam, message.lParam);
        TranslateMessage(&message);
        q09_dispatching = 1;
        DispatchMessageA(&message);
        q09_dispatching = 0;
    }
}

void w95t_entry(void)
{
    WNDCLASSA window_class;
    HWND own;

    probe_begin("Q09EXPOS");
    q09_child = probe_has_argument(Q09_CHILD_ARGUMENT);
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = q09_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(NULL);
    window_class.hIcon = NULL;
    window_class.hCursor = LoadCursorA(NULL, IDC_ARROW);
    window_class.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = NULL;
    window_class.lpszClassName = "W95T_Q09";
    RegisterClassA(&window_class);

    if (q09_child) {
        probe_phase("child");
        own = q09_create("Q09C", 200, 120);
        q09_show(own, "c");
        SetTimer(own, Q09_CHILD_TIMER, Q09_CHILD_LIFE_MS, NULL);
        q09_loop();
        probe_exit(0);
    }

    probe_phase("setup");
    q09_a = q09_create("Q09A", 40, 40);
    q09_b = q09_create("Q09B", 200, 120);
    probe_check(q09_a != NULL && q09_b != NULL, "created");
    if (q09_a == NULL || q09_b == NULL) {
        probe_finish();
    }
    q09_show(q09_a, "a");
    q09_show(q09_b, "b");
    SetTimer(q09_a, Q09_TIMER, Q09_TICK_MS, NULL);
    q09_loop();
    if (q09_process.hProcess != NULL) {
        CloseHandle(q09_process.hThread);
        CloseHandle(q09_process.hProcess);
    }
    probe_finish();
}
