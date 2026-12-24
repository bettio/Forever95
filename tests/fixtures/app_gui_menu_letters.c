/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Letters typed in a menu (PROVISIONAL, but for what the recorded programs show).
 * An item answers to the letter its text marks, or, where no item marks it, to the
 * one its text begins with. An item that alone answers is chosen, and of several
 * the next is selected, grayed ones passed over; where all of them are grayed the
 * menu closes. A letter of none is the owner's to say, with a beep where it says
 * nothing. What counts is the character the key makes, so that Shift alone is no
 * letter, and a space on the bar opens the system menu.
 *
 * Every key is typed before its menu opens, with an Escape for each level after it,
 * so that no menu stays open. The program stands in for the helper that plays the
 * system's sounds, and so hears the beeps.
 */

#include "app_answers.h"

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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    long x;
    long y;
} MSG;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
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
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int wMsgFilterMin,
                                                 unsigned int wMsgFilterMax,
                                                 unsigned int wRemoveMsg);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) long __stdcall CallWindowProcA(long lpPrevWndFunc, void *hWnd,
                                                     unsigned int Msg, unsigned int wParam,
                                                     long lParam);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) void *__stdcall CreatePopupMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall DestroyMenu(void *hMenu);
__declspec(dllimport) int __stdcall TrackPopupMenu(void *hMenu, unsigned int uFlags, int x, int y,
                                                   int nReserved, void *hWnd, const void *prcRect);
__declspec(dllimport) int __stdcall MessageBeep(unsigned int uType);
__declspec(dllimport) void __stdcall keybd_event(unsigned char bVk, unsigned char bScan,
                                                 unsigned long dwFlags, unsigned long dwExtraInfo);

#define GWL_WNDPROC (-4)
#define WM_CONTEXTMENU 0x007BU
#define WM_KEYDOWN 0x0100U
#define WM_COMMAND 0x0111U
#define WM_SYSCOMMAND 0x0112U
#define WM_INITMENUPOPUP 0x0117U
#define WM_MENUCHAR 0x0120U
#define WM_EXITMENULOOP 0x0212U
#define SC_KEYMENU 0xF100U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CHILD 0x40000000UL
#define WS_CAPTION 0x00C00000UL
#define WS_POPUP 0x80000000UL
#define PM_REMOVE 0x0001U
#define MF_GRAYED 0x0001U
#define MF_POPUP 0x0010U
#define MF_SEPARATOR 0x0800U
#define TPM_RETURNCMD 0x0100U
#define MNC_CLOSE 0x00010000L
#define MNC_EXECUTE 0x00020000L
#define MNC_SELECT 0x00030000L
#define KEYEVENTF_EXTENDEDKEY 0x0001UL
#define KEYEVENTF_KEYUP 0x0002UL
#define VK_RETURN 0x0D
#define VK_SHIFT 0x10
#define VK_ESCAPE 0x1B
#define VK_LEFT 0x25
#define VK_RIGHT 0x27

/* The helper that plays the system's sounds, which this program stands in for (user_startup.h). */
#define SYSCALL_SYSTEM_SOUNDS 0xF043U
#define SYSTEM_SOUNDS_REGISTER 0U
#define SYSTEM_SOUNDS_WAIT 1U
#define MB_ICONASTERISK 0x40U

/* A menu's levels at most, and the bar: an Escape for each. */
#define LEVELS 3

static void *window;
static void *bar;
static long char_answer;
static long box_procedure;

/* What the window heard since the last keys were typed. */
static unsigned long asks;
static unsigned long asked_with;
static unsigned long asked_menu;
static unsigned long popups;
static unsigned long system_popups;
static unsigned long ends;
static unsigned long command;
static unsigned long keys_down;

static unsigned int sounds_call(unsigned int operation, unsigned int *kind)
{
    unsigned int result = SYSCALL_SYSTEM_SOUNDS;

    __asm__ volatile("int $0x30"
                     : "+a"(result), "+c"(operation), "=d"(*kind)
                     :
                     : "memory", "cc");

    return result;
}

