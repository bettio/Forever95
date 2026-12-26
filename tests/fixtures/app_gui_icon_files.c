/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The icon-file program: it writes a cursor file and an icon file of two sizes
 * to C:, then loads them back with LoadCursorFromFileA and LoadImageA's
 * LR_LOADFROMFILE: the cursor at its size with its hot spot, the icon's
 * picture of the size asked for, and of the default size, and a bitmap file
 * as a DIB section and as a bitmap of the screen's. A file not there,
 * and a file that is no icon, answer 0. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    int fIcon;
    unsigned long xHotspot;
    unsigned long yHotspot;
    void *hbmMask;
    void *hbmColor;
} ICONINFO;

typedef struct
{
    long bmType;
    long bmWidth;
    long bmHeight;
    long bmWidthBytes;
    unsigned short bmPlanes;
    unsigned short bmBitsPixel;
    void *bmBits;
} BITMAP;

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall WriteFile(void *hFile, const void *lpBuffer,
                                              unsigned long nNumberOfBytesToWrite,
                                              unsigned long *lpNumberOfBytesWritten,
                                              void *lpOverlapped);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall DeleteFileA(const char *lpFileName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall LoadCursorFromFileA(const char *lpFileName);
__declspec(dllimport) void *__stdcall LoadImageA(void *hInst, const char *name, unsigned int type,
                                                 int cx, int cy, unsigned int fuLoad);
__declspec(dllimport) int __stdcall GetIconInfo(void *hIcon, ICONINFO *piconinfo);
__declspec(dllimport) int __stdcall DestroyCursor(void *hCursor);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) int __stdcall GetObjectA(void *h, int c, void *pv);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);

#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define ERROR_FILE_NOT_FOUND 2UL
#define IMAGE_BITMAP 0U
#define IMAGE_ICON 1U
#define IMAGE_CURSOR 2U
#define LR_LOADFROMFILE 0x0010U
#define LR_DEFAULTSIZE 0x0040U
#define LR_CREATEDIBSECTION 0x2000U

/* The cursor's hot spot, which only its file says. */
#define HOT_X 5
#define HOT_Y 7

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static unsigned char cursor_file[400];
static unsigned char icon_file[600];
static unsigned char bitmap_file[128];
static unsigned char strip_file[14 + 40 + 8 + 5000 * 4];

static void put16(unsigned char *at, unsigned long value)
{
    at[0] = (unsigned char) value;
    at[1] = (unsigned char) (value >> 8);
}

static void put32(unsigned char *at, unsigned long value)
{
    put16(at, value & 0xFFFFUL);
    put16(at + 2, value >> 16);
}

/*
 * A one-bit picture of @p side pixels as an icon file holds it: the header,
 * black and white, the XOR image with a white square in its middle, and the
 * mask that shows only that square's frame. Its length is the answer.
 */
static unsigned long put_picture(unsigned char *at, unsigned long side)
{
    unsigned long row_bytes = ((side + 31UL) / 32UL) * 4UL;
    unsigned long image_bytes = row_bytes * side;
    unsigned char *xor_image = at + 40 + 8;
    unsigned char *mask = xor_image + image_bytes;

    for (unsigned long index = 0; index < 48 + 2 * image_bytes; index++) {
        at[index] = 0;
    }
    put32(at, 40);
    put32(at + 4, side);
    put32(at + 8, 2 * side);
    put16(at + 12, 1);
    put16(at + 14, 1);
    put32(at + 20, 2 * image_bytes);
    at[44] = at[45] = at[46] = 0xFF;
    for (unsigned long y = 0; y < side; y++) {
        for (unsigned long x = 0; x < side; x++) {
            int inside = x >= side / 4 && x < 3 * side / 4 && y >= side / 4 && y < 3 * side / 4;
            unsigned char bit = (unsigned char) (0x80U >> (x % 8));

            if (inside) {
                xor_image[y * row_bytes + x / 8] |= bit;
            } else {
                mask[y * row_bytes + x / 8] |= bit;
            }
        }
    }

    return 48 + 2 * image_bytes;
}

static unsigned long make_cursor(void)
{
    unsigned long length;

    put16(cursor_file, 0);
    put16(cursor_file + 2, 2);
    put16(cursor_file + 4, 1);
    cursor_file[6] = 32;
    cursor_file[7] = 32;
    put16(cursor_file + 10, HOT_X);
    put16(cursor_file + 12, HOT_Y);
    length = put_picture(cursor_file + 22, 32);
    put32(cursor_file + 14, length);
    put32(cursor_file + 18, 22);

    return 22 + length;
}

