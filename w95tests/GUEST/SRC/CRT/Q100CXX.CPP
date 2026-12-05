/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C++ built with /GX and /MD, so its exceptions go through MSVCRT20.DLL.
 */

/*
 * C++ exceptions as Visual C++ 2.0 compiles them and Windows 95 dispatches
 * them: _CxxThrowException raises 0xE06D7363, each function's frame is
 * handled by MSVCRT20's __CxxFrameHandler, and the catch runs after
 * RtlUnwind has destroyed the locals in between. One entry, Q100CXX:
 *
 *   - cxx: a throw of an int caught by its type; a derived object caught by
 *     a reference to its base (its virtual call answers the derived kind),
 *     by value (sliced), and by a pointer to the base; a rethrow from a
 *     catch (...) caught outside; locals of two functions destroyed in order
 *     before the catch runs; a new throw from inside a catch. Each line has
 *     the objects made, copied and destroyed, and the order of those events
 *     with the catches' own marks, so the copies the runtime makes show;
 *   - kid: in children of their own (/q100ck N): RaiseException caught by
 *     catch (...) (1) and an access violation caught by it (2), each
 *     writing its own lines; a C++ exception nothing catches (3) and a
 *     RaiseException nothing catches (4), with no standard handles, so that
 *     only how they end, their exit codes, reaches the trace.
 *
 * Only the first thread writes lines; each child ends by itself or is ended
 * after 5 s.
 */

extern "C" {
#include "PROBEPX.H"
}

#define Q100C_ID "Q100CXX"
#define Q100C_KID "/q100ck"
#define Q100C_CODE 0x100D0000UL
#define Q100C_RAISED 0xE0001234UL
#define Q100C_KID_MS 5000UL
#define Q100C_KID_SEH 1
#define Q100C_KID_FAULT 2
#define Q100C_KID_LOOSE_CXX 3
#define Q100C_KID_LOOSE_SEH 4
#define Q100C_ORDER_CAP 32

static DWORD q100c_made;
static DWORD q100c_copied;
static DWORD q100c_gone;
static char q100c_order[Q100C_ORDER_CAP];
static int q100c_order_length;

static void q100c_mark(char letter)
{
    if (q100c_order_length + 1 < Q100C_ORDER_CAP) {
        q100c_order[q100c_order_length++] = letter;
        q100c_order[q100c_order_length] = '\0';
    }
}

static void q100c_reset(void)
{
    q100c_made = 0;
    q100c_copied = 0;
    q100c_gone = 0;
    q100c_order_length = 0;
    q100c_order[0] = '\0';
}

/* An object whose life shows in the order: m made, c copied, d destroyed. */
class Q100CBase
{
public:
    Q100CBase(int value) : held(value)
    {
        q100c_made++;
        q100c_mark('m');
    }
    Q100CBase(const Q100CBase &other) : held(other.held)
    {
        q100c_copied++;
        q100c_mark('c');
    }
    virtual ~Q100CBase()
    {
        q100c_gone++;
        q100c_mark('d');
    }
    virtual int kind() const
    {
        return 1;
    }
    int value() const
    {
        return held;
    }

private:
    int held;
};

class Q100CDerived : public Q100CBase
{
public:
    Q100CDerived(int value) : Q100CBase(value)
    {
    }
    Q100CDerived(const Q100CDerived &other) : Q100CBase(other)
    {
    }
    virtual int kind() const
    {
        return 2;
    }
};

/* A local whose destructor writes its letter: the unwind's order. */
class Q100CGuard
{
public:
    Q100CGuard(char letter) : mark(letter)
    {
    }
    ~Q100CGuard()
    {
        q100c_mark(mark);
    }

private:
    char mark;
};

static void q100c_line(const char *label, int caught, long value, int kind)
{
    probe_start("cx");
    probe_str("c", label);
    probe_u32("caught", (DWORD) caught);
    probe_s32("v", value);
    probe_s32("k", (long) kind);
    probe_u32("m", q100c_made);
    probe_u32("cp", q100c_copied);
    probe_u32("d", q100c_gone);
    probe_str("ord", q100c_order[0] != '\0' ? q100c_order : "-");
    probe_end();
}

/* ---- cxx: throws and catches ------------------------------------------------------------- */

static void q100c_case_int(void)
{
    int caught = 0;
    long value = 0;

    q100c_reset();
    try {
        throw 42;
    } catch (int thrown) {
        caught = 1;
        value = thrown;
    }
    q100c_line("int", caught, value, 0);
}

static void q100c_case_reference(void)
{
    int caught = 0;
    long value = 0;
    int kind = 0;

    q100c_reset();
    try {
        throw Q100CDerived(7);
    } catch (Q100CBase &base) {
        caught = 1;
        value = base.value();
        kind = base.kind();
        q100c_mark('C');
    }
    q100c_line("byref", caught, value, kind);
}

static void q100c_case_value(void)
{
    int caught = 0;
    long value = 0;
    int kind = 0;

    q100c_reset();
    try {
        throw Q100CDerived(8);
    } catch (Q100CBase base) {
        caught = 1;
        value = base.value();
        kind = base.kind();
        q100c_mark('C');
    }
    q100c_line("byval", caught, value, kind);
}

static void q100c_case_pointer(void)
{
    int caught = 0;
    long value = 0;
    int kind = 0;

    q100c_reset();
    {
        Q100CDerived object(5);

        try {
            throw &object;
        } catch (Q100CBase *base) {
            caught = 1;
            value = base->value();
            kind = base->kind();
            q100c_mark('C');
        }
    }
    q100c_line("byptr", caught, value, kind);
}

