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
 * A person at another program's boxes: the file named on the command line has
 * a step a line, and what comes of each is written.
 *
 *   start COMMAND LINE   a program
 *   box TITLE            go on with another window, of that title, once it is there
 *   back TITLE           go on with one that was there before
 *   shut                 close it
 *   page NUMBER          show a property sheet's page
 *   text ID WORDS        wait until a control has these words
 *   has ID WORDS         say what it has, whether that begins with them or not
 *   type ID WORDS        put them there
 *   choose ID NUMBER     select a list's row
 *   rows ID WORDS        wait until a list has one row, with these words, or none without any
 *   press ID             click it
 *   click ID X Y         click it there
 *   keys WORDS           typed where the focus is, as it moves
 *   gray ID, ready ID    wait until it is grayed, or is not
 *   file PATH            write what a file has
 *   say WORDS
 *   settle               let the program draw what has changed
 *   stay                 for whoever takes a picture then
 *   gone                 wait until the box is no more
 *   ended                wait until the program has ended
 *   then PATH            the next start has that file's steps in place of these
 *
 * A step that does not come true in fifteen seconds is said to have failed, and
 * is the last.
 */

#include "win32.h"

#define GW_CHILD 5
#define GW_HWNDNEXT 2
#define ROOM 4096U
#define TITLE_SIZE 128
#define TEXT_SIZE 400
#define PATIENCE 150
#define LOOK_EVERY 100UL
#define SETTLED 300UL
#define PSM_SETCURSEL (0x0400U + 101U)
#define WM_GETTEXT 0x000DU

__declspec(dllimport) HWND WINAPI FindWindowExA(HWND hWndParent, HWND hWndChildAfter,
                                                const char *lpszClass, const char *lpszWindow);

__declspec(dllimport) BOOL WINAPI AttachThreadInput(DWORD idAttach, DWORD idAttachTo,
                                                    BOOL fAttach);

__declspec(dllimport) BOOL WINAPI CopyFileA(const char *lpExistingFileName,
                                            const char *lpNewFileName, BOOL bFailIfExists);

static HWND box;
static HANDLE program;
static const char *steps_path;

static void say(const char *text)
{
    DWORD written;

    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), text, (DWORD) lstrlenA(text), &written, 0);
}

static void say_line(const char *step, const char *words)
{
    static char line[TEXT_SIZE + 64];

    lstrcpyA(line, step);
    lstrcatA(line, " ");
    lstrcatA(line, words);
    lstrcatA(line, "\r\n");
    say(line);
}

/* A visible control: the box's own before those of the pages in it, which may have the same number. */
static HWND find_below(HWND window, LONG id)
{
    HWND found = 0;

    for (HWND child = GetWindow(window, GW_CHILD); child != 0;
         child = GetWindow(child, GW_HWNDNEXT)) {
        if (IsWindowVisible(child) && GetWindowLongA(child, GWL_ID) == id) {
            return child;
        }
    }
    for (HWND child = GetWindow(window, GW_CHILD); child != 0 && found == 0;
         child = GetWindow(child, GW_HWNDNEXT)) {
        found = IsWindowVisible(child) ? find_below(child, id) : 0;
    }

    return found;
}

static LONG read_id(const char **at)
{
    LONG id = 0;

    while (**at >= '0' && **at <= '9') {
        id = id * 10 + (*(*at)++ - '0');
    }
    while (**at == ' ') {
        (*at)++;
    }

    return id;
}

static BOOL starts_with(const char *text, const char *with)
{
    while (*with != '\0' && *text == *with) {
        text++;
        with++;
    }

    return *with == '\0';
}

static BOOL start(char *command_line)
{
    STARTUPINFOA startup;
    PROCESS_INFORMATION process;

    for (DWORD i = 0; i < sizeof(startup); i++) {
        ((char *) &startup)[i] = 0;
    }
    startup.cb = sizeof(startup);
    if (!CreateProcessA(0, command_line, 0, 0, FALSE, 0, 0, 0, &startup, &process)) {
        return FALSE;
    }
    CloseHandle(process.hThread);
    if (program != 0) {
        CloseHandle(program);
    }
    program = process.hProcess;

    return TRUE;
}

static BOOL find_box(const char *title, HWND before)
{

    box = 0;
    do {
        box = FindWindowExA(0, box, 0, title);
    } while (box != 0 && (box == before || !IsWindowVisible(box)));

    return box != 0;
}

