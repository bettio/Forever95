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
 * The desktop's wallpaper: SPI_SETDESKWALLPAPER, PaintDesktop and where the
 * setting is kept (wallpaper.c, metrics.c:400-405, listview.c:900-940).
 * Each entry is a mode of this program; every case opens with a "case" line.
 * The program writes its own bitmaps into C:\W95T\Q100WALL and removes them.
 * Every picture is 4x2 pixels of eight colours no system colour uses, so a
 * readout tells which file is shown, whether tiled (and from which origin)
 * or centred (and where), or none: a topmost window of this program's own over
 * the screen's middle is painted with PaintDesktop and read back.
 *
 *   Q100WALL (/memory), copy A (list RUN12, Program Manager): every change in
 *     memory only, no SPIF_UPDATEINIFILE. From a good 24-bit file, another
 *     24-bit one, an 8-bit one, a missing one, "", "(None)" and "(none)";
 *     each answer, last error and what then shows (wallpaper.c:82, :195).
 *     uiParam 1 beside 0 (metrics.c:403). SPIF_SENDWININICHANGE alone against
 *     no flag: who hears what. PaintDesktop into a memory DC, a DIB section's
 *     and a compatible bitmap's, with a wallpaper and without
 *     (wallpaper.c:251). The wallpaper found is set again, and the readout
 *     compared with the first one.
 *   Q100WBAD (/badfile), copy T2 (list RUN12X, last): the files USER has to
 *     read another way, each as the cases above, the least likely to upset it
 *     first: not a bitmap, OS/2's 12-byte header, RLE4 and RLE8. A top-down
 *     file is not among them: on run 12's first try SPI_SETDESKWALLPAPER
 *     answered it FALSE with the last error kept, and the PaintDesktop after
 *     it brought Windows 95 down, every program after it with it.
 *   Q100WINI (/inifile), copy T1 (list RUN12S, Program Manager): what cannot
 *     be put back byte for byte. TileWallpaper's default and which of WIN.INI's
 *     [Desktop] and the registry's Control Panel\Desktop decides, when it is
 *     read; Paint's own sequence (TileWallpaper "1" in one byte, then
 *     SPIF_UPDATEINIFILE|SPIF_SENDWININICHANGE, uiParam 1); then what
 *     SPIF_UPDATEINIFILE writes to WIN.INI and the registry for a file,
 *     "(None)" and "" (wallpaper.c:156, :178). Pictures DK15 (tiled) and DK16
 *     (centred). The values found are written back.
 *   Q100WLAB (/label), copy B's capture boot (RUN12E, Explorer, no Plus!): a
 *     screen-sized wallpaper set in memory, then My Computer's label box read
 *     from the screen before and after the desktop is redrawn: the desktop's
 *     colour as a box behind the white text, or the wallpaper (listview.c:
 *     904, :937). Picture DK05. "absent" without Shell_TrayWnd, "skip"
 *     without C:\W95T\COPYB.TXT; the wallpaper found is set again.
 *
 * Only the main thread writes lines. A hidden window of this program's own
 * records each WM_SETTINGCHANGE it is sent during a call.
 */

#include "PROBEPX.H"
#include "PROBESH.H"
#include "W95X.H"

#define QW_PROGRAM "Q100WALL"
#define QW_CODE 0x10F00000UL
#define QW_MARKER "C:\\W95T\\COPYB.TXT"
#define QW_DIR "C:\\W95T\\Q100WALL"
#define QW_CLASS "W95T_QWL"
#define QW_RX_CLASS "W95T_QWLR"
#define QW_DESKTOP_KEY "Control Panel\\Desktop"

/* The window painted with PaintDesktop: it covers the screen's middle and the work area's. */
#define QW_VIEW_X 288
#define QW_VIEW_Y 216
#define QW_VIEW_W 64
#define QW_VIEW_H 48
#define QW_PICTURE_W 4
#define QW_PICTURE_H 2
#define QW_RXS 16
#define QW_TEXT 128
#define QW_FULL_W 640
#define QW_FULL_H 480
#define QW_LATE_MS 30000

#ifndef SPIF_UPDATEINIFILE
#define SPIF_UPDATEINIFILE 0x0001
#endif
#ifndef SPIF_SENDWININICHANGE
#define SPIF_SENDWININICHANGE 0x0002
#endif
#ifndef WM_SETTINGCHANGE
#define WM_SETTINGCHANGE WM_WININICHANGE
#endif
#ifndef BI_RLE8
#define BI_RLE8 1L
#define BI_RLE4 2L
#endif
#define QW_LVM_GETITEMRECT 0x100E
#define QW_LVM_GETITEMSTATE 0x102C
#define QW_LVM_GETITEMTEXTA 0x102D
#define QW_LVIR_ICON 1
#define QW_LVIR_LABEL 2
#define QW_LVIS_FOCUSED 0x0001
#define QW_LVIS_SELECTED 0x0002
/* Where this program's structures live in probe_shared()'s page, clear of PROBESH's. */
#define QW_AT_ITEM 1024
#define QW_AT_RECT 1088
#define QW_AT_TEXT 1152
#define QW_AT_TEXT_MAX 64

/* PaintDesktop is USER32's since Windows 3.1; VC2's header leaves it out. */
__declspec(dllimport) BOOL WINAPI PaintDesktop(HDC dc);

/* ---- the pictures --------------------------------------------------------------------- */

/* Set A, the good file every case starts from; set B, every other file, rotated by one. */
static const DWORD qw_set_a[8] = {0xFF0000UL, 0x00FF00UL, 0x0000FFUL, 0xFFFF00UL,
                                  0xFF00FFUL, 0x00FFFFUL, 0x800000UL, 0x008000UL};
static const DWORD qw_set_b[8] = {0x00FF00UL, 0x0000FFUL, 0xFFFF00UL, 0xFF00FFUL,
                                  0x00FFFFUL, 0x800000UL, 0x008000UL, 0xFF0000UL};

typedef struct QwFile
{
    const char *name;
    const char *what;
} QwFile;

#define QW_FILE_A 0
#define QW_FILE_B24 1
#define QW_FILE_B8 2
#define QW_FILE_RLE8 3
#define QW_FILE_RLE4 4
#define QW_FILE_OS2 5
#define QW_FILE_TEXT 6
#define QW_FILE_MISSING 7
#define QW_FILES 8

static const QwFile qw_files[QW_FILES] = {
    {QW_DIR "\\W24.BMP", "a24"},     {QW_DIR "\\W24B.BMP", "b24"},  {QW_DIR "\\W8.BMP", "b8"},
    {QW_DIR "\\WRLE8.BMP", "rle8"},  {QW_DIR "\\WRLE4.BMP", "rle4"}, {QW_DIR "\\WOS2.BMP", "os2"},
    {QW_DIR "\\WTXT.BMP", "text"},   {QW_DIR "\\WNONE.BMP", "miss"},
};

