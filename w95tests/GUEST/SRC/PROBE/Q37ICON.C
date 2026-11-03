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
 * Icons and cursors: loading, copying, making and drawing them, a class's
 * small icon, and the cursor each part of a window sets.
 *
 * Window m (a WS_OVERLAPPEDWINDOW with both scroll bars and menu Q37MENU, at
 * 100,60 300x220) holds an edit e and a button b; w1 and w2 are windows of
 * two classes registered with RegisterClassExA, w1's without a small icon and
 * w2's with Q37S. The pointer is moved with mouse_event only in the hit
 * phase, where m's messages are traced (S sent, P removed by this probe's
 * PeekMessageA loop, R the answer).
 *
 *   - metrics: icon, small icon and cursor sizes;
 *   - system: every IDI_ icon and IDC_ cursor, as GetIconInfo describes them
 *     (sizes, hot spots and CRCs only: they are Windows 95's pictures);
 *   - own: which of Q37I's four images LoadIconA, LoadImageA and CopyImage
 *     pick for each size and flag (each image has a marker colour of its own
 *     at 2,2, read back after drawing it), the cursor's hot spot, and what
 *     LR_LOADMAP3DCOLORS and LR_LOADTRANSPARENT make of Q37G's grays;
 *   - create: CreateIconIndirect and CreateIcon, and what destroying answers;
 *   - draw: DrawIcon and DrawIconEx with each DI_ flag, stretched, and with a
 *     flicker-free brush (pixels of this probe's own icon);
 *   - small: the icon in w1's and w2's captions, WM_GETICON and GCL_HICONSM,
 *     then WM_SETICON;
 *   - hit: the pointer over each part of m: WM_SETCURSOR, then GetCursor by
 *     name;
 *   - setcursor: SetCursor's and ShowCursor's answers.
 */

#include "PROBEPX.H"
#include "PROBEMS.H"
#include "W95X.H"

#define Q37_ID "Q37ICON"
#define Q37_DC 48
#define Q37_ROW 1024

typedef struct Q37Named
{
    const char *name;
    WORD id;
} Q37Named;

static const Q37Named q37_icons[] = {
    {"app", 32512}, {"hand", 32513}, {"ques", 32514}, {"excl", 32515}, {"aster", 32516},
    {"winlogo", 32517},
};

static const Q37Named q37_cursors[] = {
    {"arrow", 32512},  {"ibeam", 32513},  {"wait", 32514},   {"cross", 32515},
    {"up", 32516},     {"size", 32640},   {"icon", 32641},   {"sizenwse", 32642},
    {"sizenesw", 32643}, {"sizewe", 32644}, {"sizens", 32645}, {"sizeall", 32646},
    {"no", 32648},     {"appstart", 32650}, {"help", 32651},
};

#define Q37_CURSORS (sizeof(q37_cursors) / sizeof(q37_cursors[0]))

static HINSTANCE q37_instance;
static HWND q37_m;
static HWND q37_e;
static HWND q37_b;
static HWND q37_w1;
static HWND q37_w2;
static HDC q37_screen;
static HDC q37_dc;
static HBITMAP q37_bitmap;
static HGDIOBJ q37_old_bitmap;
static HCURSOR q37_cursor_handles[Q37_CURSORS];
static HICON q37_class_icon;
static HICON q37_class_small;
static int q37_tracing;
static BYTE q37_row[Q37_ROW];
static struct
{
    BITMAPINFOHEADER header;
    RGBQUAD colours[256];
} q37_info;

/* ---- helpers --------------------------------------------------------------- */

static void q37_rect(RECT *rect, long left, long top, long right, long bottom)
{
    rect->left = left;
    rect->top = top;
    rect->right = right;
    rect->bottom = bottom;
}

static void q37_pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        if (q37_tracing && message.hwnd == q37_m && message.message != WM_TIMER &&
            message.message != 0x0118) {
            probe_trace_x('P', message.hwnd, message.message, message.wParam, message.lParam);
        }
        probe_ms_dispatch(&message);
    }
}

