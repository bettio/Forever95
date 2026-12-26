/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our DLLs for what is not installed (ADR-855): each call's answer, what it
 * takes off the stack, that it writes nothing, and its ordinal. It reports
 * through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall ImmAssociateContext(void *hWnd, unsigned long hIMC);
__declspec(dllimport) unsigned long __stdcall ImmGetCandidateListA(unsigned long hIMC,
                                                                   unsigned long deIndex,
                                                                   void *lpCandList,
                                                                   unsigned long dwBufLen);
__declspec(dllimport) long __stdcall ImmGetCompositionStringA(unsigned long hIMC,
                                                              unsigned long dwIndex, void *lpBuf,
                                                              unsigned long dwBufLen);
__declspec(dllimport) long __stdcall ImmGetCompositionStringW(unsigned long hIMC,
                                                              unsigned long dwIndex, void *lpBuf,
                                                              unsigned long dwBufLen);
__declspec(dllimport) unsigned long __stdcall ImmGetContext(void *hWnd);
__declspec(dllimport) void *__stdcall ImmGetDefaultIMEWnd(void *hWnd);
__declspec(dllimport) int __stdcall ImmGetOpenStatus(unsigned long hIMC);
__declspec(dllimport) int __stdcall ImmNotifyIME(unsigned long hIMC, unsigned long dwAction,
                                                 unsigned long dwIndex, unsigned long dwValue);
__declspec(dllimport) int __stdcall ImmReleaseContext(void *hWnd, unsigned long hIMC);
__declspec(dllimport) int __stdcall ImmSetOpenStatus(unsigned long hIMC, int fOpen);
__declspec(dllimport) int __stdcall ICInfo(unsigned long fccType, unsigned long fccHandler,
                                           void *lpicinfo);
__declspec(dllimport) void *__stdcall ICLocate(unsigned long fccType, unsigned long fccHandler,
                                               void *lpbiIn, void *lpbiOut, unsigned short wFlags);
__declspec(dllimport) long __stdcall ICGetInfo(void *hic, void *picinfo, unsigned long cb);
__declspec(dllimport) long __stdcall ICSendMessage(void *hic, unsigned int msg, unsigned long dw1,
                                                   unsigned long dw2);
__declspec(dllimport) unsigned long __cdecl
ICCompress(void *hic, unsigned long dwFlags, void *lpbiOutput, void *lpData, void *lpbiInput,
           void *lpBits, unsigned long *lpckid, unsigned long *lpdwFlags, long lFrameNum,
           unsigned long dwFrameSize, unsigned long dwQuality, void *lpbiPrev, void *lpPrev);
__declspec(dllimport) unsigned long __cdecl ICDecompress(void *hic, unsigned long dwFlags,
                                                         void *lpbiFormat, void *lpData, void *lpbi,
                                                         void *lpBits);
__declspec(dllimport) void *__cdecl MCIWndCreateA(void *hwndParent, void *hInstance,
                                                  unsigned long dwStyle, const char *szFile);
__declspec(dllimport) long __stdcall DirectPlayCreate(const void *lpGUID, void **lplpDP,
                                                      void *pUnk);
__declspec(dllimport) long __stdcall DirectPlayEnumerate(void *lpEnumDPCallback, void *lpContext);
__declspec(dllimport) long __stdcall DirectPlayEnumerateA(void *lpEnumDPCallback, void *lpContext);
__declspec(dllimport) long __stdcall DirectPlayLobbyCreateA(const void *lpGUID, void **lplpDPL,
                                                            void *lpUnk, void *lpData,
                                                            unsigned long dwDataSize);
__declspec(dllimport) long __stdcall DirectInputCreateA(void *hinst, unsigned long dwVersion,
                                                        void **lplpDirectInput, void *punkOuter);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define UNTOUCHED 0xDEADUL
#define FOURCC_VIDC 0x63646976UL
#define E_INVALIDARG 0x80070057UL
#define DPERR_UNAVAILABLE 0x887700FAUL
#define E_FAIL 0x80004005UL
#define FILL 0x5A5A5A5AUL
#define ICERR_BADHANDLE 0xFFFFFFF8UL
#define WORDS 32

/* What every call is given to write to, and none does. */
static unsigned long untouched[WORDS];
static unsigned long before_call;
static unsigned long last_answer;
static int stack_balanced = 1;
static int providers;

/* The call's answer, with the stack held to where it was. */
static unsigned long answered(unsigned long answer, unsigned long stack)
{
    stack_balanced = stack_balanced && before_call == stack;
    return answer;
}

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), last_answer = (unsigned long) (expression),                \
     answered(last_answer, app_stack_pointer()))

static int unwritten(void)
{
    for (int index = 0; index < WORDS; index++) {
        if (untouched[index] != FILL) {
            return 0;
        }
    }
    return 1;
}

/* Whether @p library has @p function at @p ordinal. */
static int at(const char *library, unsigned long ordinal, void *function)
{
    return GetProcAddress(GetModuleHandleA(library), (const char *) ordinal) == function;
}