static BYTE qw_bytes[1400];
static DWORD qw_used;

static void qw_put(DWORD value, DWORD count)
{
    DWORD index;

    for (index = 0; index < count && qw_used < sizeof(qw_bytes); index++) {
        qw_bytes[qw_used++] = (BYTE) (value >> (8 * index));
    }
}

/* The file header for what qw_bytes will hold, its pixels at @p offset. */
static void qw_file_header(DWORD size, DWORD offset)
{
    qw_used = 0;
    qw_put(0x4D42, 2);
    qw_put(size, 4);
    qw_put(0, 4);
    qw_put(offset, 4);
}

static void qw_info_header(long height, DWORD bits, DWORD compression, DWORD colors)
{
    qw_put(40, 4);
    qw_put(QW_PICTURE_W, 4);
    qw_put((DWORD) height, 4);
    qw_put(1, 2);
    qw_put(bits, 2);
    qw_put(compression, 4);
    qw_put(0, 4);
    qw_put(0, 4);
    qw_put(0, 4);
    qw_put(colors, 4);
    qw_put(0, 4);
}

static void qw_table(const DWORD *set, DWORD entries)
{
    DWORD index;

    for (index = 0; index < entries; index++) {
        qw_put(index < 8 ? set[index] : 0, 4);
    }
}

/* A 24-bit row, 12 bytes: no padding at four pixels. */
static void qw_row24(const DWORD *set, DWORD row)
{
    DWORD x;

    for (x = 0; x < QW_PICTURE_W; x++) {
        qw_put(set[row * 4 + x], 3);
    }
}

static int qw_write(const char *path, const BYTE *bytes, DWORD size)
{
    HANDLE file =
        CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    WriteFile(file, bytes, size, &written, NULL);
    CloseHandle(file);
    return written == size;
}

/* Each test file built in qw_bytes and written; answers how many were written. */
static DWORD qw_files_make(void)
{
    static const char text[] = "This is not a bitmap.\r\n";
    DWORD made = 0;
    DWORD row;

    CreateDirectoryA(QW_DIR, NULL);
    /* 24-bit, bottom-up: set A, then set B. */
    qw_file_header(54 + 24, 54);
    qw_info_header(QW_PICTURE_H, 24, BI_RGB, 0);
    qw_row24(qw_set_a, 1);
    qw_row24(qw_set_a, 0);
    made += (DWORD) qw_write(qw_files[QW_FILE_A].name, qw_bytes, qw_used);
    qw_file_header(54 + 24, 54);
    qw_info_header(QW_PICTURE_H, 24, BI_RGB, 0);
    qw_row24(qw_set_b, 1);
    qw_row24(qw_set_b, 0);
    made += (DWORD) qw_write(qw_files[QW_FILE_B24].name, qw_bytes, qw_used);
    /* 8-bit with an eight-entry table, rows of four indices. */
    qw_file_header(54 + 32 + 8, 54 + 32);
    qw_info_header(QW_PICTURE_H, 8, BI_RGB, 8);
    qw_table(qw_set_b, 8);
    qw_put(0x07060504UL, 4);
    qw_put(0x03020100UL, 4);
    made += (DWORD) qw_write(qw_files[QW_FILE_B8].name, qw_bytes, qw_used);
    /* RLE8: each row an absolute run of four, then end of line; end of bitmap last. */
    qw_file_header(54 + 32 + 18, 54 + 32);
    qw_info_header(QW_PICTURE_H, 8, BI_RLE8, 8);
    qw_table(qw_set_b, 8);
    for (row = 2; row > 0; row--) {
        DWORD base = (row - 1) * 4;

        qw_put(0x0400, 2);
        qw_put(base | ((base + 1) << 8) | ((base + 2) << 16) | ((base + 3) << 24), 4);
        qw_put(row == 1 ? 0x0100UL : 0x0000UL, 2);
    }
    qw_put(0, 2);
    made += (DWORD) qw_write(qw_files[QW_FILE_RLE8].name, qw_bytes, qw_used);
    /* RLE4: each row an absolute run of four nibbles, then end of line; end of bitmap last. */
    qw_file_header(54 + 64 + 14, 54 + 64);
    qw_info_header(QW_PICTURE_H, 4, BI_RLE4, 16);
    qw_table(qw_set_b, 16);
    for (row = 2; row > 0; row--) {
        DWORD base = (row - 1) * 4;

        qw_put(0x0400, 2);
        qw_put(((base << 4) | (base + 1)) | (((base + 2) << 4 | (base + 3)) << 8), 2);
        qw_put(row == 1 ? 0x0100UL : 0x0000UL, 2);
    }
    qw_put(0, 2);
    made += (DWORD) qw_write(qw_files[QW_FILE_RLE4].name, qw_bytes, qw_used);
    /* OS/2 1.x: a 12-byte BITMAPCOREHEADER, 24-bit, rows as Windows' own. */
    qw_file_header(26 + 24, 26);
    qw_put(12, 4);
    qw_put(QW_PICTURE_W, 2);
    qw_put(QW_PICTURE_H, 2);
    qw_put(1, 2);
    qw_put(24, 2);
    qw_row24(qw_set_b, 1);
    qw_row24(qw_set_b, 0);
    made += (DWORD) qw_write(qw_files[QW_FILE_OS2].name, qw_bytes, qw_used);
    made += (DWORD) qw_write(qw_files[QW_FILE_TEXT].name, (const BYTE *) text,
                             sizeof(text) - 1);
    DeleteFileA(qw_files[QW_FILE_MISSING].name);
    probe_start("files");
    probe_u32("made", made);
    probe_end();
    return made;
}

static void qw_files_drop(void)
{
    DWORD index;
    DWORD gone = 0;

    for (index = 0; index < QW_FILES; index++) {
        if (DeleteFileA(qw_files[index].name)) {
            gone++;
        }
    }
    DeleteFileA(QW_DIR "\\WFULL.BMP");
    probe_start("filesx");
    probe_u32("gone", gone);
    probe_u32("dir", (DWORD) RemoveDirectoryA(QW_DIR));
    probe_end();
}

/* ---- the program's state -------------------------------------------------------------- */

typedef struct QwRx
{
    DWORD wparam;
    char ism;
    char lp;
    char text[25];
} QwRx;

typedef struct QwMode
{
    const char *word;
    const char *id;
    void (*run)(void);
} QwMode;

