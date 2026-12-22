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
 * Setup's screen behind the wizard, laid out as Windows 98's Setup laid out
 * its own (ADR-600): a plain blue, and down the left a sidebar listing
 * Setup's steps, the one under way marked, with the time the copying has
 * left beneath them. The colours are our own.
 */

#include "f95setup.h"
#include "look.h"

#define BACKDROP_CLASS "F95SetupBackdrop"
#define TITLE "Forever95 Setup"
#define SCREEN_BLUE RGB(0, 72, 136)
#define SIDEBAR_BLUE RGB(0, 40, 96)
#define EDGE_BLUE RGB(72, 120, 184)
#define TITLE_TEXT RGB(255, 255, 255)
#define DONE_TEXT RGB(200, 216, 240)
#define CURRENT_TEXT RGB(255, 255, 255)
#define PENDING_TEXT RGB(120, 148, 196)
#define MARKER_COLOUR RGB(255, 224, 64)
/* The committed build's MS Sans Serif comes in 13, 16 and 20 pixels only. */
#define TITLE_HEIGHT 20
#define STEP_HEIGHT 16
#define TIME_HEIGHT 13
#define MARGIN 16
#define TITLE_TOP 24
#define STEPS_TOP 76
#define STEP_GAP 12
/* The room the marker takes left of each step's text. */
#define MARKER_ROOM 14
#define MARKER_WIDTH 6
#define MARKER_HEIGHT 9
/* The time text's two lines, this far above the screen's bottom, each taller than its letters. */
#define TIME_BOTTOM 32
#define TIME_LINE 16

static const char *const step_texts[SetupStepCount] = {
    "Preparing to set up Forever95",
    "Collecting information about your computer",
    "Copying Forever95's files to your computer",
    "Finishing Setup",
    "Restarting your computer",
};

static HWND backdrop;
static UINT steps_shown;
static setup_step_t current_step;
static char time_text[SETUP_LOOK_TIME_TEXT_SIZE];
static HFONT title_font;
static HFONT step_font;
static HFONT current_font;
static HFONT time_font;

static HFONT make_font(int height, int weight)
{
    return CreateFontA(-height, 0, 0, 0, weight, FALSE, FALSE, FALSE, ANSI_CHARSET, 0, 0, 0, 0,
                       "MS Sans Serif");
}

static void fill(HDC dc, const RECT *area, COLORREF colour)
{
    HBRUSH brush = CreateSolidBrush(colour);

    FillRect(dc, area, brush);
    DeleteObject(brush);
}

static void sidebar_rect(HWND window, RECT *sidebar)
{
    GetClientRect(window, sidebar);
    sidebar->right = sidebar->left + setup_look_sidebar_width(sidebar->right - sidebar->left);
}

/* A small triangle pointing at the step under way. */
static void draw_marker(HDC dc, LONG top)
{
    POINT corners[3] = {{MARGIN, top},
                        {MARGIN + MARKER_WIDTH, top + MARKER_HEIGHT / 2},
                        {MARGIN, top + MARKER_HEIGHT - 1}};
    HBRUSH brush = CreateSolidBrush(MARKER_COLOUR);
    HPEN pen = CreatePen(PS_SOLID, 1, MARKER_COLOUR);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);

    Polygon(dc, corners, 3);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);
}

