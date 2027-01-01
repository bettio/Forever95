/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is Windows program code, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A thread beside a fixture's calls that may show a box: it notes each box by
 * its caption and answers it, and it ends the program when a call does not come
 * back. For fixtures with app_tree.h's tree.
 */

#ifndef APP_BOX_WATCH_H
#define APP_BOX_WATCH_H

#include "app_tree.h"

IMPORTED void *__stdcall CreateThread(void *security, DWORD stack, DWORD(__stdcall *start)(void *),
                                      void *parameter, DWORD flags, DWORD *id);
IMPORTED void __stdcall Sleep(DWORD milliseconds);
IMPORTED DWORD __stdcall GetTickCount(void);
IMPORTED DWORD __stdcall GetCurrentProcessId(void);
IMPORTED void *__stdcall GetDesktopWindow(void);
IMPORTED void *__stdcall GetWindow(void *window, UINT which);
IMPORTED void *__stdcall GetDlgItem(void *box, int id);
IMPORTED int __stdcall IsWindowVisible(void *window);
IMPORTED int __stdcall GetClassNameA(void *window, char *name, int size);
IMPORTED int __stdcall GetWindowTextA(void *window, char *text, int size);
IMPORTED DWORD __stdcall GetWindowThreadProcessId(void *window, DWORD *process);
IMPORTED int __stdcall PostMessageA(void *window, UINT message, UINT wparam, long lparam);

#define GW_CHILD 5U
#define GW_HWNDNEXT 2U
#define WM_COMMAND 0x0111U
/* A box with one button has it under this number (Q21MBOX). */
#define IDCANCEL 2
#define IDYES 6
#define IDNO 7

/* A call that takes longer than this does not end. */
#define WATCH_TOO_LONG_MS 12000UL

typedef struct
{
    /* IDYES or IDNO, for a box that asks. */
    int answer;
    /* The boxes' texts are noted too, not their captions alone. */
    int words;
    volatile int running;
    DWORD began;
    char boxes[400];
    DWORD length;
} BoxWatch;

static BoxWatch watched;

static void watch_note(const char *text)
{
    while (*text != '\0' && watched.length + 1 < sizeof(watched.boxes)) {
        watched.boxes[watched.length++] = *text == '\n' ? ' ' : *text;
        text++;
    }
    watched.boxes[watched.length] = '\0';
}

/* The program's own dialog box that shows, whatever its caption; 0 when there is none. */
static void *watch_box_shown(void)
{
    char class_name[16];
    void *window = GetWindow(GetDesktopWindow(), GW_CHILD);

    for (; window != 0; window = GetWindow(window, GW_HWNDNEXT)) {
        DWORD process = 0;

        GetWindowThreadProcessId(window, &process);
        if (process == GetCurrentProcessId() && IsWindowVisible(window) &&
            GetClassNameA(window, class_name, sizeof(class_name)) != 0 &&
            app_text_equal(class_name, "#32770")) {
            return window;
        }
    }

    return 0;
}

/* A box's words: what its texts that show say. */
static void watch_note_words(void *box)
{
    char class_name[16];
    char text[300];

    for (void *item = GetWindow(box, GW_CHILD); item != 0; item = GetWindow(item, GW_HWNDNEXT)) {
        if (IsWindowVisible(item) &&
            GetClassNameA(item, class_name, sizeof(class_name)) != 0 &&
            (class_name[0] == 'S' || class_name[0] == 's') &&
            GetWindowTextA(item, text, sizeof(text)) != 0) {
            watch_note(": ");
            watch_note(text);
        }
    }
}

/* "Deleting...", "Copying..." and "Moving..." ask nothing: they say how far a call is. */
static int watch_is_progress(const char *caption)
{
    DWORD length = app_strlen(caption);

    return length > 3 && app_text_equal(caption + length - 3, "...");
}

static DWORD __stdcall watch_thread(void *parameter)
{
    char caption[64];

    (void) parameter;
    for (;;) {
        void *box = watched.running ? watch_box_shown() : 0;

        if (box != 0 && GetWindowTextA(box, caption, sizeof(caption)) != 0 &&
            !watch_is_progress(caption)) {
            watch_note(" [");
            watch_note(caption);
            if (watched.words) {
                watch_note_words(box);
            }
            watch_note("]");
            PostMessageA(box, WM_COMMAND,
                         (UINT) (GetDlgItem(box, IDNO) != 0 ? watched.answer : IDCANCEL), 0);
            for (int tries = 0; tries < 100 && watch_box_shown() == box; tries++) {
                Sleep(20);
            }
        }
        if (watched.running && GetTickCount() - watched.began > WATCH_TOO_LONG_MS) {
            put("=it does not end:");
            put_tree();
            put(watched.boxes);
            say_line();
            ExitProcess(1);
        }
        Sleep(10);
    }
}

static void watch_start(int answer)
{
    DWORD id;

    watched.answer = answer;
    watched.words = is_told("words");
    CreateThread(0, 0, watch_thread, 0, 0, &id);
}

/* Around each call: what it shows from the first on is in watched.boxes. */
static void watch_begin(void)
{
    watched.length = 0;
    watched.boxes[0] = '\0';
    watched.began = GetTickCount();
    watched.running = 1;
}

static void watch_end(void)
{
    watched.running = 0;
}

#endif /* APP_BOX_WATCH_H */