static const char *qw_id = QW_PROGRAM;
static HINSTANCE qw_instance;
static DWORD qw_started;
static HWND qw_view;
static HWND qw_rx_window;
static QwRx qw_rx[QW_RXS];
static DWORD qw_rx_count;
static int qw_listening;
static char qw_found_paper[QW_TEXT];
static BYTE *qw_bits;
static HBITMAP qw_section;
static HDC qw_memory;

static int qw_late(const char *what)
{
    if (GetTickCount() - qw_started < QW_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static void qw_case(const char *tag)
{
    probe_start("case");
    probe_str("c", tag);
    probe_u32("ds", (GetTickCount() - qw_started + 50) / 100);
    probe_end();
}

static void qw_error(const char *key, DWORD error)
{
    if (error == 0x9595UL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

static void qw_pump(DWORD ms)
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
        Sleep(10);
    }
}

static void qw_copy(char *to, const char *from, DWORD cap)
{
    DWORD index;

    for (index = 0; index + 1 < cap && from[index] != '\0'; index++) {
        to[index] = from[index];
    }
    to[index] = '\0';
}

/* ---- the windows: the painted one and the listener ------------------------------------- */

static LRESULT CALLBACK qw_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_SETTINGCHANGE && window == qw_rx_window && qw_listening) {
        if (qw_rx_count < QW_RXS) {
            QwRx *rx = &qw_rx[qw_rx_count++];

            rx->wparam = (DWORD) wparam;
            rx->ism = (char) (InSendMessage() ? '1' : '0');
            rx->text[0] = '\0';
            if (lparam == 0) {
                rx->lp = '0';
            } else if (!IsBadStringPtrA((LPCSTR) lparam, 64)) {
                rx->lp = 's';
                qw_copy(rx->text, (const char *) lparam, sizeof(rx->text));
            } else {
                rx->lp = 'x';
            }
        }
        return 0;
    }
    if (message == WM_ERASEBKGND && window == qw_view) {
        return 1;
    }
    if (message == WM_PAINT && window == qw_view) {
        PAINTSTRUCT paint;

        BeginPaint(window, &paint);
        EndPaint(window, &paint);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static void qw_windows_make(void)
{
    WNDCLASSA wc;

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = qw_proc;
    wc.hInstance = qw_instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.lpszClassName = QW_CLASS;
    RegisterClassA(&wc);
    qw_view = CreateWindowExA(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, QW_CLASS, "", WS_POPUP,
                              QW_VIEW_X, QW_VIEW_Y, QW_VIEW_W, QW_VIEW_H, NULL, NULL, qw_instance,
                              NULL);
    qw_rx_window = CreateWindowExA(0, QW_CLASS, "Q100 listener", WS_OVERLAPPEDWINDOW, 0, 0, 100,
                                   60, NULL, NULL, qw_instance, NULL);
    if (qw_view != NULL) {
        ShowWindow(qw_view, SW_SHOWNA);
        UpdateWindow(qw_view);
    }
    qw_section = NULL;
    qw_memory = CreateCompatibleDC(NULL);
    {
        BITMAPINFO info;
        void *memory = NULL;

        probe_zero(&info, sizeof(info));
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = QW_VIEW_W;
        info.bmiHeader.biHeight = -QW_VIEW_H;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 24;
        info.bmiHeader.biCompression = BI_RGB;
        qw_section = CreateDIBSection(NULL, &info, DIB_RGB_COLORS, &memory, NULL, 0);
        qw_bits = (BYTE *) memory;
    }
    probe_start("win");
    probe_u32("view", (DWORD) (qw_view != NULL));
    probe_u32("rx", (DWORD) (qw_rx_window != NULL));
    probe_u32("sec", (DWORD) (qw_section != NULL && qw_memory != NULL));
    probe_end();
    qw_pump(200);
}

static void qw_windows_gone(void)
{
    if (qw_view != NULL) {
        DestroyWindow(qw_view);
    }
    if (qw_rx_window != NULL) {
        DestroyWindow(qw_rx_window);
    }
    if (qw_memory != NULL) {
        DeleteDC(qw_memory);
    }
    if (qw_section != NULL) {
        DeleteObject(qw_section);
    }
    qw_pump(100);
}

/* ---- what shows ------------------------------------------------------------------------ */

static DWORD qw_pixel(const BYTE *bits, long width, long x, long y)
{
    DWORD stride = ((DWORD) width * 3 + 3) & ~3UL;
    const BYTE *at = bits + (DWORD) y * stride + (DWORD) x * 3;

    return ((DWORD) at[2] << 16) | ((DWORD) at[1] << 8) | at[0];
}

static DWORD qw_rgb(COLORREF color)
{
    return ((DWORD) GetRValue(color) << 16) | ((DWORD) GetGValue(color) << 8) | GetBValue(color);
}

/* How many pixels match a set tiled from phase (px, py), the area's corner at (ox, oy). */
static DWORD qw_tile_matches(const BYTE *bits, const DWORD *set, long ox, long oy, long px,
                             long py)
{
    DWORD matches = 0;
    long x;
    long y;

    for (y = 0; y < QW_VIEW_H; y++) {
        for (x = 0; x < QW_VIEW_W; x++) {
            long sx = ox + x + px;
            long sy = oy + y + py;

            if (qw_pixel(bits, QW_VIEW_W, x, y) == set[(sx & 3) + 4 * (sy & 1)]) {
                matches++;
            }
        }
    }
    return matches;
}

/*
 * The 64x48 area in qw_bits read: how many pixels are the desktop's colour, the
 * box round the others, the best tiling phase of each set and its count, and
 * the picture's kind: tA/tB tiled, cA/cB a 4x2 block alone, bg nothing, mix.
 */
static void qw_classify(const char *tag, long ox, long oy)
{
    DWORD background = qw_rgb(GetSysColor(COLOR_BACKGROUND));
    DWORD total = QW_VIEW_W * QW_VIEW_H;
    DWORD plain = 0;
    DWORD best_a = 0;
    DWORD best_b = 0;
    long phase_a = -1;
    long phase_b = -1;
    long left = QW_VIEW_W;
    long top = QW_VIEW_H;
    long right = -1;
    long bottom = -1;
    const char *kind = "mix";
    long px;
    long py;
    long x;
    long y;
    RECT box;

    for (y = 0; y < QW_VIEW_H; y++) {
        for (x = 0; x < QW_VIEW_W; x++) {
            if (qw_pixel(qw_bits, QW_VIEW_W, x, y) == background) {
                plain++;
            } else {
                left = x < left ? x : left;
                top = y < top ? y : top;
                right = x > right ? x : right;
                bottom = y > bottom ? y : bottom;
            }
        }
    }
    for (py = 0; py < 2; py++) {
        for (px = 0; px < 4; px++) {
            DWORD a = qw_tile_matches(qw_bits, qw_set_a, ox, oy, px, py);
            DWORD b = qw_tile_matches(qw_bits, qw_set_b, ox, oy, px, py);

            if (a > best_a) {
                best_a = a;
                phase_a = px + 4 * py;
            }
            if (b > best_b) {
                best_b = b;
                phase_b = px + 4 * py;
            }
        }
    }
    if (plain == total) {
        kind = "bg";
    } else if (best_a == total) {
        kind = "tA";
    } else if (best_b == total) {
        kind = "tB";
    } else if (right - left + 1 == QW_PICTURE_W && bottom - top + 1 == QW_PICTURE_H &&
               plain == total - QW_PICTURE_W * QW_PICTURE_H) {
        DWORD a_ok = 0;
        DWORD b_ok = 0;

        for (y = 0; y < QW_PICTURE_H; y++) {
            for (x = 0; x < QW_PICTURE_W; x++) {
                DWORD pixel = qw_pixel(qw_bits, QW_VIEW_W, left + x, top + y);

                a_ok += pixel == qw_set_a[x + 4 * y] ? 1 : 0;
                b_ok += pixel == qw_set_b[x + 4 * y] ? 1 : 0;
            }
        }
        kind = a_ok == 8 ? "cA" : b_ok == 8 ? "cB" : "blk";
    }
    if (right >= 0) {
        SetRect(&box, ox + left, oy + top, ox + right + 1, oy + bottom + 1);
    } else {
        SetRect(&box, 0, 0, 0, 0);
    }
    probe_start("look");
    probe_str("c", tag);
    probe_str("k", kind);
    probe_u32("nbg", plain);
    probe_rect("box", &box);
    probe_s32("pa", phase_a);
    probe_u32("na", best_a);
    probe_s32("pb", phase_b);
    probe_u32("nb", best_b);
    probe_end();
    probe_start("lookc");
    probe_str("c", tag);
    probe_hex("crc", probe_crc32(0, qw_bits, ((QW_VIEW_W * 3 + 3) & ~3UL) * QW_VIEW_H));
    probe_hex("bg", background);
    probe_hex("p0", qw_pixel(qw_bits, QW_VIEW_W, 0, 0));
    probe_hex("pc", qw_pixel(qw_bits, QW_VIEW_W, 318 - QW_VIEW_X, 239 - QW_VIEW_Y));
    probe_end();
}

/* The window over the screen's middle painted with PaintDesktop and read back. */
static DWORD qw_view_read(const char *tag)
{
    HDC dc;
    HGDIOBJ old;
    BOOL painted = FALSE;
    DWORD crc;

    if (qw_view == NULL || qw_section == NULL || qw_memory == NULL) {
        probe_start("look");
        probe_str("c", tag);
        probe_str("k", "none");
        probe_end();
        return 0;
    }
    dc = GetDC(qw_view);
    painted = PaintDesktop(dc);
    old = SelectObject(qw_memory, qw_section);
    BitBlt(qw_memory, 0, 0, QW_VIEW_W, QW_VIEW_H, dc, 0, 0, SRCCOPY);
    GdiFlush();
    SelectObject(qw_memory, old);
    ReleaseDC(qw_view, dc);
    probe_start("pd");
    probe_str("c", tag);
    probe_u32("r", (DWORD) painted);
    probe_end();
    qw_classify(tag, QW_VIEW_X, QW_VIEW_Y);
    crc = probe_crc32(0, qw_bits, ((QW_VIEW_W * 3 + 3) & ~3UL) * QW_VIEW_H);
    return crc;
}

/* ---- the setting ----------------------------------------------------------------------- */

/* SPI_SETDESKWALLPAPER, its answer and last error, and what was heard during it. */
static BOOL qw_set(const char *tag, UINT parameter, const char *path, UINT flags)
{
    DWORD error;
    BOOL ok;
    DWORD index;

    qw_rx_count = 0;
    qw_listening = 1;
    SetLastError(0x9595);
    ok = SystemParametersInfoA(SPI_SETDESKWALLPAPER, parameter, (PVOID) path, flags);
    error = GetLastError();
    qw_listening = 0;
    probe_start("set");
    probe_str("c", tag);
    probe_u32("ui", parameter);
    probe_u32("fl", flags);
    probe_u32("ok", (DWORD) ok);
    qw_error("err", error);
    probe_u32("rx", qw_rx_count);
    probe_end();
    for (index = 0; index < qw_rx_count; index++) {
        char flag[2];

        probe_start("rx");
        probe_str("c", tag);
        probe_hex("wp", qw_rx[index].wparam);
        flag[0] = qw_rx[index].ism;
        flag[1] = '\0';
        probe_str("ism", flag);
        flag[0] = qw_rx[index].lp;
        probe_str("lp", flag);
        probe_short_text("lt", qw_rx[index].text);
        probe_end();
    }
    return ok;
}

/* WIN.INI's [Desktop] value of @p key ("-" absent) and the registry's, on one line. */
static void qw_value_line(const char *tag, const char *key)
{
    static char ini[QW_TEXT];
    static BYTE data[QW_TEXT];
    DWORD size = sizeof(data) - 1;
    DWORD type = 0;
    LONG got = -1;
    HKEY desktop;

    GetProfileStringA("Desktop", key, "-", ini, sizeof(ini));
    probe_zero(data, sizeof(data));
    if (RegOpenKeyExA(HKEY_CURRENT_USER, QW_DESKTOP_KEY, 0, KEY_READ, &desktop) ==
        ERROR_SUCCESS) {
        got = RegQueryValueExA(desktop, (LPSTR) key, NULL, &type, data, &size);
        RegCloseKey(desktop);
    }
    probe_start("val");
    probe_str("c", tag);
    probe_short_text("k", key);
    probe_short_text("ini", ini);
    probe_s32("got", got);
    probe_u32("t", type);
    probe_u32("n", got == ERROR_SUCCESS ? size : 0);
    probe_short_text("reg", got == ERROR_SUCCESS && type == REG_SZ ? (const char *) data : "-");
    probe_end();
}

static void qw_values_lines(const char *tag)
{
    qw_value_line(tag, "Wallpaper");
    qw_value_line(tag, "TileWallpaper");
    qw_value_line(tag, "Pattern");
}

/* The wallpaper as found: the registry's, else WIN.INI's, else "(None)". */
static void qw_found_read(void)
{
    BYTE data[QW_TEXT];
    DWORD size = sizeof(data) - 1;
    DWORD type = 0;
    HKEY desktop;
    int got = 0;

    probe_zero(data, sizeof(data));
    if (RegOpenKeyExA(HKEY_CURRENT_USER, QW_DESKTOP_KEY, 0, KEY_READ, &desktop) ==
        ERROR_SUCCESS) {
        got = RegQueryValueExA(desktop, "Wallpaper", NULL, &type, data, &size) == ERROR_SUCCESS &&
              type == REG_SZ;
        RegCloseKey(desktop);
    }
    if (got) {
        qw_copy(qw_found_paper, (const char *) data, sizeof(qw_found_paper));
    } else {
        GetProfileStringA("Desktop", "Wallpaper", "(None)", qw_found_paper, sizeof(qw_found_paper));
    }
    probe_start("found");
    probe_str("src", got ? "reg" : "ini");
    probe_short_text("wp", qw_found_paper);
    probe_end();
}

/* One case: back to set A first unless asked not to, then the call and what shows. */
static void qw_try(const char *tag, UINT parameter, const char *path, UINT flags, int from_a)
{
    qw_case(tag);
    if (from_a) {
        qw_set("pre", 0, qw_files[QW_FILE_A].name, 0);
        qw_view_read("pre");
    }
    qw_set(tag, parameter, path, flags);
    qw_view_read(tag);
}

/* ---- PaintDesktop into memory DCs ----------------------------------------------------- */

/* PaintDesktop into a DIB section's DC and a compatible bitmap's, both first filled grey. */
static void qw_memory_paint(const char *tag)
{
    static BYTE rows[((QW_VIEW_W * 3 + 3) & ~3UL) * QW_VIEW_H];
    HDC memory = CreateCompatibleDC(NULL);
    HDC screen = GetDC(NULL);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, QW_VIEW_W, QW_VIEW_H);
    HBRUSH grey = CreateSolidBrush(RGB(0x40, 0x40, 0x40));
    HGDIOBJ old;
    BITMAPINFO info;
    RECT whole;
    BOOL painted;
    char name[16];
    int lines = 0;
    DWORD index;

    SetRect(&whole, 0, 0, QW_VIEW_W, QW_VIEW_H);
    qw_case(tag);
    if (memory != NULL && qw_section != NULL) {
        old = SelectObject(memory, qw_section);
        FillRect(memory, &whole, grey);
        painted = PaintDesktop(memory);
        GdiFlush();
        SelectObject(memory, old);
        lstrcpyA(name, tag);
        lstrcatA(name, "_dib");
        probe_start("pd");
        probe_str("c", name);
        probe_u32("r", (DWORD) painted);
        probe_end();
        qw_classify(name, 0, 0);
    }
    if (memory != NULL && bitmap != NULL) {
        old = SelectObject(memory, bitmap);
        FillRect(memory, &whole, grey);
        painted = PaintDesktop(memory);
        SelectObject(memory, old);
        probe_zero(&info, sizeof(info));
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = QW_VIEW_W;
        info.bmiHeader.biHeight = -QW_VIEW_H;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 24;
        info.bmiHeader.biCompression = BI_RGB;
        lines = GetDIBits(screen, bitmap, 0, QW_VIEW_H, rows, &info, DIB_RGB_COLORS);
        for (index = 0; lines == QW_VIEW_H && index < sizeof(rows); index++) {
            qw_bits[index] = rows[index];
        }
        lstrcpyA(name, tag);
        lstrcatA(name, "_ddb");
        probe_start("pd");
        probe_str("c", name);
        probe_u32("r", (DWORD) painted);
        probe_s32("lines", (long) lines);
        probe_end();
        if (lines == QW_VIEW_H) {
            qw_classify(name, 0, 0);
        }
    }
    if (grey != NULL) {
        DeleteObject(grey);
    }
    if (bitmap != NULL) {
        DeleteObject(bitmap);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    ReleaseDC(NULL, screen);
}

typedef struct QwKept
{
    char ini[QW_TEXT];
    int ini_had;
    BYTE data[QW_TEXT];
    DWORD size;
    DWORD type;
    int reg_had;
} QwKept;

static QwKept qw_kept_paper;
static QwKept qw_kept_tile;

static void qw_keep(QwKept *kept, const char *key)
{
    HKEY desktop;

    GetProfileStringA("Desktop", key, "\x01", kept->ini, sizeof(kept->ini));
    kept->ini_had = kept->ini[0] != '\x01';
    kept->size = sizeof(kept->data);
    kept->reg_had = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, QW_DESKTOP_KEY, 0, KEY_READ, &desktop) ==
        ERROR_SUCCESS) {
        kept->reg_had = RegQueryValueExA(desktop, (LPSTR) key, NULL, &kept->type, kept->data,
                                         &kept->size) == ERROR_SUCCESS;
        RegCloseKey(desktop);
    }
}

