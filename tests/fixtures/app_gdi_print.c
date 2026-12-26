/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The GDI32 printing program: what Notepad's printing calls answer with no
 * printer. CreateFontA's fourteen arguments, the most any export takes, come
 * back off the stack exactly; the charset, the mapping calls, a DC for a
 * printer and the document calls follow. It reports what it found in its exit
 * status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long cx;
    long cy;
} SIZE;

typedef struct
{
    long x;
    long y;
} POINT;

#define MM_TEXT 1
#define MM_ANISOTROPIC 8
#define ANSI_CHARSET 0
#define DEFAULT_CHARSET 1
#define SP_ERROR (-1)

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) void *__stdcall CreateFontA(int nHeight, int nWidth, int nEscapement,
                                                 int nOrientation, int fnWeight,
                                                 unsigned long fdwItalic,
                                                 unsigned long fdwUnderline,
                                                 unsigned long fdwStrikeOut,
                                                 unsigned long fdwCharSet,
                                                 unsigned long fdwOutputPrecision,
                                                 unsigned long fdwClipPrecision,
                                                 unsigned long fdwQuality,
                                                 unsigned long fdwPitchAndFamily,
                                                 const char *lpszFace);
__declspec(dllimport) int __stdcall GetTextCharset(void *hdc);
__declspec(dllimport) int __stdcall SetMapMode(void *hdc, int fnMapMode);
__declspec(dllimport) int __stdcall SetWindowExtEx(void *hdc, int nXExtent, int nYExtent,
                                                   SIZE *lpSize);
__declspec(dllimport) int __stdcall SetViewportExtEx(void *hdc, int nXExtent, int nYExtent,
                                                     SIZE *lpSize);
__declspec(dllimport) int __stdcall LPtoDP(void *hdc, POINT *lpPoints, int nCount);
__declspec(dllimport) void *__stdcall CreateDCA(const char *lpszDriver, const char *lpszDevice,
                                               const char *lpszOutput, const void *lpInitData);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall StartDocA(void *hdc, const void *lpdi);
__declspec(dllimport) int __stdcall StartPage(void *hdc);
__declspec(dllimport) int __stdcall EndPage(void *hdc);
__declspec(dllimport) int __stdcall EndDoc(void *hdc);
__declspec(dllimport) int __stdcall AbortDoc(void *hdc);
__declspec(dllimport) int __stdcall SetAbortProc(void *hdc, void *lpAbortProc);
__declspec(dllimport) int __stdcall GetObjectA(void *hgdiobj, int cbBuffer, void *lpvObject);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) void *__stdcall CreatePen(int fnPenStyle, int nWidth,
                                               unsigned long crColor);

typedef struct
{
    long lfHeight;
    long lfWidth;
    long lfEscapement;
    long lfOrientation;
    long lfWeight;
    unsigned char lfItalic;
    unsigned char lfUnderline;
    unsigned char lfStrikeOut;
    unsigned char lfCharSet;
    unsigned char lfOutPrecision;
    unsigned char lfClipPrecision;
    unsigned char lfQuality;
    unsigned char lfPitchAndFamily;
    char lfFaceName[32];
} LOGFONTA;

typedef struct
{
    unsigned int lopnStyle;
    POINT lopnWidth;
    unsigned long lopnColor;
} LOGPEN;

#define DEFAULT_GUI_FONT 17
#define SYSTEM_FONT 13
#define WHITE_BRUSH 0

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int check_font(void *dc)
{
    void *font;
    void *previous;
    int deleted;

    CALL(font = CreateFontA(-12, 0, 0, 0, 400, 0, 0, 0, ANSI_CHARSET, 0, 0, 0, 0, "Courier"));
    CALL(previous = SelectObject(dc, font));
    CALL(SelectObject(dc, previous));
    CALL(deleted = DeleteObject(font));

    return font != 0 && previous != 0 && deleted;
}

static int check_charset(void *dc)
{
    int answer[2];

    CALL(answer[0] = GetTextCharset(dc));
    CALL(answer[1] = GetTextCharset((void *) 0x1234));

    return answer[0] == ANSI_CHARSET && answer[1] == DEFAULT_CHARSET;
}