static void click(HWND control, LONG x, LONG y)
{
    PostMessageA(control, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
    PostMessageA(control, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
}

/* The focus of the box's thread, which only a thread that shares its input is told. */
static HWND focus_of_box(void)
{
    DWORD thread = GetWindowThreadProcessId(box, 0);
    HWND focus;

    AttachThreadInput(GetCurrentThreadId(), thread, TRUE);
    focus = GetFocus();
    AttachThreadInput(GetCurrentThreadId(), thread, FALSE);

    return focus;
}

static BOOL type_keys(const char *keys)
{
    for (; *keys != '\0'; keys++) {
        HWND focus = focus_of_box();

        if (focus == 0) {
            return FALSE;
        }
        SendMessageA(focus, WM_CHAR, (WPARAM) (BYTE) *keys, 1);
    }

    return TRUE;
}

static BOOL show_file(const char *path)
{
    static char bytes[ROOM];
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    DWORD length = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    ReadFile(file, bytes, sizeof(bytes) - 1U, &length, 0);
    CloseHandle(file);
    bytes[length] = '\0';
    say(bytes);

    return TRUE;
}

/* One try at a step, which is over when it answers TRUE. */
static BOOL step(char *line)
{
    static char text[TEXT_SIZE];
    const char *at = line;
    HWND control;
    LONG id;

    if (starts_with(line, "start ")) {
        return start(line + 6);
    }
    if (starts_with(line, "box ")) {
        return find_box(line + 4, box);
    }
    if (starts_with(line, "back ")) {
        return find_box(line + 5, 0);
    }
    if (starts_with(line, "shut")) {
        return PostMessageA(box, WM_CLOSE, 0, 0);
    }
    if (starts_with(line, "then ")) {
        return CopyFileA(line + 5, steps_path, FALSE);
    }
    if (starts_with(line, "file ")) {
        return show_file(line + 5);
    }
    if (starts_with(line, "say ")) {
        return TRUE;
    }
    if (starts_with(line, "settle")) {
        Sleep(SETTLED);
        return TRUE;
    }
    if (starts_with(line, "keys ")) {
        return type_keys(line + 5);
    }
    if (starts_with(line, "stay")) {
        Sleep(INFINITE);
    }
    if (starts_with(line, "gone")) {
        return !IsWindow(box);
    }
    if (starts_with(line, "ended")) {
        return WaitForSingleObject(program, 0) == WAIT_OBJECT_0;
    }
    while (*at != ' ' && *at != '\0') {
        at++;
    }
    while (*at == ' ') {
        at++;
    }
    id = read_id(&at);
    if (starts_with(line, "page ")) {
        SendMessageA(box, PSM_SETCURSEL, (WPARAM) id, 0);
        return TRUE;
    }

    control = find_below(box, id);
    if (control == 0) {
        return FALSE;
    }
    if (starts_with(line, "gray ")) {
        return !IsWindowEnabled(control);
    }
    if (starts_with(line, "ready ")) {
        return IsWindowEnabled(control);
    }
    if (starts_with(line, "press ")) {
        click(control, 4, 4);
        return TRUE;
    }
    if (starts_with(line, "click ")) {
        LONG x = read_id(&at);

        click(control, x, read_id(&at));
        return TRUE;
    }
    if (starts_with(line, "type ")) {
        SendMessageA(control, WM_SETTEXT, 0, (LPARAM) at);
        return TRUE;
    }
    if (starts_with(line, "rows ")) {
        if (*at == '\0') {
            return SendMessageA(control, LB_GETCOUNT, 0, 0) == 0;
        }
        SendMessageA(control, LB_GETTEXT, 0, (LPARAM) text);
        return SendMessageA(control, LB_GETCOUNT, 0, 0) == 1 && lstrcmpA(text, at) == 0;
    }
    if (starts_with(line, "choose ")) {
        SendMessageA(control, LB_SETCURSEL, (WPARAM) read_id(&at), 0);
        PostMessageA(GetParent(control), WM_COMMAND, MAKELONG(id, LBN_SELCHANGE),
                     (LPARAM) control);
        return TRUE;
    }
    text[0] = '\0';
    SendMessageA(control, WM_GETTEXT, sizeof(text), (LPARAM) text);
    if (starts_with(line, "has ")) {
        say_line("it has", text);
        return starts_with(text, at);
    }

    return starts_with(line, "text ") && lstrcmpA(text, at) == 0;
}

static BOOL come_true(char *line)
{
    for (int i = 0; i < PATIENCE; i++) {
        if (step(line)) {
            return TRUE;
        }
        Sleep(LOOK_EVERY);
    }

    return FALSE;
}

static DWORD read_steps(char *steps)
{
    const char *path = GetCommandLineA();
    HANDLE file;
    DWORD length = 0;

    while (*path != ' ' && *path != '\0') {
        path++;
    }
    while (*path == ' ') {
        path++;
    }
    steps_path = path;
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0);
    if (file != INVALID_HANDLE_VALUE) {
        ReadFile(file, steps, ROOM - 1U, &length, 0);
        CloseHandle(file);
    }

    return length;
}

void mainCRTStartup(void)
{
    static char steps[ROOM];
    DWORD length = read_steps(steps);
    DWORD at = 0;

    while (at < length) {
        char *line = steps + at;

        while (at < length && steps[at] != '\r' && steps[at] != '\n') {
            at++;
        }
        steps[at] = '\0';
        do {
            at++;
        } while (at < length && (steps[at] == '\r' || steps[at] == '\n'));
        if (line[0] == '#') {
            continue;
        }
        if (!come_true(line)) {
            say_line("FAILED:", line);
            ExitProcess(1);
        }
        say_line("done:", line);
    }
    say(length != 0 ? "all steps done\r\n" : "FAILED: no steps\r\n");
    ExitProcess(length != 0 ? 0 : 1);
}