static void qw_put_back(const QwKept *kept, const char *key)
{
    HKEY desktop;

    WriteProfileStringA("Desktop", key, kept->ini_had ? kept->ini : NULL);
    if (RegCreateKeyA(HKEY_CURRENT_USER, QW_DESKTOP_KEY, &desktop) == ERROR_SUCCESS) {
        if (kept->reg_had) {
            RegSetValueExA(desktop, key, 0, kept->type, kept->data, kept->size);
        } else {
            RegDeleteValueA(desktop, (LPSTR) key);
        }
        RegCloseKey(desktop);
    }
}

/*
 * After changes made in memory only: whether WIN.INI's and the registry's value
 * of @p key are still the ones found. A registry value that moved is put back,
 * byte for byte; a WIN.INI one could not be, and is only reported.
 */
static int qw_unchanged(const QwKept *kept, const char *key)
{
    QwKept now;
    int ini_same;
    int reg_same;
    DWORD index;

    qw_keep(&now, key);
    ini_same = now.ini_had == kept->ini_had &&
               (!kept->ini_had || lstrcmpA(now.ini, kept->ini) == 0);
    reg_same = now.reg_had == kept->reg_had &&
               (!kept->reg_had || (now.type == kept->type && now.size == kept->size));
    for (index = 0; reg_same && kept->reg_had && index < kept->size; index++) {
        reg_same = now.data[index] == kept->data[index];
    }
    if (!reg_same) {
        HKEY desktop;

        if (RegCreateKeyA(HKEY_CURRENT_USER, QW_DESKTOP_KEY, &desktop) == ERROR_SUCCESS) {
            if (kept->reg_had) {
                RegSetValueExA(desktop, key, 0, kept->type, kept->data, kept->size);
            } else {
                RegDeleteValueA(desktop, (LPSTR) key);
            }
            RegCloseKey(desktop);
        }
    }
    probe_start("same");
    probe_short_text("k", key);
    probe_u32("ini", (DWORD) ini_same);
    probe_u32("reg", (DWORD) reg_same);
    probe_end();
    return ini_same && reg_same;
}

