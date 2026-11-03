/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#include "PROBEPX.H"

#ifndef SPI_GETWORKAREA
#define SPI_GETWORKAREA 0x0030
#endif

/* At most 24 characters survive in a value; three values make a row line. */
#define PX_FIELD 24
#define PX_CHUNK 72
/* Ten "|c=RRGGBB" entries fit a legend line next to an 8-character id and name. */
#define PX_LEGEND_PER_LINE 10
#define PX_SYSCOLORS 25

typedef struct PxColour
{
    COLORREF colour;
    char code;
} PxColour;

static const PxColour px_fixed[] = {
    {RGB(0, 0, 0), 'K'},       {RGB(0, 0, 128), 'N'},     {RGB(128, 128, 128), 'G'},
    {RGB(192, 192, 192), 'S'}, {RGB(255, 255, 255), 'W'}, {RGB(0, 128, 128), 'T'},
    {RGB(128, 0, 0), 'm'},     {RGB(0, 128, 0), 'e'},     {RGB(128, 128, 0), 'o'},
    {RGB(128, 0, 128), 'p'},   {RGB(255, 0, 0), 'r'},     {RGB(0, 255, 0), 'l'},
    {RGB(255, 255, 0), 'y'},   {RGB(0, 0, 255), 'b'},     {RGB(255, 0, 255), 'f'},
    {RGB(0, 255, 255), 'c'},
};

/* Every printable letter the fixed table and '.' leave free, and no '|' or ';'. */
static const char px_codes[] = "0123456789ABCDEFHIJLMOPQRUVXYZadghijknqstuvwxz";
#define PX_DYNAMIC (sizeof(px_codes) - 1)

static COLORREF px_dynamic[PX_DYNAMIC];
static DWORD px_dynamic_count;
static COLORREF px_row[PX_CHUNK];
static DWORD px_crc_table[256];
static int px_crc_ready;

static char px_code(COLORREF colour)
{
    DWORD index;

    if (colour == CLR_INVALID) {
        return '.';
    }
    for (index = 0; index < sizeof(px_fixed) / sizeof(px_fixed[0]); index++) {
        if (px_fixed[index].colour == colour) {
            return px_fixed[index].code;
        }
    }
    for (index = 0; index < px_dynamic_count; index++) {
        if (px_dynamic[index] == colour) {
            return px_codes[index];
        }
    }
    return '?';
}

/* "RRGGBB": a COLORREF holds 0x00BBGGRR, and the legend reads like the probes' own. */
static void px_format_rgb(char *text, COLORREF colour)
{
    static const char table[] = "0123456789ABCDEF";
    DWORD bytes[3];
    DWORD index;

    bytes[0] = colour & 0xFF;
    bytes[1] = (colour >> 8) & 0xFF;
    bytes[2] = (colour >> 16) & 0xFF;
    for (index = 0; index < 3; index++) {
        text[index * 2] = table[bytes[index] >> 4];
        text[index * 2 + 1] = table[bytes[index] & 0xF];
    }
    text[6] = '\0';
}

/* Letters for the chunk's new colours, defined before the row that uses them. */
static void px_legend(const char *name, long count)
{
    char key[2];
    char rgb[7];
    long index;
    DWORD listed = 0;

    key[1] = '\0';
    for (index = 0; index < count; index++) {
        COLORREF colour = px_row[index];

        if (px_code(colour) != '?' || px_dynamic_count >= PX_DYNAMIC) {
            continue;
        }
        if (listed == 0) {
            probe_start("pxk");
            probe_str("f", name);
        }
        px_dynamic[px_dynamic_count] = colour;
        key[0] = px_codes[px_dynamic_count];
        px_dynamic_count++;
        px_format_rgb(rgb, colour);
        probe_str(key, rgb);
        listed++;
        if (listed == PX_LEGEND_PER_LINE) {
            probe_end();
            listed = 0;
        }
    }
    if (listed != 0) {
        probe_end();
    }
}

void probe_px_dc(const char *name, HDC dc, long left, long top, long width, long height)
{
    static const char *const keys[] = {"r0", "r1", "r2"};
    char field[PX_FIELD + 1];
    long y;
    long chunk;
    long start;
    long index;

    px_dynamic_count = 0;
    for (y = 0; y < height; y++) {
        for (chunk = 0; chunk < width; chunk += PX_CHUNK) {
            long count = width - chunk < PX_CHUNK ? width - chunk : PX_CHUNK;
            COLORREF unknown = 0;
            int has_unknown = 0;

            for (index = 0; index < count; index++) {
                px_row[index] = GetPixel(dc, left + chunk + index, top + y);
            }
            px_legend(name, count);
            probe_start("px");
            probe_str("f", name);
            probe_s32("y", y);
            probe_s32("x", chunk);
            for (start = 0; start < count; start += PX_FIELD) {
                for (index = 0; index < PX_FIELD && start + index < count; index++) {
                    field[index] = px_code(px_row[start + index]);
                    if (field[index] == '?' && !has_unknown) {
                        unknown = px_row[start + index];
                        has_unknown = 1;
                    }
                }
                field[index] = '\0';
                probe_str(keys[start / PX_FIELD], field);
            }
            probe_end();
            if (has_unknown) {
                probe_start("pxq");
                probe_str("f", name);
                probe_s32("y", y);
                probe_s32("x", chunk);
                probe_hex("c", (DWORD) unknown);
                probe_end();
            }
        }
    }
}

