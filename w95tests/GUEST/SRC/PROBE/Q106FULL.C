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
 * DirectDraw's exclusive mode: the screen at 800x600x16 and back. A popup
 * window of its own, whose messages are traced as Q105SWCH traces them. It
 * changes the screen, so it runs last but one, on a throwaway copy. One
 * entry, Q106FULL:
 *
 *   - exclusive: SetCooperativeLevel with DDSCL_NORMAL, then DDSCL_EXCLUSIVE
 *     alone, DDSCL_FULLSCREEN alone and both; a second object asking for
 *     exclusive mode while the first holds it;
 *   - mode: SetDisplayMode(800, 600, 16), IDirectDraw2's five-argument form
 *     at 640x480x16, a size no card lists, 24 bits at 800x600, and
 *     800x600x16 again; GetDisplayMode after each;
 *   - chain: a flip chain of one back buffer with the caps 0x2218: the
 *     front's description, GetAttachedSurface for the back buffer, the flip
 *     and the front buffer, each buffer's memory (told apart by a word
 *     written into each), Flip with DDFLIP_WAIT, Flip to the back buffer by
 *     name, Flip on the back buffer, Flip without DDFLIP_WAIT three times, a
 *     colour fill onto the front; then a chain of two back buffers and the
 *     order its memory turns in;
 *   - lost: a mode change with a chain and a system-memory surface alive:
 *     IsLost, Blt, Lock and Restore on each, and the chain made again;
 *   - back: SetCooperativeLevel(NULL, DDSCL_NORMAL), RestoreDisplayMode and
 *     Release; then a second object in exclusive mode at 800x600x16,
 *     released with no RestoreDisplayMode.
 *
 * After each call that can change the screen: the messages sent during it
 * and for 600 ms after, then the screen (GetDeviceCaps and the metrics), the
 * foreground and active windows, and the window's rectangle, styles and
 * place in the z-order. Nothing is printed while a surface is locked. The
 * screen ends at the mode it started in.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "PROBEMS.H"

#include "Q106DX.H"

#define Q106F_ID "Q106FULL"
#define Q106F_MARKER 0x51065106UL
#define Q106F_PUMP_CAP 400
#define Q106F_SETTLE_MS 600UL
#define Q106F_WM_SYSTIMER 0x0118
#define Q106F_CHAIN                                                                              \
    (Q106_DDSCAPS_PRIMARYSURFACE | Q106_DDSCAPS_FLIP | Q106_DDSCAPS_COMPLEX |                    \
     Q106_DDSCAPS_3DDEVICE)
#define Q106F_EXCLUSIVE (Q106_DDSCL_FULLSCREEN | Q106_DDSCL_EXCLUSIVE)

typedef LONG(WINAPI *Q106FChange)(void *devmode, DWORD flags);

static HINSTANCE q106f_instance;
static HMODULE q106f_dll;
static Q106DDCreate q106f_create;
static Q106FChange q106f_change;
static void *q106f_dd;
static void *q106f_dd2;
static HWND q106f_window;
static DWORD q106f_desc[32];
static DWORD q106f_fx[Q106_FX_DWORDS];
static DWORD q106f_width;
static DWORD q106f_height;
static DWORD q106f_bits;

static void q106f_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static LRESULT CALLBACK q106f_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = probe_quiet == 0 && message != WM_TIMER && message != Q106F_WM_SYSTIMER;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    result = DefWindowProcA(window, message, wparam, lparam);
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

/* Messages for this thread's windows for @p ms, traced as 'P' and dispatched. */
static void q106f_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();
    DWORD count = 0;

    for (;;) {
        while (count < Q106F_PUMP_CAP && PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            count++;
            if (probe_quiet == 0 && message.message != WM_TIMER &&
                message.message != Q106F_WM_SYSTIMER) {
                probe_trace_x('P', message.hwnd, message.message, message.wParam,
                              message.lParam);
            }
            TranslateMessage(&message);
            probe_ms_dispatch(&message);
        }
        if (GetTickCount() - start >= ms) {
            break;
        }
        Sleep(10);
    }
    probe_start("pumped");
    probe_u32("n", count);
    probe_end();
}