static unsigned long make_icon(void)
{
    unsigned long small_length;
    unsigned long large_length;

    put16(icon_file, 0);
    put16(icon_file + 2, 1);
    put16(icon_file + 4, 2);
    small_length = put_picture(icon_file + 38, 16);
    large_length = put_picture(icon_file + 38 + small_length, 32);
    icon_file[6] = 16;
    icon_file[7] = 16;
    icon_file[8] = 2;
    put16(icon_file + 10, 1);
    put16(icon_file + 12, 1);
    put32(icon_file + 14, small_length);
    put32(icon_file + 18, 38);
    icon_file[22] = 32;
    icon_file[23] = 32;
    icon_file[24] = 2;
    put16(icon_file + 26, 1);
    put16(icon_file + 28, 1);
    put32(icon_file + 30, large_length);
    put32(icon_file + 34, 38 + small_length);

    return 38 + small_length + large_length;
}

static int file_written(const char *path, const void *bytes, unsigned long length)
{
    void *file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    unsigned long written = 0;
    int ok;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    ok = WriteFile(file, bytes, length, &written, 0) && written == length;

    return CloseHandle(file) && ok;
}

static int bitmap_is(void *bitmap, long width, long height)
{
    BITMAP shape;
    int read;
    int same;

    if (bitmap == 0) {
        return 0;
    }
    CALL(read = GetObjectA(bitmap, sizeof(shape), &shape));
    same = read != 0 && shape.bmWidth == width && shape.bmHeight == height;
    CALL(DeleteObject(bitmap));

    return same;
}

/* Its kind, its size and its hot spot, through GetIconInfo; a one-bit picture has no colour. */
static int picture_is(void *picture, int is_icon, long side, unsigned long x, unsigned long y)
{
    ICONINFO info;
    int got;

    if (picture == 0) {
        return 0;
    }
    CALL(got = GetIconInfo(picture, &info));

    return got && (info.fIcon != 0) == (is_icon != 0) && info.xHotspot == x &&
           info.yHotspot == y && info.hbmColor == 0 && bitmap_is(info.hbmMask, side, 2 * side);
}

/*
 * A .bmp file of 5 by 3 pixels at eight bits, four colours, and six bytes of
 * nothing between its table and its pixels, as some programs leave there.
 */
#define BMP_PIXELS (14 + 40 + 16 + 6)

static unsigned long make_bitmap(void)
{
    put16(bitmap_file, 0x4D42);
    put32(bitmap_file + 2, BMP_PIXELS + 24);
    put32(bitmap_file + 10, BMP_PIXELS);
    put32(bitmap_file + 14, 40);
    put32(bitmap_file + 18, 5);
    put32(bitmap_file + 22, 3);
    put16(bitmap_file + 26, 1);
    put16(bitmap_file + 28, 8);
    put32(bitmap_file + 46, 4);
    for (unsigned long index = 0; index < 24; index++) {
        bitmap_file[BMP_PIXELS + index] = (unsigned char) (index % 4);
    }

    return BMP_PIXELS + 24;
}

/* A strip of one column and 5000 rows, more than the 4096 that were the most. */
static int strip_loaded(void)
{
    unsigned long length = 14 + 40 + 8 + 5000 * 4;
    BITMAP shape;
    void *strip;
    int read;

    put16(strip_file, 0x4D42);
    put32(strip_file + 2, length);
    put32(strip_file + 10, 62);
    put32(strip_file + 14, 40);
    put32(strip_file + 18, 1);
    put32(strip_file + 22, 5000);
    put16(strip_file + 26, 1);
    put16(strip_file + 28, 8);
    put32(strip_file + 46, 2);
    strip_file[length - 4] = 1;
    if (!file_written("C:\\STRIP.BMP", strip_file, length)) {
        return 0;
    }
    CALL(strip = LoadImageA(0, "C:\\STRIP.BMP", IMAGE_BITMAP, 0, 0,
                            LR_LOADFROMFILE | LR_CREATEDIBSECTION));
    if (strip == 0) {
        return 0;
    }
    CALL(read = GetObjectA(strip, sizeof(shape), &shape));

    return read != 0 && ((const unsigned char *) shape.bmBits)[4999 * 4] == 1 &&
           bitmap_is(strip, 1, 5000) && DeleteFileA("C:\\STRIP.BMP");
}

