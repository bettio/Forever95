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
 * Window words, classes by module and the message's extra information, as
 * Windows 95 keeps them, for rules written from Win32's documentation. Two
 * entries share the program:
 *
 *   Q100WORD (/word):
 *     - get: GetWindowWord at every offset from -1 to two past the end of 6
 *       and 7 extra bytes, the bytes set first to 11 22 33 ..., and at the
 *       negative indices (GWW_HINSTANCE, GWW_HWNDPARENT, GWW_ID and their
 *       neighbours) on an unowned, an owned and a child window, each against
 *       the low and high words of GetWindowLongA's answer;
 *     - set: SetWindowWord at every offset that ends inside the extra bytes,
 *       even and odd, the bytes read back after each; GWW_ID set on a child;
 *     - kid: the same words of a window another process (/q100wkid) made,
 *       and one set from here, which that process then reads;
 *     - classes: a local class found by another module's instance, by none,
 *       by its own; the same name registered by two modules (which one each
 *       instance finds); a global class and a local one of one name;
 *     - unreg: UnregisterClassA with a window of the class left, twice, by
 *       atom, with another module's instance and with none, on a global
 *       class, and on another module's class; Q100HOOK.DLL is the other
 *       module, loaded for its instance alone;
 *     - extra: SetMessageExtraInfo and GetMessageExtraInfo around a posted
 *       message, a sent one, keys and a pointer move from keybd_event and
 *       mouse_event with their own dwExtraInfo, read after each message is
 *       taken, and after a peek that leaves it.
 *   Q100WRDX (/wordx), copy T2's RUN12X, the last line of that list: what
 *     16-bit USER does with bad input, each case in a child that ends itself:
 *     - /q100wset: SetWindowWord at the last byte of the extra bytes and past
 *       them, which may write outside the window's record;
 *     - /q100wbtn: UnregisterClassA("BUTTON"), by every instance, then whether
 *       a BUTTON can still be made, in the child and afterwards here. It may
 *       leave no button for anything after it, so nothing runs after it.
 *
 * Errors are read right after each call; a call that left the last error
 * alone says "kept". Children never write a line: they leave their answers in
 * the mapping Q100WSH.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "W95X.H"

#define Q100W_ID "Q100WORD"
#define Q100W_X_ID "Q100WRDX"

/* Children's words; none holds a mode word, and none holds another. */
#define Q100W_KID "/q100wkid"
#define Q100W_SET "/q100wset"
#define Q100W_BUTTON "/q100wbtn"
#define Q100W_DEPTH "Q100WDEPTH"

#define Q100W_SHARE_NAME "Q100WSH"
#define Q100W_SHARE_SIZE 4096
#define Q100W_READY_NAME "Q100WRDY"
#define Q100W_GO_NAME "Q100WGO"
#define Q100W_DLL "Q100HOOK.DLL"
#define Q100W_SENTINEL 0xC100UL
#define Q100W_CODE 0xC2000000UL

#define Q100W_CLASS "W95T_Q100W"
#define Q100W_CLASS6 "W95T_Q100W6"
#define Q100W_CLASS7 "W95T_Q100W7"
#define Q100W_MOD_CLASS "W95T_Q100M"
#define Q100W_GLOBAL_CLASS "W95T_Q100G"
#define Q100W_UNREG_CLASS "W95T_Q100U"
#define Q100W_CHILD_ID 1234
#define Q100W_SETS 16

#ifndef GWW_HINSTANCE
#define GWW_HINSTANCE (-6)
#endif
#ifndef GWW_HWNDPARENT
#define GWW_HWNDPARENT (-8)
#endif
#ifndef GWW_ID
#define GWW_ID (-12)
#endif

/* Windows 95's, which the 1994 headers do not declare. */
__declspec(dllimport) LPARAM WINAPI SetMessageExtraInfo(LPARAM info);

typedef struct Q100WSet
{
    DWORD cb;
    long index;
    DWORD answer;
    DWORD error;
    BYTE bytes[8];
} Q100WSet;

typedef struct Q100WShare
{
    /* /q100wkid */
    HWND kid_window;
    DWORD kid_stage;
    DWORD kid_word;
    DWORD kid_word_error;
    DWORD kid_long;
    /* /q100wset */
    DWORD set_stage;
    DWORD set_count;
    Q100WSet sets[Q100W_SETS];
    /* /q100wbtn */
    DWORD btn_stage;
    DWORD btn_null;
    DWORD btn_null_error;
    DWORD btn_user;
    DWORD btn_user_error;
    DWORD btn_self;
    DWORD btn_self_error;
    DWORD btn_info;
    DWORD btn_made;
    DWORD btn_made_error;
    DWORD btn_edit;
} Q100WShare;

static HINSTANCE q100w_instance;
static char q100w_self[MAX_PATH];
static char q100w_bin[MAX_PATH];
static Q100WShare *q100w_share;
static HMODULE q100w_other;
static HWND q100w_main;

/* Which procedure made a window: the program's own (a) or its second (b). */
static WNDPROC q100w_proc_a;
static WNDPROC q100w_proc_b;

/* What GetMessageExtraInfo said inside a sent message. */
static LPARAM q100w_inside;
static DWORD q100w_sent;

/* ---- helpers ------------------------------------------------------------------------- */

static void *q100w_map(const char *name, DWORD size)
{
    HANDLE mapping = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, size, name);

    if (mapping == NULL) {
        return NULL;
    }
    return MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, 0);
}

