/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ddraw.vblank: the display's refresh as DDRAW.DLL keeps it from the clock
 * (ADR-486): 60 Hz, a vertical blank in every refresh, the scan line below
 * the screen's height, and waits that end at a refresh's blank, a period
 * apart. Times are read from the performance counter, 1,193,180 counts a
 * second, so a refresh is 19,886 counts.
 */

#include "app_checks.h"
#include "ddraw.h"

__declspec(dllimport) HRESULT WINAPI DirectDrawCreate(GUID *lpGUID, IDirectDraw **lplpDD,
                                                      IUnknown *pUnkOuter);
__declspec(dllimport) BOOL WINAPI QueryPerformanceCounter(DWORD *lpPerformanceCount);

#define SM_CYSCREEN 1
#define PERIOD 19886UL
#define GARBAGE 0xA5A5A5A5UL
#define WAITS 6

static const GUID iid_second = DDRAW_IID_IDIRECTDRAW2;

static unsigned long before_call;
static int stack_balanced = 1;

static unsigned long stack_pointer(void)
{
    unsigned long value;

    __asm__ __volatile__("movl %%esp, %0" : "=r"(value));
    return value;
}

/* The stack is where it was after a call: every stdcall popped what it took. */
#define BALANCED(expression)                                                                       \
    (before_call = stack_pointer(), (expression),                                                  \
     stack_balanced = stack_balanced && before_call == stack_pointer())

/* The counter's low half: a test's differences fit it. */
static DWORD counts(void)
{
    DWORD count[2] = {0, 0};

    QueryPerformanceCounter(count);
    return count[0];
}

static int frequency_is_sixty(IDirectDraw *dd, IDirectDraw2 *dd2)
{
    DWORD first = GARBAGE;
    DWORD second = GARBAGE;
    HRESULT answer;
    HRESULT through_second;
    HRESULT nowhere;

    BALANCED(answer = dd->lpVtbl->GetMonitorFrequency(dd, &first));
    BALANCED(through_second = dd2->lpVtbl->GetMonitorFrequency(dd2, &second));
    BALANCED(nowhere = dd->lpVtbl->GetMonitorFrequency(dd, NULL));
    return answer == DD_OK && first == 60 && through_second == DD_OK && second == 60 &&
           nowhere == DDERR_INVALIDPARAMS;
}

/* Sampled over five refreshes, the blank is seen to come and go. */
static int status_comes_and_goes(IDirectDraw *dd)
{
    DWORD start = counts();
    int in_blank = 0;
    int visible = 0;
    int answers = 1;
    HRESULT nowhere;

    while (counts() - start < 5 * PERIOD) {
        BOOL status = (BOOL) GARBAGE;
        HRESULT answer;

        BALANCED(answer = dd->lpVtbl->GetVerticalBlankStatus(dd, &status));
        answers = answers && answer == DD_OK && (status == TRUE || status == FALSE);
        in_blank += status == TRUE;
        visible += status == FALSE;
    }
    BALANCED(nowhere = dd->lpVtbl->GetVerticalBlankStatus(dd, NULL));
    return answers && in_blank > 0 && visible > in_blank && nowhere == DDERR_INVALIDPARAMS;
}

/* Every line is one of the screen's, many are seen, and the blank has none. */
static int scan_lines(IDirectDraw *dd)
{
    DWORD height = (DWORD) GetSystemMetrics(SM_CYSCREEN);
    DWORD start = counts();
    DWORD lowest = GARBAGE;
    DWORD highest = 0;
    int in_blank = 0;
    int fine = 1;
    HRESULT nowhere;

    while (counts() - start < 5 * PERIOD) {
        DWORD line = GARBAGE;
        HRESULT answer;

        BALANCED(answer = dd->lpVtbl->GetScanLine(dd, &line));
        if (answer == DDERR_VERTICALBLANKINPROGRESS) {
            fine = fine && line == GARBAGE;
            in_blank++;
        } else {
            fine = fine && answer == DD_OK && line < height;
            lowest = line < lowest ? line : lowest;
            highest = line > highest ? line : highest;
        }
    }
    BALANCED(nowhere = dd->lpVtbl->GetScanLine(dd, NULL));
    return fine && in_blank > 0 && lowest < height / 4 && highest > height * 3 / 4 &&
           nowhere == DDERR_INVALIDPARAMS;
}

/*
 * Waits for the blank's beginning, or its end, a refresh apart: each ends
 * at a whole number of periods from the first, within a quarter of one,
 * and the five after the first take five periods or a little more. One may
 * end late without failing, for a host busy with other machines.
 */
static int waits_keep_time(IDirectDraw *dd, DWORD flags)
{
    DWORD ended[WAITS];
    int fine = 1;
    int aligned = 0;

    for (int index = 0; index < WAITS; index++) {
        HRESULT answer;

        BALANCED(answer = dd->lpVtbl->WaitForVerticalBlank(dd, flags, NULL));
        ended[index] = counts();
        fine = fine && answer == DD_OK;
    }
    for (int index = 1; index < WAITS; index++) {
        DWORD apart = (ended[index] - ended[0]) % PERIOD;

        aligned += apart < PERIOD / 4 || apart > PERIOD - PERIOD / 4;
    }
    return fine && aligned >= WAITS - 2 && ended[WAITS - 1] - ended[0] > 4 * PERIOD + PERIOD / 2 &&
           ended[WAITS - 1] - ended[0] < 7 * PERIOD + PERIOD / 2;
}