static void paint(HWND window)
{
    PAINTSTRUCT paint_info;
    RECT client;
    RECT sidebar;
    HDC dc = BeginPaint(window, &paint_info);
    HGDIOBJ old_font;
    LONG top = STEPS_TOP;

    GetClientRect(window, &client);
    sidebar_rect(window, &sidebar);
    fill(dc, &sidebar, SIDEBAR_BLUE);
    RECT edge = {sidebar.right, client.top, sidebar.right + 1, client.bottom};
    fill(dc, &edge, EDGE_BLUE);
    RECT rest = {edge.right, client.top, client.right, client.bottom};
    fill(dc, &rest, SCREEN_BLUE);

    SetBkMode(dc, TRANSPARENT);
    old_font = SelectObject(dc, title_font);
    SetTextColor(dc, TITLE_TEXT);
    TextOutA(dc, MARGIN, TITLE_TOP, TITLE, sizeof(TITLE) - 1);

    for (UINT step = 0; step < steps_shown; step++) {
        RECT text = {MARGIN + MARKER_ROOM, top, sidebar.right - MARGIN, client.bottom};
        BOOL current = step == (UINT) current_step;

        SelectObject(dc, current ? current_font : step_font);
        SetTextColor(dc, current                      ? CURRENT_TEXT
                         : step < (UINT) current_step ? DONE_TEXT
                                                      : PENDING_TEXT);
        if (current) {
            draw_marker(dc, top + (STEP_HEIGHT - MARKER_HEIGHT) / 2);
        }
        top += DrawTextA(dc, step_texts[step], -1, &text, DT_WORDBREAK | DT_NOPREFIX) + STEP_GAP;
    }

    if (time_text[0] != '\0') {
        RECT estimate = {MARGIN, client.bottom - TIME_BOTTOM - 2 * TIME_LINE,
                         sidebar.right - MARGIN, client.bottom - TIME_BOTTOM};

        SelectObject(dc, time_font);
        SetTextColor(dc, DONE_TEXT);
        DrawTextA(dc, time_text, -1, &estimate, DT_WORDBREAK | DT_NOPREFIX);
    }
    SelectObject(dc, old_font);
    EndPaint(window, &paint_info);
}

static LRESULT WINAPI backdrop_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_PAINT:
        paint(window);
        return 0;
    case WM_ERASEBKGND:
        /* WM_PAINT covers all of it. */
        return 1;
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

static void repaint_sidebar(void)
{
    RECT sidebar;

    sidebar_rect(backdrop, &sidebar);
    InvalidateRect(backdrop, &sidebar, FALSE);
}

HWND setup_background_create(HINSTANCE instance, BOOL first_start)
{
    WNDCLASSA backdrop_class = {0};

    /* A machine restarts only at Forever95's first start. */
    steps_shown = first_start ? SetupStepCount : SetupStepRestarting;
    current_step = SetupStepCollecting;
    backdrop_class.lpfnWndProc = backdrop_proc;
    backdrop_class.hInstance = instance;
    backdrop_class.hCursor = LoadCursorA(0, IDC_ARROW);
    backdrop_class.lpszClassName = BACKDROP_CLASS;
    if (!RegisterClassA(&backdrop_class)) {
        return 0;
    }
    title_font = make_font(TITLE_HEIGHT, FW_BOLD);
    step_font = make_font(STEP_HEIGHT, FW_NORMAL);
    current_font = make_font(STEP_HEIGHT, FW_BOLD);
    time_font = make_font(TIME_HEIGHT, FW_NORMAL);
    backdrop = CreateWindowExA(0, BACKDROP_CLASS, TITLE, WS_POPUP | WS_VISIBLE, 0, 0,
                               GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), 0, 0,
                               instance, 0);
    if (backdrop != 0) {
        UpdateWindow(backdrop);
    }

    return backdrop;
}

void setup_background_step(setup_step_t step)
{
    if (backdrop == 0 || step == current_step) {
        return;
    }
    current_step = step;
    if (step != SetupStepCopying) {
        time_text[0] = '\0';
    }
    repaint_sidebar();
    /* Before a restart, the step shows before the machine goes. */
    UpdateWindow(backdrop);
}

void setup_background_time(DWORD minutes)
{
    char text[SETUP_LOOK_TIME_TEXT_SIZE];

    setup_look_time_text(minutes, text, sizeof(text));
    if (backdrop == 0 || lstrcmpiA(text, time_text) == 0) {
        return;
    }
    lstrcpyA(time_text, text);
    repaint_sidebar();
}