static void q100w_paths(void)
{
    DWORD length = GetModuleFileNameA(NULL, q100w_self, MAX_PATH);
    DWORD last = 0;
    DWORD index;

    if (length == 0 || length >= MAX_PATH) {
        q100w_self[0] = '\0';
        length = 0;
    }
    for (index = 0; index < length; index++) {
        if (q100w_self[index] == '\\') {
            last = index;
        }
    }
    for (index = 0; index < last; index++) {
        q100w_bin[index] = q100w_self[index];
    }
    q100w_bin[last] = '\0';
}

static void q100w_pump(DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_ALLINPUT);
    }
}

static int q100w_wait(HANDLE object, DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;

    for (;;) {
        if (MsgWaitForMultipleObjects(1, &object, FALSE, 50, QS_ALLINPUT) == WAIT_OBJECT_0) {
            return 1;
        }
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            return 0;
        }
    }
}

static DWORD q100w_kid_end(PROCESS_INFORMATION *process, DWORD ms)
{
    DWORD code = 0xFFFFFFFFUL;

    if (process->hProcess == NULL) {
        return code;
    }
    if (!q100w_wait(process->hProcess, ms)) {
        TerminateProcess(process->hProcess, Q100W_CODE | 0xDE);
        WaitForSingleObject(process->hProcess, 2000);
    }
    GetExitCodeProcess(process->hProcess, &code);
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    process->hProcess = NULL;
    return code;
}

