/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The taskbar's parts: where they lie, the windows that get a button, the
 * clock, and the drawing. The look follows Windows 95's taskbar from memory
 * of its shape, not from a measurement: nothing here is held to its pixels.
 */

#include "shell.h"

#define LOCALE_USER_DEFAULT 0x0400UL
#define TEXT_PAD 6
#define LOGO_SIZE 16
#define ICON_PAD 3

RECT shell_start_rect(void)
{
    RECT start = {SHELL_START_LEFT, SHELL_BUTTON_TOP, SHELL_START_LEFT + SHELL_START_WIDTH,
                  SHELL_BUTTON_TOP + SHELL_BUTTON_HEIGHT};

    return start;
}

RECT shell_clock_rect(void)
{
    RECT clock = {SHELL_SCREEN_WIDTH - 2 - SHELL_CLOCK_WIDTH, SHELL_BUTTON_TOP,
                  SHELL_SCREEN_WIDTH - 2, SHELL_BUTTON_TOP + SHELL_BUTTON_HEIGHT};

    return clock;
}

/* The buttons share the room between the Start button and the clock, none wider than the most. */
RECT shell_task_rect(const ShellTasks *tasks, int index)
{
    int room = shell_clock_rect().left - 4 - SHELL_TASKS_LEFT;
    int width = tasks->count > 0 ? room / tasks->count - SHELL_TASK_GAP : room;
    RECT task;

    if (width > SHELL_TASK_WIDTH_MAX) {
        width = SHELL_TASK_WIDTH_MAX;
    }
    task.left = SHELL_TASKS_LEFT + index * (width + SHELL_TASK_GAP);
    task.top = SHELL_BUTTON_TOP;
    task.right = task.left + width;
    task.bottom = SHELL_BUTTON_TOP + SHELL_BUTTON_HEIGHT;

    return task;
}

int shell_task_at(const ShellTasks *tasks, POINT point)
{
    for (int index = 0; index < tasks->count; index++) {
        RECT task = shell_task_rect(tasks, index);

        if (point.x >= task.left && point.x < task.right && point.y >= task.top &&
            point.y < task.bottom) {
            return index;
        }
    }

    return -1;
}

static BOOL same_text(const char *a, const char *b)
{
    int index = 0;

    while (a[index] == b[index]) {
        if (a[index] == '\0') {
            return TRUE;
        }
        index++;
    }

    return FALSE;
}

/*
 * A window gets a button as Windows 95's taskbar gives one: shown,
 * top-level, owned by nobody, not a tool window, and with a title (PROVISIONAL:
 * the rule as documented, not measured here).
 */