/* A CRC of a bitmap as 24-bit rows, bottom first, and its shape. */
static DWORD q37_sum(HBITMAP bitmap, BITMAP *shape)
{
    DWORD crc = 0;
    long y;

    probe_zero(shape, sizeof(*shape));
    if (bitmap == NULL || !GetObjectA(bitmap, sizeof(*shape), shape) ||
        shape->bmWidth * 3 > Q37_ROW) {
        return 0;
    }
    for (y = 0; y < shape->bmHeight; y++) {
        probe_zero(&q37_info, sizeof(q37_info.header));
        q37_info.header.biSize = sizeof(BITMAPINFOHEADER);
        q37_info.header.biWidth = shape->bmWidth;
        q37_info.header.biHeight = shape->bmHeight;
        q37_info.header.biPlanes = 1;
        q37_info.header.biBitCount = 24;
        q37_info.header.biCompression = BI_RGB;
        GetDIBits(q37_screen, bitmap, (UINT) y, 1, q37_row, (BITMAPINFO *) &q37_info,
                  DIB_RGB_COLORS);
        crc = probe_crc32(crc, q37_row, (DWORD) shape->bmWidth * 3);
    }
    return crc;
}

static void q37_icon_line(const char *name, HICON icon)
{
    ICONINFO info;
    BITMAP mask;
    BITMAP colour;
    DWORD mask_crc = 0;
    DWORD colour_crc = 0;
    BOOL got = FALSE;

    probe_zero(&info, sizeof(info));
    probe_zero(&mask, sizeof(mask));
    probe_zero(&colour, sizeof(colour));
    if (icon != NULL) {
        got = GetIconInfo(icon, &info);
    }
    if (got) {
        mask_crc = q37_sum(info.hbmMask, &mask);
        colour_crc = q37_sum(info.hbmColor, &colour);
    }
    probe_start("ico");
    probe_str("f", name);
    probe_set("h", icon);
    probe_u32("icon", (DWORD) info.fIcon);
    probe_point("hot", (long) info.xHotspot, (long) info.yHotspot);
    probe_point("mask", mask.bmWidth, mask.bmHeight);
    probe_hex("mcrc", mask_crc);
    probe_point("color", colour.bmWidth, colour.bmHeight);
    probe_u32("cbpp", colour.bmBitsPixel);
    probe_hex("ccrc", colour_crc);
    probe_end();
    if (got) {
        if (info.hbmMask != NULL) {
            DeleteObject(info.hbmMask);
        }
        if (info.hbmColor != NULL) {
            DeleteObject(info.hbmColor);
        }
    }
}

/* Draw an icon at its own size on green, and read its marker and a corner. */
static void q37_pick(const char *name, HICON icon)
{
    RECT all;
    HBRUSH green = CreateSolidBrush(RGB(0, 128, 0));
    BOOL drawn = FALSE;

    q37_rect(&all, 0, 0, Q37_DC, Q37_DC);
    FillRect(q37_dc, &all, green);
    DeleteObject(green);
    if (icon != NULL) {
        drawn = DrawIconEx(q37_dc, 0, 0, icon, 0, 0, 0, NULL, DI_NORMAL);
    }
    probe_start("pick");
    probe_str("f", name);
    probe_u32("ok", (DWORD) drawn);
    probe_hex("marker", (DWORD) GetPixel(q37_dc, 3, 3));
    probe_hex("corner", (DWORD) GetPixel(q37_dc, 0, 0));
    probe_hex("mid", (DWORD) GetPixel(q37_dc, 7, 9));
    probe_hex("far", (DWORD) GetPixel(q37_dc, 40, 40));
    probe_end();
}

/* The colours of a rectangle of the memory DC, as a CRC, and how many differ from green. */
static void q37_area(const char *name, long width, long height)
{
    DWORD crc = 0;
    DWORD count = 0;
    long x;
    long y;

    for (y = 0; y < height; y++) {
        for (x = 0; x < width; x++) {
            COLORREF colour = GetPixel(q37_dc, x, y);

            crc = probe_crc32(crc, &colour, sizeof(colour));
            if (colour != RGB(0, 128, 0)) {
                count++;
            }
        }
    }
    probe_start("area");
    probe_str("f", name);
    probe_point("size", width, height);
    probe_u32("n", count);
    probe_hex("crc", crc);
    probe_end();
}

static void q37_green(void)
{
    RECT all;
    HBRUSH green = CreateSolidBrush(RGB(0, 128, 0));

    q37_rect(&all, 0, 0, Q37_DC, Q37_DC);
    FillRect(q37_dc, &all, green);
    DeleteObject(green);
}