static void q100w_error(const char *key, DWORD error)
{
    if (error == Q100W_SENTINEL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

/* "11223344..." for @p count bytes. */
static void q100w_hex_bytes(const char *key, const BYTE *bytes, DWORD count)
{
    static const char digits[] = "0123456789ABCDEF";
    char text[24];
    DWORD index;

    for (index = 0; index < count && index < 11; index++) {
        text[2 * index] = digits[bytes[index] >> 4];
        text[2 * index + 1] = digits[bytes[index] & 15];
    }
    text[2 * index] = '\0';
    probe_str(key, text);
}

static LRESULT CALLBACK q100w_main_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_USER + 0x11) {
        q100w_inside = GetMessageExtraInfo();
        q100w_sent++;
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static LRESULT CALLBACK q100w_proc_one(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static LRESULT CALLBACK q100w_proc_two(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    return DefWindowProcA(window, message, wparam, lparam);
}

static ATOM q100w_class(const char *name, WNDPROC procedure, HINSTANCE instance, int extra,
                        UINT style)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.style = style;
    wc.lpfnWndProc = procedure;
    wc.cbWndExtra = extra;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = name;
    return RegisterClassA(&wc);
}

/* The extra bytes set to 11 22 33 ... through two longs that cover them. */
static void q100w_pattern(HWND window, DWORD cb)
{
    if (cb == 6) {
        SetWindowLongA(window, 0, 0x44332211L);
        SetWindowLongA(window, 2, 0x66554433L);
    } else {
        SetWindowLongA(window, 0, 0x44332211L);
        SetWindowLongA(window, 3, 0x77665544L);
    }
}

/* The extra bytes as they are, read through the same two longs. */
static void q100w_bytes(HWND window, DWORD cb, BYTE *bytes)
{
    DWORD first = (DWORD) GetWindowLongA(window, 0);
    DWORD second = (DWORD) GetWindowLongA(window, (int) cb - 4);
    DWORD index;

    for (index = 0; index < 4; index++) {
        bytes[index] = (BYTE) (first >> (8 * index));
    }
    for (index = 0; index < 4; index++) {
        bytes[cb - 4 + index] = (BYTE) (second >> (8 * index));
    }
}

/* ---- Q100WORD's phases --------------------------------------------------------------------- */

static void q100w_get_offsets(const char *tag, HWND window, DWORD cb)
{
    long index;
    WORD value;
    DWORD error;

    q100w_pattern(window, cb);
    for (index = -1; index <= (long) cb + 1; index++) {
        SetLastError(Q100W_SENTINEL);
        value = GetWindowWord(window, (int) index);
        error = GetLastError();
        probe_start(tag);
        probe_u32("cb", cb);
        probe_s32("i", index);
        probe_hex("g", (DWORD) value);
        q100w_error("e", error);
        probe_end();
    }
}

/* SetWindowWord where the word ends inside the extra bytes; the rest is copy T2's. */
static void q100w_set_offsets(const char *tag, HWND window, DWORD cb)
{
    long index;
    WORD answer;
    DWORD error;
    BYTE bytes[8];

    for (index = 0; index + 2 <= (long) cb; index++) {
        q100w_pattern(window, cb);
        SetLastError(Q100W_SENTINEL);
        answer = SetWindowWord(window, (int) index, (WORD) (0xA0A0 + index));
        error = GetLastError();
        q100w_bytes(window, cb, bytes);
        probe_start(tag);
        probe_u32("cb", cb);
        probe_s32("i", index);
        probe_hex("r", (DWORD) answer);
        q100w_error("e", error);
        q100w_hex_bytes("b", bytes, cb);
        probe_end();
    }
}

/* The word against the long's low and high words: 1, 2, or 0 for neither. */
static DWORD q100w_part(WORD word, DWORD value)
{
    if (word == LOWORD(value)) {
        return 1;
    }
    if (word == HIWORD(value)) {
        return 2;
    }
    return 0;
}

static void q100w_negative(const char *what, HWND window)
{
    static const long indices[] = {-2, -4, -6, -8, -10, -12, -16, -20, -21};
    DWORD index;
    WORD value;
    DWORD error;
    DWORD as_long;
    DWORD long_error;

    for (index = 0; index < sizeof(indices) / sizeof(indices[0]); index++) {
        SetLastError(Q100W_SENTINEL);
        value = GetWindowWord(window, (int) indices[index]);
        error = GetLastError();
        SetLastError(Q100W_SENTINEL);
        as_long = (DWORD) GetWindowLongA(window, (int) indices[index]);
        long_error = GetLastError();
        probe_start("neg");
        probe_str("w", what);
        probe_s32("i", indices[index]);
        probe_hex("g", (DWORD) value);
        q100w_error("e", error);
        probe_u32("part", q100w_part(value, as_long));
        q100w_error("le", long_error);
        probe_u32("lz", (DWORD) (as_long == 0));
        probe_end();
    }
}

/* Which window a word names, as its low word: the owner, the parent, the program's. */
static const char *q100w_word_names(WORD value, HWND owner, HWND parent)
{
    if (value == 0) {
        return "0";
    }
    if (owner != NULL && value == LOWORD((DWORD) owner)) {
        return "owner";
    }
    if (parent != NULL && value == LOWORD((DWORD) parent)) {
        return "parent";
    }
    return "other";
}

static void q100w_family(const char *what, HWND window, HWND owner, HWND parent)
{
    WORD hwndparent = GetWindowWord(window, GWW_HWNDPARENT);
    WORD id = GetWindowWord(window, GWW_ID);
    WORD instance = GetWindowWord(window, GWW_HINSTANCE);
    DWORD long_parent = (DWORD) GetWindowLongA(window, GWL_HWNDPARENT);
    DWORD long_id = (DWORD) GetWindowLongA(window, GWL_ID);
    DWORD long_instance = (DWORD) GetWindowLongA(window, GWL_HINSTANCE);

    probe_start("fam");
    probe_str("w", what);
    probe_str("p", q100w_word_names(hwndparent, owner, parent));
    probe_str("lp", q100w_word_names(LOWORD(long_parent), owner, parent));
    probe_u32("id", (DWORD) id);
    probe_u32("idp", q100w_part(id, long_id));
    probe_hex("inst", (DWORD) instance);
    probe_u32("ip", q100w_part(instance, long_instance));
    probe_u32("li", (DWORD) (long_instance == (DWORD) q100w_instance));
    probe_end();
}

static void q100w_phase_words(void)
{
    HWND six;
    HWND seven;
    HWND owned;
    HWND child;
    WORD answer;
    DWORD error;

    probe_phase("words");
    six = CreateWindowExA(0, Q100W_CLASS6, "w6", WS_OVERLAPPED, 0, 0, 100, 80, NULL, NULL,
                          q100w_instance, NULL);
    seven = CreateWindowExA(0, Q100W_CLASS7, "w7", WS_OVERLAPPED, 0, 0, 100, 80, NULL, NULL,
                            q100w_instance, NULL);
    owned = CreateWindowExA(0, Q100W_CLASS6, "wo", WS_POPUP, 0, 0, 100, 80, q100w_main, NULL,
                            q100w_instance, NULL);
    child = CreateWindowExA(0, Q100W_CLASS6, "wc", WS_CHILD, 0, 0, 40, 20, q100w_main,
                            (HMENU) Q100W_CHILD_ID, q100w_instance, NULL);
    probe_start("words");
    probe_set("w6", six);
    probe_set("w7", seven);
    probe_set("wo", owned);
    probe_set("wc", child);
    probe_end();
    if (six == NULL || seven == NULL || owned == NULL || child == NULL) {
        return;
    }
    q100w_get_offsets("get", six, 6);
    q100w_get_offsets("get", seven, 7);
    q100w_set_offsets("set", six, 6);
    q100w_set_offsets("set", seven, 7);
    q100w_negative("w6", six);
    q100w_negative("wo", owned);
    q100w_negative("wc", child);
    q100w_family("w6", six, NULL, NULL);
    q100w_family("wo", owned, q100w_main, NULL);
    q100w_family("wc", child, NULL, q100w_main);

    /* GWW_ID set on a child: the answer, and the identifier as GetDlgCtrlID reads it after. */
    SetLastError(Q100W_SENTINEL);
    answer = SetWindowWord(child, GWW_ID, 4321);
    error = GetLastError();
    probe_start("setid");
    probe_u32("r", (DWORD) answer);
    q100w_error("e", error);
    probe_u32("now", (DWORD) GetDlgCtrlID(child));
    probe_u32("word", (DWORD) GetWindowWord(child, GWW_ID));
    probe_end();

    DestroyWindow(child);
    DestroyWindow(owned);
    DestroyWindow(seven);
    DestroyWindow(six);
}

static void q100w_phase_kid(void)
{
    PROCESS_INFORMATION process;
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, Q100W_READY_NAME);
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, Q100W_GO_NAME);
    HWND window;
    long index;
    WORD value;
    DWORD error;
    WORD answer;
    DWORD code;
    int up;

    probe_phase("kid");
    probe_zero(q100w_share, sizeof(*q100w_share));
    if (ready == NULL || go == NULL || !probe_spawn_self(Q100W_KID, &process)) {
        probe_start("kid");
        probe_str("spawn", "failed");
        probe_end();
        return;
    }
    up = q100w_wait(ready, 8000);
    window = q100w_share->kid_window;
    probe_start("kid");
    probe_u32("up", (DWORD) up);
    probe_set("w", window);
    probe_u32("live", (DWORD) (window != NULL && IsWindow(window)));
    probe_end();
    if (up && window != NULL) {
        for (index = 0; index <= 4; index++) {
            SetLastError(Q100W_SENTINEL);
            value = GetWindowWord(window, (int) index);
            error = GetLastError();
            probe_start("kget");
            probe_s32("i", index);
            probe_hex("g", (DWORD) value);
            q100w_error("e", error);
            probe_end();
        }
        value = GetWindowWord(window, GWW_ID);
        probe_start("kneg");
        probe_u32("id", (DWORD) value);
        probe_hex("inst", (DWORD) GetWindowWord(window, GWW_HINSTANCE));
        probe_hex("par", (DWORD) GetWindowWord(window, GWW_HWNDPARENT));
        probe_end();
        SetLastError(Q100W_SENTINEL);
        answer = SetWindowWord(window, 2, 0xBEEF);
        error = GetLastError();
        probe_start("kset");
        probe_hex("r", (DWORD) answer);
        q100w_error("e", error);
        probe_hex("here", (DWORD) GetWindowWord(window, 2));
        probe_end();
    }
    SetEvent(go);
    code = q100w_kid_end(&process, 6000);
    probe_start("kidend");
    probe_hex("code", code);
    probe_u32("stage", q100w_share->kid_stage);
    probe_hex("there", q100w_share->kid_word);
    q100w_error("te", q100w_share->kid_word_error);
    probe_hex("long", q100w_share->kid_long);
    probe_end();
    CloseHandle(ready);
    CloseHandle(go);
}