void probe_px_screen(const char *name, long left, long top, long width, long height)
{
    HDC dc = GetDC(NULL);

    probe_px_dc(name, dc, left, top, width, height);
    ReleaseDC(NULL, dc);
}

void probe_px_window(const char *name, HWND window)
{
    RECT rect;

    if (window == NULL || !GetWindowRect(window, &rect)) {
        return;
    }
    probe_px_screen(name, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top);
}

void probe_px_client(const char *name, HWND window, long left, long top, long width,
                     long height)
{
    POINT origin;

    if (window == NULL) {
        return;
    }
    origin.x = left;
    origin.y = top;
    ClientToScreen(window, &origin);
    probe_px_screen(name, origin.x, origin.y, width, height);
}

void probe_px_ink(const char *name, HDC dc, const RECT *rect, COLORREF background)
{
    RECT box;
    DWORD count = 0;
    DWORD crc = 0;
    long x;
    long y;

    box.left = rect->right;
    box.top = rect->bottom;
    box.right = rect->left;
    box.bottom = rect->top;
    for (y = rect->top; y < rect->bottom; y++) {
        for (x = rect->left; x < rect->right; x++) {
            if (GetPixel(dc, x, y) != background) {
                long at[2];

                at[0] = x - rect->left;
                at[1] = y - rect->top;
                crc = probe_crc32(crc, at, sizeof(at));
                count++;
                if (x < box.left) {
                    box.left = x;
                }
                if (y < box.top) {
                    box.top = y;
                }
                if (x + 1 > box.right) {
                    box.right = x + 1;
                }
                if (y + 1 > box.bottom) {
                    box.bottom = y + 1;
                }
            }
        }
    }
    if (count == 0) {
        box.left = box.top = box.right = box.bottom = 0;
    } else {
        box.left -= rect->left;
        box.right -= rect->left;
        box.top -= rect->top;
        box.bottom -= rect->top;
    }
    probe_start("ink");
    probe_str("f", name);
    probe_rect("box", &box);
    probe_u32("n", count);
    probe_hex("crc", crc);
    probe_end();
}

DWORD probe_crc32(DWORD crc, const void *data, DWORD size)
{
    const BYTE *bytes = (const BYTE *) data;
    DWORD index;

    if (!px_crc_ready) {
        DWORD value;

        for (value = 0; value < 256; value++) {
            DWORD entry = value;
            int bit;

            for (bit = 0; bit < 8; bit++) {
                entry = (entry & 1) ? (entry >> 1) ^ 0xEDB88320 : entry >> 1;
            }
            px_crc_table[value] = entry;
        }
        px_crc_ready = 1;
    }
    crc = ~crc;
    for (index = 0; index < size; index++) {
        crc = px_crc_table[(crc ^ bytes[index]) & 0xFF] ^ (crc >> 8);
    }
    return ~crc;
}

void probe_env(const char *when)
{
    HDC dc = GetDC(NULL);
    RECT work;
    long bits = GetDeviceCaps(dc, BITSPIXEL);
    long planes = GetDeviceCaps(dc, PLANES);
    long colours = GetDeviceCaps(dc, NUMCOLORS);
    DWORD raster = (DWORD) GetDeviceCaps(dc, RASTERCAPS);
    long dpi = GetDeviceCaps(dc, LOGPIXELSY);
    long width = GetSystemMetrics(SM_CXSCREEN);
    long height = GetSystemMetrics(SM_CYSCREEN);
    HWND tray = FindWindowA("Shell_TrayWnd", NULL);
    HWND manager = FindWindowA("Progman", NULL);
    int manager_icon = manager != NULL && IsIconic(manager);
    HWND front = GetForegroundWindow();
    DWORD front_process = 0;
    int caps = GetKeyState(VK_CAPITAL) & 1;
    int num = GetKeyState(VK_NUMLOCK) & 1;
    DWORD double_click = GetDoubleClickTime();
    DWORD blink = GetCaretBlinkTime();
    DWORD colours_crc = 0;
    int index;

    ReleaseDC(NULL, dc);
    probe_zero(&work, sizeof(work));
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    if (front != NULL) {
        GetWindowThreadProcessId(front, &front_process);
    }
    for (index = 0; index < PX_SYSCOLORS; index++) {
        DWORD colour = GetSysColor(index);

        colours_crc = probe_crc32(colours_crc, &colour, sizeof(colour));
    }

    probe_start("env");
    probe_str("when", when);
    probe_s32("bpp", bits);
    probe_s32("planes", planes);
    probe_s32("ncol", colours);
    probe_hex("raster", raster);
    probe_point("scr", width, height);
    probe_s32("dpi", dpi);
    probe_rect("work", &work);
    probe_end();

    probe_start("env2");
    probe_str("when", when);
    probe_u32("tray", tray != NULL);
    probe_u32("pm", manager != NULL);
    probe_u32("pmicon", (DWORD) manager_icon);
    if (front == NULL) {
        probe_str("fg", "none");
    } else {
        probe_str("fg", front_process == GetCurrentProcessId() ? "own" : "other");
    }
    probe_u32("caps", (DWORD) caps);
    probe_u32("num", (DWORD) num);
    probe_u32("dblclk", double_click);
    probe_u32("blink", blink);
    probe_hex("syscrc", colours_crc);
    probe_end();
}
