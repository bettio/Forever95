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
 * The four menu calls Q96RISK never reached, each in a child of its own.
 * Q96RISK (run 11) stopped in its eighth child: a 32 KB MENUEX template
 * stopped the whole machine, so its children 10 to 13 never ran. Q82RISK (run
 * 9) meant to run two of them but wrote each child's number in decimal and
 * read it back in hexadecimal, so its children 10 and 11 ran the default case
 * and their lines say nothing. This program carries those four cases alone and
 * none of the templates:
 *
 *   tnull    InsertMenuItemA with MIIM_TYPE | MIIM_ID, fType MFT_STRING and
 *            dwTypeData NULL, then what the menu holds: its count (run 9
 *            read -1 here, from the default case), each item's id, the first
 *            item's text, the new item's state, and an item appended after;
 *   tset     SetMenuItemInfoA giving an item MFT_STRING with no text, then
 *            its text, state and what GetMenuItemInfoA reads back;
 *   big      GetMenuItemInfoA with cbSize 0x1000, every field asked for and a
 *            buffer of 40 characters, the structure at the start of 8 KB of
 *            0xCD: the answer, what it wrote into the structure and how far
 *            past it (run 9 read cch 0xFF here, from the default case);
 *   bignull  the same with no buffer and cch 0.
 *
 * Each child (this program with /q100kid N, N written and read in hex, so
 * the number means the same on both sides) writes what it found into a
 * mapping all of them open by name, slot 1 as it starts and slot 0 as it
 * ends, and exits with the same mark; a child that faults leaves its slots
 * half written and its fault as its exit code. Every child ends itself after
 * 4 s, whatever call it is in, and is ended after 5 s. Only this process
 * writes lines.
 *
 * The program runs alone on a throwaway copy of the guest (RUN12R): if a
 * child hangs inside 16-bit USER as Q96RISK's did, nothing else is lost.
 *
 * Lines: bind (the calls taken by name), kmap (the mapping), kid (a child's
 * exit code, whether it was ended, its seconds, its start and end marks),
 * then the case's own: tnull/tnull2, tset, big/big2/big3.
 */

#include "PROBEPX.H"
#include "PROBEIN.H"
#include "W95X.H"

#define Q100_RISK_ID "Q100RISK"
#define Q100_KID_WORD "/q100kid"

#define Q100_SENTINEL 0x6464
#define Q100_FILL 0xCDCDCDCDUL
#define Q100_MIIM_ALL 0x3F

/* Past this, a child is not started and a "late" line says so: TSTRUN ends an entry at 60 s. */
#define Q100_LATE_MS 30000

#define Q100_MAP_NAME "W95T_Q100RISK"
#define Q100_MAP_SLOTS 32
#define Q100_KID_MARK 0x64000000UL
#define Q100_KID_GUARD_CODE 0x64DE0000UL
#define Q100_KID_WAIT_MS 5000
#define Q100_KID_LIFE_MS 4000

#define Q100_KID_TNULL 1
#define Q100_KID_TSET 2
#define Q100_KID_BIG 3
#define Q100_KID_BIGNULL 4
#define Q100_KIDS 4

static const char *const q100_kid_names[Q100_KIDS + 1] = {"-", "tnull", "tset", "big", "bignull"};

typedef BOOL(WINAPI *Q100InfoGet)(HMENU menu, UINT item, BOOL by_position, MENUITEMINFOA *info);
typedef BOOL(WINAPI *Q100InfoSet)(HMENU menu, UINT item, BOOL by_position,
                                  const MENUITEMINFOA *info);

/* ---- the calls taken by name, as Q96MENU2 takes them ---------------------------------- */

typedef struct Q100Bind
{
    const char *name;
    FARPROC proc;
} Q100Bind;

#define Q100_B_GETINFO 0
#define Q100_B_SETINFO 1
#define Q100_B_INSERT 2
#define Q100_BINDS 3

static Q100Bind q100_binds[Q100_BINDS] = {
    {"GetMenuItemInfoA", NULL},
    {"SetMenuItemInfoA", NULL},
    {"InsertMenuItemA", NULL},
};