/* No input method: 0 for everything but the text being written, and the last error as it was. */
static int input_method(void)
{
    unsigned long answers = 0;

    SetLastError(UNTOUCHED);
    answers |= CALL(ImmGetCandidateListA(0, 0, untouched, sizeof(untouched)));
    answers |= CALL(ImmGetCompositionStringA(0, 8, untouched, sizeof(untouched)) + 1);
    answers |= CALL(ImmGetCompositionStringW(0, 8, untouched, sizeof(untouched)) + 1);
    answers |= CALL(ImmGetContext(0));
    answers |= CALL(ImmSetOpenStatus(0, 0));
    answers |= CALL(ImmGetOpenStatus(0));
    answers |= CALL(ImmNotifyIME(0, 0x15, 4, 0));
    answers |= CALL(ImmAssociateContext(0, 0));
    answers |= CALL(ImmReleaseContext(0, 0));
    answers |= CALL(ImmGetDefaultIMEWnd(0));
    return answers == 0 && unwritten() && GetLastError() == UNTOUCHED &&
           at("IMM32.DLL", 1, ImmAssociateContext) && at("IMM32.DLL", 15, ImmGetCandidateListA) &&
           at("IMM32.DLL", 22, ImmGetCompositionStringA) &&
           at("IMM32.DLL", 23, ImmGetCompositionStringW) &&
           at("IMM32.DLL", 25, ImmGetContext) && at("IMM32.DLL", 29, ImmGetDefaultIMEWnd) &&
           at("IMM32.DLL", 40, ImmGetOpenStatus) && at("IMM32.DLL", 53, ImmNotifyIME) &&
           at("IMM32.DLL", 57, ImmReleaseContext) && at("IMM32.DLL", 66, ImmSetOpenStatus);
}

/* No codec for a video, and no window to show one in. */
static int video(void)
{
    unsigned long answers = 0;

    answers |= CALL(ICInfo(FOURCC_VIDC, 0, untouched));
    answers |= CALL(ICLocate(FOURCC_VIDC, 0, untouched, untouched, 2));
    answers |= CALL(ICGetInfo(0, untouched, sizeof(untouched)));
    answers |= CALL(ICSendMessage(0, 0x5000, 0, 0)) ^ ICERR_BADHANDLE;
    answers |= CALL(ICCompress(0, 0, untouched, untouched, untouched, untouched, untouched, untouched,
                               0, 0, 0, 0, 0)) ^
               ICERR_BADHANDLE;
    answers |= CALL(ICDecompress(0, 0, untouched, untouched, untouched, untouched)) ^
               ICERR_BADHANDLE;
    answers |= CALL(MCIWndCreateA(0, 0, 0, "A.AVI"));
    return answers == 0 && unwritten() && at("MSVFW32.DLL", 23, ICCompress) &&
           at("MSVFW32.DLL", 26, ICDecompress) && at("MSVFW32.DLL", 30, ICGetInfo) &&
           at("MSVFW32.DLL", 33, ICInfo) && at("MSVFW32.DLL", 35, ICLocate) &&
           at("MSVFW32.DLL", 40, ICSendMessage) && at("MSVFW32.DLL", 45, MCIWndCreateA);
}

static int __stdcall provider(void *guid, char *name, unsigned long major, unsigned long minor,
                              void *context)
{
    (void) guid;
    (void) name;
    (void) major;
    (void) minor;
    (void) context;
    providers++;
    return 1;
}

/* No provider to play over: none listed, and nothing made. */
static int network_play(void)
{
    int fine;

    fine = CALL(DirectPlayEnumerateA(provider, 0)) == 0 &&
           CALL(DirectPlayEnumerate(provider, 0)) == 0 && providers == 0;
    fine = fine && CALL(DirectPlayEnumerateA(0, 0)) == E_INVALIDARG;
    fine = fine && CALL(DirectPlayCreate(untouched, (void **) untouched, 0)) == DPERR_UNAVAILABLE;
    fine =
        fine && CALL(DirectPlayLobbyCreateA(0, (void **) untouched, 0, 0, 0)) == DPERR_UNAVAILABLE;
    return fine && unwritten() && at("DPLAYX.DLL", 1, DirectPlayCreate) &&
           at("DPLAYX.DLL", 2, DirectPlayEnumerateA) &&
           at("DPLAYX.DLL", 4, DirectPlayLobbyCreateA) && at("DPLAYX.DLL", 9, DirectPlayEnumerate);
}

/* DirectInput is there to be found, and makes nothing. */
static int direct_input(void)
{
    return CALL(DirectInputCreateA(0, 0x0500, (void **) untouched, 0)) == E_FAIL && unwritten() &&
           at("DINPUT.DLL", 1, DirectInputCreateA);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    for (int index = 0; index < WORDS; index++) {
        untouched[index] = FILL;
    }
    if (input_method()) {
        checks |= APP_NOT_INSTALLED_INPUT_METHOD;
    }
    if (video()) {
        checks |= APP_NOT_INSTALLED_VIDEO;
    }
    if (network_play()) {
        checks |= APP_NOT_INSTALLED_NETWORK_PLAY;
    }
    if (direct_input()) {
        checks |= APP_NOT_INSTALLED_DIRECT_INPUT;
    }
    if (stack_balanced) {
        checks |= APP_NOT_INSTALLED_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