/* Five pixels packed as a run: no section holds such bytes, so a plain bitmap comes of it. */
static int packed_loaded(void)
{
    static const unsigned char run[4] = {5, 1, 0, 1};
    void *packed;

    put32(bitmap_file + 22, 1);
    put32(bitmap_file + 30, 1);
    put32(bitmap_file + 34, sizeof(run));
    for (unsigned long index = 0; index < sizeof(run); index++) {
        bitmap_file[BMP_PIXELS + index] = run[index];
    }
    if (!file_written("C:\\TEST.BMP", bitmap_file, BMP_PIXELS + sizeof(run))) {
        return 0;
    }
    CALL(packed = LoadImageA(0, "C:\\TEST.BMP", IMAGE_BITMAP, 0, 0,
                             LR_LOADFROMFILE | LR_CREATEDIBSECTION));

    return bitmap_is(packed, 5, 1);
}

/* As a DIB section it keeps its depth and its bytes; else it is of the screen's; and stretched. */
static int bitmap_loaded(void)
{
    BITMAP shape;
    void *section;
    void *plain;
    void *wide;
    void *none;
    int right;

    CALL(section = LoadImageA(0, "C:\\TEST.BMP", IMAGE_BITMAP, 0, 0,
                              LR_LOADFROMFILE | LR_CREATEDIBSECTION));
    CALL(plain = LoadImageA(0, "C:\\TEST.BMP", IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE));
    CALL(wide = LoadImageA(0, "C:\\TEST.BMP", IMAGE_BITMAP, 10, 6, LR_LOADFROMFILE));
    CALL(none = LoadImageA(0, "C:\\NOTICON.ICO", IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE));
    if (section == 0 || plain == 0 || none != 0 || !bitmap_is(wide, 10, 6)) {
        return 0;
    }
    CALL(right = GetObjectA(section, sizeof(shape), &shape) == sizeof(shape));
    right = right && shape.bmBitsPixel == 8 && shape.bmWidthBytes == 8 && shape.bmBits != 0;
    for (unsigned long index = 0; right && index < 24; index++) {
        right = ((const unsigned char *) shape.bmBits)[index] == index % 4;
    }
    right = right && GetObjectA(plain, sizeof(shape), &shape) != 0 && shape.bmBits == 0 &&
            shape.bmBitsPixel == 32;

    return bitmap_is(section, 5, 3) && bitmap_is(plain, 5, 3) && right;
}

void mainCRTStartup(void)
{
    static const char not_icon[] = "This is a text file, not an icon.\r\n";
    unsigned long checks = 0;
    void *cursor;
    void *small;
    void *large;
    void *missing;
    void *refused;
    unsigned long missing_error;

    if (file_written("C:\\TEST.CUR", cursor_file, make_cursor()) &&
        file_written("C:\\TEST.ICO", icon_file, make_icon()) &&
        file_written("C:\\NOTICON.ICO", not_icon, sizeof(not_icon) - 1)) {
        checks |= APP_ICONFILE_WRITTEN;
    }

    CALL(cursor = LoadCursorFromFileA("C:\\TEST.CUR"));
    if (picture_is(cursor, 0, 32, HOT_X, HOT_Y)) {
        checks |= APP_ICONFILE_CURSOR;
    }
    CALL(small = LoadImageA(0, "C:\\TEST.ICO", IMAGE_ICON, 16, 16, LR_LOADFROMFILE));
    CALL(large = LoadImageA(0, "C:\\TEST.ICO", IMAGE_ICON, 0, 0, LR_LOADFROMFILE | LR_DEFAULTSIZE));
    if (picture_is(small, 1, 16, 8, 8) && picture_is(large, 1, 32, 16, 16) && small != large) {
        checks |= APP_ICONFILE_ICON;
    }

    if (file_written("C:\\TEST.BMP", bitmap_file, make_bitmap()) && bitmap_loaded() &&
        packed_loaded() && strip_loaded() &&
        DeleteFileA("C:\\TEST.BMP")) {
        checks |= APP_ICONFILE_BITMAP;
    }

    SetLastError(0);
    CALL(missing = LoadImageA(0, "C:\\NOPE.CUR", IMAGE_CURSOR, 0, 0, LR_LOADFROMFILE));
    missing_error = GetLastError();
    CALL(refused = LoadImageA(0, "C:\\NOTICON.ICO", IMAGE_ICON, 0, 0, LR_LOADFROMFILE));
    if (missing == 0 && missing_error == ERROR_FILE_NOT_FOUND && refused == 0) {
        checks |= APP_ICONFILE_REFUSED;
    }

    if (DestroyCursor(cursor) && DestroyIcon(small) && DestroyIcon(large) &&
        DeleteFileA("C:\\TEST.CUR") && DeleteFileA("C:\\TEST.ICO") &&
        DeleteFileA("C:\\NOTICON.ICO")) {
        checks |= APP_ICONFILE_DESTROYED;
    }
    if (stack_balanced) {
        checks |= APP_ICONFILE_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
