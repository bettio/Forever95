/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Whose a window class is: a program and its library each register one of the
 * same name, one alone, and one for everybody; the module named by its handle,
 * by its instance or not at all; a dialog's controls; and a library that is
 * freed.
 */
#include "kit.h"

const char w16_name[] = "W16CLSM";

ATOM FAR PASCAL W16LibRegister(LPCSTR name, UINT style);
HWND FAR PASCAL W16LibMake(LPCSTR name);
BOOL FAR PASCAL W16LibForget(LPCSTR name);
BOOL FAR PASCAL W16LibMenued(LPCSTR name, LPCSTR menu, LPSTR told);

static HINSTANCE instance;

LRESULT FAR PASCAL __export W16ClassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return msg == WM_USER ? 0x4150L : DefWindowProc(hwnd, msg, wp, lp);
}

static ATOM registered(LPCSTR name)
{
    WNDCLASS wc = {0};

    wc.lpfnWndProc = W16ClassProc;
    wc.hInstance = instance;
    wc.lpszClassName = name;

    return RegisterClass(&wc);
}

/* A window's class: the program's (4150h), the library's (4C49h) or none. */
static void window(const char *key, HWND hwnd)
{
    w16_hex(key, hwnd != NULL ? LOWORD(SendMessage(hwnd, WM_USER, 0, 0L)) : 0, 4);
    if (hwnd != NULL) {
        w16_dec("ours", GetWindowWord(hwnd, GWW_HINSTANCE) == (WORD) instance);
        DestroyWindow(hwnd);
    }
}

static HWND made_by(LPCSTR name, HINSTANCE by)
{
    return CreateWindow(name, "", WS_POPUP, 0, 0, 10, 10, NULL, NULL, by, NULL);
}

static HWND made(LPCSTR name)
{
    return made_by(name, instance);
}

static void both(const char *tag, LPCSTR name)
{
    WNDCLASS wc;

    w16_line(tag);
    window("program", made(name));
    window("library", W16LibMake(name));
    w16_dec("known", GetClassInfo(instance, name, &wc) != 0);
    w16_flush();
}

/* Whose @p handle is. */
static const char *whose(HINSTANCE handle, HINSTANCE asked)
{
    HMODULE module = GetModuleHandle((LPCSTR) MAKELP(0, handle));

    if (handle == (HINSTANCE) 0x7777) {
        return "untouched";
    }
    if (handle == NULL) {
        return "none";
    }
    if (handle == asked) {
        return "asked";
    }

    return module == GetModuleHandle("USER") ? "USER" : "other";
}

/* The class by which @p by finds a name: a window's, and GetClassInfo's answer. */
static void found(const char *tag, LPCSTR name, HINSTANCE by)
{
    WNDCLASS wc;
    HWND hwnd;

    w16_line(tag);
    w16_text("class", name);
    hwnd = made_by(name, by);
    w16_hex("window", hwnd != NULL ? LOWORD(SendMessage(hwnd, WM_USER, 0, 0L)) : 0, 4);
    if (hwnd != NULL) {
        w16_dec("as_asked", GetWindowWord(hwnd, GWW_HINSTANCE) == (WORD) by);
        w16_dec("as_program", GetWindowWord(hwnd, GWW_HINSTANCE) == (WORD) instance);
        w16_dec("class_program",
                GetClassWord(hwnd, GCW_HMODULE) == (WORD) GetModuleHandle(w16_name));
        w16_dec("class_library",
                GetClassWord(hwnd, GCW_HMODULE) == (WORD) GetModuleHandle("W16CLSL"));
        DestroyWindow(hwnd);
    }
    wc.hInstance = (HINSTANCE) 0x7777;
    w16_dec("known", GetClassInfo(by, name, &wc) != 0);
    w16_text("told", whose(wc.hInstance, by));
    w16_flush();
}

/* The box ends at once, with its control's answer, 1 when it has none. */
BOOL FAR PASCAL __export W16ClassBox(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    HWND control;

    (void) wp;
    (void) lp;
    if (msg != WM_INITDIALOG) {
        return FALSE;
    }
    control = GetDlgItem(hwnd, 100);
    EndDialog(hwnd, control != NULL ? LOWORD(SendMessage(control, WM_USER, 0, 0L)) : 1);

    return TRUE;
}