static const char *q37_cursor_name(HCURSOR cursor)
{
    DWORD index;

    if (cursor == NULL) {
        return "null";
    }
    for (index = 0; index < Q37_CURSORS; index++) {
        if (q37_cursor_handles[index] == cursor) {
            return q37_cursors[index].name;
        }
    }
    return "other";
}

/* ---- metrics, system ------------------------------------------------------- */

static void q37_metrics(void)
{
    probe_phase("metrics");
    probe_start("metrics");
    probe_point("icon", GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON));
    probe_point("small", GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON));
    probe_point("cursor", GetSystemMetrics(SM_CXCURSOR), GetSystemMetrics(SM_CYCURSOR));
    probe_point("spacing", GetSystemMetrics(SM_CXICONSPACING),
                GetSystemMetrics(SM_CYICONSPACING));
    probe_end();
}

static void q37_system(void)
{
    DWORD index;

    probe_phase("system");
    for (index = 0; index < sizeof(q37_icons) / sizeof(q37_icons[0]); index++) {
        HICON icon = LoadIconA(NULL, MAKEINTRESOURCE(q37_icons[index].id));

        q37_icon_line(q37_icons[index].name, icon);
    }
    for (index = 0; index < Q37_CURSORS; index++) {
        HCURSOR again;

        q37_cursor_handles[index] = LoadCursorA(NULL, MAKEINTRESOURCE(q37_cursors[index].id));
        again = LoadCursorA(NULL, MAKEINTRESOURCE(q37_cursors[index].id));
        q37_icon_line(q37_cursors[index].name, (HICON) q37_cursor_handles[index]);
        probe_start("same");
        probe_str("f", q37_cursors[index].name);
        probe_str("again", again == q37_cursor_handles[index] ? "yes" : "no");
        probe_end();
    }
}

/* ---- own ------------------------------------------------------------------- */

static void q37_image(const char *name, LPCSTR resource, UINT type, int cx, int cy, UINT flags)
{
    HANDLE image = LoadImageA(q37_instance, resource, type, cx, cy, flags);

    if (type == IMAGE_BITMAP) {
        BITMAP shape;
        DWORD crc = q37_sum((HBITMAP) image, &shape);

        probe_start("bmp");
        probe_str("f", name);
        probe_set("h", image);
        probe_point("size", shape.bmWidth, shape.bmHeight);
        probe_u32("bpp", shape.bmBitsPixel);
        probe_hex("crc", crc);
        probe_end();
        if (image != NULL) {
            SelectObject(q37_dc, image);
            probe_px_dc(name, q37_dc, 0, 0, 16, 8);
            SelectObject(q37_dc, q37_bitmap);
            DeleteObject(image);
        }
        return;
    }
    q37_icon_line(name, (HICON) image);
    q37_pick(name, (HICON) image);
    if (image != NULL && (flags & LR_SHARED) == 0) {
        if (type == IMAGE_CURSOR) {
            DestroyCursor((HCURSOR) image);
        } else {
            DestroyIcon((HICON) image);
        }
    }
}

