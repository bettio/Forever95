/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The picture SHELL32 gives a file (ADR-635). The program writes its files to
 * C:\ICONS, each a few bytes that say what the file is, and prints two lines
 * for each: its name and its type as the shell shows them, its icon's index and
 * two rows of the icon drawn on magenta, a pixel a character; then the same rows
 * of its small icon. '#' is black, '.' where the icon is clear, 'o' any other
 * colour. The rows are where the pictures differ: the middle, which the letters
 * of a DOS program's cross, and the bottom, where a shortcut's arrow is.
 */

#include "app_support.h"

#define SHGFI_SMALLICON 0x00000001U
#define SHGFI_ICON 0x00000100U
#define SHGFI_DISPLAYNAME 0x00000200U
#define SHGFI_TYPENAME 0x00000400U
#define SHGFI_ATTRIBUTES 0x00000800U
#define SFGAO_LINK 0x00010000UL
#define SHGFI_USEFILEATTRIBUTES 0x00000010U

#define GENERIC_WRITE 0x40000000UL
#define CREATE_ALWAYS 2UL
#define FILE_ATTRIBUTE_NORMAL 0x80UL
#define INVALID_HANDLE_VALUE ((void *) -1)
#define DI_NORMAL 0x0003U
#define MAGENTA 0x00FF00FFUL

typedef struct
{
    void *hIcon;
    int iIcon;
    unsigned long dwAttributes;
    char szDisplayName[260];
    char szTypeName[80];
} SHFILEINFOA;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) void *__stdcall CreateFileA(const char *lpFileName,
                                                  unsigned long dwDesiredAccess,
                                                  unsigned long dwShareMode,
                                                  void *lpSecurityAttributes,
                                                  unsigned long dwCreationDisposition,
                                                  unsigned long dwFlagsAndAttributes,
                                                  void *hTemplateFile);
__declspec(dllimport) int __stdcall CloseHandle(void *hObject);
__declspec(dllimport) int __stdcall CreateDirectoryA(const char *lpPathName,
                                                     void *lpSecurityAttributes);
__declspec(dllimport) unsigned long __stdcall SHGetFileInfoA(const char *pszPath,
                                                            unsigned long dwFileAttributes,
                                                            SHFILEINFOA *psfi,
                                                            unsigned int cbFileInfo,
                                                            unsigned int uFlags);
__declspec(dllimport) void *__stdcall ExtractIconA(void *hInst, const char *lpszExeFileName,
                                                  unsigned int nIconIndex);
__declspec(dllimport) unsigned int __stdcall ExtractIconExA(const char *lpszFile, int nIconIndex,
                                                           void **phiconLarge, void **phiconSmall,
                                                           unsigned int nIcons);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall DrawIconEx(void *hdc, int xLeft, int yTop, void *hIcon,
                                              int cxWidth, int cyWidth, unsigned int istepIfAniCur,
                                              void *hbrFlickerFreeDraw, unsigned int diFlags);
__declspec(dllimport) int __stdcall DestroyIcon(void *hIcon);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);

void mainCRTStartup(void);

static SHFILEINFOA info;
static char line[512];
static unsigned long used;
static unsigned char bytes[4096];

static void put(const char *text)
{
    while (*text != '\0' && used < sizeof(line) - 1) {
        line[used++] = *text++;
    }
}

static void put_number(long value)
{
    char digits[12];
    int at = sizeof(digits) - 1;

    if (value < 0) {
        put("-");
        value = -value;
    }
    digits[at] = '\0';
    do {
        digits[--at] = (char) ('0' + value % 10);
        value /= 10;
    } while (value != 0);
    put(digits + at);
}

static void end_line(void)
{
    unsigned long written;

    put("\r\n");
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, used, &written, 0);
    used = 0;
}

/* Two rows of an icon drawn at its size, and the icon let go; "none" for no icon. */
static void put_rows(void *icon, int side, int middle, int bottom)
{
    void *screen = GetDC(0);
    void *memory = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, side, side);
    void *brush = CreateSolidBrush(MAGENTA);
    void *old = SelectObject(memory, bitmap);
    RECT square = {0, 0, side, side};

    FillRect(memory, &square, brush);
    put(" ");
    if (icon == 0) {
        put("none");
    } else {
        DrawIconEx(memory, 0, 0, icon, side, side, 0, 0, DI_NORMAL);
        for (int row = 0; row < 2; row++) {
            for (int x = 0; x < side; x++) {
                unsigned long color = GetPixel(memory, x, row == 0 ? middle : bottom);

                put(color == 0 ? "#" : color == MAGENTA ? "." : "o");
            }
            put(row == 0 ? " " : "");
        }
        DestroyIcon(icon);
    }
    SelectObject(memory, old);
    DeleteObject(bitmap);
    DeleteObject(brush);
    DeleteDC(memory);
    ReleaseDC(0, screen);
}