/* The procedure a window was made with: the first, the second, or neither. */
static const char *q100w_proc_name(HWND window)
{
    WNDPROC procedure;

    if (window == NULL) {
        return "-";
    }
    procedure = (WNDPROC) GetWindowLongA(window, GWL_WNDPROC);
    if (procedure == q100w_proc_a) {
        return "a";
    }
    if (procedure == q100w_proc_b) {
        return "b";
    }
    return "other";
}

static void q100w_make_line(const char *what, const char *name, HINSTANCE instance)
{
    HWND window;
    DWORD error;

    SetLastError(Q100W_SENTINEL);
    window = CreateWindowExA(0, name, "m", WS_POPUP, 0, 0, 40, 30, NULL, NULL, instance, NULL);
    error = GetLastError();
    probe_start("make");
    probe_str("c", what);
    probe_set("h", window);
    q100w_error("e", error);
    probe_str("proc", q100w_proc_name(window));
    probe_end();
    if (window != NULL) {
        DestroyWindow(window);
    }
}

static void q100w_info_line(const char *what, const char *name, HINSTANCE instance)
{
    WNDCLASSA wc;
    BOOL found;
    DWORD error;
    const char *procedure = "-";

    probe_zero(&wc, sizeof(wc));
    SetLastError(Q100W_SENTINEL);
    found = GetClassInfoA(instance, name, &wc);
    error = GetLastError();
    if (found) {
        procedure = wc.lpfnWndProc == q100w_proc_a   ? "a"
                    : wc.lpfnWndProc == q100w_proc_b ? "b"
                                                     : "other";
    }
    probe_start("info");
    probe_str("c", what);
    probe_u32("r", (DWORD) found);
    q100w_error("e", error);
    probe_str("proc", procedure);
    probe_u32("ci", (DWORD) (found && wc.hInstance == q100w_instance));
    probe_u32("co", (DWORD) (found && wc.hInstance == (HINSTANCE) q100w_other));
    probe_end();
}

static void q100w_register_line(const char *what, ATOM atom, DWORD error)
{
    probe_start("reg");
    probe_str("c", what);
    probe_u32("r", (DWORD) (atom != 0));
    q100w_error("e", error);
    probe_end();
}

static void q100w_unregister_line(const char *what, LPCSTR name, HINSTANCE instance)
{
    BOOL answer;
    DWORD error;

    SetLastError(Q100W_SENTINEL);
    answer = UnregisterClassA(name, instance);
    error = GetLastError();
    probe_start("unreg");
    probe_str("c", what);
    probe_u32("r", (DWORD) answer);
    q100w_error("e", error);
    probe_end();
}

/* Whatever a case left of the class goes, quietly, so each case starts from none. */
static void q100w_clean(const char *name)
{
    UnregisterClassA(name, q100w_instance);
    if (q100w_other != NULL) {
        UnregisterClassA(name, (HINSTANCE) q100w_other);
    }
}

