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
 * What the probes of a 256-colour DirectDraw screen share, over Q106DX.H: the
 * slots and flags of palettes, clippers and BltFast, a popup window that holds
 * the screen, the object, the mode, surfaces, and the answers' lines. Static
 * functions, as each probe is one source and uses every one of them.
 *
 * Nothing is printed while a surface is locked or its DC is out: Windows 95
 * may hold its Win16 lock then, and a program's output needs it.
 */

#ifndef W95T_Q122KIT_H
#define W95T_Q122KIT_H

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "Q106DX.H"

#define Q122_SF_GETCLIPPER 15
#define Q122_SF_GETPALETTE 20
#define Q122_SF_RELEASEDC 26
#define Q122_SF_SETCLIPPER 28
#define Q122_SF_SETPALETTE 31

/* IDirectDrawPalette's slots, and IDirectDrawClipper's. */
#define Q122_PL_GETCAPS 3
#define Q122_PL_GETENTRIES 4
#define Q122_PL_INITIALIZE 5
#define Q122_PL_SETENTRIES 6
#define Q122_CL_GETCLIPLIST 3
#define Q122_CL_GETHWND 4
#define Q122_CL_INITIALIZE 5
#define Q122_CL_ISCHANGED 6
#define Q122_CL_SETCLIPLIST 7
#define Q122_CL_SETHWND 8

#define Q122_PCAPS_4BIT 0x01UL
#define Q122_PCAPS_8BITENTRIES 0x02UL
#define Q122_PCAPS_8BIT 0x04UL
#define Q122_PCAPS_INITIALIZE 0x08UL
#define Q122_PCAPS_PRIMARY 0x10UL
#define Q122_PCAPS_ALLOW256 0x40UL

#define Q122_FAST_SRCKEY 0x01UL
#define Q122_FAST_DESTKEY 0x02UL
#define Q122_FAST_WAIT 0x10UL

#define Q122_MARKER 0x51225122UL
#define Q122_EXCLUSIVE (Q106_DDSCL_FULLSCREEN | Q106_DDSCL_EXCLUSIVE)
#define Q122_PRIMARY Q106_DDSCAPS_PRIMARYSURFACE
#define Q122_CHAIN (Q106_DDSCAPS_PRIMARYSURFACE | Q106_DDSCAPS_FLIP | Q106_DDSCAPS_COMPLEX)
#define Q122_SYSTEM (Q106_DDSCAPS_OFFSCREENPLAIN | Q106_DDSCAPS_SYSTEMMEMORY)

static HINSTANCE q122_instance;
static HMODULE q122_dll;
static void *q122_dd;
static HWND q122_window;
static DWORD q122_desc[32];
static DWORD q122_fx[Q106_FX_DWORDS];

static void q122_phase(const char *name)
{
    probe_phase(name);
    probe_start("phase");
    probe_str("p", name);
    probe_end();
}

static void q122_answer(const char *tag, const char *name, long answer)
{
    probe_start(tag);
    probe_str("c", name);
    probe_hex("r", (DWORD) answer);
    probe_end();
}

static void q122_pump(DWORD ms)
{
    MSG message;
    DWORD start = GetTickCount();

    do {
        while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageA(&message);
        }
        Sleep(10);
    } while (GetTickCount() - start < ms);
}

/* A picture that stands still long enough for the host to take it. */
static void q122_hold(const char *name)
{
    q122_pump(100);
    probe_start("hold");
    probe_str("c", name);
    probe_end();
    q122_pump(900);
}

static void q122_make_window(const char *title, WNDPROC procedure)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = procedure;
    wc.hInstance = q122_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = "Q122";
    RegisterClassA(&wc);
    q122_window = CreateWindowExA(0, "Q122", title, WS_POPUP, 40, 40, 240, 160, NULL, NULL,
                                  q122_instance, NULL);
    probe_name_window(q122_window, "main");
    ShowWindow(q122_window, SW_SHOWNORMAL);
    SetForegroundWindow(q122_window);
    q122_pump(300);
}

/* The object, at the normal level; 0 and a line when the system has none. */
static int q122_open(void)
{
    Q106DDCreate create = NULL;
    long answer;

    q122_dll = LoadLibraryA("DDRAW.DLL");
    if (q122_dll != NULL) {
        create = (Q106DDCreate) GetProcAddress(q122_dll, "DirectDrawCreate");
    }
    answer = create != NULL ? create(NULL, &q122_dd, NULL) : -1;
    q122_answer("create", "dd", answer);
    return answer == 0 && q122_dd != NULL;
}

/* Exclusive mode at 640x480 in 256 colours. */
static int q122_take_screen(void)
{
    long level = Q106_CALL2(q122_dd, Q106_DD_SETCOOPERATIVELEVEL, q122_window, Q122_EXCLUSIVE);
    long mode = Q106_CALL3(q122_dd, Q106_DD_SETDISPLAYMODE, 640, 480, 8);

    q122_pump(500);
    q122_answer("level", "excl", level);
    q122_answer("mode", "640x8", mode);
    return level == 0 && mode == 0;
}