#define q100_getinfo ((Q100InfoGet) q100_binds[Q100_B_GETINFO].proc)
#define q100_setinfo ((Q100InfoSet) q100_binds[Q100_B_SETINFO].proc)
#define q100_insert ((Q100InfoSet) q100_binds[Q100_B_INSERT].proc)

static DWORD q100_started;
static DWORD *q100_kid_slots;
static DWORD q100_kid_role;
static DWORD *q100_risk_slots;

/* ---- small helpers ------------------------------------------------------------------- */

static void q100_arm(void)
{
    SetLastError(Q100_SENTINEL);
}

static void q100_err(const char *key, DWORD error)
{
    if (error == Q100_SENTINEL) {
        probe_str(key, "kept");
    } else {
        probe_u32(key, error);
    }
}

static int q100_too_late(const char *what)
{
    if (GetTickCount() - q100_started < Q100_LATE_MS) {
        return 0;
    }
    probe_start("late");
    probe_str("skipped", what);
    probe_end();
    return 1;
}

static DWORD q100_cat(char *text, DWORD length, DWORD cap, const char *more)
{
    DWORD index;

    for (index = 0; more[index] != '\0' && length + 1 < cap; index++) {
        text[length] = more[index];
        length++;
    }
    text[length] = '\0';
    return length;
}

/* Upper-case hex without leading zeros, as probe_argument_hex() reads it back. */
static DWORD q100_cat_hex(char *text, DWORD length, DWORD cap, DWORD value)
{
    static const char table[] = "0123456789ABCDEF";
    char digits[8];
    DWORD count = 0;

    do {
        digits[count] = table[value & 0xF];
        value >>= 4;
        count++;
    } while (value != 0 && count < 8);
    while (count > 0 && length + 1 < cap) {
        count--;
        text[length] = digits[count];
        length++;
    }
    text[length] = '\0';
    return length;
}

static void q100_bind(int quiet)
{
    HMODULE user = GetModuleHandleA("USER32.DLL");
    DWORD index;
    DWORD found = 0;

    for (index = 0; index < Q100_BINDS; index++) {
        q100_binds[index].proc =
            user != NULL ? GetProcAddress(user, q100_binds[index].name) : NULL;
        if (q100_binds[index].proc != NULL) {
            found++;
        }
    }
    if (quiet) {
        return;
    }
    probe_start("bind");
    probe_u32("n", found);
    probe_u32("miss", Q100_BINDS - found);
    probe_end();
    for (index = 0; index < Q100_BINDS; index++) {
        if (q100_binds[index].proc == NULL) {
            probe_start("bind");
            probe_str("missing", q100_binds[index].name);
            probe_end();
        }
    }
}

/* ---- the children ------------------------------------------------------------------------ */

static void q100_kid_put(DWORD slot, DWORD value)
{
    if (q100_kid_slots != NULL && slot < Q100_MAP_SLOTS) {
        q100_kid_slots[slot] = value;
    }
}

/* Every child ends itself, whatever call it is stuck in. */
static DWORD WINAPI q100_kid_guard(LPVOID parameter)
{
    (void) parameter;
    Sleep(Q100_KID_LIFE_MS);
    ExitProcess(Q100_KID_GUARD_CODE | q100_kid_role);
    return 0;
}

/*
 * InsertMenuItemA of a MFT_STRING item with no text, then what the menu
 * still is (82R:22-23, never measured: the default case's answer).
 */