static void q37_own(void)
{
    HICON plain;
    HICON again;
    HANDLE shared1;
    HANDLE shared2;
    HANDLE file;
    HANDLE copy;
    HANDLE same;

    probe_phase("own");
    plain = LoadIconA(q37_instance, "Q37I");
    again = LoadIconA(q37_instance, "Q37I");
    q37_icon_line("loadicon", plain);
    q37_pick("loadicon", plain);
    probe_start("same");
    probe_str("f", "loadicon");
    probe_str("again", again == plain ? "yes" : "no");
    probe_end();
    q37_icon_line("loadcur", (HICON) LoadCursorA(q37_instance, "Q37C"));

    q37_image("li_def", "Q37I", IMAGE_ICON, 0, 0, LR_DEFAULTSIZE);
    q37_image("li_0", "Q37I", IMAGE_ICON, 0, 0, 0);
    q37_image("li_16", "Q37I", IMAGE_ICON, 16, 16, 0);
    q37_image("li_24", "Q37I", IMAGE_ICON, 24, 24, 0);
    q37_image("li_48", "Q37I", IMAGE_ICON, 48, 48, 0);
    q37_image("li_mono", "Q37I", IMAGE_ICON, 32, 32, LR_MONOCHROME);
    q37_image("ls_32", "Q37S", IMAGE_ICON, 32, 32, 0);
    q37_image("ls_def", "Q37S", IMAGE_ICON, 0, 0, LR_DEFAULTSIZE);
    q37_image("lc_0", "Q37C", IMAGE_CURSOR, 0, 0, 0);
    q37_image("lc_16", "Q37C", IMAGE_CURSOR, 16, 16, 0);
    q37_image("lg_plain", "Q37G", IMAGE_BITMAP, 0, 0, 0);
    q37_image("lg_3d", "Q37G", IMAGE_BITMAP, 0, 0, LR_LOADMAP3DCOLORS);
    q37_image("lg_tr", "Q37G", IMAGE_BITMAP, 0, 0, LR_LOADTRANSPARENT);
    q37_image("lg_both", "Q37G", IMAGE_BITMAP, 0, 0, LR_LOADMAP3DCOLORS | LR_LOADTRANSPARENT);

    shared1 = LoadImageA(q37_instance, "Q37I", IMAGE_ICON, 32, 32, LR_SHARED);
    shared2 = LoadImageA(q37_instance, "Q37I", IMAGE_ICON, 32, 32, LR_SHARED);
    file = LoadImageA(NULL, "C:\\W95T\\SRC\\PROBE\\Q37I.ICO", IMAGE_ICON, 0, 0,
                      LR_LOADFROMFILE | LR_DEFAULTSIZE);
    probe_start("shared");
    probe_set("s1", shared1);
    probe_str("same", shared1 == shared2 ? "yes" : "no");
    probe_str("plain", shared1 == (HANDLE) plain ? "yes" : "no");
    probe_set("file", file);
    probe_end();
    q37_pick("file", (HICON) file);
    if (file != NULL) {
        DestroyIcon((HICON) file);
    }

    copy = CopyImage(plain, IMAGE_ICON, 16, 16, 0);
    q37_icon_line("copy16", (HICON) copy);
    q37_pick("copy16", (HICON) copy);
    same = CopyImage(plain, IMAGE_ICON, 0, 0, LR_COPYRETURNORG);
    probe_start("copy");
    probe_str("org", same == (HANDLE) plain ? "yes" : "no");
    probe_end();
    if (copy != NULL) {
        DestroyIcon((HICON) copy);
    }
    if (same != NULL && same != (HANDLE) plain) {
        DestroyIcon((HICON) same);
    }
}

/* ---- create ---------------------------------------------------------------- */

static void q37_create(void)
{
    static BYTE and_bits[128];
    static BYTE xor_bits[128];
    ICONINFO info;
    HICON made;
    HICON mono;
    HDC dc;
    HGDIOBJ old;
    BOOL first;
    BOOL second;
    BOOL shared;
    int index;

    probe_phase("create");
    probe_zero(&info, sizeof(info));
    for (index = 0; index < 128; index++) {
        and_bits[index] = (BYTE) ((index / 4) < 8 ? 0xFF : 0x00);
        xor_bits[index] = (BYTE) ((index % 4) < 2 ? 0xF0 : 0x0F);
    }
    info.fIcon = TRUE;
    info.xHotspot = 3;
    info.yHotspot = 9;
    info.hbmMask = CreateBitmap(32, 32, 1, 1, and_bits);
    info.hbmColor = CreateCompatibleBitmap(q37_screen, 32, 32);
    dc = CreateCompatibleDC(q37_screen);
    old = SelectObject(dc, info.hbmColor);
    PatBlt(dc, 0, 0, 32, 32, BLACKNESS);
    PatBlt(dc, 4, 4, 8, 8, WHITENESS);
    SelectObject(dc, old);
    DeleteDC(dc);
    made = CreateIconIndirect(&info);
    q37_icon_line("indirect", made);
    q37_pick("indirect", made);
    DeleteObject(info.hbmMask);
    DeleteObject(info.hbmColor);

    mono = CreateIcon(q37_instance, 32, 32, 1, 1, and_bits, xor_bits);
    q37_icon_line("createicon", mono);
    q37_pick("createicon", mono);

    first = made != NULL ? DestroyIcon(made) : FALSE;
    second = made != NULL ? DestroyIcon(made) : FALSE;
    shared = DestroyIcon(LoadIconA(NULL, MAKEINTRESOURCE(32512)));
    probe_start("destroy");
    probe_u32("first", (DWORD) first);
    probe_u32("second", (DWORD) second);
    probe_u32("shared", (DWORD) shared);
    probe_u32("mono", (DWORD) (mono != NULL ? DestroyIcon(mono) : FALSE));
    probe_u32("cursor", (DWORD) DestroyCursor(LoadCursorA(q37_instance, "Q37C")));
    probe_end();
    q37_icon_line("app_after", LoadIconA(NULL, MAKEINTRESOURCE(32512)));
}

