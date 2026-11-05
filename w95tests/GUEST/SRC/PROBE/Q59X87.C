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
 * The x87 state Windows 95 hands a program: the control, status and tag
 * words a 32-bit program finds in the unit where it starts running code of
 * its own. Nothing here computes; every value is read with the no-wait store
 * instructions (FNSTCW, FNSTSW, FNSTENV) and printed in hex.
 *
 *   - entry: the first statements of the program's entry, before any call;
 *     what Q59DLL's DllMain saw at DLL_PROCESS_ATTACH (it is imported
 *     statically, so it ran first) and at the first DLL_THREAD_ATTACH;
 *   - thread: the first statements of a CreateThread thread; then the
 *     creator loads another control word and makes a second thread, to see
 *     whether a creator's control word reaches its new thread, and whether
 *     its own survives the switches while it waits;
 *   - fninit: what FNINIT leaves, the unit's own default.
 *
 * Every line is "state" with at= naming the moment, cw, sw and, where the
 * environment was stored, tw.
 */

#include "PROBE.H"

#define Q59_ID "Q59X87"
#define Q59_WAIT_MS 5000
#define Q59_EXIT 0x59

/* Rounding to nearest, 24-bit precision, only DM, UM and PM masked: every
 * field differs from both 0x027F and 0x037F. */
#define Q59_PARENT_CONTROL 0x0372

#define Q59DLL_CONTROL 0
#define Q59DLL_STATUS 1
#define Q59DLL_TAG 2
#define Q59DLL_ATTACHES 3
#define Q59DLL_THREAD_CONTROL 4
#define Q59DLL_THREAD_STATUS 5
#define Q59DLL_THREADS 6

__declspec(dllimport) DWORD WINAPI Q59DllState(DWORD which);

typedef struct Q59State
{
    WORD control;
    WORD status;
    WORD tag;
} Q59State;

static Q59State q59_workers[2];

/* ---- helpers --------------------------------------------------------------- */

static void q59_print(const char *at, DWORD control, DWORD status, DWORD tag, int has_tag)
{
    probe_start("state");
    probe_str("at", at);
    probe_hex("cw", control);
    probe_hex("sw", status);
    if (has_tag) {
        probe_hex("tw", tag);
    }
    probe_end();
}

static WORD q59_control_now(void)
{
    WORD control;

    __asm {
        fnstcw word ptr control
    }
    return control;
}

static WORD q59_status_now(void)
{
    WORD status;

    __asm {
        fnstsw word ptr status
    }
    return status;
}

static void q59_load_control(WORD control)
{
    /* FNCLEX first: a control word that unmasks exceptions must not meet a
     * pending one left in the status word. */
    __asm {
        fnclex
        fldcw word ptr control
    }
}

/* ---- thread ---------------------------------------------------------------- */

static DWORD WINAPI q59_worker(LPVOID parameter)
{
    WORD control;
    WORD status;
    DWORD environment[7];

    __asm {
        fnstcw word ptr control
        fnstsw word ptr status
        fnstenv environment
        fldcw word ptr control
    }
    q59_workers[(DWORD) parameter & 1].control = control;
    q59_workers[(DWORD) parameter & 1].status = status;
    q59_workers[(DWORD) parameter & 1].tag = (WORD) (environment[2] & 0xFFFF);
    return Q59_EXIT;
}

static void q59_run_worker(DWORD index, const char *at)
{
    HANDLE thread;
    DWORD id = 0;
    DWORD waited = 0xFFFFFFFF;
    DWORD code = 0;

    thread = CreateThread(NULL, 0, q59_worker, (LPVOID) index, 0, &id);
    probe_check(thread != NULL, "create");
    if (thread == NULL) {
        return;
    }
    waited = WaitForSingleObject(thread, Q59_WAIT_MS);
    probe_check(waited == WAIT_OBJECT_0, "wait");
    GetExitCodeThread(thread, &code);
    probe_check(code == Q59_EXIT, "exit_code");
    CloseHandle(thread);
    if (waited == WAIT_OBJECT_0) {
        q59_print(at, q59_workers[index].control, q59_workers[index].status,
                  q59_workers[index].tag, 1);
    }
}

static void q59_threads(WORD entry_control)
{
    WORD set;
    WORD after;

    probe_phase("thread");
    q59_print("main", q59_control_now(), q59_status_now(), 0, 0);
    q59_run_worker(0, "thread1");

    q59_load_control(Q59_PARENT_CONTROL);
    set = q59_control_now();
    q59_run_worker(1, "thread2");
    after = q59_control_now();
    q59_load_control(entry_control);

    probe_start("parent");
    probe_hex("set", set);
    probe_hex("after", after);
    probe_hex("back", q59_control_now());
    probe_end();
    probe_check(set == Q59_PARENT_CONTROL, "parent_set");

    q59_print("dllthread", Q59DllState(Q59DLL_THREAD_CONTROL), Q59DllState(Q59DLL_THREAD_STATUS), 0,
              0);
    probe_start("dllthread");
    probe_u32("n", Q59DllState(Q59DLL_THREADS));
    probe_end();
}

/* ---- fninit ---------------------------------------------------------------- */

static void q59_fninit(WORD entry_control)
{
    WORD control;
    WORD status;
    DWORD environment[7];

    probe_phase("fninit");
    __asm {
        fninit
        fnstcw word ptr control
        fnstsw word ptr status
        fnstenv environment
        fldcw word ptr control
    }
    q59_load_control(entry_control);
    q59_print("fninit", control, status, environment[2] & 0xFFFF, 1);
    probe_check(control == 0x037F, "fninit_control");
}

/* ---- entry ----------------------------------------------------------------- */

void w95t_entry(void)
{
    WORD control;
    WORD status;
    DWORD environment[7];

    /* Before any call: FNSTENV masks every exception afterwards, so the
     * control word goes back as it was. */
    __asm {
        fnstcw word ptr control
        fnstsw word ptr status
        fnstenv environment
        fldcw word ptr control
    }

    probe_no_fault_box();
    probe_begin(Q59_ID);

    probe_phase("entry");
    q59_print("entry", control, status, environment[2] & 0xFFFF, 1);
    q59_print("dllattach", Q59DllState(Q59DLL_CONTROL), Q59DllState(Q59DLL_STATUS),
              Q59DllState(Q59DLL_TAG), 1);
    probe_start("dllattach");
    probe_u32("n", Q59DllState(Q59DLL_ATTACHES));
    probe_end();
    probe_check(Q59DllState(Q59DLL_ATTACHES) == 1, "attach_once");

    q59_threads(control);
    q59_fninit(control);
    probe_finish();
}