/* A thousand units to 96 pixels, as a printing program sets a page up. */
static int check_mapping(void *dc)
{
    SIZE old = {7, 7};
    POINT points[2] = {{500, 250}, {-1000, 6}};
    int answer[5];

    CALL(answer[0] = SetMapMode(dc, MM_ANISOTROPIC));
    CALL(answer[1] = SetMapMode(dc, 99));
    CALL(answer[2] = SetWindowExtEx(dc, 1000, 1000, &old));
    int window_extent = old.cx == 1 && old.cy == 1;
    CALL(answer[3] = SetViewportExtEx(dc, 96, 96, 0));
    CALL(answer[4] = LPtoDP(dc, points, 2));

    return answer[0] == MM_TEXT && answer[1] == 0 && answer[2] && window_extent && answer[3] &&
           answer[4] && points[0].x == 48 && points[0].y == 24 && points[1].x == -96 &&
           points[1].y == 1;
}

static int check_printer(void *dc)
{
    void *printer;
    int answer[7];

    CALL(printer = CreateDCA("WINSPOOL", "Printer", 0, 0));
    CALL(answer[0] = DeleteDC(dc));
    CALL(answer[1] = StartDocA(dc, 0));
    CALL(answer[2] = StartPage(dc));
    CALL(answer[3] = EndPage(dc));
    CALL(answer[4] = EndDoc(dc));
    CALL(answer[5] = AbortDoc(dc));
    CALL(answer[6] = SetAbortProc(dc, 0));

    return printer == 0 && answer[0] == 0 && answer[1] == SP_ERROR && answer[2] == SP_ERROR &&
           answer[3] == SP_ERROR && answer[4] == SP_ERROR && answer[5] == SP_ERROR &&
           answer[6] == SP_ERROR;
}

/*
 * The dialog font as Windows 95 describes it (Q24FIND), a size asked with no
 * buffer, a created pen read back, a brush's colour, and a handle that names
 * nothing.
 */
static int check_objects(void)
{
    LOGFONTA font;
    LOGPEN pen;
    unsigned long brush[3];
    int answer[5];
    void *red;

    CALL(answer[0] = GetObjectA(GetStockObject(DEFAULT_GUI_FONT), sizeof(font), &font));
    CALL(answer[1] = GetObjectA(GetStockObject(SYSTEM_FONT), 0, 0));
    CALL(red = CreatePen(0, 3, 0x0000FFUL));
    CALL(answer[2] = GetObjectA(red, sizeof(pen), &pen));
    CALL(answer[3] = GetObjectA(GetStockObject(WHITE_BRUSH), sizeof(brush), brush));
    CALL(answer[4] = GetObjectA((void *) 0x1234, sizeof(pen), &pen));
    DeleteObject(red);

    return answer[0] == 60 && font.lfHeight == -11 && font.lfWeight == 400 &&
           font.lfFaceName[0] == 'M' && font.lfFaceName[3] == 'S' && font.lfFaceName[13] == '\0' &&
           answer[1] == 60 && answer[2] == 16 && pen.lopnStyle == 0 && pen.lopnWidth.x == 3 &&
           pen.lopnColor == 0x0000FFUL && answer[3] == 12 && brush[0] == 0 &&
           brush[1] == 0xFFFFFFUL && answer[4] == 0;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    void *dc = GetDC(0);

    if (check_font(dc)) {
        bits |= APP_GDI_PRINT_FONT;
    }
    if (check_charset(dc)) {
        bits |= APP_GDI_PRINT_CHARSET;
    }
    if (check_mapping(dc)) {
        bits |= APP_GDI_PRINT_MAPPING;
    }
    if (check_printer(dc)) {
        bits |= APP_GDI_PRINT_PRINTER;
    }
    if (check_objects()) {
        bits |= APP_GDI_PRINT_OBJECTS;
    }
    ReleaseDC(0, dc);
    if (stack_balanced) {
        bits |= APP_GDI_PRINT_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