/* ---- Q100WALL: in memory, on copy A ---------------------------------------------------- */

/* The wallpaper found, kept and read; then the test files. Answers the found readout. */
static DWORD qw_cases_begin(void)
{
    DWORD found_crc;

    probe_env("start");
    qw_windows_make();
    qw_found_read();
    qw_values_lines("found");
    qw_keep(&qw_kept_paper, "Wallpaper");
    qw_keep(&qw_kept_tile, "TileWallpaper");
    found_crc = qw_view_read("found");
    qw_files_make();
    return found_crc;
}

/* The wallpaper found set again, and checked against what was kept and read at the start. */
static void qw_cases_end(DWORD found_crc)
{
    DWORD back_crc;
    int same_paper;
    int same_tile;

    qw_case("restore");
    qw_set("back", 0, qw_found_paper, 0);
    back_crc = qw_view_read("back");
    qw_values_lines("end");
    same_paper = qw_unchanged(&qw_kept_paper, "Wallpaper");
    same_tile = qw_unchanged(&qw_kept_tile, "TileWallpaper");
    probe_start("restore");
    probe_short_text("wp", qw_found_paper);
    probe_u32("pix", (DWORD) (back_crc == found_crc));
    probe_u32("restored", (DWORD) (back_crc == found_crc && same_paper && same_tile));
    probe_end();
    qw_files_drop();
    qw_windows_gone();
}