static BOOL deserves_button(HWND window, HWND bar)
{
    if (window == bar || !IsWindowVisible(window) || GetWindow(window, GW_OWNER) != 0) {
        return FALSE;
    }

    return (GetWindowLongA(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW) == 0 &&
           GetWindowTextLengthA(window) > 0;
}

typedef struct
{
    ShellTasks found;
    HWND bar;
} Listing;

static BOOL WINAPI list_one(HWND window, LPARAM parameter)
{
    Listing *listing = (Listing *) parameter;
    ShellTask *task;

    if (listing->found.count == SHELL_TASKS_MAX || !deserves_button(window, listing->bar)) {
        return TRUE;
    }
    task = &listing->found.tasks[listing->found.count];
    task->window = window;
    GetWindowTextA(window, task->title, SHELL_TITLE_SIZE);
    /* Its class's small icon, which a class with only a large one is given too. */
    task->icon = (HICON) GetClassLongA(window, GCL_HICONSM);
    if (task->icon == 0) {
        task->icon = (HICON) GetClassLongA(window, GCL_HICON);
    }
    listing->found.count++;

    return TRUE;
}

/*
 * EnumWindows lists the windows from the top, so the newest stays first.
 * The buttons keep the order the windows came in: each found already keeps
 * its place, and new ones go after them.
 */
BOOL shell_tasks_refresh(ShellTasks *tasks, HWND bar)
{
    static Listing listing;
    static ShellTasks ordered;
    HWND front = GetForegroundWindow();
    BOOL changed = FALSE;

    listing.found.count = 0;
    listing.bar = bar;
    EnumWindows(list_one, (LPARAM) &listing);

    ordered.count = 0;
    for (int kept = 0; kept < tasks->count; kept++) {
        for (int index = 0; index < listing.found.count; index++) {
            if (listing.found.tasks[index].window == tasks->tasks[kept].window) {
                ordered.tasks[ordered.count++] = listing.found.tasks[index];
                listing.found.tasks[index].window = 0;
                break;
            }
        }
    }
    for (int index = listing.found.count - 1; index >= 0; index--) {
        if (listing.found.tasks[index].window != 0) {
            ordered.tasks[ordered.count++] = listing.found.tasks[index];
        }
    }

    if (ordered.count != tasks->count) {
        changed = TRUE;
    }
    for (int index = 0; index < ordered.count && !changed; index++) {
        changed = ordered.tasks[index].window != tasks->tasks[index].window ||
                  !same_text(ordered.tasks[index].title, tasks->tasks[index].title);
    }
    for (int index = 0; index < ordered.count; index++) {
        tasks->tasks[index] = ordered.tasks[index];
    }
    tasks->count = ordered.count;

    /* Clicking the bar puts it in front: the button pushed stays the last other window's. */
    if (front != bar && front != tasks->front) {
        tasks->front = front;
        changed = TRUE;
    }

    return changed;
}

BOOL shell_clock_update(Shell *shell)
{
    SYSTEMTIME now;
    char text[sizeof(shell->time)];

    GetLocalTime(&now);
    if (GetTimeFormatA(LOCALE_USER_DEFAULT, TIME_NOSECONDS, &now, 0, text, sizeof(text)) == 0 ||
        same_text(text, shell->time)) {
        return FALSE;
    }
    for (unsigned int index = 0; index < sizeof(text); index++) {
        shell->time[index] = text[index];
    }

    return TRUE;
}

static void write_in(HDC dc, RECT box, const char *text, UINT format)
{
    DrawTextA(dc, text, -1, &box, format | DT_SINGLELINE | DT_VCENTER);
}

static void paint_start(const Shell *shell, HDC dc)
{
    RECT start = shell_start_rect();
    RECT words = start;

    DrawFrameControl(dc, &start, DFC_BUTTON,
                     DFCS_BUTTONPUSH | (shell->start_down ? DFCS_PUSHED : 0));
    words.left += 4 + LOGO_SIZE + 3;
    if (shell->start_down) {
        OffsetRect(&words, 1, 1);
    }
    DrawIconEx(dc, start.left + 4 + (shell->start_down ? 1 : 0),
               start.top + (SHELL_BUTTON_HEIGHT - LOGO_SIZE) / 2 + (shell->start_down ? 1 : 0),
               shell->logo, LOGO_SIZE, LOGO_SIZE, 0, 0, DI_NORMAL);
    SelectObject(dc, shell->bold);
    write_in(dc, words, "Start", DT_LEFT);
}

static void paint_tasks(const Shell *shell, HDC dc)
{
    SelectObject(dc, shell->normal);
    for (int index = 0; index < shell->tasks.count; index++) {
        const ShellTask *task = &shell->tasks.tasks[index];
        RECT button = shell_task_rect(&shell->tasks, index);
        BOOL front = task->window == shell->tasks.front;
        RECT words = button;

        int shift = front ? 1 : 0;

        DrawFrameControl(dc, &button, DFC_BUTTON, DFCS_BUTTONPUSH | (front ? DFCS_PUSHED : 0));
        DrawIconEx(dc, button.left + ICON_PAD + shift,
                   button.top + (SHELL_BUTTON_HEIGHT - LOGO_SIZE) / 2 + shift,
                   task->icon != 0 ? task->icon : shell->application, LOGO_SIZE, LOGO_SIZE, 0, 0,
                   DI_NORMAL);
        words.left += ICON_PAD + LOGO_SIZE + ICON_PAD;
        words.right -= TEXT_PAD;
        if (front) {
            OffsetRect(&words, 1, 1);
        }
        write_in(dc, words, task->title, DT_LEFT | DT_END_ELLIPSIS);
    }
}

static void paint_clock(const Shell *shell, HDC dc)
{
    RECT clock = shell_clock_rect();

    DrawEdge(dc, &clock, BDR_SUNKENOUTER, BF_RECT);
    SelectObject(dc, shell->normal);
    write_in(dc, clock, shell->time, DT_CENTER);
}

void shell_paint(const Shell *shell, HDC dc)
{
    RECT bar = {0, 0, SHELL_SCREEN_WIDTH, SHELL_BAR_HEIGHT};

    FillRect(dc, &bar, GetSysColorBrush(COLOR_3DFACE));
    DrawEdge(dc, &bar, EDGE_RAISED, BF_TOP);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    paint_start(shell, dc);
    paint_tasks(shell, dc);
    paint_clock(shell, dc);
}