static void q100w_phase_classes(void)
{
    HINSTANCE other = (HINSTANCE) q100w_other;
    ATOM atom;
    DWORD error;

    probe_phase("classes");
    q100w_proc_a = q100w_proc_one;
    q100w_proc_b = q100w_proc_two;

    /* A local class of the program's, asked for by other instances. */
    SetLastError(Q100W_SENTINEL);
    atom = q100w_class(Q100W_MOD_CLASS, q100w_proc_one, q100w_instance, 0, 0);
    q100w_register_line("m_exe", atom, GetLastError());
    q100w_make_line("m_by_exe", Q100W_MOD_CLASS, q100w_instance);
    q100w_make_line("m_by_dll", Q100W_MOD_CLASS, other);
    q100w_make_line("m_by_null", Q100W_MOD_CLASS, NULL);
    q100w_info_line("m_exe", Q100W_MOD_CLASS, q100w_instance);
    q100w_info_line("m_dll", Q100W_MOD_CLASS, other);
    q100w_info_line("m_null", Q100W_MOD_CLASS, NULL);

    /* The same name again for the program, then for the DLL. */
    SetLastError(Q100W_SENTINEL);
    atom = q100w_class(Q100W_MOD_CLASS, q100w_proc_two, q100w_instance, 0, 0);
    q100w_register_line("m_exe_again", atom, GetLastError());
    SetLastError(Q100W_SENTINEL);
    atom = q100w_class(Q100W_MOD_CLASS, q100w_proc_two, other, 0, 0);
    error = GetLastError();
    q100w_register_line("m_dll", atom, error);
    q100w_make_line("mm_by_exe", Q100W_MOD_CLASS, q100w_instance);
    q100w_make_line("mm_by_dll", Q100W_MOD_CLASS, other);
    q100w_make_line("mm_by_null", Q100W_MOD_CLASS, NULL);
    q100w_info_line("mm_exe", Q100W_MOD_CLASS, q100w_instance);
    q100w_info_line("mm_dll", Q100W_MOD_CLASS, other);
    q100w_unregister_line("mm_exe", Q100W_MOD_CLASS, q100w_instance);
    q100w_make_line("md_by_exe", Q100W_MOD_CLASS, q100w_instance);
    q100w_make_line("md_by_dll", Q100W_MOD_CLASS, other);
    q100w_unregister_line("mm_dll", Q100W_MOD_CLASS, other);
    q100w_clean(Q100W_MOD_CLASS);

    /* A global class of the program's and a local one of the DLL's, of one name. */
    SetLastError(Q100W_SENTINEL);
    atom = q100w_class(Q100W_GLOBAL_CLASS, q100w_proc_one, q100w_instance, 0, CS_GLOBALCLASS);
    q100w_register_line("g_exe", atom, GetLastError());
    SetLastError(Q100W_SENTINEL);
    atom = q100w_class(Q100W_GLOBAL_CLASS, q100w_proc_two, other, 0, 0);
    q100w_register_line("gl_dll", atom, GetLastError());
    q100w_make_line("g_by_exe", Q100W_GLOBAL_CLASS, q100w_instance);
    q100w_make_line("g_by_dll", Q100W_GLOBAL_CLASS, other);
    q100w_make_line("g_by_null", Q100W_GLOBAL_CLASS, NULL);
    q100w_info_line("g_null", Q100W_GLOBAL_CLASS, NULL);
    q100w_unregister_line("gl_dll", Q100W_GLOBAL_CLASS, other);
    q100w_make_line("gx_by_dll", Q100W_GLOBAL_CLASS, other);
    q100w_unregister_line("g_exe", Q100W_GLOBAL_CLASS, q100w_instance);
    q100w_clean(Q100W_GLOBAL_CLASS);
}

static void q100w_phase_unregister(void)
{
    HINSTANCE other = (HINSTANCE) q100w_other;
    HWND window;
    ATOM atom;

    probe_phase("unreg");
    /* With a window of the class left, then without, then twice. */
    SetLastError(Q100W_SENTINEL);
    atom = q100w_class(Q100W_UNREG_CLASS, q100w_proc_one, q100w_instance, 0, 0);
    q100w_register_line("u_left", atom, GetLastError());
    window = CreateWindowExA(0, Q100W_UNREG_CLASS, "u", WS_POPUP, 0, 0, 40, 30, NULL, NULL,
                             q100w_instance, NULL);
    q100w_unregister_line("u_left", Q100W_UNREG_CLASS, q100w_instance);
    probe_start("left");
    probe_u32("alive", (DWORD) (window != NULL && IsWindow(window)));
    probe_str("proc", q100w_proc_name(window));
    probe_end();
    if (window != NULL) {
        DestroyWindow(window);
    }
    q100w_unregister_line("u_gone", Q100W_UNREG_CLASS, q100w_instance);
    q100w_unregister_line("u_twice", Q100W_UNREG_CLASS, q100w_instance);
    q100w_clean(Q100W_UNREG_CLASS);

    /* By atom. */
    SetLastError(Q100W_SENTINEL);
    atom = q100w_class(Q100W_UNREG_CLASS, q100w_proc_one, q100w_instance, 0, 0);
    q100w_register_line("u_atom", atom, GetLastError());
    q100w_unregister_line("u_atom", (LPCSTR) MAKEINTATOM(atom), q100w_instance);
    q100w_info_line("u_atom", Q100W_UNREG_CLASS, q100w_instance);
    q100w_clean(Q100W_UNREG_CLASS);

    /* With another module's instance and with none, then its own. */
    SetLastError(Q100W_SENTINEL);
    atom = q100w_class(Q100W_UNREG_CLASS, q100w_proc_one, q100w_instance, 0, 0);
    q100w_register_line("u_mod", atom, GetLastError());
    q100w_unregister_line("u_by_dll", Q100W_UNREG_CLASS, other);
    q100w_unregister_line("u_by_null", Q100W_UNREG_CLASS, NULL);
    q100w_unregister_line("u_by_exe", Q100W_UNREG_CLASS, q100w_instance);
    q100w_clean(Q100W_UNREG_CLASS);

    /* A global class, by another module's instance, by none, by its own. */
    SetLastError(Q100W_SENTINEL);
    atom = q100w_class(Q100W_UNREG_CLASS, q100w_proc_one, q100w_instance, 0, CS_GLOBALCLASS);
    q100w_register_line("u_glob", atom, GetLastError());
    q100w_unregister_line("ug_by_dll", Q100W_UNREG_CLASS, other);
    q100w_unregister_line("ug_by_null", Q100W_UNREG_CLASS, NULL);
    q100w_unregister_line("ug_by_exe", Q100W_UNREG_CLASS, q100w_instance);
    q100w_clean(Q100W_UNREG_CLASS);

    /* The DLL's own class, by the program's instance, then by its own. */
    SetLastError(Q100W_SENTINEL);
    atom = q100w_class(Q100W_UNREG_CLASS, q100w_proc_two, other, 0, 0);
    q100w_register_line("u_dll", atom, GetLastError());
    q100w_unregister_line("ud_by_exe", Q100W_UNREG_CLASS, q100w_instance);
    q100w_unregister_line("ud_by_dll", Q100W_UNREG_CLASS, other);
    q100w_clean(Q100W_UNREG_CLASS);
    q100w_unregister_line("u_none", "W95T_Q100Z", q100w_instance);
}

