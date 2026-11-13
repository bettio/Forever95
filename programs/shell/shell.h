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
 * SHELL.EXE, the optional shell (ADR-186): a taskbar along the screen's
 * bottom, with a Start button whose menu starts the boot's programs, a
 * button for each program's window, and a clock. What its parts share.
 */

#ifndef SHELL_H
#define SHELL_H

#include "win32.h"

/* The taskbar, along the bottom of the 640x480 screen. */
#define SHELL_SCREEN_WIDTH 640
#define SHELL_SCREEN_HEIGHT 480
#define SHELL_BAR_HEIGHT 28
#define SHELL_BAR_TOP (SHELL_SCREEN_HEIGHT - SHELL_BAR_HEIGHT)

/* What is inside it, in the bar's own coordinates. */
#define SHELL_BUTTON_TOP 4
#define SHELL_BUTTON_HEIGHT 22
#define SHELL_START_LEFT 2
#define SHELL_START_WIDTH 54
#define SHELL_CLOCK_WIDTH 60
#define SHELL_TASKS_LEFT (SHELL_START_LEFT + SHELL_START_WIDTH + 4)
#define SHELL_TASK_GAP 3
#define SHELL_TASK_WIDTH_MAX 160

/* The windows that get a button; more are left without one. */
#define SHELL_TASKS_MAX 24
#define SHELL_TITLE_SIZE 64

typedef struct
{
    HWND window;
    char title[SHELL_TITLE_SIZE];
    /* The window's small icon, its class's; another program's, so never destroyed here. */
    HICON icon;
} ShellTask;

typedef struct
{
    ShellTask tasks[SHELL_TASKS_MAX];
    int count;
    /* The window last in front that was not the taskbar, whose button is pushed. */
    HWND front;
} ShellTasks;

/* The taskbar's state, kept by shell.c and read by the parts that draw it. */
typedef struct
{
    HWND bar;
    HINSTANCE instance;
    HICON logo;
    /* What a window with no icon of its own shows. */
    HICON application;
    HGDIOBJ bold;
    HGDIOBJ normal;
    /* Pushed while the Start menu is open. */
    BOOL start_down;
    ShellTasks tasks;
    /* The clock's text as last drawn, so a new minute is noticed. */
    char time[16];
} Shell;

/* Where each part of the bar lies. */
RECT shell_start_rect(void);
RECT shell_clock_rect(void);
RECT shell_task_rect(const ShellTasks *tasks, int index);

/* The taskbar drawn whole. */
void shell_paint(const Shell *shell, HDC dc);

/*
 * The top-level windows listed again: TRUE when anything a button shows
 * changed (a window come or gone, a title, the window in front).
 */
BOOL shell_tasks_refresh(ShellTasks *tasks, HWND bar);

/* The task button under a point of the bar, or -1. */
int shell_task_at(const ShellTasks *tasks, POINT point);

/* The clock's text now: TRUE when it differs from what was drawn. */
BOOL shell_clock_update(Shell *shell);

/* The Start menu shown above its button; FALSE when Shut Down was chosen. */
BOOL shell_start_menu(Shell *shell);

/* The Start menu's owner-drawn items, measured and drawn for the bar's procedure. */
void shell_start_measure(MEASUREITEMSTRUCT *item);
void shell_start_draw(const Shell *shell, const DRAWITEMSTRUCT *item);

#endif /* SHELL_H */