/* A dialog of one control, of the class both modules have, or of none. */
static void dialog(const char *key, HINSTANCE by, int controls)
{
    static BYTE box[] = {0,    0,    0,    0x80, 1,   10, 0,   10, 0,   60,  0,   40,  0,   0,   0,
                         0,    /* the control: */ 5,  0,  5,   0,  20,  0,   20,  0,   100, 0,   0,
                         0,    0,    0x50, 'W',  '1', '6', 'S', 'a', 'm', 'e', 0,   0,   0};
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, sizeof(box));
    LPBYTE at = GlobalLock(block);
    int index;

    for (index = 0; index < sizeof(box); index++) {
        at[index] = box[index];
    }
    at[4] = (BYTE) controls;
    GlobalUnlock(block);
    w16_hex(key, (WORD) DialogBoxIndirectParam(by, block, NULL, (DLGPROC) W16ClassBox, 0L), 4);
    GlobalFree(block);
}

/* Two classes of one name, each with a menu of its own by name. */
static void menus(void)
{
    WNDCLASS wc = {0};
    char told[20];

    wc.lpfnWndProc = W16ClassProc;
    wc.hInstance = instance;
    wc.lpszMenuName = "OURS";
    wc.lpszClassName = "W16Menued";
    RegisterClass(&wc);
    told[0] = 0;
    w16_line("menus");
    w16_dec("registered", W16LibMenued("W16Menued", "THEIRS", told));
    w16_text("library", told);
    GetClassInfo(instance, "W16Menued", &wc);
    w16_text("program", wc.lpszMenuName);
    w16_flush();
}

/* A library loaded, its class registered, and freed; what is left of the class. */
static void freed(void)
{
    typedef ATOM(FAR PASCAL * Register)(LPCSTR name, UINT style);
    typedef HWND(FAR PASCAL * Make)(LPCSTR name);
    HINSTANCE library = LoadLibrary("W16CLSD.DLL");
    Register fill = (Register) GetProcAddress(library, "W16LIBREGISTER");
    Make make = (Make) GetProcAddress(library, "W16LIBMAKE");
    WNDCLASS wc;
    HWND hwnd;

    w16_line("freed");
    w16_dec("loaded", (WORD) library >= 32);
    w16_dec("own", fill("W16Same", 0) != 0);
    w16_dec("all", fill("W16Gone", CS_GLOBALCLASS) != 0);
    hwnd = make("W16Same");
    w16_hex("window", hwnd != NULL ? LOWORD(SendMessage(hwnd, WM_USER, 0, 0L)) : 0, 4);
    if (hwnd != NULL) {
        DestroyWindow(hwnd);
    }
    w16_dec("known", GetClassInfo(instance, "W16Gone", &wc) != 0);
    FreeLibrary(library);
    w16_dec("then", GetClassInfo(instance, "W16Gone", &wc) != 0);
    library = LoadLibrary("W16CLSD.DLL");
    fill = (Register) GetProcAddress(library, "W16LIBREGISTER");
    w16_dec("own_again", fill("W16Same", 0) != 0);
    w16_dec("all_again", fill("W16Gone", CS_GLOBALCLASS) != 0);
    FreeLibrary(library);
    w16_flush();
}

/* What else names a program: its segments, its blocks, its task. */
static void other_names(void)
{
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, 64);

    found("data", "W16Same", (HINSTANCE) SELECTOROF((LPVOID) &instance));
    found("code", "W16Same", (HINSTANCE) SELECTOROF((LPVOID) W16ClassProc));
    found("block", "W16Same", (HINSTANCE) block);
    found("task", "W16Same", (HINSTANCE) GetCurrentTask());
    found("system", "W16Same", (HINSTANCE) GetModuleHandle("USER"));
    found("system", "W16All", (HINSTANCE) GetModuleHandle("USER"));
    found("library_code", "W16Same", (HINSTANCE) SELECTOROF((LPVOID) W16LibMake));
    GlobalFree(block);
}

/* A window's instance changed, and whose BUTTON is. */
static void words(void)
{
    HWND hwnd = made("BUTTON");
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, 64);

    w16_line("words");
    w16_dec("was", SetWindowWord(hwnd, GWW_HINSTANCE, (WORD) block) == (WORD) instance);
    w16_dec("is", GetWindowWord(hwnd, GWW_HINSTANCE) == (WORD) block);
    GlobalFree(block);
    w16_text("button", whose((HINSTANCE) GetClassWord(hwnd, GCW_HMODULE), NULL));
    w16_dec("box_nothing", DialogBox(NULL, MAKEINTRESOURCE(1), NULL, (DLGPROC) W16ClassBox));
    w16_dec("box_missing", DialogBox(instance, MAKEINTRESOURCE(1), NULL, (DLGPROC) W16ClassBox));
    w16_flush();
    DestroyWindow(hwnd);
}