static const char *last_name(const char *path)
{
    const char *name = path;

    for (const char *at = path; *at != '\0'; at++) {
        name = *at == '\\' ? at + 1 : name;
    }

    return name;
}

/* A file as the shell shows it, given its attributes or looked up. */
static void show(const char *path, int given)
{
    unsigned int flags = given ? SHGFI_USEFILEATTRIBUTES : 0;
    unsigned long attributes = given ? FILE_ATTRIBUTE_NORMAL : 0;

    app_fill(&info, 0, sizeof(info));
    SHGetFileInfoA(path, attributes, &info, sizeof(info),
                   flags | SHGFI_DISPLAYNAME | SHGFI_TYPENAME | SHGFI_ATTRIBUTES | SHGFI_ICON);
    put(last_name(path));
    put(given ? " given <" : " <");
    put(info.szDisplayName);
    put("> <");
    put(info.szTypeName);
    put("> ");
    put(!given && (info.dwAttributes & SFGAO_LINK) != 0 ? "link " : "");
    put_number(info.iIcon);
    put_rows(info.hIcon, 32, 14, 30);
    end_line();
    info.hIcon = 0;
    SHGetFileInfoA(path, attributes, &info, sizeof(info), flags | SHGFI_ICON | SHGFI_SMALLICON);
    put(last_name(path));
    put(given ? " given small" : " small");
    put_rows(info.hIcon, 16, 6, 14);
    end_line();
}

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

/* The first @p length of the file's bytes, written to C:\ICONS\name. */
static void write_file(const char *name, unsigned long length)
{
    char path[64];
    unsigned long at = 0;
    unsigned long written = 0;
    void *file;

    for (const char *from = "C:\\ICONS\\"; *from != '\0'; from++) {
        path[at++] = *from;
    }
    while (*name != '\0') {
        path[at++] = *name++;
    }
    path[at] = '\0';
    file = CreateFileA(path, GENERIC_WRITE, 0, 0, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, 0);
    if (file == INVALID_HANDLE_VALUE) {
        put("not written: ");
        put(path);
        end_line();
        return;
    }
    if (length != 0) {
        WriteFile(file, bytes, length, &written, 0);
    }
    CloseHandle(file);
    app_fill(bytes, 0, sizeof(bytes));
}

/*
 * A one-bit picture of @p side pixels as an icon file holds it: a black box
 * across all of it but @p margin pixels at each side. Its length is the answer.
 */
static unsigned long put_picture(unsigned char *at, unsigned long side, unsigned long margin)
{
    unsigned long row_bytes = ((side + 31UL) / 32UL) * 4UL;
    unsigned long image_bytes = row_bytes * side;
    unsigned char *mask = at + 48 + image_bytes;

    put32(at, 40);
    put32(at + 4, side);
    put32(at + 8, 2 * side);
    put16(at + 12, 1);
    put16(at + 14, 1);
    put32(at + 20, 2 * image_bytes);
    at[44] = at[45] = at[46] = 0xFF;
    for (unsigned long y = 0; y < side; y++) {
        for (unsigned long x = 0; x < side; x++) {
            if (x < margin || x >= side - margin) {
                mask[y * row_bytes + x / 8] |= (unsigned char) (0x80U >> (x % 8));
            }
        }
    }

    return 48 + 2 * image_bytes;
}

/* A file of one kind of picture, an icon's (1) or a cursor's (2), of 32 pixels and, second, of 16. */
static unsigned long put_icon_file(unsigned long type, int pictures)
{
    static const unsigned long sides[2] = {32, 16};
    static const unsigned long margins[2] = {3, 5};
    unsigned long end = 6 + 16 * (unsigned long) pictures;

    put16(bytes + 2, type);
    put16(bytes + 4, (unsigned long) pictures);
    for (int index = 0; index < pictures; index++) {
        unsigned char *entry = bytes + 6 + 16 * index;
        unsigned long length = put_picture(bytes + end, sides[index], margins[index]);

        entry[0] = (unsigned char) sides[index];
        entry[1] = (unsigned char) sides[index];
        entry[2] = type == 1 ? 2 : 0;
        put16(entry + 4, type == 1 ? 1 : 7);
        put16(entry + 6, type == 1 ? 1 : 9);
        put32(entry + 8, length);
        put32(entry + 12, end);
        end += length;
    }

    return end;
}

/* An icon file taken as a program takes one, by its count and by index. */
static void extract(const char *path)
{
    void *large[2] = {0, 0};
    void *small[2] = {0, 0};

    put("extracted ");
    put(path);
    put(" ");
    put_number((long) ExtractIconA(0, path, (unsigned int) -1));
    put(" ");
    put_number((long) ExtractIconExA(path, -1, 0, 0, 0));
    put(ExtractIconA(0, path, 1) == 0 ? "" : " a second");
    put(ExtractIconA(0, path, (unsigned int) -2) == 0 ? "" : " a number");
    put(" ");
    put_number((long) ExtractIconExA(path, 0, large, small, 2));
    put_rows(large[0], 32, 14, 30);
    end_line();
    put("extracted ");
    put(path);
    put(" small");
    put_rows(small[0], 16, 6, 14);
    end_line();
}