static void q100w_extra_line(const char *what, UINT message, WPARAM wparam, LPARAM extra)
{
    probe_start("xi");
    probe_str("c", what);
    if (message != 0) {
        probe_hex("m", message);
        probe_hex("w", (DWORD) wparam);
    }
    probe_hex("x", (DWORD) extra);
    probe_end();
}

/* Takes every message for @p ms, writing what GetMessageExtraInfo says after each. */
static void q100w_take_input(const char *what, DWORD ms)
{
    DWORD start = GetTickCount();
    MSG message;
    LPARAM extra;
    DWORD seen = 0;

    for (;;) {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            extra = GetMessageExtraInfo();
            if ((message.message >= WM_KEYFIRST && message.message <= WM_KEYLAST) ||
                message.message == WM_MOUSEMOVE || message.message == WM_USER + 0x10) {
                q100w_extra_line(what, message.message, message.wParam, extra);
                seen++;
            }
            DispatchMessageA(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        MsgWaitForMultipleObjects(0, NULL, FALSE, 10, QS_ALLINPUT);
    }
    probe_start("xn");
    probe_str("c", what);
    probe_u32("n", seen);
    probe_end();
}

static void q100w_key(BYTE vk, DWORD flags, DWORD extra)
{
    keybd_event(vk, (BYTE) MapVirtualKeyA(vk, 0), flags, extra);
}

static void q100w_phase_extra(void)
{
    LPARAM old;
    LPARAM now;
    RECT rect;
    MSG message;
    DWORD x;
    DWORD y;
    int front;

    probe_phase("extra");
    /* The pointer away from the window, so that no move comes but the one sent. */
    probe_in_park();
    ShowWindow(q100w_main, SW_SHOW);
    SetForegroundWindow(q100w_main);
    SetFocus(q100w_main);
    q100w_pump(150);

    old = SetMessageExtraInfo(0x11111111L);
    now = GetMessageExtraInfo();
    probe_start("xset");
    probe_hex("old", (DWORD) old);
    probe_hex("now", (DWORD) now);
    probe_end();

    PostMessageA(q100w_main, WM_USER + 0x10, 0, 0);
    q100w_take_input("posted", 100);
    q100w_extra_line("after_post", 0, 0, GetMessageExtraInfo());

    SetMessageExtraInfo(0x22222222L);
    q100w_sent = 0;
    SendMessageA(q100w_main, WM_USER + 0x11, 0, 0);
    probe_start("xsent");
    probe_u32("n", q100w_sent);
    probe_hex("in", (DWORD) q100w_inside);
    probe_hex("after", (DWORD) GetMessageExtraInfo());
    probe_end();

    SetMessageExtraInfo(0x33333333L);
    front = probe_in_front();
    probe_start("xfront");
    probe_u32("ours", (DWORD) front);
    probe_end();
    if (front) {
        q100w_key('Q', 0, 0x0000ABC1UL);
        q100w_key('Q', KEYEVENTF_KEYUP, 0x0000ABC2UL);
    }
    q100w_take_input("keys", 300);
    q100w_extra_line("after_keys", 0, 0, GetMessageExtraInfo());

    GetWindowRect(q100w_main, &rect);
    x = ((DWORD) ((rect.left + rect.right) / 2) * 65536 + 32768) / 640;
    y = ((DWORD) ((rect.top + rect.bottom) / 2 + 10) * 65536 + 32768) / 480;
    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, x, y, 0, 0x0000ABC3UL);
    q100w_take_input("move", 300);
    q100w_extra_line("after_move", 0, 0, GetMessageExtraInfo());

    PostMessageA(q100w_main, WM_USER + 0x10, 1, 0);
    q100w_take_input("posted2", 100);

    /* A key looked at and left, then taken. */
    SetMessageExtraInfo(0x44444444L);
    if (probe_in_front()) {
        q100w_key('Q', 0, 0x0000ABC4UL);
        q100w_key('Q', KEYEVENTF_KEYUP, 0x0000ABC5UL);
    }
    Sleep(100);
    probe_zero(&message, sizeof(message));
    PeekMessageA(&message, NULL, WM_KEYFIRST, WM_KEYLAST, PM_NOREMOVE);
    q100w_extra_line("peek", message.message, message.wParam, GetMessageExtraInfo());
    q100w_take_input("taken", 300);
    probe_in_park();
    q100w_pump(100);
}