static void q106f_state(const char *when)
{
    HDC screen = GetDC(NULL);
    RECT rect;

    probe_start("state");
    probe_str("at", when);
    probe_s32("hres", GetDeviceCaps(screen, HORZRES));
    probe_s32("vres", GetDeviceCaps(screen, VERTRES));
    probe_s32("bpp", GetDeviceCaps(screen, BITSPIXEL));
    probe_s32("cx", GetSystemMetrics(SM_CXSCREEN));
    probe_s32("cy", GetSystemMetrics(SM_CYSCREEN));
    probe_window("fg", GetForegroundWindow());
    probe_window("act", GetActiveWindow());
    probe_end();
    ReleaseDC(NULL, screen);
    probe_zero(&rect, sizeof(rect));
    GetWindowRect(q106f_window, &rect);
    probe_start("win");
    probe_str("at", when);
    probe_rect("r", &rect);
    probe_hex("st", (DWORD) GetWindowLongA(q106f_window, GWL_STYLE));
    probe_hex("ex", (DWORD) GetWindowLongA(q106f_window, GWL_EXSTYLE));
    probe_u32("vis", (DWORD) IsWindowVisible(q106f_window));
    probe_window("above", GetWindow(q106f_window, GW_HWNDPREV));
    probe_end();
}

static void q106f_mode(const char *when, void *dd)
{
    long answer;

    probe_zero(q106f_desc, sizeof(q106f_desc));
    q106f_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    answer = Q106_CALL1(dd, Q106_DD_GETDISPLAYMODE, q106f_desc);
    probe_start("gdm");
    probe_str("at", when);
    probe_hex("r", (DWORD) answer);
    probe_u32("w", q106f_desc[Q106_SD_WIDTH]);
    probe_u32("h", q106f_desc[Q106_SD_HEIGHT]);
    probe_s32("pi", (long) q106f_desc[Q106_SD_PITCH]);
    probe_u32("bits", q106f_desc[Q106_SD_PF + Q106_PF_BITS]);
    probe_u32("rr", q106f_desc[Q106_SD_REFRESH]);
    probe_hex("rm", q106f_desc[Q106_SD_PF + Q106_PF_R]);
    probe_hex("gm", q106f_desc[Q106_SD_PF + Q106_PF_G]);
    probe_end();
}

static void q106f_do(const char *name)
{
    probe_start("do");
    probe_str("c", name);
    probe_end();
}

static void q106f_ret(const char *name, long answer, DWORD start)
{
    probe_start("ret");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_u32("ms", (GetTickCount() - start) / 100 * 100);
    probe_end();
}

static void q106f_answer(const char *tag, const char *name, long answer)
{
    probe_start(tag);
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_end();
}

static long q106f_level(const char *name, void *dd, HWND window, DWORD flags)
{
    DWORD start;
    long answer;

    q106f_do(name);
    start = GetTickCount();
    answer = Q106_CALL2(dd, Q106_DD_SETCOOPERATIVELEVEL, window, flags);
    q106f_ret(name, answer, start);
    q106f_pump(Q106F_SETTLE_MS);
    q106f_state(name);
    return answer;
}

/* SetDisplayMode through @p dd; @p five for IDirectDraw2's form. */
static long q106f_set_mode(const char *name, void *dd, DWORD width, DWORD height, DWORD bits,
                           int five)
{
    DWORD start;
    long answer = -1;

    q106f_do(name);
    start = GetTickCount();
    if (dd != NULL && five) {
        answer = Q106_CALL5(dd, Q106_DD_SETDISPLAYMODE, width, height, bits, 0, 0);
    } else if (dd != NULL) {
        answer = Q106_CALL3(dd, Q106_DD_SETDISPLAYMODE, width, height, bits);
    }
    q106f_ret(name, answer, start);
    q106f_pump(Q106F_SETTLE_MS);
    q106f_state(name);
    if (dd != NULL) {
        q106f_mode(name, dd);
    }
    return answer;
}