/*
 * The blank's end follows its beginning within the same refresh, and the
 * next beginning comes most of a refresh after that end. The blank lasts
 * under a millisecond, so a host busy with other machines can hold the
 * program past it: a try in five that keeps the order is enough, where an
 * end waiting for a beginning, or the reverse, breaks every try.
 */
static int ends_follow_beginnings(IDirectDraw *dd)
{
    int kept = 0;

    for (int attempt = 0; attempt < 5 && !kept; attempt++) {
        DWORD begun;
        DWORD ended;
        DWORD begun_again;
        HRESULT answers[3];

        BALANCED(answers[0] = dd->lpVtbl->WaitForVerticalBlank(dd, DDWAITVB_BLOCKBEGIN, NULL));
        begun = counts();
        BALANCED(answers[1] = dd->lpVtbl->WaitForVerticalBlank(dd, DDWAITVB_BLOCKEND, NULL));
        ended = counts();
        BALANCED(answers[2] = dd->lpVtbl->WaitForVerticalBlank(dd, DDWAITVB_BLOCKBEGIN, NULL));
        begun_again = counts();
        kept = answers[0] == DD_OK && answers[1] == DD_OK && answers[2] == DD_OK &&
               ended - begun < PERIOD / 2 && begun_again - ended > PERIOD / 2 &&
               begun_again - ended < PERIOD + PERIOD / 2;
    }
    return kept;
}

static int waits_refused(IDirectDraw *dd)
{
    HRESULT none;
    HRESULT unknown;
    HRESULT both;
    HRESULT event;

    BALANCED(none = dd->lpVtbl->WaitForVerticalBlank(dd, 0, NULL));
    BALANCED(unknown = dd->lpVtbl->WaitForVerticalBlank(dd, 8, NULL));
    BALANCED(both = dd->lpVtbl->WaitForVerticalBlank(
                 dd, DDWAITVB_BLOCKBEGIN | DDWAITVB_BLOCKEND, NULL));
    BALANCED(event = dd->lpVtbl->WaitForVerticalBlank(dd, DDWAITVB_BLOCKBEGINEVENT, NULL));
    return none == DDERR_INVALIDPARAMS && unknown == DDERR_INVALIDPARAMS &&
           both == DDERR_INVALIDPARAMS && event == DDERR_UNSUPPORTED;
}

/* No object, no answer: each method first checks what it was called on. */
static int no_object(IDirectDraw *dd)
{
    IDirectDraw *nothing = NULL;
    DWORD value = GARBAGE;
    BOOL status = (BOOL) GARBAGE;
    HRESULT answers[4];

    BALANCED(answers[0] = dd->lpVtbl->GetMonitorFrequency(nothing, &value));
    BALANCED(answers[1] = dd->lpVtbl->GetScanLine(nothing, &value));
    BALANCED(answers[2] = dd->lpVtbl->GetVerticalBlankStatus(nothing, &status));
    BALANCED(answers[3] = dd->lpVtbl->WaitForVerticalBlank(nothing, DDWAITVB_BLOCKBEGIN, NULL));
    return answers[0] == DDERR_INVALIDOBJECT && answers[1] == DDERR_INVALIDOBJECT &&
           answers[2] == DDERR_INVALIDOBJECT && answers[3] == DDERR_INVALIDOBJECT &&
           value == GARBAGE && status == (BOOL) GARBAGE;
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    IDirectDraw *dd = NULL;
    IDirectDraw2 *dd2 = NULL;

    DirectDrawCreate(NULL, &dd, NULL);
    if (dd != NULL && dd->lpVtbl->SetCooperativeLevel(dd, NULL, DDSCL_NORMAL) == DD_OK &&
        dd->lpVtbl->QueryInterface(dd, &iid_second, (void **) &dd2) == DD_OK) {
        if (frequency_is_sixty(dd, dd2)) {
            checks |= APP_DDRAW_VBLANK_FREQUENCY;
        }
        if (status_comes_and_goes(dd)) {
            checks |= APP_DDRAW_VBLANK_STATUS;
        }
        if (scan_lines(dd)) {
            checks |= APP_DDRAW_VBLANK_SCAN_LINE;
        }
        if (waits_keep_time(dd, DDWAITVB_BLOCKBEGIN)) {
            checks |= APP_DDRAW_VBLANK_BEGIN;
        }
        if (waits_keep_time(dd, DDWAITVB_BLOCKEND)) {
            checks |= APP_DDRAW_VBLANK_END;
        }
        if (ends_follow_beginnings(dd)) {
            checks |= APP_DDRAW_VBLANK_ORDER;
        }
        if (waits_refused(dd)) {
            checks |= APP_DDRAW_VBLANK_REFUSED;
        }
        if (no_object(dd)) {
            checks |= APP_DDRAW_VBLANK_NO_OBJECT;
        }
        if (stack_balanced) {
            checks |= APP_DDRAW_VBLANK_STACK_BALANCE;
        }
    }
    if (dd2 != NULL) {
        dd2->lpVtbl->Release(dd2);
    }
    if (dd != NULL) {
        dd->lpVtbl->Release(dd);
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