static void q100c_case_rethrow(void)
{
    int caught = 0;
    long value = 0;
    int kind = 0;

    q100c_reset();
    try {
        try {
            throw Q100CDerived(9);
        } catch (...) {
            q100c_mark('I');
            throw;
        }
    } catch (Q100CDerived &derived) {
        caught = 1;
        value = derived.value();
        kind = derived.kind();
        q100c_mark('O');
    }
    q100c_line("rethrow", caught, value, kind);
}

static void q100c_thrower(void)
{
    Q100CGuard first('1');
    Q100CGuard second('2');

    throw 5;
}

static void q100c_middle(void)
{
    Q100CGuard middle('3');

    q100c_thrower();
}

static void q100c_case_unwind(void)
{
    int caught = 0;
    long value = 0;

    q100c_reset();
    try {
        Q100CGuard outer('0');

        q100c_middle();
    } catch (int thrown) {
        caught = 1;
        value = thrown;
        q100c_mark('C');
    }
    q100c_line("unwind", caught, value, 0);
}

static void q100c_case_nested(void)
{
    int caught = 0;
    long value = 0;

    q100c_reset();
    try {
        try {
            throw Q100CBase(1);
        } catch (Q100CBase &) {
            q100c_mark('A');
            throw Q100CBase(2);
        }
    } catch (Q100CBase &second) {
        caught = 1;
        value = second.value();
        q100c_mark('B');
    }
    q100c_line("nested", caught, value, 0);
}

/* ---- kid: what may end the process ----------------------------------------------------------- */

static void q100c_kid_seh(void)
{
    int caught = 0;

    q100c_reset();
    try {
        Q100CGuard guard('g');

        RaiseException(Q100C_RAISED, 0, 0, NULL);
    } catch (...) {
        caught = 1;
        q100c_mark('C');
    }
    q100c_line("seh", caught, 0, 0);
}

static void q100c_kid_fault(void)
{
    volatile DWORD *reserved =
        (volatile DWORD *) VirtualAlloc(NULL, 4096, MEM_RESERVE, PAGE_READWRITE);
    int caught = 0;

    if (reserved == NULL) {
        ExitProcess(Q100C_CODE | 0xEE);
    }
    q100c_reset();
    try {
        Q100CGuard guard('g');

        *reserved = 1;
    } catch (...) {
        caught = 1;
        q100c_mark('C');
    }
    q100c_line("fault", caught, 0, 0);
}

/* A child writes its own lines (1, 2) or none (3, 4), and never a verdict. */
static void q100c_kid(DWORD role)
{
    probe_begin(Q100C_ID);
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
    if (role == Q100C_KID_SEH) {
        q100c_kid_seh();
    } else if (role == Q100C_KID_FAULT) {
        q100c_kid_fault();
    } else if (role == Q100C_KID_LOOSE_CXX) {
        throw Q100CDerived(3);
    } else if (role == Q100C_KID_LOOSE_SEH) {
        RaiseException(Q100C_RAISED, 0, 0, NULL);
    }
    ExitProcess(Q100C_CODE | role);
}

/* This program again with /q100ck @p role, given the standard handles or none. */
static BOOL q100c_spawn(DWORD role, int handles, PROCESS_INFORMATION *process)
{
    char path[MAX_PATH];
    char command[MAX_PATH + 32];
    STARTUPINFOA startup;
    DWORD length = GetModuleFileNameA(NULL, path, MAX_PATH);

    if (length == 0 || length >= MAX_PATH) {
        return FALSE;
    }
    lstrcpyA(command, "\"");
    lstrcatA(command, path);
    lstrcatA(command, "\" " Q100C_KID " ");
    probe_format_hex(command, (DWORD) lstrlenA(command), role);
    probe_zero(&startup, sizeof(startup));
    probe_zero(process, sizeof(*process));
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    if (handles) {
        startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
        startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    }
    return CreateProcessA(path, command, NULL, NULL, TRUE, 0, NULL, NULL, &startup, process);
}

static void q100c_kid_case(const char *label, DWORD role, int handles)
{
    PROCESS_INFORMATION process;
    DWORD code = 0;
    int killed = 0;
    BOOL spawned = q100c_spawn(role, handles, &process);

    if (spawned) {
        if (WaitForSingleObject(process.hProcess, Q100C_KID_MS) != WAIT_OBJECT_0) {
            TerminateProcess(process.hProcess, 0xDEAD);
            WaitForSingleObject(process.hProcess, 3000);
            killed = 1;
        }
        GetExitCodeProcess(process.hProcess, &code);
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
    probe_start("kid");
    probe_str("c", label);
    probe_u32("spawned", (DWORD) spawned);
    probe_hex("code", code);
    probe_u32("killed", (DWORD) killed);
    probe_end();
}

int main(void)
{
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
    if (probe_has_argument(Q100C_KID)) {
        q100c_kid(probe_argument_hex(Q100C_KID));
    }
    probe_begin(Q100C_ID);
    probe_env("start");
    probe_phase("cxx");
    q100c_case_int();
    q100c_case_reference();
    q100c_case_value();
    q100c_case_pointer();
    q100c_case_rethrow();
    q100c_case_unwind();
    q100c_case_nested();
    probe_phase("kid");
    q100c_kid_case("seh", Q100C_KID_SEH, 1);
    q100c_kid_case("fault", Q100C_KID_FAULT, 1);
    q100c_kid_case("loose_cxx", Q100C_KID_LOOSE_CXX, 0);
    q100c_kid_case("loose_seh", Q100C_KID_LOOSE_SEH, 0);
    probe_env("end");
    probe_finish();
    return 0;
}