static void *q106f_chain(DWORD backs, long *answer)
{
    void *front = (void *) Q106F_MARKER;

    probe_zero(q106f_desc, sizeof(q106f_desc));
    q106f_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    q106f_desc[Q106_SD_FLAGS] = Q106_DDSD_CAPS | Q106_DDSD_BACKBUFFERCOUNT;
    q106f_desc[Q106_SD_BACKBUFFERS] = backs;
    q106f_desc[Q106_SD_CAPS] = Q106F_CHAIN;
    *answer = Q106_CALL3(q106f_dd, Q106_DD_CREATESURFACE, q106f_desc, &front, NULL);
    if (*answer != 0 || front == (void *) Q106F_MARKER) {
        return NULL;
    }
    return front;
}

static void *q106f_attached(void *surface, DWORD caps, long *answer)
{
    DWORD wanted = caps;
    void *out = (void *) Q106F_MARKER;

    *answer = Q106_CALL2(surface, Q106_SF_GETATTACHEDSURFACE, &wanted, &out);
    if (*answer != 0 || out == (void *) Q106F_MARKER) {
        return NULL;
    }
    return out;
}

/* Lock @p surface: its pointer and first word, @p value written there unless 0. */
static long q106f_word(void *surface, DWORD value, DWORD *pointer, DWORD *word)
{
    long answer;

    *pointer = 0;
    *word = Q106F_MARKER;
    probe_zero(q106f_desc, sizeof(q106f_desc));
    q106f_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    answer = Q106_CALL4(surface, Q106_SF_LOCK, NULL, q106f_desc, Q106_DDLOCK_WAIT, NULL);
    if (answer == 0) {
        WORD *bytes = (WORD *) q106f_desc[Q106_SD_SURFACE];

        *pointer = (DWORD) bytes;
        *word = bytes[0];
        if (value != 0) {
            bytes[0] = (WORD) value;
        }
        Q106_CALL1(surface, Q106_SF_UNLOCK, bytes);
    }
    return answer;
}

/* Each surface's first word and its memory's place against @p base, read after the locks. */
static void q106f_memory(const char *name, void **surfaces, DWORD count, DWORD base)
{
    static const char *const words[3] = {"w0", "w1", "w2"};
    static const char *const answers[3] = {"r0", "r1", "r2"};
    static const char *const offsets[3] = {"o0", "o1", "o2"};
    DWORD pointer[3];
    DWORD word[3];
    long answer[3];
    DWORD index;

    for (index = 0; index < count && index < 3; index++) {
        answer[index] = q106f_word(surfaces[index], 0, &pointer[index], &word[index]);
    }
    probe_start("mem");
    probe_str("c", name);
    for (index = 0; index < count && index < 3; index++) {
        probe_hex(words[index], word[index]);
    }
    probe_end();
    probe_start("at");
    probe_str("c", name);
    for (index = 0; index < count && index < 3; index++) {
        probe_hex(answers[index], (DWORD) answer[index]);
        probe_s32(offsets[index], pointer[index] != 0 ? (long) (pointer[index] - base) : -1);
    }
    probe_end();
}

static long q106f_flip(void *surface, void *target, DWORD flags)
{
    return Q106_CALL2(surface, Q106_SF_FLIP, target, flags);
}

static long q106f_fill(void *surface)
{
    probe_zero(q106f_fx, sizeof(q106f_fx));
    q106f_fx[Q106_FX_SIZE] = Q106_FX_BYTES;
    q106f_fx[Q106_FX_FILL] = 0x001F;
    return Q106_CALL5(surface, Q106_SF_BLT, NULL, NULL, NULL,
                      Q106_DDBLT_COLORFILL | Q106_DDBLT_WAIT, q106f_fx);
}