static void icon_files(void)
{
    write_file("SUN.ICO", put_icon_file(1, 2));
    write_file("HAND.CUR", put_icon_file(2, 1));
    app_fill(bytes, 'T', 100);
    write_file("TEXT.ICO", 100);
    put16(bytes + 2, 1);
    put16(bytes + 4, 3);
    write_file("CUT.ICO", 20);
    show("C:\\ICONS\\SUN.ICO", 0);
    show("C:\\ICONS\\HAND.CUR", 0);
    show("C:\\ICONS\\TEXT.ICO", 0);
    show("C:\\ICONS\\CUT.ICO", 0);
    extract("C:\\ICONS\\SUN.ICO");
    extract("C:\\ICONS\\TEXT.ICO");
}

/* A file with an MZ header, and a new one of two letters after it when @p letters is given. */
static void put_program(const char *letters)
{
    bytes[0] = 'M';
    bytes[1] = 'Z';
    if (letters != 0) {
        put32(bytes + 0x3C, 0x40);
        bytes[0x40] = (unsigned char) letters[0];
        bytes[0x41] = (unsigned char) letters[1];
        /* An NE header's resource table and the names after it: none, both past the header. */
        put16(bytes + 0x40 + 0x24, letters[0] == 'N' ? 0x40 : 0);
        put16(bytes + 0x40 + 0x26, letters[0] == 'N' ? 0x40 : 0);
    }
}

/* Programs with no icon of their own, told by their bytes: what runs each. */
static void programs(void)
{
    static const char com[] = "\xB8\x00\x4C\xCD\x21";

    put_program(0);
    write_file("DOS.EXE", 0x40);
    bytes[0] = 'Z';
    bytes[1] = 'M';
    write_file("SWAPPED.EXE", 0x40);
    put_program("LE");
    write_file("EXTENDER.EXE", 0x100);
    for (unsigned index = 0; index < sizeof(com) - 1; index++) {
        bytes[index] = (unsigned char) com[index];
    }
    write_file("TOOL.COM", sizeof(com) - 1);
    put_program(0);
    write_file("MZ.COM", 0x40);
    put_program("NE");
    write_file("WIN16.EXE", 0x100);
    put_program("NE");
    write_file("WIN16.COM", 0x100);
    put_program("PE");
    write_file("WIN32.EXE", 0x100);
    put_program("PE");
    write_file("WIN32.COM", 0x100);
    write_file("EMPTY.EXE", 0);
    show("C:\\ICONS\\DOS.EXE", 0);
    show("C:\\ICONS\\SWAPPED.EXE", 0);
    show("C:\\ICONS\\EXTENDER.EXE", 0);
    show("C:\\ICONS\\TOOL.COM", 0);
    show("C:\\ICONS\\MZ.COM", 0);
    show("C:\\ICONS\\WIN16.EXE", 0);
    show("C:\\ICONS\\WIN16.COM", 0);
    show("C:\\ICONS\\WIN32.EXE", 0);
    show("C:\\ICONS\\WIN32.COM", 0);
    show("C:\\ICONS\\EMPTY.EXE", 0);
    /* Given its attributes, no file is read: Windows 95's one picture for a program. */
    show("C:\\ICONS\\DOS.EXE", 1);
    show("C:\\ICONS\\TOOL.COM", 1);
    /* A shortcut shows its target's, with the arrow. */
    show("C:\\LINKS\\Dos tool.lnk", 0);
    show("C:\\LINKS\\Windows 3 tool.lnk", 0);
}

/*
 * A type whose class names one icon for all its files, a Write document's:
 * the third of WORDPAD.EXE's, whether the file is there or only its name is.
 */
static void type_icons(void)
{
    write_file("LETTER.WRI", 0);
    show("C:\\ICONS\\LETTER.WRI", 0);
    show("C:\\ICONS\\NOWHERE.WRI", 1);
}

/* PIFs, shortcuts by their class: one that names an icon shows it, another a picture of its own. */
static void pifs(void)
{
    show("C:\\PIFS\\PLAIN.PIF", 0);
    show("C:\\PIFS\\OLD.PIF", 0);
    show("C:\\PIFS\\NAMED.PIF", 0);
    show("C:\\PIFS\\GONE.PIF", 0);
    show("C:\\PIFS\\PLAIN.PIF", 1);
}

void mainCRTStartup(void)
{
    CreateDirectoryA("C:\\ICONS", 0);
    icon_files();
    programs();
    type_icons();
    pifs();

    ExitProcess(0);
}