static void q100_kid_textnull(void)
{
    static char text[64];
    HMENU menu = CreatePopupMenu();
    MENUITEMINFOA info;
    BOOL result = FALSE;
    DWORD error;
    int count;

    AppendMenuA(menu, MF_STRING, 1, "Kid");
    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = MIIM_TYPE | MIIM_ID;
    info.wID = 2;
    info.dwTypeData = NULL;
    q100_arm();
    if (q100_insert != NULL) {
        result = q100_insert(menu, 1, TRUE, &info);
    }
    error = GetLastError();
    q100_kid_put(2, (DWORD) result);
    q100_kid_put(3, error);
    q100_kid_put(4, (DWORD) GetMenuItemCount(menu));
    q100_kid_put(5, (DWORD) IsMenu(menu));
    q100_kid_put(6, GetMenuItemID(menu, 0));
    q100_kid_put(7, GetMenuItemID(menu, 1));
    probe_zero(text, sizeof(text));
    q100_kid_put(8, (DWORD) GetMenuStringA(menu, 0, text, sizeof(text) - 1, MF_BYPOSITION));
    q100_kid_put(9, GetMenuState(menu, 1, MF_BYPOSITION));
    q100_kid_put(10, (DWORD) AppendMenuA(menu, MF_STRING, 3, "After"));
    count = GetMenuItemCount(menu);
    q100_kid_put(11, (DWORD) count);
    q100_kid_put(12, GetMenuItemID(menu, count - 1));
    q100_kid_put(13, (DWORD) DestroyMenu(menu));
}

/* SetMenuItemInfoA giving an item MFT_STRING with no text, and the item after. */
static void q100_kid_setnull(void)
{
    static char text[64];
    HMENU menu = CreatePopupMenu();
    MENUITEMINFOA info;
    BOOL result = FALSE;
    DWORD error;

    AppendMenuA(menu, MF_STRING, 1, "Kid");
    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = MIIM_TYPE;
    info.dwTypeData = NULL;
    q100_arm();
    if (q100_setinfo != NULL) {
        result = q100_setinfo(menu, 0, TRUE, &info);
    }
    error = GetLastError();
    q100_kid_put(2, (DWORD) result);
    q100_kid_put(3, error);
    q100_kid_put(4, (DWORD) GetMenuItemCount(menu));
    probe_zero(text, sizeof(text));
    q100_kid_put(5, (DWORD) GetMenuStringA(menu, 0, text, sizeof(text) - 1, MF_BYPOSITION));
    q100_kid_put(6, GetMenuState(menu, 0, MF_BYPOSITION));
    probe_zero(&info, sizeof(info));
    info.cbSize = sizeof(info);
    info.fMask = MIIM_TYPE;
    info.dwTypeData = NULL;
    info.cch = 0;
    info.fType = Q100_FILL;
    if (q100_getinfo != NULL && q100_getinfo(menu, 0, TRUE, &info)) {
        q100_kid_put(7, info.cch);
        q100_kid_put(8, info.fType);
    } else {
        q100_kid_put(7, 0xFFFFFFFFUL);
        q100_kid_put(8, 0xFFFFFFFFUL);
    }
    DestroyMenu(menu);
}

/*
 * GetMenuItemInfoA with cbSize 0x1000, the structure at the start of 8 KB of
 * 0xCD: what it answers, what it wrote into the structure and how far past it
 * (82R:24-25, never measured: the default case's answer). With a buffer and
 * cch 40, or as Q82RISK meant to, with none and cch 0.
 */