static void q106f_describe(const char *name, void *surface)
{
    DWORD caps = Q106F_MARKER;
    long answer;
    long got_caps;

    probe_zero(q106f_desc, sizeof(q106f_desc));
    q106f_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    answer = Q106_CALL1(surface, Q106_SF_GETSURFACEDESC, q106f_desc);
    got_caps = Q106_CALL1(surface, Q106_SF_GETCAPS, &caps);
    probe_start("sd");
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_hex("fl", q106f_desc[Q106_SD_FLAGS]);
    probe_u32("w", q106f_desc[Q106_SD_WIDTH]);
    probe_u32("h", q106f_desc[Q106_SD_HEIGHT]);
    probe_s32("pi", (long) q106f_desc[Q106_SD_PITCH]);
    probe_u32("bb", q106f_desc[Q106_SD_BACKBUFFERS]);
    probe_hex("caps", q106f_desc[Q106_SD_CAPS]);
    probe_end();
    probe_start("sdc");
    probe_str("c", name);
    probe_hex("r", (DWORD) got_caps);
    probe_hex("caps", caps);
    probe_u32("bits", q106f_desc[Q106_SD_PF + Q106_PF_BITS]);
    probe_hex("rm", q106f_desc[Q106_SD_PF + Q106_PF_R]);
    probe_hex("gm", q106f_desc[Q106_SD_PF + Q106_PF_G]);
    probe_end();
}