/* ---- draw ------------------------------------------------------------------ */

static void q37_draw(void)
{
    static const UINT flags[5] = {DI_NORMAL, DI_MASK, DI_IMAGE, DI_COMPAT, DI_NORMAL | DI_COMPAT};
    static const char *const names[5] = {"normal", "mask", "image", "compat", "ncompat"};
    HICON icon = LoadIconA(q37_instance, "Q37I");
    HICON small = (HICON) LoadImageA(q37_instance, "Q37S", IMAGE_ICON, 16, 16, 0);
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    DWORD index;

    probe_phase("draw");
    q37_green();
    probe_start("drawicon");
    probe_u32("ok", (DWORD) DrawIcon(q37_dc, 0, 0, icon));
    probe_end();
    q37_area("drawicon", 34, 34);
    probe_px_dc("drawicon", q37_dc, 0, 0, 34, 34);
    for (index = 0; index < 5; index++) {
        q37_green();
        DrawIconEx(q37_dc, 0, 0, small, 16, 16, 0, NULL, flags[index]);
        q37_area(names[index], 18, 18);
        probe_px_dc(names[index], q37_dc, 0, 0, 18, 18);
    }
    q37_green();
    DrawIconEx(q37_dc, 0, 0, icon, 0, 0, 0, NULL, DI_NORMAL | DI_DEFAULTSIZE);
    q37_area("defsize", 34, 34);
    q37_green();
    DrawIconEx(q37_dc, 0, 0, icon, 16, 16, 0, NULL, DI_NORMAL);
    q37_area("shrink", 18, 18);
    probe_px_dc("shrink", q37_dc, 0, 0, 18, 18);
    q37_green();
    DrawIconEx(q37_dc, 0, 0, small, 40, 40, 0, NULL, DI_NORMAL);
    q37_area("grow", 42, 42);
    q37_green();
    DrawIconEx(q37_dc, 0, 0, small, 16, 16, 0, red, DI_NORMAL);
    q37_area("flicker", 18, 18);
    probe_px_dc("flicker", q37_dc, 0, 0, 18, 18);
    DeleteObject(red);
    if (small != NULL) {
        DestroyIcon(small);
    }
}

/* ---- small ----------------------------------------------------------------- */

static void q37_caption_strip(const char *name, HWND window)
{
    RECT rect;
    long frame = GetSystemMetrics(SM_CYFRAME);

    GetWindowRect(window, &rect);
    probe_px_screen(name, rect.left + frame, rect.top + frame, 22,
                    GetSystemMetrics(SM_CYCAPTION) - 1);
}

static const char *q37_class_icon_name(HICON icon)
{
    if (icon == NULL) {
        return "null";
    }
    if (icon == q37_class_small) {
        return "small";
    }
    if (icon == q37_class_icon) {
        return "big";
    }
    return "other";
}

static void q37_small_lines(const char *name, HWND window)
{
    HICON small = (HICON) SendMessageA(window, WM_GETICON, ICON_SMALL, 0);
    HICON big = (HICON) SendMessageA(window, WM_GETICON, ICON_BIG, 0);
    HICON class_small = (HICON) GetClassLongA(window, GCL_HICONSM);
    HICON class_big = (HICON) GetClassLongA(window, GCL_HICON);

    probe_start("small");
    probe_str("f", name);
    probe_set("wsm", small);
    probe_set("wbig", big);
    probe_str("csm", q37_class_icon_name(class_small));
    probe_str("cbig", q37_class_icon_name(class_big));
    probe_end();
}

static void q37_small(void)
{
    HICON small = (HICON) LoadImageA(q37_instance, "Q37S", IMAGE_ICON, 16, 16, 0);
    HICON previous;

    probe_phase("small");
    q37_small_lines("w1", q37_w1);
    q37_small_lines("w2", q37_w2);
    q37_caption_strip("w1cap", q37_w1);
    q37_caption_strip("w2cap", q37_w2);
    previous = (HICON) SendMessageA(q37_w1, WM_SETICON, ICON_SMALL, (LPARAM) small);
    RedrawWindow(q37_w1, NULL, NULL, RDW_FRAME | RDW_INVALIDATE | RDW_UPDATENOW);
    q37_pump();
    probe_start("seticon");
    probe_set("prev", previous);
    probe_end();
    q37_small_lines("w1set", q37_w1);
    q37_caption_strip("w1set", q37_w1);
}