/* Windows within a window: whose class one is, the structure says. */
static HWND child_of(HWND client, HINSTANCE by)
{
    MDICREATESTRUCT mdi;

    mdi.szClass = "W16Same";
    mdi.szTitle = "";
    mdi.hOwner = by;
    mdi.x = mdi.y = 0;
    mdi.cx = mdi.cy = 50;
    mdi.style = 0;
    mdi.lParam = 0;

    return (HWND) LOWORD(
        SendMessage(client, WM_MDICREATE, 0, (LPARAM) (MDICREATESTRUCT FAR *) &mdi));
}

static void children(HINSTANCE library)
{
    HWND frame = CreateWindow("W16Ours", "", WS_OVERLAPPEDWINDOW, 0, 0, 200, 200, NULL, NULL,
                              instance, NULL);
    CLIENTCREATESTRUCT create;
    HWND client;
    HWND child;
    HINSTANCE by[3];
    static const char *const keys[] = {"program", "library", "nothing"};
    int index;

    create.hWindowMenu = NULL;
    create.idFirstChild = 500;
    client = CreateWindow("MDICLIENT", "", WS_CHILD, 0, 0, 200, 200, frame, (HMENU) 1, instance,
                          (LPSTR) (CLIENTCREATESTRUCT FAR *) &create);
    by[0] = instance;
    by[1] = library;
    by[2] = NULL;
    w16_line("children");
    for (index = 0; index < 3; index++) {
        child = child_of(client, by[index]);
        w16_hex(keys[index], child != NULL ? LOWORD(SendMessage(child, WM_USER, 0, 0L)) : 0, 4);
        w16_dec("asked", child != NULL && GetWindowWord(child, GWW_HINSTANCE) == (WORD) by[index]);
    }
    w16_flush();
    DestroyWindow(frame);
}

int w16_main(void)
{
    HINSTANCE module = GetModuleHandle(w16_name);
    HINSTANCE library = GetModuleHandle("W16CLSL");
    ATOM first;
    ATOM second;

    instance = (HINSTANCE) w16_init[5];
    first = registered("W16Same");
    second = W16LibRegister("W16Same", 0);
    w16_line("same");
    w16_dec("program", first != 0);
    w16_dec("library", second != 0);
    w16_dec("one_atom", first == second);
    w16_dec("twice", W16LibRegister("W16Same", 0) != 0);
    w16_flush();
    both("same", "W16Same");
    registered("W16Ours");
    both("ours", "W16Ours");
    W16LibRegister("W16Theirs", 0);
    both("theirs", "W16Theirs");
    W16LibRegister("W16All", CS_GLOBALCLASS);
    both("all", "W16All");
    found("instance", "W16Same", instance);
    found("module", "W16Same", module);
    found("nothing", "W16Same", NULL);
    found("nothing", "W16Theirs", NULL);
    found("theirs", "W16Same", library);
    found("theirs", "W16Theirs", library);
    found("global", "W16All", NULL);
    found("system", "BUTTON", instance);
    found("system", "BUTTON", NULL);
    found("system", "BUTTON", library);
    found("wild", "W16Same", (HINSTANCE) 0x1234);
    other_names();
    words();
    children(library);
    w16_line("dialog");
    dialog("program", instance, 1);
    dialog("library", library, 1);
    dialog("nothing", NULL, 1);
    dialog("empty", instance, 0);
    dialog("empty_nothing", NULL, 0);
    w16_flush();
    menus();
    freed();
    instance = module;
    w16_line("by_module");
    w16_dec("registered", registered("W16Module") != 0);
    instance = (HINSTANCE) w16_init[5];
    w16_dec("twice", registered("W16Module") != 0);
    w16_flush();
    instance = NULL;
    w16_line("by_nothing");
    w16_dec("registered", registered("W16Nobody") != 0);
    instance = (HINSTANCE) w16_init[5];
    w16_dec("twice", registered("W16Nobody") != 0);
    w16_flush();
    found("nobody", "W16Nobody", instance);
    found("nobody", "W16Nobody", NULL);
    w16_line("forget");
    w16_dec("nothing", UnregisterClass("W16Module", NULL) != 0);
    w16_dec("module", UnregisterClass("W16Module", module) != 0);
    w16_dec("library", W16LibForget("W16Same") != 0);
    w16_dec("again", W16LibForget("W16Same") != 0);
    w16_dec("not_ours", W16LibForget("W16Ours") != 0);
    w16_flush();
    both("left", "W16Same");
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
