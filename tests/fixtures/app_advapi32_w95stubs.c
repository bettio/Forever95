/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The security program: ADVAPI32's calls Windows 95 exports only as failing
 * stubs (the security calls, the service manager's and the wide registry
 * calls), each called once with buffers it could write. Each must answer as
 * Windows 95's does (TRUE for the two security-descriptor calls, 0 for the
 * rest), leave ERROR_CALL_NOT_IMPLEMENTED, write nothing, and remove exactly
 * its arguments. It reports what it found in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) unsigned long __stdcall AdjustTokenPrivileges(unsigned long, unsigned long,
                                                                    void *, unsigned long, void *,
                                                                    unsigned long *);
__declspec(dllimport) unsigned long __stdcall AllocateAndInitializeSid(
    void *, unsigned long, unsigned long, unsigned long, unsigned long, unsigned long,
    unsigned long, unsigned long, unsigned long, unsigned long, void **);
__declspec(dllimport) unsigned long __stdcall EqualSid(void *, void *);
__declspec(dllimport) unsigned long __stdcall FreeSid(void *);
__declspec(dllimport) unsigned long __stdcall GetTokenInformation(unsigned long, unsigned long,
                                                                  void *, unsigned long,
                                                                  unsigned long *);
__declspec(dllimport) unsigned long __stdcall InitializeSecurityDescriptor(void *, unsigned long);
__declspec(dllimport) unsigned long __stdcall LookupPrivilegeValueA(const char *, const char *,
                                                                    void *);
__declspec(dllimport) unsigned long __stdcall OpenProcessToken(unsigned long, unsigned long,
                                                               unsigned long *);
__declspec(dllimport) unsigned long __stdcall OpenThreadToken(unsigned long, unsigned long,
                                                              unsigned long, unsigned long *);
__declspec(dllimport) unsigned long __stdcall SetSecurityDescriptorOwner(void *, void *,
                                                                         unsigned long);
__declspec(dllimport) unsigned long __stdcall OpenSCManagerA(const char *, const char *,
                                                             unsigned long);
__declspec(dllimport) unsigned long __stdcall CloseServiceHandle(unsigned long);
__declspec(dllimport) long __stdcall RegSetValueExW(unsigned long, const unsigned short *,
                                                    unsigned long, unsigned long,
                                                    const unsigned char *, unsigned long);
__declspec(dllimport) long __stdcall RegCreateKeyExW(unsigned long, const unsigned short *,
                                                     unsigned long, unsigned short *,
                                                     unsigned long, unsigned long, void *,
                                                     unsigned long *, unsigned long *);
__declspec(dllimport) long __stdcall RegQueryValueExW(unsigned long, const unsigned short *,
                                                      unsigned long *, unsigned long *,
                                                      unsigned char *, unsigned long *);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

#define ERROR_CALL_NOT_IMPLEMENTED 120UL
#define UNTOUCHED_ERROR 0x20005A5AUL
#define SENTINEL 0xA5U
#define BUFFER_SIZE 64
#define HKEY_CURRENT_USER 0x80000001UL
#define KEY_ALL_ACCESS 0xF003FUL
#define REG_SZ 1UL

static unsigned char buffer[BUFFER_SIZE];
static unsigned long handle_out;
static unsigned long length_out;
static void *sid_out;
static unsigned long before_call;
static int stack_balanced = 1;
static int answers_right = 1;
static int true_pair = 1;
static int errors_right = 1;
static int service_and_wide = 1;
static const unsigned short key_name[] = {'S', 'o', 'f', 't', 'w', 'a', 'r', 'e', '\\', 'X', 0};
static const unsigned short value_name[] = {'V', 0};

static void arm(void)
{
    for (int index = 0; index < BUFFER_SIZE; index++) {
        buffer[index] = SENTINEL;
    }
    handle_out = 0x5A5A5A5AUL;
    length_out = 0x5A5A5A5AUL;
    sid_out = (void *) 0x5A5A5A5AUL;
}

static int untouched(void)
{
    for (int index = 0; index < BUFFER_SIZE; index++) {
        if (buffer[index] != SENTINEL) {
            return 0;
        }
    }
    return handle_out == 0x5A5A5A5AUL && length_out == 0x5A5A5A5AUL &&
           sid_out == (void *) 0x5A5A5A5AUL;
}

static int written_nothing = 1;

/* Each call must set the error, balance the stack and leave every buffer as it was. */
#define STUB(expected, expression, right)                                                          \
    do {                                                                                           \
        unsigned long answer;                                                                      \
        arm();                                                                                     \
        SetLastError(UNTOUCHED_ERROR);                                                             \
        before_call = app_stack_pointer();                                                         \
        answer = (expression);                                                                     \
        stack_balanced = stack_balanced && before_call == app_stack_pointer();                     \
        (right) = (right) && answer == (expected);                                                 \
        errors_right = errors_right && GetLastError() == ERROR_CALL_NOT_IMPLEMENTED;               \
        written_nothing = written_nothing && untouched();                                          \
    } while (0)

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    STUB(0, AdjustTokenPrivileges(1, 0, buffer, BUFFER_SIZE, buffer, &length_out), answers_right);
    STUB(0,
         AllocateAndInitializeSid(buffer, 1, 32, 544, 0, 0, 0, 0, 0, 0, &sid_out),
         answers_right);
    STUB(0, EqualSid(buffer, buffer), answers_right);
    STUB(0, FreeSid(buffer), answers_right);
    STUB(0, GetTokenInformation(1, 1, buffer, BUFFER_SIZE, &length_out), answers_right);
    STUB(0, LookupPrivilegeValueA(0, "SeShutdownPrivilege", buffer), answers_right);
    STUB(0, OpenProcessToken(1, 0x28, &handle_out), answers_right);
    STUB(0, OpenThreadToken(1, 0x28, 0, &handle_out), answers_right);
    if (answers_right) {
        checks |= APP_ADVSTUBS_ANSWERS;
    }

    /* The two whose nibble says TRUE: they claim success and still write nothing. */
    STUB(1, InitializeSecurityDescriptor(buffer, 1), true_pair);
    STUB(1, SetSecurityDescriptorOwner(buffer, buffer, 0), true_pair);
    if (true_pair) {
        checks |= APP_ADVSTUBS_TRUE_PAIR;
    }

    /*
     * The service manager's and the wide registry calls: 0 each, which a
     * registry call means as ERROR_SUCCESS though nothing was stored.
     */
    STUB(0, OpenSCManagerA(0, 0, KEY_ALL_ACCESS), service_and_wide);
    STUB(0, CloseServiceHandle(0x5A5A5A5AUL), service_and_wide);
    STUB(0,
         (unsigned long) RegSetValueExW(HKEY_CURRENT_USER, value_name, 0, REG_SZ, buffer, 8),
         service_and_wide);
    STUB(0,
         (unsigned long) RegCreateKeyExW(HKEY_CURRENT_USER, key_name, 0, 0, 0, KEY_ALL_ACCESS, 0,
                                         &handle_out, &length_out),
         service_and_wide);
    STUB(0,
         (unsigned long) RegQueryValueExW(HKEY_CURRENT_USER, value_name, 0, &handle_out, buffer,
                                          &length_out),
         service_and_wide);
    if (service_and_wide) {
        checks |= APP_ADVSTUBS_SERVICE_AND_WIDE;
    }
    if (errors_right) {
        checks |= APP_ADVSTUBS_ERRORS;
    }
    if (written_nothing) {
        checks |= APP_ADVSTUBS_UNWRITTEN;
    }
    if (stack_balanced) {
        checks |= APP_ADVSTUBS_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