/* ---- hit ------------------------------------------------------------------- */

static void q37_hit_one(const char *name, long x, long y)
{
    probe_phase(name);
    q37_tracing = 1;
    probe_in_move(x, y);
    Sleep(80);
    q37_pump();
    q37_tracing = 0;
    probe_start("cursor");
    probe_str("f", name);
    probe_point("pt", x, y);
    probe_str("is", q37_cursor_name(GetCursor()));
    probe_end();
}

static void q37_hit(void)
{
    RECT window;
    RECT client;
    POINT origin;
    long frame = GetSystemMetrics(SM_CXFRAME);
    long caption = GetSystemMetrics(SM_CYCAPTION);
    long menu = GetSystemMetrics(SM_CYMENU);
    long bar = GetSystemMetrics(SM_CXVSCROLL);
    long mid_x;
    long mid_y;
    RECT child;

    SetForegroundWindow(q37_m);
    q37_pump();
    GetWindowRect(q37_m, &window);
    GetClientRect(q37_m, &client);
    origin.x = 0;
    origin.y = 0;
    ClientToScreen(q37_m, &origin);
    mid_x = (window.left + window.right) / 2;
    mid_y = (window.top + window.bottom) / 2;
    q37_hit_one("h_caption", mid_x, window.top + frame + caption / 2);
    q37_hit_one("h_sysmenu", window.left + frame + 8, window.top + frame + caption / 2);
    q37_hit_one("h_close", window.right - frame - 9, window.top + frame + caption / 2);
    q37_hit_one("h_left", window.left + 1, mid_y);
    q37_hit_one("h_right", window.right - 2, mid_y);
    q37_hit_one("h_top", mid_x, window.top + 1);
    q37_hit_one("h_bottom", mid_x, window.bottom - 2);
    q37_hit_one("h_tl", window.left + 1, window.top + 1);
    q37_hit_one("h_br", window.right - 2, window.bottom - 2);
    q37_hit_one("h_tr", window.right - 2, window.top + 1);
    q37_hit_one("h_bl", window.left + 1, window.bottom - 2);
    q37_hit_one("h_menu", origin.x + 60, origin.y - menu / 2);
    q37_hit_one("h_client", origin.x + 200, origin.y + 100);
    GetWindowRect(q37_e, &child);
    q37_hit_one("h_edit", (child.left + child.right) / 2, (child.top + child.bottom) / 2);
    GetWindowRect(q37_b, &child);
    q37_hit_one("h_button", (child.left + child.right) / 2, (child.top + child.bottom) / 2);
    q37_hit_one("h_vbar", origin.x + client.right + bar / 2, origin.y + 40);
    q37_hit_one("h_hbar", origin.x + 40, origin.y + client.bottom + bar / 2);
    q37_hit_one("h_sizebox", origin.x + client.right + bar / 2,
                origin.y + client.bottom + bar / 2);
    q37_hit_one("h_desktop", 620, 460);
    probe_in_park();
    q37_pump();
}

/* ---- setcursor ------------------------------------------------------------- */

static void q37_setcursor(void)
{
    HCURSOR arrow = q37_cursor_handles[0];
    HCURSOR wait = q37_cursor_handles[2];
    HCURSOR before;
    HCURSOR first;
    HCURSOR second;
    HCURSOR third;
    int counts[4];

    probe_phase("setcursor");
    before = GetCursor();
    first = SetCursor(wait);
    second = SetCursor(NULL);
    third = SetCursor(arrow);
    counts[0] = ShowCursor(FALSE);
    counts[1] = ShowCursor(TRUE);
    counts[2] = ShowCursor(TRUE);
    counts[3] = ShowCursor(FALSE);
    probe_start("setcursor");
    probe_str("before", q37_cursor_name(before));
    probe_str("r1", q37_cursor_name(first));
    probe_str("r2", q37_cursor_name(second));
    probe_str("r3", q37_cursor_name(third));
    probe_str("now", q37_cursor_name(GetCursor()));
    probe_s32("c0", counts[0]);
    probe_s32("c1", counts[1]);
    probe_s32("c2", counts[2]);
    probe_s32("c3", counts[3]);
    probe_end();
}

