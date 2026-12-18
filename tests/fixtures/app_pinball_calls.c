/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The calls NT 4.0's 3D Pinball needs before it can run, answered as Windows
 * 95 answers with no MIDI device (ADR-395): MCI's open of the sequencer with
 * Pinball's own song is refused, no device installed, and gives no device;
 * playing and closing a device no open gave are refused, no such device.
 * With no display driver to list other modes (ADR-405), no mode, and the
 * screen's own 640 by 480 at 32 bits, are taken, while 8 bits or 800 by 600
 * cannot be shown, as Windows 95 answers a mode its driver lacks; and the
 * static colours of a palette it does not have cannot be given up. An 8-bit
 * DIB drawn with DIB_PAL_COLORS, as Pinball draws its table, takes each
 * pixel's colour from the palette the DC holds, past its first twenty
 * entries too. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long dwCallback;
    unsigned int wDeviceID;
    const char *lpstrDeviceType;
    const char *lpstrElementName;
    const char *lpstrAlias;
} MCI_OPEN_PARMSA;

__declspec(dllimport) unsigned long __stdcall mciSendCommandA(unsigned int IDDevice,
                                                              unsigned int uMsg,
                                                              unsigned long fdwCommand,
                                                              unsigned long dwParam);
__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) long __stdcall ChangeDisplaySettingsA(void *lpDevMode, unsigned long dwFlags);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned int __stdcall SetSystemPaletteUse(void *hdc, unsigned int uUsage);
__declspec(dllimport) void *__stdcall CreatePalette(const void *lplgpl);
__declspec(dllimport) void *__stdcall SelectPalette(void *hdc, void *hpal, int bForceBackground);
__declspec(dllimport) unsigned int __stdcall RealizePalette(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall StretchDIBits(void *hdc, int xDest, int yDest, int DestWidth,
                                                  int DestHeight, int xSrc, int ySrc, int SrcWidth,
                                                  int SrcHeight, const void *lpBits,
                                                  const void *lpbmi, unsigned int iUsage,
                                                  unsigned long rop);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);

#define MCI_OPEN 0x0803U
#define MCI_CLOSE 0x0804U
#define MCI_PLAY 0x0806U
#define MCI_OPEN_TYPE 0x00002000UL
#define MCI_OPEN_ELEMENT 0x00000200UL
#define MCIERR_INVALID_DEVICE_ID 257UL
#define MCIERR_DEVICE_NOT_INSTALLED 306UL
#define NO_DEVICE 0xD0D0U

/* DEVMODEA as Windows 95 lays it out: 148 bytes, dmSize at 36, dmFields at 40, the mode at 104. */
#define DEVMODE_BYTES 148
#define DM_BITSPERPEL 0x00040000UL
#define DM_PELSWIDTH 0x00080000UL
#define DM_PELSHEIGHT 0x00100000UL
#define CDS_TEST 0x00000002UL
#define DISP_CHANGE_SUCCESSFUL 0L
#define DISP_CHANGE_FAILED (-1L)
#define SYSPAL_ERROR 0U
#define SYSPAL_NOSTATIC 2U
#define DIB_PAL_COLORS 1U
#define SRCCOPY 0x00CC0020UL
#define PAL_PIXELS 4

/* A palette of 256 colours all its own, and an 8-bit DIB whose table indexes it one to one. */
static struct
{
    unsigned short palVersion;
    unsigned short palNumEntries;
    unsigned char entries[256][4];
} palette;

static struct
{
    unsigned long biSize;
    long biWidth;
    long biHeight;
    unsigned short biPlanes;
    unsigned short biBitCount;
    unsigned long biCompression;
    unsigned long biSizeImage;
    long biXPelsPerMeter;
    long biYPelsPerMeter;
    unsigned long biClrUsed;
    unsigned long biClrImportant;
    unsigned short indices[256];
} dib;

static const unsigned char pixels[PAL_PIXELS] = {5, 30, 200, 250};

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void put32(unsigned char *at, unsigned long value)
{
    at[0] = (unsigned char) value;
    at[1] = (unsigned char) (value >> 8);
    at[2] = (unsigned char) (value >> 16);
    at[3] = (unsigned char) (value >> 24);
}

/* ChangeDisplaySettingsA's answer for a mode of @p width by @p height at @p bits, tested only. */
static long tried(unsigned long width, unsigned long height, unsigned long bits)
{
    unsigned char mode[DEVMODE_BYTES];
    long answer;

    app_fill(mode, 0, sizeof(mode));
    mode[36] = DEVMODE_BYTES;
    put32(mode + 40, DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT);
    put32(mode + 104, bits);
    put32(mode + 108, width);
    put32(mode + 112, height);
    CALL(answer = ChangeDisplaySettingsA(mode, CDS_TEST));

    return answer;
}