static void q122_close(void)
{
    long restored = Q106_CALL0(q122_dd, Q106_DD_RESTOREDISPLAYMODE);
    long level = Q106_CALL2(q122_dd, Q106_DD_SETCOOPERATIVELEVEL, NULL, Q106_DDSCL_NORMAL);
    long left = Q106_RELEASE(q122_dd);

    q122_dd = NULL;
    q122_pump(500);
    q122_answer("back", "restore", restored);
    q122_answer("back", "normal", level);
    q122_answer("back", "release", left);
}

static void q122_describe(DWORD fields, DWORD caps)
{
    probe_zero(q122_desc, sizeof(q122_desc));
    q122_desc[Q106_SD_SIZE] = Q106_SD_BYTES;
    q122_desc[Q106_SD_FLAGS] = Q106_DDSD_CAPS | fields;
    q122_desc[Q106_SD_CAPS] = caps;
}

/* A surface of @p width by @p height, or the screen's for 0; NULL when refused. */
static void *q122_surface(const char *name, DWORD caps, DWORD width, DWORD height)
{
    void *out = (void *) Q122_MARKER;
    long answer;

    q122_describe(width != 0 ? Q106_DDSD_WIDTH | Q106_DDSD_HEIGHT : 0, caps);
    q122_desc[Q106_SD_WIDTH] = width;
    q122_desc[Q106_SD_HEIGHT] = height;
    if ((caps & Q106_DDSCAPS_FLIP) != 0) {
        q122_desc[Q106_SD_FLAGS] |= Q106_DDSD_BACKBUFFERCOUNT;
        q122_desc[Q106_SD_BACKBUFFERS] = 1;
    }
    answer = Q106_CALL3(q122_dd, Q106_DD_CREATESURFACE, q122_desc, &out, NULL);
    q122_answer("cs", name, answer);
    return answer == 0 && out != (void *) Q122_MARKER ? out : NULL;
}

/* The whole surface locked: its bytes and pitch, or NULL. Print nothing until the unlock. */
static BYTE *q122_lock(void *surface, DWORD *pitch, long *answer)
{
    q122_describe(0, 0);
    *answer = Q106_CALL4(surface, Q106_SF_LOCK, NULL, q122_desc, Q106_DDLOCK_WAIT, NULL);
    *pitch = q122_desc[Q106_SD_PITCH];
    return *answer == 0 ? (BYTE *) q122_desc[Q106_SD_SURFACE] : NULL;
}

static long q122_fill(void *surface, RECT *rect, DWORD value)
{
    probe_zero(q122_fx, sizeof(q122_fx));
    q122_fx[Q106_FX_SIZE] = Q106_FX_BYTES;
    q122_fx[Q106_FX_FILL] = value;
    return Q106_CALL5(surface, Q106_SF_BLT, rect, NULL, NULL,
                      Q106_DDBLT_COLORFILL | Q106_DDBLT_WAIT, q122_fx);
}

/* Sixteen pixels of a row, four to a value, the first in the highest byte. */
static void q122_row(const char *name, void *surface, DWORD x, DWORD y)
{
    static const char *const keys[4] = {"b0", "b1", "b2", "b3"};
    DWORD value[4];
    DWORD pitch;
    DWORD index;
    long answer;
    BYTE *bytes = q122_lock(surface, &pitch, &answer);

    for (index = 0; index < 4; index++) {
        value[index] = 0;
    }
    if (bytes != NULL) {
        for (index = 0; index < 16; index++) {
            value[index / 4] = value[index / 4] << 8 | bytes[y * pitch + x + index];
        }
        Q106_CALL1(surface, Q106_SF_UNLOCK, NULL);
    }
    probe_start("row");
    probe_str("c", name);
    probe_u32("y", y);
    probe_hex("r", (DWORD) answer);
    for (index = 0; index < 4; index++) {
        probe_hex(keys[index], value[index]);
    }
    probe_end();
}

/* A palette of @p flags whose entry i is (i, 255 - i, i * 3), or its reverse. */
static void *q122_palette(const char *name, DWORD flags, int reversed)
{
    static PALETTEENTRY entries[256];
    void *out = (void *) Q122_MARKER;
    long answer;
    int index;

    for (index = 0; index < 256; index++) {
        int level = reversed ? 255 - index : index;

        entries[index].peRed = (BYTE) level;
        entries[index].peGreen = (BYTE) (255 - level);
        entries[index].peBlue = (BYTE) (level * 3);
        entries[index].peFlags = 0;
    }
    answer = Q106_CALL4(q122_dd, Q106_DD_CREATEPALETTE, flags, entries, &out, NULL);
    probe_start("pal");
    probe_str("c", name);
    probe_hex("fl", flags);
    probe_hex("r", (DWORD) answer);
    probe_set("o", out);
    probe_u32("kept", (DWORD) (out == (void *) Q122_MARKER));
    probe_end();
    return answer == 0 && out != (void *) Q122_MARKER ? out : NULL;
}

/* How many hold @p object: an AddRef and its Release. */
static void q122_count(const char *name, void *object)
{
    long more = Q106_ADDREF(object);
    long left = Q106_RELEASE(object);

    probe_start("cnt");
    probe_str("c", name);
    probe_s32("add", more);
    probe_s32("rel", left);
    probe_end();
}

#endif /* W95T_Q122KIT_H */