static void q100w_run_word(void)
{
    char path[MAX_PATH + 16];

    lstrcpyA(path, q100w_bin);
    lstrcatA(path, "\\");
    lstrcatA(path, Q100W_DLL);
    q100w_other = LoadLibraryA(path);
    probe_start("mod");
    probe_set("other", q100w_other);
    probe_end();
    q100w_main = CreateWindowExA(0, Q100W_CLASS, "Q100 word", WS_OVERLAPPEDWINDOW, 40, 40, 260, 180,
                                 NULL, NULL, q100w_instance, NULL);
    probe_check(q100w_main != NULL, "main window");
    if (q100w_main == NULL) {
        return;
    }
    probe_name_window(q100w_main, "m");
    q100w_phase_words();
    q100w_phase_kid();
    if (q100w_other != NULL) {
        q100w_phase_classes();
        q100w_phase_unregister();
    }
    q100w_phase_extra();
    DestroyWindow(q100w_main);
    q100w_pump(100);
    if (q100w_other != NULL) {
        FreeLibrary(q100w_other);
    }
}

/* ---- Q100WRDX: bad input, each in a child ----------------------------------------------- */

static void q100w_run_risky(void)
{
    PROCESS_INFORMATION process;
    DWORD code;
    DWORD index;
    const Q100WSet *set;
    WNDCLASSA wc;
    BOOL info;
    HWND button;
    DWORD error;

    probe_zero(q100w_share, sizeof(*q100w_share));
    probe_phase("wset");
    code = 0xFFFFFFFFUL;
    if (probe_spawn_self(Q100W_SET, &process)) {
        code = q100w_kid_end(&process, 8000);
    }
    probe_start("wset");
    probe_hex("code", code);
    probe_u32("stage", q100w_share->set_stage);
    probe_u32("n", q100w_share->set_count);
    probe_end();
    for (index = 0; index < q100w_share->set_count && index < Q100W_SETS; index++) {
        set = &q100w_share->sets[index];
        probe_start("xset");
        probe_u32("cb", set->cb);
        probe_s32("i", set->index);
        probe_hex("r", set->answer);
        q100w_error("e", set->error);
        q100w_hex_bytes("b", set->bytes, set->cb);
        probe_end();
    }

    probe_phase("button");
    code = 0xFFFFFFFFUL;
    if (probe_spawn_self(Q100W_BUTTON, &process)) {
        code = q100w_kid_end(&process, 8000);
    }
    probe_start("bkid");
    probe_hex("code", code);
    probe_u32("stage", q100w_share->btn_stage);
    probe_end();
    probe_start("bun");
    probe_u32("null", q100w_share->btn_null);
    q100w_error("ne", q100w_share->btn_null_error);
    probe_u32("user", q100w_share->btn_user);
    q100w_error("ue", q100w_share->btn_user_error);
    probe_u32("self", q100w_share->btn_self);
    q100w_error("se", q100w_share->btn_self_error);
    probe_end();
    probe_start("bthere");
    probe_u32("info", q100w_share->btn_info);
    probe_u32("made", q100w_share->btn_made);
    q100w_error("me", q100w_share->btn_made_error);
    probe_u32("edit", q100w_share->btn_edit);
    probe_end();

    /* And in this process, afterwards: is BUTTON gone for everyone? */
    probe_zero(&wc, sizeof(wc));
    info = GetClassInfoA(NULL, "BUTTON", &wc);
    SetLastError(Q100W_SENTINEL);
    button = CreateWindowExA(0, "BUTTON", "b", WS_POPUP | BS_PUSHBUTTON, 0, 0, 40, 20, NULL, NULL,
                             q100w_instance, NULL);
    error = GetLastError();
    probe_start("bhere");
    probe_u32("info", (DWORD) info);
    probe_u32("made", (DWORD) (button != NULL));
    q100w_error("me", error);
    probe_end();
    if (button != NULL) {
        DestroyWindow(button);
    }
}

static void q100w_set_kid(void)
{
    static const long tail[] = {-1, 0, 1};
    HWND windows[2];
    DWORD cbs[2];
    DWORD which;
    DWORD index;
    Q100WSet *set;
    long offset;

    q100w_share = (Q100WShare *) q100w_map(Q100W_SHARE_NAME, Q100W_SHARE_SIZE);
    if (q100w_share == NULL) {
        ExitProcess(Q100W_CODE | 0x10);
    }
    q100w_share->set_stage = 1;
    cbs[0] = 6;
    cbs[1] = 7;
    windows[0] = CreateWindowExA(0, Q100W_CLASS6, "s6", WS_OVERLAPPED, 0, 0, 100, 80, NULL, NULL,
                                 q100w_instance, NULL);
    windows[1] = CreateWindowExA(0, Q100W_CLASS7, "s7", WS_OVERLAPPED, 0, 0, 100, 80, NULL, NULL,
                                 q100w_instance, NULL);
    q100w_share->set_stage = 2;
    for (which = 0; which < 2; which++) {
        if (windows[which] == NULL) {
            continue;
        }
        /* The last byte, the end and one past it: a word that does not fit. */
        for (index = 0; index < sizeof(tail) / sizeof(tail[0]); index++) {
            offset = (long) cbs[which] + tail[index];
            if (q100w_share->set_count >= Q100W_SETS) {
                break;
            }
            set = &q100w_share->sets[q100w_share->set_count];
            set->cb = cbs[which];
            set->index = offset;
            q100w_pattern(windows[which], cbs[which]);
            SetLastError(Q100W_SENTINEL);
            set->answer = (DWORD) SetWindowWord(windows[which], (int) offset, 0xA5A5);
            set->error = GetLastError();
            q100w_bytes(windows[which], cbs[which], set->bytes);
            q100w_share->set_count++;
        }
    }
    q100w_share->set_stage = 3;
    if (windows[1] != NULL) {
        DestroyWindow(windows[1]);
    }
    if (windows[0] != NULL) {
        DestroyWindow(windows[0]);
    }
    q100w_share->set_stage = 4;
    ExitProcess(Q100W_CODE | 0x01);
}

