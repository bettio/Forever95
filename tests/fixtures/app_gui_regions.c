/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Region objects as a program uses them, held to what Windows 95 answered in
 * Q36RGN: made from rectangles and an ellipse, read back with GetRgnBox and
 * GetRegionData, combined in each mode and into one of their own sources,
 * tested for points, rectangles and equality, moved and reset. A region of
 * hundreds of rectangles shows they are not limited to a few. Two regions
 * are left for the end of the process to give back. One bit per rule that
 * held, with the app_checks signature (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    unsigned long dwSize;
    unsigned long iType;
    unsigned long nCount;
    unsigned long nRgnSize;
    RECT rcBound;
} RGNDATAHEADER;

#define NULLREGION 1
#define SIMPLEREGION 2
#define COMPLEXREGION 3
#define RGN_AND 1
#define RGN_OR 2
#define RGN_XOR 3
#define RGN_DIFF 4
#define RGN_COPY 5
#define RDH_RECTANGLES 1UL
#define OBJ_REGION 8UL

/* The most rectangles the probe reads back at once. */
#define DATA_RECTS 512

__declspec(dllimport) void *__stdcall CreateRectRgn(int nLeftRect, int nTopRect, int nRightRect,
                                                    int nBottomRect);
__declspec(dllimport) void *__stdcall CreateRectRgnIndirect(const RECT *lprc);
__declspec(dllimport) void *__stdcall CreateEllipticRgn(int nLeftRect, int nTopRect,
                                                        int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall CombineRgn(void *hrgnDest, void *hrgnSrc1, void *hrgnSrc2,
                                               int fnCombineMode);
__declspec(dllimport) int __stdcall GetRgnBox(void *hrgn, RECT *lprc);
__declspec(dllimport) unsigned long __stdcall GetRegionData(void *hRgn, unsigned long dwCount,
                                                            void *lpRgnData);
__declspec(dllimport) int __stdcall PtInRegion(void *hrgn, int X, int Y);
__declspec(dllimport) int __stdcall RectInRegion(void *hrgn, const RECT *lprc);
__declspec(dllimport) int __stdcall EqualRgn(void *hSrcRgn1, void *hSrcRgn2);
__declspec(dllimport) int __stdcall OffsetRgn(void *hrgn, int nXOffset, int nYOffset);
__declspec(dllimport) int __stdcall SetRectRgn(void *hrgn, int nLeftRect, int nTopRect,
                                               int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetObjectType(void *h);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static struct
{
    RGNDATAHEADER header;
    RECT rects[DATA_RECTS];
} data;

static int same_rect(const RECT *rect, long left, long top, long right, long bottom)
{
    return rect->left == left && rect->top == top && rect->right == right &&
           rect->bottom == bottom;
}

/* GetRgnBox's type and box. */
static int box_is(void *region, int type, long left, long top, long right, long bottom)
{
    RECT box;
    int answer;

    CALL(answer = GetRgnBox(region, &box));

    return answer == type && same_rect(&box, left, top, right, bottom);
}

/* The region's rectangles, read back whole; their count, or -1. */
static long read_rects(void *region)
{
    unsigned long size;
    unsigned long answer;

    CALL(size = GetRegionData(region, 0, 0));
    if (size < sizeof(RGNDATAHEADER) || size > sizeof(data)) {
        return -1;
    }
    CALL(answer = GetRegionData(region, size, &data));
    if (answer == 0 || data.header.dwSize != sizeof(RGNDATAHEADER) ||
        data.header.iType != RDH_RECTANGLES ||
        size != sizeof(RGNDATAHEADER) + data.header.nCount * sizeof(RECT)) {
        return -1;
    }

    return (long) data.header.nCount;
}

/* Made from rectangles, inverted, empty and thin, and from an ellipse (Q36RGN region). */
static unsigned long check_create(void)
{
    RECT indirect = {3, 4, 13, 9};
    void *rect;
    void *inverted;
    void *empty;
    void *thin;
    void *from;
    void *ellipse;
    int held;

    CALL(rect = CreateRectRgn(0, 0, 10, 10));
    CALL(inverted = CreateRectRgn(10, 10, 0, 0));
    CALL(empty = CreateRectRgn(0, 0, 0, 0));
    CALL(thin = CreateRectRgn(5, 5, 5, 20));
    CALL(from = CreateRectRgnIndirect(&indirect));
    CALL(ellipse = CreateEllipticRgn(0, 0, 9, 7));

    held = rect != 0 && inverted != 0 && empty != 0 && thin != 0 && from != 0 && ellipse != 0 &&
           box_is(rect, SIMPLEREGION, 0, 0, 10, 10) &&
           box_is(inverted, SIMPLEREGION, 0, 0, 10, 10) && box_is(empty, NULLREGION, 0, 0, 0, 0) &&
           box_is(thin, NULLREGION, 0, 0, 0, 0) && box_is(from, SIMPLEREGION, 3, 4, 13, 9) &&
           box_is(ellipse, COMPLEXREGION, 0, 0, 8, 6);

    CALL(DeleteObject(rect));
    CALL(DeleteObject(inverted));
    CALL(DeleteObject(empty));
    CALL(DeleteObject(thin));
    CALL(DeleteObject(from));
    CALL(DeleteObject(ellipse));

    return held ? APP_GUI_REGIONS_CREATE : 0;
}

/*
 * GetRegionData's header and rectangles for the 9x7 ellipse, Windows 95's
 * rows. Its nRgnSize and the answer for too little room are this kernel's
 * (PROVISIONAL: Q36RGN did not read them).
 */
static unsigned long check_data(void)
{
    void *ellipse;
    void *empty;
    long count;
    long nothing;
    int held;

    CALL(ellipse = CreateEllipticRgn(0, 0, 9, 7));
    CALL(empty = CreateRectRgn(0, 0, 0, 0));
    count = read_rects(ellipse);
    held = count == 4 && data.header.nRgnSize == 4 * sizeof(RECT) &&
           same_rect(&data.header.rcBound, 0, 0, 8, 6) && same_rect(&data.rects[0], 2, 0, 6, 1) &&
           same_rect(&data.rects[1], 1, 1, 7, 2) && same_rect(&data.rects[2], 0, 2, 8, 5) &&
           same_rect(&data.rects[3], 1, 5, 7, 6);
    nothing = read_rects(empty);
    held = held && nothing == 0;

    unsigned long short_answer;

    CALL(short_answer = GetRegionData(ellipse, sizeof(RGNDATAHEADER), &data));
    held = held && short_answer == 0;

    CALL(DeleteObject(ellipse));
    CALL(DeleteObject(empty));

    return held ? APP_GUI_REGIONS_DATA : 0;
}

/* Two overlapping squares in each mode, into a source, and with a source missing. */
static unsigned long check_combine(void)
{
    void *a;
    void *b;
    void *out;
    int answer;
    int held;

    CALL(a = CreateRectRgn(0, 0, 10, 10));
    CALL(b = CreateRectRgn(5, 5, 15, 15));
    CALL(out = CreateRectRgn(0, 0, 0, 0));

    CALL(answer = CombineRgn(out, a, b, RGN_OR));
    held = answer == COMPLEXREGION && read_rects(out) == 3 &&
           same_rect(&data.rects[0], 0, 0, 10, 5) && same_rect(&data.rects[1], 0, 5, 15, 10) &&
           same_rect(&data.rects[2], 5, 10, 15, 15);
    CALL(answer = CombineRgn(out, a, b, RGN_XOR));
    held = held && answer == COMPLEXREGION && read_rects(out) == 4 &&
           same_rect(&data.rects[1], 0, 5, 5, 10) && same_rect(&data.rects[2], 10, 5, 15, 10);
    CALL(answer = CombineRgn(out, a, b, RGN_DIFF));
    held = held && answer == COMPLEXREGION && read_rects(out) == 2;
    CALL(answer = CombineRgn(out, a, b, RGN_AND));
    held = held && answer == SIMPLEREGION && box_is(out, SIMPLEREGION, 5, 5, 10, 10);
    CALL(answer = CombineRgn(out, b, 0, RGN_COPY));
    held = held && answer == SIMPLEREGION && box_is(out, SIMPLEREGION, 5, 5, 15, 15);
    CALL(answer = CombineRgn(out, a, a, RGN_XOR));
    held = held && answer == NULLREGION && box_is(out, NULLREGION, 0, 0, 0, 0);

    /* A region combined into itself, and ERROR for a missing source (Q36RGN self). */
    CALL(SetRectRgn(b, 5, 0, 15, 10));
    CALL(answer = CombineRgn(a, a, b, RGN_OR));
    held = held && answer == SIMPLEREGION && box_is(a, SIMPLEREGION, 0, 0, 15, 10);
    CALL(answer = CombineRgn(out, a, 0, RGN_AND));
    held = held && answer == 0;

    /*
     * Into one of its own sources again, with more rectangles than a region
     * holds in place: whatever room the work took is given back, which the
     * end of the process counts.
     */
    void *ellipse;

    CALL(ellipse = CreateEllipticRgn(0, 0, 40, 30));
    CALL(answer = CombineRgn(ellipse, ellipse, b, RGN_OR));
    held = held && answer == COMPLEXREGION && read_rects(ellipse) > 4;
    CALL(DeleteObject(ellipse));
    CALL(answer = CombineRgn(out, a, b, 0));
    held = held && answer == 0;

    CALL(DeleteObject(a));
    CALL(DeleteObject(b));
    CALL(DeleteObject(out));

    return held ? APP_GUI_REGIONS_COMBINE : 0;
}

/* Points, rectangles, equality, a move and a reset (Q36RGN tests, move). */
static unsigned long check_tests(void)
{
    RECT meets = {14, 2, 20, 4};
    RECT misses = {15, 2, 20, 4};
    void *b;
    void *copy;
    void *other;
    int inside;
    int outside;
    int equal;
    int unequal;
    int moved;
    int set;
    int points;

    CALL(b = CreateRectRgn(5, 0, 15, 10));
    CALL(copy = CreateRectRgn(5, 0, 15, 10));
    CALL(other = CreateRectRgn(0, 0, 15, 10));
    CALL(points = !PtInRegion(b, 0, 0) && PtInRegion(b, 9, 9) && PtInRegion(b, 10, 5) &&
                  !PtInRegion(b, 5, 10) && !PtInRegion(b, -1, 0) && PtInRegion(b, 5, 5));
    CALL(inside = RectInRegion(b, &meets));
    CALL(outside = RectInRegion(b, &misses));
    CALL(equal = EqualRgn(b, copy));
    CALL(unequal = EqualRgn(other, copy));
    CALL(moved = OffsetRgn(copy, 3, -2));
    CALL(set = SetRectRgn(b, 1, 2, 3, 4));

    int held = points && inside == 15 && outside == 0 && equal != 0 && unequal == 0 &&
               moved == SIMPLEREGION && box_is(copy, SIMPLEREGION, 8, -2, 18, 8) && set != 0 &&
               box_is(b, SIMPLEREGION, 1, 2, 3, 4);

    CALL(DeleteObject(b));
    CALL(DeleteObject(copy));
    CALL(DeleteObject(other));

    return held ? APP_GUI_REGIONS_TESTS : 0;
}

/*
 * An ellipse 600x400 is 399 rows deep, far past the rectangles a region
 * holds in place, and still exact: it is its box's, it holds its middle and
 * not its corner, and cut by a band near its top, where every row is a few
 * pixels wider than the one above, it keeps each row.
 */
static unsigned long check_large(void)
{
    void *ellipse;
    void *band;
    void *cut;
    long count;
    int answer;
    int held;

    CALL(ellipse = CreateEllipticRgn(0, 0, 600, 400));
    CALL(band = CreateRectRgn(0, 10, 600, 20));
    CALL(cut = CreateRectRgn(0, 0, 0, 0));
    count = read_rects(ellipse);
    held = ellipse != 0 && count > 100 && count <= 399 &&
           box_is(ellipse, COMPLEXREGION, 0, 0, 599, 399) && PtInRegion(ellipse, 300, 200) &&
           !PtInRegion(ellipse, 2, 2);
    CALL(answer = CombineRgn(cut, ellipse, band, RGN_AND));
    count = read_rects(cut);
    held = held && answer == COMPLEXREGION && count == 10 && data.rects[0].top == 10 &&
           data.rects[9].bottom == 20 && data.rects[0].left > data.rects[9].left;

    CALL(DeleteObject(ellipse));
    CALL(DeleteObject(band));
    CALL(DeleteObject(cut));

    return held ? APP_GUI_REGIONS_LARGE : 0;
}

/* A region is an OBJ_REGION, deleted once; a deleted handle names nothing. */
static unsigned long check_objects(void)
{
    void *region;
    unsigned long type;
    int deleted;
    int again;
    RECT box;
    int gone;

    CALL(region = CreateRectRgn(1, 1, 4, 4));
    CALL(type = GetObjectType(region));
    CALL(deleted = DeleteObject(region));
    CALL(again = DeleteObject(region));
    CALL(gone = GetRgnBox(region, &box));

    return region != 0 && type == OBJ_REGION && deleted != 0 && again == 0 && gone == 0
               ? APP_GUI_REGIONS_OBJECTS
               : 0;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    void *kept;
    void *kept_large;

    bits |= check_create();
    bits |= check_data();
    bits |= check_combine();
    bits |= check_tests();
    bits |= check_large();
    bits |= check_objects();

    /* Left for the end of the process, one of them paged. */
    CALL(kept = CreateRectRgn(0, 0, 3, 3));
    CALL(kept_large = CreateEllipticRgn(0, 0, 300, 300));
    if (kept == 0 || kept_large == 0) {
        bits &= ~(unsigned long) APP_GUI_REGIONS_OBJECTS;
    }
    if (stack_balanced) {
        bits |= APP_GUI_REGIONS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