static void qw_memory_entry(void)
{
    DWORD found_crc = qw_cases_begin();

    qw_try("a24", 0, qw_files[QW_FILE_A].name, 0, 0);
    qw_try("a24u1", 1, qw_files[QW_FILE_A].name, 0, 0);
    qw_try("b24", 0, qw_files[QW_FILE_B24].name, 0, 1);
    qw_try("b8", 0, qw_files[QW_FILE_B8].name, 0, 1);
    qw_try("miss", 0, qw_files[QW_FILE_MISSING].name, 0, 1);
    qw_try("empty", 0, "", 0, 1);
    qw_try("none", 0, "(None)", 0, 1);
    qw_try("nonelc", 0, "(none)", 0, 1);
    if (!qw_late("send")) {
        qw_try("quiet", 0, qw_files[QW_FILE_A].name, 0, 0);
        qw_try("send", 0, qw_files[QW_FILE_A].name, SPIF_SENDWININICHANGE, 0);
    }
    if (!qw_late("memdc")) {
        qw_set("pre", 0, qw_files[QW_FILE_A].name, 0);
        qw_memory_paint("mem_a");
        qw_set("pre", 0, "(None)", 0);
        qw_memory_paint("mem_none");
    }
    qw_cases_end(found_crc);
}

/* ---- Q100WBAD: the files read another way, on copy T2 ------------------------------------ */

static void qw_badfile_entry(void)
{
    DWORD found_crc = qw_cases_begin();

    qw_try("text", 0, qw_files[QW_FILE_TEXT].name, 0, 1);
    qw_try("os2", 0, qw_files[QW_FILE_OS2].name, 0, 1);
    qw_try("rle4", 0, qw_files[QW_FILE_RLE4].name, 0, 1);
    qw_try("rle8", 0, qw_files[QW_FILE_RLE8].name, 0, 1);
    qw_cases_end(found_crc);
}

/* ---- Q100WINI: WIN.INI, the registry and SPIF_UPDATEINIFILE, on copy T1 --------------- */

/* TileWallpaper written to WIN.INI ("" deletes it) and the registry (NULL deletes, its size
 * given, Paint's own one byte included). */
static void qw_tile_sources(const char *ini, const char *reg, DWORD reg_size)
{
    HKEY desktop;

    WriteProfileStringA("Desktop", "TileWallpaper", ini[0] != '\0' ? ini : NULL);
    if (RegCreateKeyA(HKEY_CURRENT_USER, QW_DESKTOP_KEY, &desktop) == ERROR_SUCCESS) {
        if (reg != NULL) {
            RegSetValueExA(desktop, "TileWallpaper", 0, REG_SZ, (const BYTE *) reg, reg_size);
        } else {
            RegDeleteValueA(desktop, "TileWallpaper");
        }
        RegCloseKey(desktop);
    }
}

typedef struct QwTileCase
{
    const char *tag;
    const char *ini;
    const char *reg;
    DWORD reg_size;
    UINT parameter;
} QwTileCase;

/* Which source decides tiling, and the default with neither (wallpaper.c:156). */
static const QwTileCase qw_tile_cases[] = {
    {"dflt", "", NULL, 0, 0},    {"i1", "1", NULL, 0, 0},     {"i0", "0", NULL, 0, 0},
    {"r1", "", "1", 2, 0},       {"r0", "", "0", 2, 0},       {"i1r0", "1", "0", 2, 0},
    {"i0r1", "0", "1", 2, 0},    {"r1one", "", "1", 1, 0},    {"ui1", "0", "0", 2, 1},
};

static void qw_tile_case(const QwTileCase *one)
{
    qw_case(one->tag);
    qw_tile_sources(one->ini, one->reg, one->reg_size);
    qw_value_line(one->tag, "TileWallpaper");
    qw_set(one->tag, one->parameter, qw_files[QW_FILE_A].name, 0);
    qw_view_read(one->tag);
}

static void qw_ini_entry(void)
{
    DWORD index;

    probe_env("start");
    qw_windows_make();
    qw_found_read();
    qw_values_lines("found");
    qw_keep(&qw_kept_paper, "Wallpaper");
    qw_keep(&qw_kept_tile, "TileWallpaper");
    qw_view_read("found");
    qw_files_make();
    for (index = 0; index < sizeof(qw_tile_cases) / sizeof(qw_tile_cases[0]); index++) {
        qw_tile_case(&qw_tile_cases[index]);
    }
    /* Tiled by WIN.INI, then WIN.INI changed with no call: is it read again at a paint? */
    qw_case("later");
    qw_tile_sources("1", NULL, 0);
    qw_set("later", 0, qw_files[QW_FILE_A].name, 0);
    qw_tile_sources("0", NULL, 0);
    InvalidateRect(qw_view, NULL, TRUE);
    qw_pump(200);
    qw_view_read("later");
    if (!qw_late("paint")) {
        /* Paint's Set As Wallpaper: TileWallpaper "1" in one byte, then both flags. */
        qw_case("paint1");
        qw_tile_sources("", "1", 1);
        qw_set("paint1", 1, qw_files[QW_FILE_A].name, SPIF_UPDATEINIFILE | SPIF_SENDWININICHANGE);
        qw_view_read("paint1");
        qw_values_lines("paint1");
        probe_shot("DK15", 0);
        qw_case("paint0");
        qw_tile_sources("", "0", 1);
        qw_set("paint0", 0, qw_files[QW_FILE_A].name, SPIF_UPDATEINIFILE | SPIF_SENDWININICHANGE);
        qw_view_read("paint0");
        qw_values_lines("paint0");
        probe_shot("DK16", 0);
    }
    if (!qw_late("upd")) {
        qw_case("upd");
        qw_set("upd", 0, qw_files[QW_FILE_B8].name, SPIF_UPDATEINIFILE);
        qw_values_lines("upd");
        qw_case("updnone");
        qw_set("updnone", 0, "(None)", SPIF_UPDATEINIFILE);
        qw_values_lines("updnone");
        qw_case("updempty");
        qw_set("updempty", 0, "", SPIF_UPDATEINIFILE);
        qw_values_lines("updempty");
        qw_case("updsend");
        qw_set("updsend", 0, qw_files[QW_FILE_A].name, SPIF_UPDATEINIFILE | SPIF_SENDWININICHANGE);
        qw_values_lines("updsend");
    }
    qw_case("restore");
    qw_put_back(&qw_kept_paper, "Wallpaper");
    qw_put_back(&qw_kept_tile, "TileWallpaper");
    qw_set("back", 0, qw_found_paper, 0);
    qw_view_read("back");
    qw_values_lines("end");
    qw_files_drop();
    qw_windows_gone();
}