static void q100w_button_kid(void)
{
    WNDCLASSA wc;
    HWND window;
    HMODULE user = GetModuleHandleA("USER32.DLL");

    q100w_share = (Q100WShare *) q100w_map(Q100W_SHARE_NAME, Q100W_SHARE_SIZE);
    if (q100w_share == NULL) {
        ExitProcess(Q100W_CODE | 0x20);
    }
    q100w_share->btn_stage = 1;
    SetLastError(Q100W_SENTINEL);
    q100w_share->btn_self = (DWORD) UnregisterClassA("BUTTON", q100w_instance);
    q100w_share->btn_self_error = GetLastError();
    q100w_share->btn_stage = 2;
    SetLastError(Q100W_SENTINEL);
    q100w_share->btn_null = (DWORD) UnregisterClassA("BUTTON", NULL);
    q100w_share->btn_null_error = GetLastError();
    q100w_share->btn_stage = 3;
    SetLastError(Q100W_SENTINEL);
    q100w_share->btn_user = (DWORD) UnregisterClassA("BUTTON", (HINSTANCE) user);
    q100w_share->btn_user_error = GetLastError();
    q100w_share->btn_stage = 4;
    probe_zero(&wc, sizeof(wc));
    q100w_share->btn_info = (DWORD) GetClassInfoA(NULL, "BUTTON", &wc);
    SetLastError(Q100W_SENTINEL);
    window = CreateWindowExA(0, "BUTTON", "b", WS_POPUP | BS_PUSHBUTTON, 0, 0, 40, 20, NULL, NULL,
                             q100w_instance, NULL);
    q100w_share->btn_made_error = GetLastError();
    q100w_share->btn_made = (DWORD) (window != NULL);
    if (window != NULL) {
        DestroyWindow(window);
    }
    q100w_share->btn_edit = (DWORD) GetClassInfoA(NULL, "EDIT", &wc);
    q100w_share->btn_stage = 5;
    ExitProcess(Q100W_CODE | 0x02);
}

/* ---- the other process's window -------------------------------------------------------- */

static void q100w_window_kid(void)
{
    HANDLE ready = CreateEventA(NULL, TRUE, FALSE, Q100W_READY_NAME);
    HANDLE go = CreateEventA(NULL, TRUE, FALSE, Q100W_GO_NAME);
    HWND window;

    q100w_share = (Q100WShare *) q100w_map(Q100W_SHARE_NAME, Q100W_SHARE_SIZE);
    if (q100w_share == NULL || ready == NULL || go == NULL) {
        ExitProcess(Q100W_CODE | 0x30);
    }
    q100w_share->kid_stage = 1;
    window = CreateWindowExA(0, Q100W_CLASS6, "k6", WS_OVERLAPPED, 0, 0, 100, 80, NULL, (HMENU) 0,
                             q100w_instance, NULL);
    if (window != NULL) {
        q100w_pattern(window, 6);
    }
    q100w_share->kid_window = window;
    q100w_share->kid_stage = 2;
    SetEvent(ready);
    q100w_wait(go, 10000);
    if (window != NULL) {
        SetLastError(Q100W_SENTINEL);
        q100w_share->kid_word = (DWORD) GetWindowWord(window, 2);
        q100w_share->kid_word_error = GetLastError();
        q100w_share->kid_long = (DWORD) GetWindowLongA(window, 0);
        DestroyWindow(window);
    }
    q100w_share->kid_stage = 3;
    q100w_pump(50);
    ExitProcess(Q100W_CODE | 0x03);
}

/* ---- the entry ------------------------------------------------------------------------ */

static void q100w_register_all(void)
{
    q100w_class(Q100W_CLASS, q100w_main_proc, q100w_instance, 0, 0);
    q100w_class(Q100W_CLASS6, q100w_proc_one, q100w_instance, 6, 0);
    q100w_class(Q100W_CLASS7, q100w_proc_one, q100w_instance, 7, 0);
}

void w95t_entry(void)
{
    char depth[8];
    int risky;
    const char *id;

    probe_no_fault_box();
    q100w_instance = GetModuleHandleA(NULL);
    q100w_paths();
    q100w_register_all();
    if (probe_has_argument(Q100W_KID)) {
        q100w_window_kid();
    }
    if (probe_has_argument(Q100W_SET)) {
        q100w_set_kid();
    }
    if (probe_has_argument(Q100W_BUTTON)) {
        q100w_button_kid();
    }
    probe_zero(depth, sizeof(depth));
    if (GetEnvironmentVariableA(Q100W_DEPTH, depth, sizeof(depth)) != 0) {
        ExitProcess(Q100W_CODE | 0xEE);
    }
    SetEnvironmentVariableA(Q100W_DEPTH, "1");
    /* "/wordx" holds "/word": asked first. */
    risky = probe_has_argument("/wordx");
    id = risky ? Q100W_X_ID : Q100W_ID;
    probe_begin(id);
    probe_in_init(id);
    probe_env("start");
    q100w_share = (Q100WShare *) q100w_map(Q100W_SHARE_NAME, Q100W_SHARE_SIZE);
    probe_check(q100w_share != NULL, "shared block");
    if (q100w_share != NULL) {
        if (risky) {
            q100w_run_risky();
        } else {
            q100w_run_word();
        }
    }
    probe_env("end");
    probe_finish();
}