/* ---- the program ----------------------------------------------------------- */

static LRESULT CALLBACK q37_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    char kind = probe_ms_enter();
    int traced = q37_tracing && window == q37_m && probe_quiet == 0 && message != WM_TIMER &&
                 message != 0x0118;
    LRESULT result;

    if (traced) {
        probe_trace_x(kind, window, message, wparam, lparam);
    }
    if (message == WM_DESTROY && window == q37_m) {
        PostQuitMessage(0);
        result = 0;
    } else {
        result = DefWindowProcA(window, message, wparam, lparam);
    }
    if (traced) {
        probe_result_x(message, result, lparam);
    }
    probe_ms_leave();
    return result;
}

static void q37_register(const char *name, HICON icon, HICON small, LPCSTR menu)
{
    WNDCLASSEXA wc;

    probe_zero(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = q37_proc;
    wc.hInstance = q37_instance;
    wc.hIcon = icon;
    wc.hIconSm = small;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszMenuName = menu;
    wc.lpszClassName = name;
    RegisterClassExA(&wc);
}

void w95t_entry(void)
{
    MSG message;
    HICON icon;
    HICON small;

    probe_begin(Q37_ID);
    probe_in_init(Q37_ID);
    q37_instance = GetModuleHandleA(NULL);
    probe_env("start");
    probe_trace_mouse(1);

    icon = LoadIconA(q37_instance, "Q37I");
    small = (HICON) LoadImageA(q37_instance, "Q37S", IMAGE_ICON, 16, 16, 0);
    q37_class_icon = icon;
    q37_class_small = small;
    q37_register("W95T_Q37", icon, NULL, "Q37MENU");
    q37_register("W95T_Q37A", icon, NULL, NULL);
    q37_register("W95T_Q37B", icon, small, NULL);
    q37_m = CreateWindowExA(0, "W95T_Q37", "Q37", WS_OVERLAPPEDWINDOW | WS_VSCROLL | WS_HSCROLL,
                            100, 60, 300, 220, NULL, NULL, q37_instance, NULL);
    probe_name_window(q37_m, "m");
    q37_e = CreateWindowExA(0, "Edit", "edit", WS_CHILD | WS_VISIBLE | WS_BORDER, 10, 10, 100, 24,
                            q37_m, (HMENU) 1, q37_instance, NULL);
    q37_b = CreateWindowExA(0, "Button", "button", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 10, 50,
                            100, 24, q37_m, (HMENU) 2, q37_instance, NULL);
    probe_name_window(q37_e, "e");
    probe_name_window(q37_b, "b");
    q37_w1 = CreateWindowExA(0, "W95T_Q37A", "w1", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 10, 300, 200,
                             80, NULL, NULL, q37_instance, NULL);
    q37_w2 = CreateWindowExA(0, "W95T_Q37B", "w2", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 230, 300,
                             200, 80, NULL, NULL, q37_instance, NULL);
    probe_name_window(q37_w1, "w1");
    probe_name_window(q37_w2, "w2");
    ShowWindow(q37_m, SW_SHOW);
    UpdateWindow(q37_m);
    SetForegroundWindow(q37_m);
    probe_in_park();
    q37_pump();

    q37_screen = GetDC(NULL);
    q37_dc = CreateCompatibleDC(q37_screen);
    q37_bitmap = CreateCompatibleBitmap(q37_screen, Q37_DC, Q37_DC);
    q37_old_bitmap = SelectObject(q37_dc, q37_bitmap);

    q37_metrics();
    q37_system();
    q37_own();
    q37_create();
    q37_draw();
    q37_small();
    q37_hit();
    q37_setcursor();

    SelectObject(q37_dc, q37_old_bitmap);
    DeleteObject(q37_bitmap);
    DeleteDC(q37_dc);
    ReleaseDC(NULL, q37_screen);
    probe_env("end");
    DestroyWindow(q37_w1);
    DestroyWindow(q37_w2);
    DestroyWindow(q37_m);
    while (GetMessageA(&message, NULL, 0, 0)) {
        probe_ms_dispatch(&message);
    }
    probe_check(!IsWindow(q37_m), "closed");
    probe_finish();
}