/* ---- Q100WLAB: My Computer's label over a wallpaper, under Explorer ------------------- */

static HWND qw_desk_list;

typedef struct QwSeek
{
    const char *class_name;
    HWND found;
} QwSeek;

static BOOL CALLBACK qw_kid_one(HWND window, LPARAM parameter)
{
    QwSeek *seek = (QwSeek *) parameter;
    char name[32];

    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpA(name, seek->class_name) == 0) {
        seek->found = window;
        return FALSE;
    }
    return TRUE;
}

static HWND qw_kid(HWND parent, const char *class_name)
{
    QwSeek seek;

    seek.class_name = class_name;
    seek.found = NULL;
    if (parent != NULL) {
        EnumChildWindows(parent, (WNDENUMPROC) qw_kid_one, (LPARAM) &seek);
    }
    return seek.found;
}

static DWORD qw_send(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *answered)
{
    DWORD result = 0;
    int ok = window != NULL && SendMessageTimeoutA(window, message, wparam, lparam,
                                                   SMTO_ABORTIFHUNG, 1000, &result) != 0;

    if (answered != NULL) {
        *answered = ok;
    }
    return ok ? result : 0;
}

/* Item 0's rectangle of @p code in screen coordinates, through the shared page. */
static int qw_item_rect(DWORD code, RECT *rect)
{
    BYTE *page = probe_shared();
    int answered = 0;
    POINT corner;
    DWORD ok;

    SetRect(rect, 0, 0, 0, 0);
    if (page == NULL || qw_desk_list == NULL) {
        return 0;
    }
    probe_zero(page + QW_AT_RECT, 16);
    *(DWORD *) (page + QW_AT_RECT) = code;
    ok = qw_send(qw_desk_list, QW_LVM_GETITEMRECT, 0, (LPARAM) (page + QW_AT_RECT), &answered);
    if (!answered || ok == 0) {
        return 0;
    }
    *rect = *(const RECT *) (page + QW_AT_RECT);
    corner.x = rect->left;
    corner.y = rect->top;
    ClientToScreen(qw_desk_list, &corner);
    OffsetRect(rect, corner.x - rect->left, corner.y - rect->top);
    return 1;
}

static void qw_item_text(char *text, DWORD size)
{
    BYTE *page = probe_shared();
    int answered = 0;
    DWORD index;

    text[0] = '\0';
    if (page == NULL || qw_desk_list == NULL) {
        return;
    }
    probe_zero(page + QW_AT_ITEM, 40);
    *(DWORD *) (page + QW_AT_ITEM + 20) = (DWORD) (page + QW_AT_TEXT);
    *(DWORD *) (page + QW_AT_ITEM + 24) = QW_AT_TEXT_MAX;
    page[QW_AT_TEXT] = '\0';
    qw_send(qw_desk_list, QW_LVM_GETITEMTEXTA, 0, (LPARAM) (page + QW_AT_ITEM), &answered);
    page[QW_AT_TEXT + QW_AT_TEXT_MAX - 1] = '\0';
    for (index = 0; index + 1 < size && page[QW_AT_TEXT + index] != '\0'; index++) {
        text[index] = (char) page[QW_AT_TEXT + index];
    }
    text[index] = '\0';
}

/*
 * The screen inside @p rect and in a ring 3 pixels wide round it, read: how
 * many pixels are the desktop's colour, white, the wallpaper's at their place
 * (set A tiled from the screen's corner) or anything else.
 */