/* The sounds asked for since the last time, a last one of its own ending the wait. */
static unsigned long beeps(void)
{
    unsigned long count = 0;
    unsigned int kind = 0;

    MessageBeep(MB_ICONASTERISK);
    while (sounds_call(SYSTEM_SOUNDS_WAIT, &kind) == 0 && kind != MB_ICONASTERISK) {
        count++;
    }

    return count;
}

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    switch (message) {
    case WM_MENUCHAR:
        asks++;
        asked_with = wparam;
        asked_menu = (unsigned long) lparam;
        return char_answer;
    case WM_INITMENUPOPUP:
        popups++;
        system_popups += ((unsigned long) lparam >> 16) != 0;
        break;
    case WM_EXITMENULOOP:
        ends++;
        break;
    case WM_COMMAND:
        command = wparam;
        return 0;
    case WM_KEYDOWN:
        keys_down++;
        break;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* A text box's, before its own. */
static long __stdcall box(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    asks += message == WM_MENUCHAR;

    return CallWindowProcA(box_procedure, hwnd, message, wparam, lparam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static void press(unsigned char vk)
{
    keybd_event(vk, 0, 0, 0);
    keybd_event(vk, 0, KEYEVENTF_KEYUP, 0);
}

/*
 * The keys of @p keys, then the Escapes: a letter or a digit is its key, with Shift
 * for a capital and for '!'; '^' is Shift alone, '<' and '>' the arrows and '\r' Enter.
 */
static void type(const char *keys)
{
    int level;

    for (; *keys != '\0'; keys++) {
        char key = *keys;

        if (key >= 'a' && key <= 'z') {
            press((unsigned char) (key - 'a' + 'A'));
        } else if ((key >= 'A' && key <= 'Z') || key == '!') {
            keybd_event(VK_SHIFT, 0, 0, 0);
            press((unsigned char) (key == '!' ? '1' : key));
            keybd_event(VK_SHIFT, 0, KEYEVENTF_KEYUP, 0);
        } else if (key == '^') {
            press(VK_SHIFT);
        } else if (key == '<' || key == '>') {
            unsigned char arrow = key == '<' ? VK_LEFT : VK_RIGHT;

            keybd_event(arrow, 0, KEYEVENTF_EXTENDEDKEY, 0);
            keybd_event(arrow, 0, KEYEVENTF_EXTENDEDKEY | KEYEVENTF_KEYUP, 0);
        } else {
            press((unsigned char) (key == '\r' ? VK_RETURN : key));
        }
    }
    for (level = 0; level < LEVELS; level++) {
        press(VK_ESCAPE);
    }
}

static void reset(void)
{
    asks = 0;
    asked_with = 0;
    asked_menu = 0;
    popups = 0;
    system_popups = 0;
    ends = 0;
    command = 0;
    keys_down = 0;
}

/* A popup of the items of @p texts, '|' between them and '~' before a grayed one, numbered from 1. */
static void *popup_of(const char *texts)
{
    void *menu = CreatePopupMenu();
    unsigned int id = 0;

    while (*texts != '\0') {
        unsigned int flags = 0;
        unsigned int length = 0;
        char text[16];

        if (*texts == '~') {
            flags = MF_GRAYED;
            texts++;
        }
        while (*texts != '\0' && *texts != '|') {
            text[length++] = *texts++;
        }
        text[length] = '\0';
        AppendMenuA(menu, flags, ++id, text);
        if (*texts == '|') {
            texts++;
        }
    }

    return menu;
}

/* The item that @p keys choose in a popup of @p texts, or 0. */
static unsigned long chosen(const char *texts, const char *keys)
{
    void *menu = popup_of(texts);
    unsigned long item;

    reset();
    type(keys);
    item = (unsigned long) TrackPopupMenu(menu, TPM_RETURNCMD, 100, 100, 0, window, 0);
    asked_menu = asked_menu == (unsigned long) menu;
    pump();
    DestroyMenu(menu);

    return item;
}

static void popup_letters(void)
{
    expect("the letter an item begins with", chosen("Copy|Source|&Open", "s"), 2);
    expect("a marked letter before it", chosen("Save|&Send|Sort", "s"), 2);
    expect("several: the first is selected", chosen("Size|~Side|Sort", "s\r"), 1);
    expect("and not chosen", chosen("Size|~Side|Sort", "s"), 0);
    expect("the next, past a grayed one", chosen("Size|~Side|Sort", "ss\r"), 3);
    expect("and round", chosen("Size|~Side|Sort", "sss\r"), 1);
    expect("one that is not grayed", chosen("&Size|~&Side", "s"), 1);
    expect("grayed ones alone", chosen("~Side|~Sort|Open", "so"), 0);
    expect("ask nobody", asks, 0);
    expect("a digit", chosen("&!st|&1st", "1"), 2);
    expect("its shifted character", chosen("&1st|&!st", "!"), 2);
    expect("Shift alone", chosen("Open", "^"), 0);
    expect("is no letter", asks, 0);
    expect("no beep so far", beeps(), 0);
}

static void popup_questions(void)
{
    expect("a letter of none leaves the popup open", chosen("Open|Rest", "qo"), 1);
    expect("its owner is asked", asks, 1);
    expect("about the letter and a popup", asked_with, 'q' | (MF_POPUP << 16));
    expect("this one", asked_menu, 1);
    expect("and a beep", beeps(), 1);
    expect("a capital", chosen("Open", "Q"), 0);
    expect("is told as one", asked_with, 'Q' | (MF_POPUP << 16));
    expect("with a beep", beeps(), 1);

    char_answer = MNC_EXECUTE | 1;
    expect("the owner chooses an item", chosen("Open|Rest", "q"), 2);
    char_answer = MNC_SELECT | 1;
    expect("the owner selects one", chosen("Open|Rest", "q"), 0);
    expect("which Enter chooses", chosen("Open|Rest", "q\r"), 2);
    char_answer = MNC_EXECUTE | 2;
    expect("an item there is not", chosen("Open|Rest", "qo"), 1);
    char_answer = MNC_CLOSE;
    expect("the owner closes the menu", chosen("Open|Rest", "qo"), 0);
    expect("none of it with a beep", beeps(), 0);
    char_answer = 0;
}

/* The command @p keys choose once @p letter, or none, was typed with Alt in @p hwnd. */
static unsigned long from_bar_of(void *hwnd, char letter, const char *keys)
{
    reset();
    type(keys);
    SendMessageA(hwnd, WM_SYSCOMMAND, SC_KEYMENU, letter);
    pump();

    return command;
}

static unsigned long from_bar(char letter, const char *keys)
{
    return from_bar_of(window, letter, keys);
}

static void bar_letters(void)
{
    expect("the letter a bar's item begins with", from_bar('f', "\r"), 101);
    expect("several: one is selected, and Enter opens it", from_bar('v', "\r"), 0);
    expect("once", popups, 1);
    expect("or the letter selects the next", from_bar('v', "v\r\r"), 401);
    expect("a grayed one", from_bar('h', "f\r"), 0);
    expect("opens nothing", popups, 0);
    expect("asks nobody", asks, 0);
    expect("and ends the loop twice over", ends, 2);
    expect("Shift alone leaves the bar as it was", from_bar(0, "^f\r"), 101);
    expect("a space", from_bar(0, " "), 0);
    expect("opens the system menu", system_popups, 1);
    expect("no beep on the bar", beeps(), 0);
}

static void bar_questions(void)
{
    expect("a letter of none on the bar", from_bar('q', "f\r"), 0);
    expect("asks", asks, 1);
    expect("about the letter alone", asked_with, 'q');
    expect("and the bar", asked_menu, (unsigned long) bar);
    expect("ends twice over", ends, 2);
    expect("with a beep", beeps(), 1);
    expect("on a selected bar", from_bar(0, "qf\r"), 0);
    expect("it ends once", ends, 1);
    expect("with a beep too", beeps(), 1);

    char_answer = MNC_EXECUTE | 1;
    expect("the owner opens an item", from_bar('q', "\r"), 201);
    char_answer = MNC_SELECT | 1;
    expect("the owner selects one, which Enter opens", from_bar('q', "\r"), 0);
    expect("once", popups, 1);
    char_answer = MNC_CLOSE;
    expect("the owner ends it", from_bar('q', "f\r"), 0);
    expect("twice over", ends, 2);
    char_answer = 0x00050000L;
    expect("an answer that is none", from_bar(0, "qf\r"), 101);
    expect("with nothing selected", from_bar('q', "f\r"), 0);
    expect("ends it once", ends, 1);
    expect("at once: the keys are the window's", keys_down, 2 + LEVELS);
    expect("and no beep", beeps(), 0);
    char_answer = 0;
}

/* A command that stands on the bar itself, its last item, and a grayed popup there. */
static void bar_commands(void)
{
    expect("the letter of a command on the bar", from_bar('g', ""), 500);
    expect("ends the loop twice over", ends, 2);
    expect("on a selected bar too", from_bar(0, "g"), 500);
    expect("once", ends, 1);
    expect("the arrows and Enter", from_bar(0, "<<\r"), 500);
    expect("open nothing", popups, 0);
    char_answer = MNC_EXECUTE | 4;
    expect("its owner's word", from_bar(0, "q"), 500);
    char_answer = 0;
    expect("Enter on a grayed one", from_bar(0, ">>\r"), 0);
    expect("opens nothing", popups, 0);
    expect("and ends the loop", keys_down, LEVELS);
}

/* Alt and a space on a window with a menu bar and no system menu. */
static void no_system_menu(void)
{
    void *menu = CreateMenu();
    void *plain;

    AppendMenuA(menu, 0, 1, "One");
    AppendMenuA(menu, MF_SEPARATOR, 0, 0);
    AppendMenuA(menu, 0, 2, "Two");
    plain = CreateWindowExA(0, "letters", "plain", WS_POPUP | WS_CAPTION | WS_VISIBLE, 60, 60, 200,
                            100, 0, menu, GetModuleHandleA(0), 0);
    pump();
    beeps();
    expect("a space without a system menu", from_bar_of(plain, ' ', "o"), 0);
    expect("asks nobody", asks, 0);
    expect("ends the loop once", ends, 1);
    expect("at once", keys_down, 1 + LEVELS);
    expect("with a beep", beeps(), 1);
    expect("an arrow passes a separator on the bar", from_bar_of(plain, 0, ">\r"), 2);
    DestroyWindow(plain);
    pump();
}

/* A text box's own menu, of whose start and end the box hears nothing. */
static void box_question(void)
{
    void *edit = CreateWindowExA(0, "EDIT", "", WS_CHILD | WS_VISIBLE, 10, 10, 100, 20, window, 0,
                                 GetModuleHandleA(0), 0);

    box_procedure = SetWindowLongA(edit, GWL_WNDPROC, (long) box);
    reset();
    type("q");
    SendMessageA(edit, WM_CONTEXTMENU, (unsigned int) edit, -1);
    pump();
    expect("a text box is asked", asks, 1);
    expect("and beeps", beeps(), 1);
    DestroyWindow(edit);
}

/* A bar's popup with one command, @p id. */
static void append_popup(const char *text, unsigned int flags, unsigned int id)
{
    void *popup = CreatePopupMenu();

    AppendMenuA(popup, 0, id, "One");
    AppendMenuA(bar, flags | MF_POPUP, (unsigned int) popup, text);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0};
    unsigned int kind;

    window_class.lpfnWndProc = procedure;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "letters";
    RegisterClassA(&window_class);

    bar = CreateMenu();
    append_popup("File", 0, 101);
    append_popup("View", 0, 201);
    append_popup("Halt", MF_GRAYED, 301);
    append_popup("Volume", 0, 401);
    AppendMenuA(bar, 0, 500, "Go");
    window = CreateWindowExA(0, "letters", "letters", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40, 400,
                             300, 0, bar, GetModuleHandleA(0), 0);
    expect("a window with a menu", window != 0, 1);
    expect("the sounds' helper", sounds_call(SYSTEM_SOUNDS_REGISTER, &kind), 0);
    pump();

    popup_letters();
    popup_questions();
    bar_letters();
    bar_questions();
    bar_commands();
    no_system_menu();
    box_question();

    DestroyWindow(window);
    pump();
    answers_end();
}
