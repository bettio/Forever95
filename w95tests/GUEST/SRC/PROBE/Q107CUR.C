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
 * Icons and cursors read from their files, by LoadImageA's LR_LOADFROMFILE
 * and LoadCursorFromFileA. A console program; one entry, Q107CUR. It writes
 * its own files first: a 32x32 one-bit cursor whose hot spot is 5, 7, an icon
 * file of a 16x16 and a 32x32 one-bit picture, a text file named .ICO and a
 * cursor file cut short. Then:
 *
 *   - where: a bare name found in the current directory, the program's
 *     directory and the Windows directory, each holding one cursor alone,
 *     and a full path;
 *   - size: the icon file loaded at 0x0, at LR_DEFAULTSIZE, at 16, and at
 *     24, which neither picture is;
 *   - kind: the cursor's hot spot; a .CUR loaded as an icon and an .ICO as a
 *     cursor;
 *   - bad: the text file, the short file and a file not there, by
 *     LoadImageA and by LoadCursorFromFileA; LR_SHARED twice on one file.
 *
 * Each case prints the handle's being there, the last error, and what
 * GetIconInfo and the mask's GetObjectA say of it. The files are deleted
 * at the end.
 */

#include "PROBEPX.H"

#define Q107C_ID "Q107CUR"
#define Q107C_UNSET 0xE0E0E0E0UL
#define Q107C_HOT_X 5
#define Q107C_HOT_Y 7

typedef HANDLE(WINAPI *Q107CLoadImage)(HINSTANCE instance, LPCSTR name, UINT type, int cx,
                                       int cy, UINT flags);
typedef HCURSOR(WINAPI *Q107CLoadCursorFile)(LPCSTR name);

#define Q107C_IMAGE_ICON 1U
#define Q107C_IMAGE_CURSOR 2U
#define Q107C_LR_SHARED 0x8000U
#define Q107C_LR_LOADFROMFILE 0x0010U
#define Q107C_LR_DEFAULTSIZE 0x0040U

static Q107CLoadImage q107c_load_image;
static Q107CLoadCursorFile q107c_load_cursor_file;
static BYTE q107c_cursor[400];
static BYTE q107c_icon[600];
static DWORD q107c_cursor_length;
static DWORD q107c_icon_length;
static char q107c_current[MAX_PATH];
static char q107c_program[MAX_PATH];
static char q107c_windows[MAX_PATH];

static void q107c_put16(BYTE *at, DWORD value)
{
    at[0] = (BYTE) (value & 0xFF);
    at[1] = (BYTE) ((value >> 8) & 0xFF);
}

static void q107c_put32(BYTE *at, DWORD value)
{
    q107c_put16(at, value & 0xFFFF);
    q107c_put16(at + 2, value >> 16);
}

/* A one-bit picture of @p side pixels as an icon file holds it; its length is the answer. */
static DWORD q107c_picture(BYTE *at, DWORD side)
{
    DWORD row = ((side + 31) / 32) * 4;
    DWORD image = row * side;
    BYTE *xor_image = at + 48;
    BYTE *mask = xor_image + image;
    DWORD x;
    DWORD y;

    probe_zero(at, 48 + 2 * image);
    q107c_put32(at, 40);
    q107c_put32(at + 4, side);
    q107c_put32(at + 8, 2 * side);
    q107c_put16(at + 12, 1);
    q107c_put16(at + 14, 1);
    q107c_put32(at + 20, 2 * image);
    at[44] = at[45] = at[46] = 0xFF;
    for (y = 0; y < side; y++) {
        for (x = 0; x < side; x++) {
            BYTE bit = (BYTE) (0x80 >> (x % 8));

            if (x >= side / 4 && x < 3 * side / 4 && y >= side / 4 && y < 3 * side / 4) {
                xor_image[y * row + x / 8] |= bit;
            } else {
                mask[y * row + x / 8] |= bit;
            }
        }
    }
    return 48 + 2 * image;
}

static void q107c_make(void)
{
    DWORD small;
    DWORD large;

    q107c_put16(q107c_cursor + 2, 2);
    q107c_put16(q107c_cursor + 4, 1);
    q107c_cursor[6] = 32;
    q107c_cursor[7] = 32;
    q107c_put16(q107c_cursor + 10, Q107C_HOT_X);
    q107c_put16(q107c_cursor + 12, Q107C_HOT_Y);
    large = q107c_picture(q107c_cursor + 22, 32);
    q107c_put32(q107c_cursor + 14, large);
    q107c_put32(q107c_cursor + 18, 22);
    q107c_cursor_length = 22 + large;

    q107c_put16(q107c_icon + 2, 1);
    q107c_put16(q107c_icon + 4, 2);
    small = q107c_picture(q107c_icon + 38, 16);
    large = q107c_picture(q107c_icon + 38 + small, 32);
    q107c_icon[6] = 16;
    q107c_icon[7] = 16;
    q107c_icon[8] = 2;
    q107c_put16(q107c_icon + 10, 1);
    q107c_put16(q107c_icon + 12, 1);
    q107c_put32(q107c_icon + 14, small);
    q107c_put32(q107c_icon + 18, 38);
    q107c_icon[22] = 32;
    q107c_icon[23] = 32;
    q107c_icon[24] = 2;
    q107c_put16(q107c_icon + 26, 1);
    q107c_put16(q107c_icon + 28, 1);
    q107c_put32(q107c_icon + 30, large);
    q107c_put32(q107c_icon + 34, 38 + small);
    q107c_icon_length = 38 + small + large;
}