/* The colour 0x00BBGGRR of the palette's entry @p index. */
static unsigned long palette_colour(unsigned int index)
{
    return (unsigned long) index | (unsigned long) (255U - index) << 8 | 0x40UL << 16;
}

/* Four pixels of the DIB drawn into a bitmap of a memory DC that holds the palette. */
static int palette_drawn(void)
{
    void *screen;
    void *memory;
    void *bitmap;
    void *hpal;
    int same = 1;

    palette.palVersion = 0x300;
    palette.palNumEntries = 256;
    for (unsigned int i = 0; i < 256; i++) {
        unsigned long colour = palette_colour(i);

        palette.entries[i][0] = (unsigned char) colour;
        palette.entries[i][1] = (unsigned char) (colour >> 8);
        palette.entries[i][2] = (unsigned char) (colour >> 16);
        palette.entries[i][3] = 0;
        dib.indices[i] = (unsigned short) i;
    }
    dib.biSize = 40;
    dib.biWidth = PAL_PIXELS;
    dib.biHeight = 1;
    dib.biPlanes = 1;
    dib.biBitCount = 8;
    CALL(screen = GetDC(0));
    CALL(memory = CreateCompatibleDC(screen));
    CALL(bitmap = CreateCompatibleBitmap(screen, PAL_PIXELS, 1));
    CALL(hpal = CreatePalette(&palette));
    CALL(ReleaseDC(0, screen));
    if (memory == 0 || bitmap == 0 || hpal == 0) {
        return 0;
    }
    CALL(SelectObject(memory, bitmap));
    CALL(SelectPalette(memory, hpal, 0));
    CALL(RealizePalette(memory));
    CALL(StretchDIBits(memory, 0, 0, PAL_PIXELS, 1, 0, 0, PAL_PIXELS, 1, pixels, &dib,
                       DIB_PAL_COLORS, SRCCOPY));
    for (int x = 0; x < PAL_PIXELS; x++) {
        unsigned long colour;

        CALL(colour = GetPixel(memory, x, 0));
        same = same && colour == palette_colour(pixels[x]);
    }
    CALL(DeleteDC(memory));
    CALL(DeleteObject(bitmap));
    CALL(DeleteObject(hpal));

    return same;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    MCI_OPEN_PARMSA open;
    unsigned long answer;
    unsigned long played;
    unsigned long closed;

    app_fill(&open, 0, sizeof(open));
    open.wDeviceID = NO_DEVICE;
    open.lpstrDeviceType = "sequencer";
    open.lpstrElementName = "PINBALL.MID";
    CALL(answer = mciSendCommandA(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_ELEMENT,
                                  (unsigned long) &open));
    if (answer == MCIERR_DEVICE_NOT_INSTALLED && open.wDeviceID == NO_DEVICE) {
        checks |= APP_PINBALL_MCI_OPEN;
    }
    CALL(played = mciSendCommandA(1, MCI_PLAY, 0, 0));
    CALL(closed = mciSendCommandA(1, MCI_CLOSE, 0, 0));
    if (played == MCIERR_INVALID_DEVICE_ID && closed == MCIERR_INVALID_DEVICE_ID) {
        checks |= APP_PINBALL_MCI_NO_DEVICE;
    }
    CALL(answer = ChangeDisplaySettingsA(0, 0));
    if (answer == DISP_CHANGE_SUCCESSFUL && tried(640, 480, 32) == DISP_CHANGE_SUCCESSFUL &&
        tried(640, 480, 8) == DISP_CHANGE_FAILED && tried(800, 600, 32) == DISP_CHANGE_FAILED) {
        checks |= APP_PINBALL_DISPLAY;
    }
    {
        void *screen;
        unsigned int usage;

        CALL(screen = GetDC(0));
        CALL(usage = SetSystemPaletteUse(screen, SYSPAL_NOSTATIC));
        CALL(ReleaseDC(0, screen));
        if (screen != 0 && usage == SYSPAL_ERROR) {
            checks |= APP_PINBALL_PALETTE;
        }
    }
    if (palette_drawn()) {
        checks |= APP_PINBALL_PAL_COLORS;
    }
    if (stack_balanced) {
        checks |= APP_PINBALL_STACK_BALANCE;
    }
    CALL(ExitProcess(APP_CHECKS_STATUS(checks)));
}