static DWORD qw_region_lines(const char *tag, const RECT *rect)
{
    static BYTE rows[((96 * 3 + 3) & ~3UL) * 48];
    DWORD background = qw_rgb(GetSysColor(COLOR_BACKGROUND));
    DWORD inside[4];
    DWORD ring[4];
    HDC screen;
    HDC memory;
    HBITMAP section;
    HGDIOBJ old;
    BITMAPINFO info;
    void *bits = NULL;
    long width = rect->right - rect->left + 6;
    long height = rect->bottom - rect->top + 6;
    DWORD crc = 0;
    long x;
    long y;
    DWORD index;

    for (index = 0; index < 4; index++) {
        inside[index] = 0;
        ring[index] = 0;
    }
    if (width <= 6 || height <= 6 || width > 96 || height > 48) {
        probe_start("reg");
        probe_str("c", tag);
        probe_str("k", "size");
        probe_rect("r", rect);
        probe_end();
        return 0;
    }
    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    screen = GetDC(NULL);
    memory = CreateCompatibleDC(screen);
    section = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    if (memory != NULL && section != NULL && bits != NULL) {
        old = SelectObject(memory, section);
        BitBlt(memory, 0, 0, (int) width, (int) height, screen, rect->left - 3, rect->top - 3,
               SRCCOPY);
        GdiFlush();
        SelectObject(memory, old);
        for (index = 0; index < (((DWORD) width * 3 + 3) & ~3UL) * (DWORD) height; index++) {
            rows[index] = ((const BYTE *) bits)[index];
        }
        for (y = 0; y < height; y++) {
            for (x = 0; x < width; x++) {
                DWORD pixel = qw_pixel(rows, width, x, y);
                long sx = rect->left - 3 + x;
                long sy = rect->top - 3 + y;
                int in = x >= 3 && x < width - 3 && y >= 3 && y < height - 3;
                DWORD *bins = in ? inside : ring;

                if (pixel == background) {
                    bins[0]++;
                } else if (pixel == 0xFFFFFFUL) {
                    bins[1]++;
                } else if (pixel == qw_set_a[(sx & 3) + 4 * (sy & 1)]) {
                    bins[2]++;
                } else {
                    bins[3]++;
                }
            }
        }
        crc = probe_crc32(0, rows, (((DWORD) width * 3 + 3) & ~3UL) * (DWORD) height);
    }
    if (section != NULL) {
        DeleteObject(section);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    ReleaseDC(NULL, screen);
    probe_start("reg");
    probe_str("c", tag);
    probe_str("k", "in");
    probe_u32("bg", inside[0]);
    probe_u32("wh", inside[1]);
    probe_u32("wp", inside[2]);
    probe_u32("ot", inside[3]);
    probe_hex("crc", crc);
    probe_end();
    probe_start("reg");
    probe_str("c", tag);
    probe_str("k", "ring");
    probe_u32("bg", ring[0]);
    probe_u32("wh", ring[1]);
    probe_u32("wp", ring[2]);
    probe_u32("ot", ring[3]);
    probe_end();
    return crc;
}

/* A screen-sized 8-bit picture of set A tiled from its corner: tiled or centred, the same. */
static int qw_full_make(const char *path)
{
    static BYTE row_even[QW_FULL_W];
    static BYTE row_odd[QW_FULL_W];
    HANDLE file;
    DWORD written = 0;
    DWORD index;
    DWORD y;
    int whole;

    qw_used = 0;
    qw_put(0x4D42, 2);
    qw_put(54 + 32 + QW_FULL_W * QW_FULL_H, 4);
    qw_put(0, 4);
    qw_put(54 + 32, 4);
    qw_put(40, 4);
    qw_put(QW_FULL_W, 4);
    qw_put(QW_FULL_H, 4);
    qw_put(1, 2);
    qw_put(8, 2);
    qw_put(BI_RGB, 4);
    qw_put(0, 4);
    qw_put(0, 4);
    qw_put(0, 4);
    qw_put(8, 4);
    qw_put(0, 4);
    qw_table(qw_set_a, 8);
    for (index = 0; index < QW_FULL_W; index++) {
        row_even[index] = (BYTE) (index & 3);
        row_odd[index] = (BYTE) (4 + (index & 3));
    }
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    whole = WriteFile(file, qw_bytes, qw_used, &written, NULL) && written == qw_used;
    /* Bottom-up: the file's first row is the screen's row 479, odd. */
    for (y = QW_FULL_H; whole && y > 0; y--) {
        whole = WriteFile(file, ((y - 1) & 1) != 0 ? row_odd : row_even, QW_FULL_W, &written,
                          NULL) &&
                written == QW_FULL_W;
    }
    CloseHandle(file);
    return whole;
}

static void qw_desk_redraw(void)
{
    HWND manager = FindWindowA("Progman", NULL);

    if (manager != NULL) {
        RedrawWindow(manager, NULL, NULL,
                     RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }
    qw_pump(600);
}

static void qw_label_entry(void)
{
    HWND tray = FindWindowA("Shell_TrayWnd", NULL);
    HWND manager = FindWindowA("Progman", NULL);
    DWORD tray_pid = 0;
    DWORD state;
    DWORD found_crc;
    DWORD back_crc;
    char text[QW_AT_TEXT_MAX];
    RECT label;
    RECT icon;
    int answered = 0;
    int full;

    probe_env("start");
    if (tray == NULL) {
        probe_start("tray");
        probe_str("found", "absent");
        probe_end();
        return;
    }
    if (GetFileAttributesA(QW_MARKER) == 0xFFFFFFFFUL) {
        probe_start("skip|nocopyb");
        probe_end();
        return;
    }
    GetWindowThreadProcessId(tray, &tray_pid);
    qw_desk_list = qw_kid(manager, "SysListView32");
    qw_item_text(text, sizeof(text));
    state = qw_send(qw_desk_list, QW_LVM_GETITEMSTATE, 0, QW_LVIS_FOCUSED | QW_LVIS_SELECTED,
                    &answered);
    qw_item_rect(QW_LVIR_LABEL, &label);
    qw_item_rect(QW_LVIR_ICON, &icon);
    probe_start("item");
    probe_u32("list", (DWORD) (qw_desk_list != NULL));
    probe_short_text("tx", text);
    probe_hex("st", state);
    probe_rect("lb", &label);
    probe_rect("ic", &icon);
    probe_end();
    qw_found_read();
    qw_values_lines("found");
    qw_case("found");
    found_crc = qw_region_lines("found", &label);
    CreateDirectoryA(QW_DIR, NULL);
    full = qw_full_make(QW_DIR "\\WFULL.BMP");
    probe_start("full");
    probe_u32("made", (DWORD) full);
    probe_end();
    qw_case("set");
    qw_set("set", 0, QW_DIR "\\WFULL.BMP", 0);
    qw_pump(1000);
    qw_region_lines("set", &label);
    qw_case("redrawn");
    qw_desk_redraw();
    qw_region_lines("redrawn", &label);
    probe_px_screen("lab", label.left - 2, label.top - 2, label.right - label.left + 4,
                    label.bottom - label.top + 4);
    qw_region_lines("icon", &icon);
    probe_shot2("DK05", tray_pid, 0, PROBE_SHOT_TOPS | PROBE_SHOT_LISTS);
    qw_case("restore");
    qw_set("back", 0, qw_found_paper, 0);
    qw_desk_redraw();
    back_crc = qw_region_lines("back", &label);
    probe_start("restore");
    probe_short_text("wp", qw_found_paper);
    probe_u32("restored", (DWORD) (back_crc == found_crc));
    probe_end();
    DeleteFileA(QW_DIR "\\WFULL.BMP");
    RemoveDirectoryA(QW_DIR);
}

/* ---- the entry ----------------------------------------------------------------------------- */

/* No mode word is a substring of another, so the order they are asked in does not matter. */
static const QwMode qw_modes[] = {
    {"/memory", "Q100WALL", qw_memory_entry},
    {"/badfile", "Q100WBAD", qw_badfile_entry},
    {"/inifile", "Q100WINI", qw_ini_entry},
    {"/label", "Q100WLAB", qw_label_entry},
};

void w95t_entry(void)
{
    DWORD index;

    probe_no_fault_box();
    qw_instance = GetModuleHandleA(NULL);
    for (index = 0; index < sizeof(qw_modes) / sizeof(qw_modes[0]); index++) {
        if (probe_has_argument(qw_modes[index].word)) {
            qw_id = qw_modes[index].id;
            qw_started = GetTickCount();
            probe_begin(qw_id);
            qw_modes[index].run();
            probe_env("end");
            probe_finish();
        }
    }
    ExitProcess(QW_CODE | 0xEF);
}