static void q107c_path(char *out, const char *directory, const char *name)
{
    int length;

    lstrcpyA(out, directory);
    length = lstrlenA(out);
    if (length > 0 && out[length - 1] != '\\') {
        lstrcatA(out, "\\");
    }
    lstrcatA(out, name);
}

static void q107c_write(const char *directory, const char *name, const void *bytes, DWORD length)
{
    char path[MAX_PATH];
    HANDLE file;
    DWORD written = 0;

    q107c_path(path, directory, name);
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, bytes, length, &written, NULL);
        CloseHandle(file);
    }
    probe_start("made");
    probe_str("n", name);
    probe_u32("w", written);
    probe_end();
}

static void q107c_remove(const char *directory, const char *name)
{
    char path[MAX_PATH];

    q107c_path(path, directory, name);
    DeleteFileA(path);
}

/* What a loaded picture is: its kind, hot spot and mask's size, then destroyed. */
static void q107c_describe(HANDLE picture)
{
    ICONINFO info;
    BITMAP shape;

    probe_set("h", picture);
    if (picture == NULL || !GetIconInfo((HICON) picture, &info)) {
        return;
    }
    probe_u32("icon", info.fIcon ? 1 : 0);
    probe_u32("hx", info.xHotspot);
    probe_u32("hy", info.yHotspot);
    probe_set("colour", info.hbmColor);
    if (info.hbmMask != NULL && GetObjectA(info.hbmMask, sizeof(shape), &shape) != 0) {
        probe_u32("mw", (DWORD) shape.bmWidth);
        probe_u32("mh", (DWORD) shape.bmHeight);
    }
    if (info.hbmMask != NULL) {
        DeleteObject(info.hbmMask);
    }
    if (info.hbmColor != NULL) {
        DeleteObject(info.hbmColor);
    }
}

static HANDLE q107c_load(const char *tag, LPCSTR name, UINT type, int cx, int cy, UINT flags,
                         int keep)
{
    HANDLE picture = NULL;
    DWORD error;

    SetLastError(Q107C_UNSET);
    if (q107c_load_image != NULL) {
        picture = q107c_load_image(NULL, name, type, cx, cy, flags);
    }
    error = GetLastError();
    probe_start(tag);
    probe_hex("e", error);
    q107c_describe(picture);
    probe_end();
    if (picture != NULL && !keep) {
        if (type == Q107C_IMAGE_CURSOR) {
            DestroyCursor((HCURSOR) picture);
        } else {
            DestroyIcon((HICON) picture);
        }
    }
    return picture;
}

/* The directory part of a path, in place: everything up to its last backslash. */
static void q107c_directory_of(char *path)
{
    int index;
    int last = -1;

    for (index = 0; path[index] != '\0'; index++) {
        if (path[index] == '\\') {
            last = index;
        }
    }
    if (last >= 0) {
        path[last] = '\0';
    }
}