static void q106f_chain_phase(void)
{
    void *surfaces[3];
    void *front;
    void *back;
    void *other;
    DWORD base = 0;
    DWORD word;
    long answer;
    long again;
    long third;

    q106f_phase("chain");
    front = q106f_chain(1, &answer);
    q106f_answer("chain", "one", answer);
    if (front == NULL) {
        return;
    }
    q106f_describe("front", front);
    back = q106f_attached(front, Q106_DDSCAPS_BACKBUFFER, &answer);
    probe_start("att");
    probe_str("c", "back");
    probe_hex("r", (DWORD) answer);
    probe_set("o", back);
    probe_end();
    if (back == NULL) {
        Q106_RELEASE(front);
        return;
    }
    q106f_describe("back", back);
    other = q106f_attached(front, Q106_DDSCAPS_FLIP, &answer);
    probe_start("att");
    probe_str("c", "flip");
    probe_hex("r", (DWORD) answer);
    probe_u32("isback", (DWORD) (other == back));
    if (other != NULL) {
        probe_hex("n", (DWORD) Q106_RELEASE(other));
    }
    probe_end();
    other = q106f_attached(back, Q106_DDSCAPS_FLIP, &answer);
    probe_start("att");
    probe_str("c", "backflip");
    probe_hex("r", (DWORD) answer);
    probe_u32("isfront", (DWORD) (other == front));
    if (other != NULL) {
        probe_hex("n", (DWORD) Q106_RELEASE(other));
    }
    probe_end();
    other = q106f_attached(back, Q106_DDSCAPS_FRONTBUFFER, &answer);
    probe_start("att");
    probe_str("c", "frontbuf");
    probe_hex("r", (DWORD) answer);
    probe_u32("isfront", (DWORD) (other == front));
    if (other != NULL) {
        probe_hex("n", (DWORD) Q106_RELEASE(other));
    }
    probe_end();
    probe_start("cnt");
    probe_hex("fadd", (DWORD) Q106_ADDREF(front));
    probe_hex("frel", (DWORD) Q106_RELEASE(front));
    probe_hex("badd", (DWORD) Q106_ADDREF(back));
    probe_hex("brel", (DWORD) Q106_RELEASE(back));
    probe_end();
    q106f_word(front, 0x1111, &base, &word);
    q106f_word(back, 0x2222, &base, &word);
    q106f_word(front, 0, &base, &word);
    surfaces[0] = front;
    surfaces[1] = back;
    q106f_memory("made", surfaces, 2, base);
    q106f_answer("flip", "wait", q106f_flip(front, NULL, Q106_DDFLIP_WAIT));
    q106f_memory("wait", surfaces, 2, base);
    q106f_answer("flip", "target", q106f_flip(front, back, Q106_DDFLIP_WAIT));
    q106f_memory("target", surfaces, 2, base);
    q106f_answer("flip", "onback", q106f_flip(back, NULL, Q106_DDFLIP_WAIT));
    answer = q106f_flip(front, NULL, 0);
    again = q106f_flip(front, NULL, 0);
    third = q106f_flip(front, NULL, 0);
    probe_start("flip");
    probe_str("c", "nowait");
    probe_hex("r1", (DWORD) answer);
    probe_hex("r2", (DWORD) again);
    probe_hex("r3", (DWORD) third);
    probe_end();
    q106f_answer("fill", "front", q106f_fill(front));
    q106f_answer("fill", "back", q106f_fill(back));
    q106f_answer("rel", "back", Q106_RELEASE(back));
    q106f_answer("rel", "front", Q106_RELEASE(front));

    front = q106f_chain(2, &answer);
    q106f_answer("chain", "two", answer);
    if (front == NULL) {
        return;
    }
    surfaces[0] = front;
    surfaces[1] = q106f_attached(front, Q106_DDSCAPS_BACKBUFFER, &answer);
    surfaces[2] = surfaces[1] != NULL ? q106f_attached(surfaces[1], Q106_DDSCAPS_FLIP, &again)
                                      : NULL;
    probe_start("att");
    probe_str("c", "two");
    probe_hex("r", (DWORD) answer);
    probe_set("b1", surfaces[1]);
    probe_set("b2", surfaces[2]);
    probe_u32("b2front", (DWORD) (surfaces[2] == front));
    probe_end();
    if (surfaces[1] != NULL && surfaces[2] != NULL && surfaces[2] != front) {
        q106f_word(front, 0xF0F0, &base, &word);
        q106f_word(surfaces[1], 0xB1B1, &base, &word);
        q106f_word(surfaces[2], 0xB2B2, &base, &word);
        q106f_word(front, 0, &base, &word);
        q106f_memory("rot0", surfaces, 3, base);
        q106f_answer("flip", "rot1", q106f_flip(front, NULL, Q106_DDFLIP_WAIT));
        q106f_memory("rot1", surfaces, 3, base);
        q106f_answer("flip", "rot2", q106f_flip(front, NULL, Q106_DDFLIP_WAIT));
        q106f_memory("rot2", surfaces, 3, base);
        q106f_answer("flip", "rot3", q106f_flip(front, NULL, Q106_DDFLIP_WAIT));
        q106f_memory("rot3", surfaces, 3, base);
    }
    if (surfaces[2] != NULL) {
        Q106_RELEASE(surfaces[2]);
    }
    if (surfaces[1] != NULL) {
        Q106_RELEASE(surfaces[1]);
    }
    q106f_answer("rel", "two", Q106_RELEASE(front));
}

static void q106f_lost_one(const char *name, void *surface)
{
    DWORD pointer;
    DWORD word;
    long lost = Q106_CALL0(surface, Q106_SF_ISLOST);
    long filled = q106f_fill(surface);
    long locked = q106f_word(surface, 0, &pointer, &word);
    long restored = Q106_CALL0(surface, Q106_SF_RESTORE);
    long after = Q106_CALL0(surface, Q106_SF_ISLOST);

    probe_start("lost");
    probe_str("c", name);
    probe_hex("is", (DWORD) lost);
    probe_hex("blt", (DWORD) filled);
    probe_hex("lock", (DWORD) locked);
    probe_hex("rest", (DWORD) restored);
    probe_hex("is2", (DWORD) after);
    probe_end();
}

