/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

#include "PROBESH.H"
#include "PROBEPX.H"

#define SH_HEAD_BYTES 54

static HWND sh_windows[PROBE_SHOT_WINDOWS];
static DWORD sh_count;
static DWORD sh_pid;
/* The file and info headers; the info header's last four fields stay 0. */
static BYTE sh_head[SH_HEAD_BYTES];

static BOOL CALLBACK sh_collect(HWND window, LPARAM lparam)
{
    DWORD pid = 0;

    (void) lparam;
    GetWindowThreadProcessId(window, &pid);
    if (pid == sh_pid && IsWindowVisible(window) && sh_count < PROBE_SHOT_WINDOWS) {
        sh_windows[sh_count] = window;
        sh_count++;
    }
    return TRUE;
}

static void sh_put(BYTE *at, DWORD value, DWORD bytes)
{
    DWORD index;

    for (index = 0; index < bytes; index++) {
        at[index] = (BYTE) (value >> (8 * index));
    }
}

/* The rows of a rectangle of the bottom-up picture, top row first. */
static DWORD sh_crc(const BYTE *bits, DWORD stride, long height, const RECT *rect)
{
    DWORD crc = 0;
    long y;

    for (y = rect->top; y < rect->bottom; y++) {
        const BYTE *row = bits + (DWORD) (height - 1 - y) * stride + (DWORD) rect->left * 3;

        crc = probe_crc32(crc, row, (DWORD) (rect->right - rect->left) * 3);
    }
    return crc;
}

static int sh_write(const char *name, const BYTE *bits, DWORD size)
{
    char path[40];
    const char *prefix = "C:\\W95T\\SHOTS\\";
    DWORD length = 0;
    DWORD index;
    DWORD written = 0;
    HANDLE file;
    int whole;

    for (index = 0; prefix[index] != '\0'; index++) {
        path[length++] = prefix[index];
    }
    for (index = 0; index < 8 && name[index] != '\0'; index++) {
        path[length++] = name[index];
    }
    path[length++] = '.';
    path[length++] = 'B';
    path[length++] = 'M';
    path[length++] = 'P';
    path[length] = '\0';
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    whole = WriteFile(file, sh_head, SH_HEAD_BYTES, &written, NULL) && written == SH_HEAD_BYTES;
    if (whole) {
        whole = WriteFile(file, bits, size, &written, NULL) && written == size;
    }
    CloseHandle(file);
    return whole;
}

int probe_shot(const char *name, DWORD pid)
{
    long width = GetSystemMetrics(SM_CXSCREEN);
    long height = GetSystemMetrics(SM_CYSCREEN);
    DWORD stride = ((DWORD) width * 3 + 3) & ~3UL;
    DWORD size = stride * (DWORD) height;
    BITMAPINFO info;
    void *bits = NULL;
    HDC screen = GetDC(NULL);
    HDC memory = CreateCompatibleDC(screen);
    HBITMAP section;
    HGDIOBJ old = NULL;
    RECT whole;
    int written = 0;
    DWORD index;

    probe_zero(&info, sizeof(info));
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 24;
    info.bmiHeader.biCompression = BI_RGB;
    info.bmiHeader.biSizeImage = size;
    section = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, NULL, 0);
    if (section != NULL && memory != NULL && bits != NULL) {
        old = SelectObject(memory, section);
        BitBlt(memory, 0, 0, (int) width, (int) height, screen, 0, 0, SRCCOPY);
        GdiFlush();
        sh_put(sh_head, 0x4D42, 2);
        sh_put(sh_head + 2, SH_HEAD_BYTES + size, 4);
        sh_put(sh_head + 6, 0, 4);
        sh_put(sh_head + 10, SH_HEAD_BYTES, 4);
        sh_put(sh_head + 14, sizeof(BITMAPINFOHEADER), 4);
        sh_put(sh_head + 18, (DWORD) width, 4);
        sh_put(sh_head + 22, (DWORD) height, 4);
        sh_put(sh_head + 26, 1, 2);
        sh_put(sh_head + 28, 24, 2);
        sh_put(sh_head + 30, BI_RGB, 4);
        sh_put(sh_head + 34, size, 4);
        written = sh_write(name, (const BYTE *) bits, size);
    }
    probe_start("shot");
    probe_str("f", name);
    probe_u32("file", (DWORD) written);
    if (bits != NULL) {
        whole.left = 0;
        whole.top = 0;
        whole.right = width;
        whole.bottom = height;
        probe_hex("crc", sh_crc((const BYTE *) bits, stride, height, &whole));
    } else {
        probe_str("crc", "none");
    }
    probe_end();

    sh_pid = pid != 0 ? pid : GetCurrentProcessId();
    sh_count = 0;
    EnumWindows(sh_collect, 0);
    for (index = 0; index < sh_count && bits != NULL; index++) {
        char class_name[32];
        RECT rect;

        class_name[0] = '\0';
        GetClassNameA(sh_windows[index], class_name, sizeof(class_name));
        GetWindowRect(sh_windows[index], &rect);
        probe_start("shotw");
        probe_str("f", name);
        probe_str("c", class_name);
        probe_rect("r", &rect);
        if (rect.left < 0) {
            rect.left = 0;
        }
        if (rect.top < 0) {
            rect.top = 0;
        }
        if (rect.right > width) {
            rect.right = width;
        }
        if (rect.bottom > height) {
            rect.bottom = height;
        }
        if (rect.right > rect.left && rect.bottom > rect.top) {
            probe_hex("crc", sh_crc((const BYTE *) bits, stride, height, &rect));
        } else {
            probe_str("crc", "off");
        }
        probe_end();
    }

    if (old != NULL) {
        SelectObject(memory, old);
    }
    if (section != NULL) {
        DeleteObject(section);
    }
    if (memory != NULL) {
        DeleteDC(memory);
    }
    ReleaseDC(NULL, screen);
    return written;
}