void w95t_entry(void)
{
    static const char text[] = "This is a text file, not an icon.\r\n";
    char path[MAX_PATH];
    HANDLE first;
    HANDLE second;
    HCURSOR cursor = NULL;
    DWORD error;

    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    probe_begin(Q107C_ID);
    probe_env("start");
    q107c_load_image =
        (Q107CLoadImage) GetProcAddress(GetModuleHandleA("USER32.DLL"), "LoadImageA");
    q107c_load_cursor_file = (Q107CLoadCursorFile) GetProcAddress(GetModuleHandleA("USER32.DLL"),
                                                                  "LoadCursorFromFileA");
    GetCurrentDirectoryA(MAX_PATH, q107c_current);
    GetModuleFileNameA(NULL, q107c_program, MAX_PATH);
    q107c_directory_of(q107c_program);
    GetWindowsDirectoryA(q107c_windows, MAX_PATH);
    probe_start("dirs");
    probe_u32("cur_is_prog", lstrcmpiA(q107c_current, q107c_program) == 0 ? 1 : 0);
    probe_u32("cur_is_win", lstrcmpiA(q107c_current, q107c_windows) == 0 ? 1 : 0);
    probe_end();

    q107c_make();
    q107c_write(q107c_current, "Q107A.CUR", q107c_cursor, q107c_cursor_length);
    q107c_write(q107c_program, "Q107B.CUR", q107c_cursor, q107c_cursor_length);
    q107c_write(q107c_windows, "Q107C.CUR", q107c_cursor, q107c_cursor_length);
    q107c_write(q107c_current, "Q107D.ICO", q107c_icon, q107c_icon_length);
    q107c_write(q107c_current, "Q107E.ICO", text, sizeof(text) - 1);
    q107c_write(q107c_current, "Q107F.CUR", q107c_cursor, 30);

    probe_phase("where");
    q107c_load("cwd", "Q107A.CUR", Q107C_IMAGE_CURSOR, 0, 0, Q107C_LR_LOADFROMFILE, 0);
    q107c_load("progdir", "Q107B.CUR", Q107C_IMAGE_CURSOR, 0, 0, Q107C_LR_LOADFROMFILE, 0);
    q107c_load("windir", "Q107C.CUR", Q107C_IMAGE_CURSOR, 0, 0, Q107C_LR_LOADFROMFILE, 0);
    q107c_path(path, q107c_current, "Q107A.CUR");
    q107c_load("full", path, Q107C_IMAGE_CURSOR, 0, 0, Q107C_LR_LOADFROMFILE, 0);

    probe_phase("size");
    q107c_load("ico_0", "Q107D.ICO", Q107C_IMAGE_ICON, 0, 0, Q107C_LR_LOADFROMFILE, 0);
    q107c_load("ico_default", "Q107D.ICO", Q107C_IMAGE_ICON, 0, 0,
               Q107C_LR_LOADFROMFILE | Q107C_LR_DEFAULTSIZE, 0);
    q107c_load("ico_16", "Q107D.ICO", Q107C_IMAGE_ICON, 16, 16, Q107C_LR_LOADFROMFILE, 0);
    q107c_load("ico_24", "Q107D.ICO", Q107C_IMAGE_ICON, 24, 24, Q107C_LR_LOADFROMFILE, 0);

    probe_phase("kind");
    q107c_load("cur_default", "Q107A.CUR", Q107C_IMAGE_CURSOR, 0, 0,
               Q107C_LR_LOADFROMFILE | Q107C_LR_DEFAULTSIZE, 0);
    q107c_load("cur_as_icon", "Q107A.CUR", Q107C_IMAGE_ICON, 0, 0, Q107C_LR_LOADFROMFILE, 0);
    q107c_load("ico_as_cursor", "Q107D.ICO", Q107C_IMAGE_CURSOR, 0, 0, Q107C_LR_LOADFROMFILE, 0);

    probe_phase("bad");
    q107c_load("text", "Q107E.ICO", Q107C_IMAGE_ICON, 0, 0, Q107C_LR_LOADFROMFILE, 0);
    q107c_load("short", "Q107F.CUR", Q107C_IMAGE_CURSOR, 0, 0, Q107C_LR_LOADFROMFILE, 0);
    q107c_load("missing", "Q107NONE.CUR", Q107C_IMAGE_CURSOR, 0, 0, Q107C_LR_LOADFROMFILE, 0);
    SetLastError(Q107C_UNSET);
    if (q107c_load_cursor_file != NULL) {
        cursor = q107c_load_cursor_file("Q107NONE.CUR");
    }
    error = GetLastError();
    probe_start("cff_missing");
    probe_set("h", cursor);
    probe_hex("e", error);
    probe_end();
    SetLastError(Q107C_UNSET);
    cursor = NULL;
    if (q107c_load_cursor_file != NULL) {
        cursor = q107c_load_cursor_file("Q107A.CUR");
    }
    probe_start("cff");
    probe_hex("e", GetLastError());
    q107c_describe(cursor);
    probe_end();
    if (cursor != NULL) {
        DestroyCursor(cursor);
    }
    first = q107c_load("shared1", "Q107A.CUR", Q107C_IMAGE_CURSOR, 0, 0,
                       Q107C_LR_LOADFROMFILE | Q107C_LR_SHARED, 1);
    second = q107c_load("shared2", "Q107A.CUR", Q107C_IMAGE_CURSOR, 0, 0,
                        Q107C_LR_LOADFROMFILE | Q107C_LR_SHARED, 1);
    probe_start("shared");
    probe_u32("same", first != NULL && first == second ? 1 : 0);
    probe_end();

    q107c_remove(q107c_current, "Q107A.CUR");
    q107c_remove(q107c_program, "Q107B.CUR");
    q107c_remove(q107c_windows, "Q107C.CUR");
    q107c_remove(q107c_current, "Q107D.ICO");
    q107c_remove(q107c_current, "Q107E.ICO");
    q107c_remove(q107c_current, "Q107F.CUR");
    probe_env("end");
    probe_finish();
}