static void q106f_lost_phase(void)
{
    void *front;
    void *back;
    void *memory = (void *) Q106F_MARKER;
    long answer;

    q106f_phase("lost");
    front = q106f_chain(1, &answer);
    q106f_answer("chain", "lost", answer);
    probe_zero(q106f_desc, sizeof(q106f_desc));
    q106f_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    q106f_desc[Q106_SD_FLAGS] = Q106_DDSD_CAPS | Q106_DDSD_WIDTH | Q106_DDSD_HEIGHT;
    q106f_desc[Q106_SD_WIDTH] = 16;
    q106f_desc[Q106_SD_HEIGHT] = 16;
    q106f_desc[Q106_SD_CAPS] = Q106_DDSCAPS_OFFSCREENPLAIN | Q106_DDSCAPS_SYSTEMMEMORY;
    answer = Q106_CALL3(q106f_dd, Q106_DD_CREATESURFACE, q106f_desc, &memory, NULL);
    q106f_answer("sysmem", "lost", answer);
    if (answer != 0) {
        memory = NULL;
    }
    if (front == NULL) {
        if (memory != NULL) {
            Q106_RELEASE(memory);
        }
        return;
    }
    back = q106f_attached(front, Q106_DDSCAPS_BACKBUFFER, &answer);
    q106f_set_mode("m640", q106f_dd, 640, 480, 16, 0);
    q106f_lost_one("front", front);
    if (back != NULL) {
        q106f_lost_one("back", back);
        Q106_RELEASE(back);
    }
    if (memory != NULL) {
        q106f_lost_one("sysmem", memory);
        Q106_RELEASE(memory);
    }
    q106f_answer("rel", "lost", Q106_RELEASE(front));
    front = q106f_chain(1, &answer);
    q106f_answer("chain", "again", answer);
    if (front != NULL) {
        q106f_describe("again", front);
        Q106_RELEASE(front);
    }
}

static void q106f_back_phase(void)
{
    void *second = NULL;
    DWORD start;
    long answer;

    q106f_phase("back");
    q106f_level("lvnull", q106f_dd, NULL, Q106_DDSCL_NORMAL);
    q106f_do("restore");
    start = GetTickCount();
    answer = Q106_CALL0(q106f_dd, Q106_DD_RESTOREDISPLAYMODE);
    q106f_ret("restore", answer, start);
    q106f_pump(Q106F_SETTLE_MS);
    q106f_state("restore");
    probe_start("rel");
    probe_str("c", "dd");
    if (q106f_dd2 != NULL) {
        probe_hex("n2", (DWORD) Q106_RELEASE(q106f_dd2));
        q106f_dd2 = NULL;
    }
    probe_hex("n", (DWORD) Q106_RELEASE(q106f_dd));
    probe_end();
    q106f_dd = NULL;
    q106f_pump(Q106F_SETTLE_MS);
    q106f_state("released");

    answer = q106f_create(NULL, &second, NULL);
    q106f_answer("create", "second", answer);
    if (answer != 0 || second == NULL) {
        return;
    }
    q106f_level("lv2", second, q106f_window, Q106F_EXCLUSIVE);
    q106f_set_mode("m800c", second, 800, 600, 16, 0);
    q106f_do("relonly");
    start = GetTickCount();
    answer = Q106_RELEASE(second);
    q106f_ret("relonly", answer, start);
    q106f_pump(Q106F_SETTLE_MS);
    q106f_state("relonly");
}

static void q106f_make_window(void)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = q106f_proc;
    wc.hInstance = q106f_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "Q106F";
    RegisterClassA(&wc);
    q106f_window = CreateWindowExA(0, "Q106F", "Q106FULL", WS_POPUP, 40, 40, 240, 160, NULL,
                                   NULL, q106f_instance, NULL);
    probe_name_window(q106f_window, "main");
    ShowWindow(q106f_window, SW_SHOWNORMAL);
    SetForegroundWindow(q106f_window);
    q106f_pump(300);
}