static void q100_kid_bigsize(int with_buffer)
{
    static char text[64];
    BYTE *region = (BYTE *) VirtualAlloc(NULL, 8192, MEM_COMMIT, PAGE_READWRITE);
    HMENU menu = CreatePopupMenu();
    MENUITEMINFOA *info;
    BOOL result = FALSE;
    DWORD error;
    DWORD first = 0xFFFFFFFFUL;
    DWORD last = 0xFFFFFFFFUL;
    DWORD changed = 0;
    DWORD index;

    AppendMenuA(menu, MF_STRING, 1, "Kid");
    if (region == NULL) {
        q100_kid_put(2, 0xFFFFFFFEUL);
        return;
    }
    for (index = 0; index < 8192; index++) {
        region[index] = 0xCD;
    }
    for (index = 0; index + 1 < sizeof(text); index++) {
        text[index] = '~';
    }
    text[sizeof(text) - 1] = '\0';
    info = (MENUITEMINFOA *) region;
    info->cbSize = 0x1000;
    info->fMask = Q100_MIIM_ALL;
    info->dwTypeData = with_buffer ? text : NULL;
    info->cch = with_buffer ? 40 : 0;
    q100_arm();
    if (q100_getinfo != NULL) {
        result = q100_getinfo(menu, 0, TRUE, info);
    }
    error = GetLastError();
    q100_kid_put(2, (DWORD) result);
    q100_kid_put(3, error);
    q100_kid_put(4, info->cch);
    q100_kid_put(5, info->fType);
    q100_kid_put(6, info->fState);
    q100_kid_put(7, info->wID);
    q100_kid_put(8, (DWORD) info->hSubMenu);
    q100_kid_put(9, info->dwItemData);
    q100_kid_put(10, info->dwTypeData == text ? 1 : info->dwTypeData == NULL ? 0 : 2);
    for (index = sizeof(MENUITEMINFOA); index < 8192; index++) {
        if (region[index] != 0xCD) {
            if (first == 0xFFFFFFFFUL) {
                first = index;
            }
            last = index;
            changed++;
        }
    }
    q100_kid_put(11, first);
    q100_kid_put(12, last);
    q100_kid_put(13, changed);
    q100_kid_put(14, info->cbSize);
    q100_kid_put(15, info->fMask);
    q100_kid_put(16, (DWORD) lstrlenA(text));
    q100_kid_put(17, (DWORD) info->hbmpChecked);
    q100_kid_put(18, (DWORD) info->hbmpUnchecked);
    DestroyMenu(menu);
}

static void q100_kid(DWORD role)
{
    HANDLE map;
    HANDLE guard;
    DWORD id;

    q100_kid_role = role;
    guard = CreateThread(NULL, 0, q100_kid_guard, NULL, 0, &id);
    if (guard != NULL) {
        CloseHandle(guard);
    }
    map = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096, Q100_MAP_NAME);
    if (map != NULL) {
        q100_kid_slots = (DWORD *) MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0);
    }
    q100_kid_put(1, Q100_KID_MARK | role);
    q100_bind(1);
    if (role == Q100_KID_TNULL) {
        q100_kid_textnull();
    } else if (role == Q100_KID_TSET) {
        q100_kid_setnull();
    } else if (role == Q100_KID_BIG || role == Q100_KID_BIGNULL) {
        q100_kid_bigsize(role == Q100_KID_BIG);
    }
    q100_kid_put(0, Q100_KID_MARK | role);
    ExitProcess(Q100_KID_MARK | role);
}

/* This program again with "/q100kid N", N in hex; its exit code, and whether it was ended. */
static DWORD q100_kid_run(DWORD role, int *ended)
{
    char arguments[24];
    PROCESS_INFORMATION process;
    DWORD length;
    DWORD code = 0;

    *ended = 0;
    length = q100_cat(arguments, 0, sizeof(arguments), Q100_KID_WORD " ");
    q100_cat_hex(arguments, length, sizeof(arguments), role);
    if (!probe_spawn_self(arguments, &process)) {
        return 0;
    }
    if (WaitForSingleObject(process.hProcess, Q100_KID_WAIT_MS) != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 0xDEAD);
        WaitForSingleObject(process.hProcess, 3000);
        *ended = 1;
    }
    GetExitCodeProcess(process.hProcess, &code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return code;
}

static DWORD q100_slot(DWORD index)
{
    return q100_risk_slots != NULL && index < Q100_MAP_SLOTS ? q100_risk_slots[index]
                                                             : 0xFFFFFFFFUL;
}

/* The child's answers, in Q96RISK's lines, so the two programs' traces read alike. */
static void q100_risk_lines(DWORD role)
{
    const char *name = q100_kid_names[role];

    if (role == Q100_KID_TNULL) {
        probe_start("tnull");
        probe_str("f", name);
        probe_u32("r", q100_slot(2));
        q100_err("e", q100_slot(3));
        probe_s32("n", (long) q100_slot(4));
        probe_u32("is", q100_slot(5));
        probe_s32("id0", (long) q100_slot(6));
        probe_s32("id1", (long) q100_slot(7));
        probe_end();
        probe_start("tnull2");
        probe_str("f", name);
        probe_s32("sl", (long) q100_slot(8));
        probe_hex("st1", q100_slot(9));
        probe_u32("ap", q100_slot(10));
        probe_s32("n2", (long) q100_slot(11));
        probe_s32("idl", (long) q100_slot(12));
        probe_u32("dm", q100_slot(13));
        probe_end();
    } else if (role == Q100_KID_TSET) {
        probe_start("tset");
        probe_str("f", name);
        probe_u32("r", q100_slot(2));
        q100_err("e", q100_slot(3));
        probe_s32("n", (long) q100_slot(4));
        probe_s32("sl", (long) q100_slot(5));
        probe_hex("st", q100_slot(6));
        probe_hex("cc", q100_slot(7));
        probe_hex("t", q100_slot(8));
        probe_end();
    } else {
        probe_start("big");
        probe_str("f", name);
        probe_u32("r", q100_slot(2));
        q100_err("e", q100_slot(3));
        probe_hex("cc", q100_slot(4));
        probe_hex("t", q100_slot(5));
        probe_hex("s", q100_slot(6));
        probe_hex("id", q100_slot(7));
        probe_end();
        probe_start("big2");
        probe_str("f", name);
        probe_hex("sub", q100_slot(8));
        probe_hex("d", q100_slot(9));
        probe_hex("ck", q100_slot(17));
        probe_hex("uk", q100_slot(18));
        probe_end();
        probe_start("big3");
        probe_str("f", name);
        probe_u32("tv", q100_slot(10));
        probe_s32("c0", (long) q100_slot(11));
        probe_s32("c1", (long) q100_slot(12));
        probe_u32("nc", q100_slot(13));
        probe_hex("cb", q100_slot(14));
        probe_hex("k", q100_slot(15));
        probe_u32("tl", q100_slot(16));
        probe_end();
    }
}

static void q100_risk(void)
{
    HANDLE map;
    DWORD role;

    probe_phase("kids");
    map = CreateFileMappingA((HANDLE) 0xFFFFFFFF, NULL, PAGE_READWRITE, 0, 4096, Q100_MAP_NAME);
    q100_risk_slots = map != NULL ? (DWORD *) MapViewOfFile(map, FILE_MAP_WRITE, 0, 0, 0) : NULL;
    probe_start("kmap");
    probe_set("v", q100_risk_slots);
    probe_end();
    for (role = 1; role <= Q100_KIDS; role++) {
        DWORD start;
        DWORD code;
        DWORD index;
        int ended;

        if (q100_too_late(q100_kid_names[role])) {
            break;
        }
        for (index = 0; q100_risk_slots != NULL && index < Q100_MAP_SLOTS; index++) {
            q100_risk_slots[index] = 0;
        }
        start = GetTickCount();
        code = q100_kid_run(role, &ended);
        probe_start("kid");
        probe_str("f", q100_kid_names[role]);
        probe_hex("x", code);
        probe_u32("ended", (DWORD) ended);
        probe_u32("s", (GetTickCount() - start + 500) / 1000);
        probe_u32("st", (DWORD) (q100_slot(1) == (Q100_KID_MARK | role)));
        probe_u32("dn", (DWORD) (q100_slot(0) == (Q100_KID_MARK | role)));
        probe_end();
        q100_risk_lines(role);
    }
    if (q100_risk_slots != NULL) {
        UnmapViewOfFile(q100_risk_slots);
    }
    if (map != NULL) {
        CloseHandle(map);
    }
}

void w95t_entry(void)
{
    probe_no_fault_box();
    q100_started = GetTickCount();
    if (probe_has_argument(Q100_KID_WORD)) {
        q100_kid(probe_argument_hex(Q100_KID_WORD));
    }
    probe_begin(Q100_RISK_ID);
    probe_in_init(Q100_RISK_ID);
    probe_env("start");
    probe_in_park();
    q100_bind(0);
    q100_risk();
    probe_phase("end");
    probe_env("end");
    probe_check(probe_in_fired() == 0, "presses");
    probe_finish();
}