void w95t_entry(void)
{
    static const Q106Guid iid_dd2 = Q106_IID_DD2;
    HWND before;
    HDC screen;
    long answer;
    void *second = NULL;

    probe_no_fault_box();
    q106f_instance = GetModuleHandleA(NULL);
    probe_begin(Q106F_ID);
    probe_in_init(Q106F_ID);
    probe_env("start");
    q106f_dll = LoadLibraryA("DDRAW.DLL");
    if (q106f_dll != NULL) {
        q106f_create = (Q106DDCreate) GetProcAddress(q106f_dll, "DirectDrawCreate");
    }
    answer = q106f_create != NULL ? q106f_create(NULL, &q106f_dd, NULL) : -1;
    if (answer != 0 || q106f_dd == NULL) {
        probe_start("none");
        probe_str("dll", "DDRAW.DLL");
        probe_set("h", q106f_dll);
        probe_hex("r", (DWORD) answer);
        probe_end();
        probe_env("end");
        probe_finish();
    }
    if (Q106_QI(q106f_dd, &iid_dd2, &q106f_dd2) != 0) {
        q106f_dd2 = NULL;
    }
    q106f_change = (Q106FChange) GetProcAddress(GetModuleHandleA("USER32.DLL"),
                                                "ChangeDisplaySettingsA");
    screen = GetDC(NULL);
    q106f_width = (DWORD) GetDeviceCaps(screen, HORZRES);
    q106f_height = (DWORD) GetDeviceCaps(screen, VERTRES);
    q106f_bits = (DWORD) GetDeviceCaps(screen, BITSPIXEL);
    ReleaseDC(NULL, screen);
    before = GetForegroundWindow();
    q106f_make_window();
    q106f_state("start");
    q106f_mode("start", q106f_dd);

    q106f_phase("exclusive");
    q106f_level("normal", q106f_dd, q106f_window, Q106_DDSCL_NORMAL);
    q106f_level("excl", q106f_dd, q106f_window, Q106_DDSCL_EXCLUSIVE);
    q106f_level("full", q106f_dd, q106f_window, Q106_DDSCL_FULLSCREEN);
    q106f_level("fullexcl", q106f_dd, q106f_window, Q106F_EXCLUSIVE);
    answer = q106f_create(NULL, &second, NULL);
    q106f_answer("create", "two", answer);
    if (answer == 0 && second != NULL) {
        q106f_level("second", second, q106f_window, Q106F_EXCLUSIVE);
        q106f_answer("rel", "two", Q106_RELEASE(second));
    }

    q106f_phase("mode");
    q106f_set_mode("m800", q106f_dd, 800, 600, 16, 0);
    q106f_set_mode("m640x5", q106f_dd2, 640, 480, 16, 1);
    q106f_set_mode("m700", q106f_dd, 700, 500, 16, 0);
    q106f_set_mode("m800x24", q106f_dd, 800, 600, 24, 0);
    q106f_set_mode("m800b", q106f_dd, 800, 600, 16, 0);
    q106f_chain_phase();
    q106f_lost_phase();
    q106f_back_phase();

    q106f_phase("end");
    screen = GetDC(NULL);
    if ((DWORD) GetDeviceCaps(screen, HORZRES) != q106f_width ||
        (DWORD) GetDeviceCaps(screen, BITSPIXEL) != q106f_bits) {
        q106f_answer("cds", "put", q106f_change != NULL ? q106f_change(NULL, 0) : -1);
        q106f_pump(Q106F_SETTLE_MS);
    }
    ReleaseDC(NULL, screen);
    q106f_state("end");
    DestroyWindow(q106f_window);
    if (before != NULL && IsWindow(before)) {
        SetForegroundWindow(before);
    }
    q106f_pump(200);
    probe_env("end");
    probe_finish();
}
