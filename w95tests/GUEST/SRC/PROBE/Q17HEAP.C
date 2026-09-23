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
 * What the process heap, Global* and Local* do, with well-formed arguments
 * only (Q17BAD tries the ill-formed ones, each in a process of its own). The
 * probe records where the heap is and how it is reserved, how far apart
 * consecutive blocks land and what lies in front of each, what HeapSize
 * answers, when freed memory is reused, merged and zeroed, when HeapReAlloc
 * moves a block, and how moveable handles relate to the pointers they lock.
 * It ends with MultiByteToWideChar and SetEnvironmentVariableA, the two names
 * C05ENV imports.
 *
 * Addresses inside the heap are printed as offsets from the heap's handle, so
 * that a different placement changes one line only.
 */

#include "PROBE.H"

#define Q17_SENTINEL 0xDEAD0017UL
#define Q17_FILL 0xAB
#define Q17_REGIONS 6
#define Q17_BIG (2UL * 1024UL * 1024UL)
#define Q17_HUGE 0x7FFFFFF0UL

static HANDLE q17_heap;
static DWORD q17_heap_base;

static DWORD q17_off(const void *pointer)
{
    if (pointer == NULL) {
        return 0xFFFFFFFFUL;
    }
    return (DWORD) pointer - (DWORD) q17_heap;
}

static void q17_arm(void)
{
    SetLastError(Q17_SENTINEL);
}

static void q17_error(void)
{
    probe_hex("err", GetLastError());
}

static int q17_in_heap(const void *pointer)
{
    MEMORY_BASIC_INFORMATION info;

    if (pointer == NULL || VirtualQuery(pointer, &info, sizeof(info)) != sizeof(info)) {
        return 0;
    }
    return (DWORD) info.AllocationBase == q17_heap_base;
}

static int q17_committed(DWORD address)
{
    MEMORY_BASIC_INFORMATION info;

    if (VirtualQuery((const void *) address, &info, sizeof(info)) != sizeof(info)) {
        return 0;
    }
    return info.State == MEM_COMMIT;
}

static void q17_fill(unsigned char *memory, DWORD size, unsigned char value)
{
    DWORD index;

    for (index = 0; index < size; index++) {
        memory[index] = value;
    }
}

static DWORD q17_word(const unsigned char *memory)
{
    return (DWORD) memory[0] | ((DWORD) memory[1] << 8) | ((DWORD) memory[2] << 16) |
           ((DWORD) memory[3] << 24);
}

/* The 16 bytes in front of a block, where a header would be. */
static void q17_peek(const char *tag, const void *pointer)
{
    DWORD address = (DWORD) pointer;

    probe_start(tag);
    probe_hex("off", q17_off(pointer));
    if (pointer != NULL && q17_committed(address - 16) && q17_committed(address - 4)) {
        probe_hex("m16", *(const DWORD *) (address - 16));
        probe_hex("m12", *(const DWORD *) (address - 12));
        probe_hex("m8", *(const DWORD *) (address - 8));
        probe_hex("m4", *(const DWORD *) (address - 4));
    } else {
        probe_str("m", "unreadable");
    }
    probe_end();
}

static void q17_where(void)
{
    MEMORY_BASIC_INFORMATION info;
    const IMAGE_DOS_HEADER *dos;
    const IMAGE_NT_HEADERS *nt;
    DWORD image;
    DWORD address;
    DWORD total = 0;
    int regions = 0;

    q17_heap = GetProcessHeap();
    probe_check(q17_heap != NULL, "process_heap");
    image = (DWORD) GetModuleHandleA(NULL);
    dos = (const IMAGE_DOS_HEADER *) image;
    nt = (const IMAGE_NT_HEADERS *) (image + (DWORD) dos->e_lfanew);

    probe_start("heap");
    probe_hex("h", (DWORD) q17_heap);
    probe_u32("same", GetProcessHeap() == q17_heap);
    probe_hex("image", image);
    probe_end();

    probe_start("pe");
    probe_hex("reserve", nt->OptionalHeader.SizeOfHeapReserve);
    probe_hex("commit", nt->OptionalHeader.SizeOfHeapCommit);
    probe_hex("image_size", nt->OptionalHeader.SizeOfImage);
    probe_hex("stack", nt->OptionalHeader.SizeOfStackReserve);
    probe_end();

    probe_zero(&info, sizeof(info));
    VirtualQuery(q17_heap, &info, sizeof(info));
    q17_heap_base = (DWORD) info.AllocationBase;
    probe_start("heap_query");
    probe_hex("h_minus_base", (DWORD) q17_heap - q17_heap_base);
    probe_hex("base_minus_image", q17_heap_base - image);
    probe_hex("alloc_protect", info.AllocationProtect);
    probe_end();

    address = q17_heap_base;
    while (regions < Q17_REGIONS) {
        probe_zero(&info, sizeof(info));
        if (VirtualQuery((const void *) address, &info, sizeof(info)) != sizeof(info) ||
            (DWORD) info.AllocationBase != q17_heap_base) {
            break;
        }
        probe_start("heap_region");
        probe_hex("at", address - q17_heap_base);
        probe_hex("size", info.RegionSize);
        probe_hex("state", info.State);
        probe_hex("protect", info.Protect);
        probe_hex("type", info.Type);
        probe_end();
        total += info.RegionSize;
        address += info.RegionSize;
        regions++;
    }
    probe_start("heap_reserved");
    probe_hex("total", total);
    probe_u32("regions", (DWORD) regions);
    probe_end();
}

static const DWORD q17_sizes[] = {1, 7, 8, 16, 100, 4096, 0, 3};

static void q17_layout(void)
{
    void *blocks[sizeof(q17_sizes) / sizeof(q17_sizes[0])];
    DWORD previous = 0;
    DWORD index;
    DWORD count = sizeof(q17_sizes) / sizeof(q17_sizes[0]);

    for (index = 0; index < count; index++) {
        q17_arm();
        blocks[index] = HeapAlloc(q17_heap, 0, q17_sizes[index]);
        probe_start("alloc");
        probe_u32("n", q17_sizes[index]);
        probe_hex("off", q17_off(blocks[index]));
        probe_hex("gap", index == 0 ? 0 : (DWORD) blocks[index] - previous);
        probe_u32("align16", (DWORD) blocks[index] & 15);
        q17_error();
        probe_end();
        if (blocks[index] != NULL) {
            q17_arm();
            probe_start("size");
            probe_u32("n", q17_sizes[index]);
            probe_u32("size", HeapSize(q17_heap, 0, blocks[index]));
            q17_error();
            probe_end();
            previous = (DWORD) blocks[index];
        }
    }
    for (index = 0; index < count; index++) {
        q17_peek("header", blocks[index]);
    }
    for (index = 0; index < count; index++) {
        if (blocks[index] != NULL) {
            q17_arm();
            probe_start("free");
            probe_u32("n", q17_sizes[index]);
            probe_u32("r", HeapFree(q17_heap, 0, blocks[index]));
            q17_error();
            probe_end();
        }
    }
    for (index = 0; index < 2; index++) {
        q17_peek("freed_header", blocks[index]);
    }
}

static void q17_reuse(void)
{
    unsigned char *a;
    unsigned char *b;
    unsigned char *c;
    unsigned char *again;
    unsigned char *zeroed;
    unsigned char *merged;

    a = (unsigned char *) HeapAlloc(q17_heap, 0, 64);
    b = (unsigned char *) HeapAlloc(q17_heap, 0, 64);
    c = (unsigned char *) HeapAlloc(q17_heap, 0, 64);
    probe_check(a != NULL && b != NULL && c != NULL, "reuse_blocks");
    if (a == NULL || b == NULL || c == NULL) {
        return;
    }
    q17_fill(a, 64, Q17_FILL);
    q17_fill(b, 64, Q17_FILL);
    probe_start("reuse_abc");
    probe_hex("a", q17_off(a));
    probe_hex("b", q17_off(b));
    probe_hex("c", q17_off(c));
    probe_end();

    HeapFree(q17_heap, 0, b);
    again = (unsigned char *) HeapAlloc(q17_heap, 0, 64);
    probe_start("reuse_same");
    probe_hex("off", q17_off(again));
    probe_u32("is_b", again == b);
    probe_hex("w0", again == NULL ? 0 : q17_word(again));
    probe_hex("w8", again == NULL ? 0 : q17_word(again + 8));
    probe_hex("w60", again == NULL ? 0 : q17_word(again + 60));
    probe_end();
    if (again != NULL) {
        q17_fill(again, 64, Q17_FILL);
        HeapFree(q17_heap, 0, again);
    }

    zeroed = (unsigned char *) HeapAlloc(q17_heap, HEAP_ZERO_MEMORY, 64);
    probe_start("reuse_zero");
    probe_hex("off", q17_off(zeroed));
    probe_hex("w0", zeroed == NULL ? 0 : q17_word(zeroed));
    probe_hex("w60", zeroed == NULL ? 0 : q17_word(zeroed + 60));
    probe_end();
    if (zeroed != NULL) {
        HeapFree(q17_heap, 0, zeroed);
    }

    /* a and b free side by side: is one 128-byte request placed at a? */
    HeapFree(q17_heap, 0, a);
    merged = (unsigned char *) HeapAlloc(q17_heap, 0, 128);
    probe_start("reuse_merge");
    probe_hex("off", q17_off(merged));
    probe_u32("at_a", merged == a);
    probe_end();
    if (merged != NULL) {
        HeapFree(q17_heap, 0, merged);
    }

    /* The smaller request after the merge: the front of the hole, or else? */
    merged = (unsigned char *) HeapAlloc(q17_heap, 0, 16);
    probe_start("reuse_split");
    probe_hex("off", q17_off(merged));
    probe_u32("at_a", merged == a);
    probe_end();
    if (merged != NULL) {
        HeapFree(q17_heap, 0, merged);
    }
    HeapFree(q17_heap, 0, c);
}

static int q17_holds(const unsigned char *memory, DWORD size, unsigned char value)
{
    DWORD index;

    for (index = 0; index < size; index++) {
        if (memory[index] != value) {
            return 0;
        }
    }
    return 1;
}

static void q17_realloc_line(const char *tag, const void *before, const void *after, DWORD size)
{
    probe_start(tag);
    probe_hex("off", q17_off(after));
    probe_u32("moved", after != NULL && after != before);
    probe_u32("size", after == NULL ? 0 : HeapSize(q17_heap, 0, after));
    probe_u32("n", size);
    q17_error();
    probe_end();
}

static void q17_realloc(void)
{
    unsigned char *block;
    unsigned char *next;
    unsigned char *grown;
    unsigned char *result;

    block = (unsigned char *) HeapAlloc(q17_heap, 0, 100);
    next = (unsigned char *) HeapAlloc(q17_heap, 0, 16);
    probe_check(block != NULL && next != NULL, "realloc_blocks");
    if (block == NULL || next == NULL) {
        return;
    }
    q17_fill(block, 100, 0x5C);

    q17_arm();
    result = (unsigned char *) HeapReAlloc(q17_heap, HEAP_REALLOC_IN_PLACE_ONLY, block, 200);
    q17_realloc_line("realloc_blocked_inplace", block, result, 200);

    q17_arm();
    grown = (unsigned char *) HeapReAlloc(q17_heap, HEAP_ZERO_MEMORY, block, 200);
    q17_realloc_line("realloc_blocked", block, grown, 200);
    if (grown == NULL) {
        return;
    }
    probe_start("realloc_content");
    probe_u32("kept", q17_holds(grown, 100, 0x5C));
    probe_u32("zeroed", q17_holds(grown + 100, 100, 0));
    probe_end();
    if (grown != block) {
        q17_peek("realloc_old", block);
    }

    q17_arm();
    result = (unsigned char *) HeapReAlloc(q17_heap, 0, grown, 40);
    q17_realloc_line("realloc_shrink", grown, result, 40);
    if (result != NULL) {
        grown = result;
    }

    /* Nothing after it now but what the shrink left: can it grow back? */
    q17_arm();
    result = (unsigned char *) HeapReAlloc(q17_heap, HEAP_REALLOC_IN_PLACE_ONLY, grown, 180);
    q17_realloc_line("realloc_free_inplace", grown, result, 180);
    if (result != NULL) {
        grown = result;
    }

    q17_arm();
    result = (unsigned char *) HeapReAlloc(q17_heap, 0, grown, 0);
    q17_realloc_line("realloc_zero", grown, result, 0);
    if (result != NULL) {
        grown = result;
    }
    HeapFree(q17_heap, 0, grown);
    HeapFree(q17_heap, 0, next);
}

static void q17_limits(void)
{
    void *big;

    q17_arm();
    big = HeapAlloc(q17_heap, 0, Q17_BIG);
    probe_start("big");
    probe_u32("ok", big != NULL);
    probe_u32("in_heap", q17_in_heap(big));
    probe_u32("size", big == NULL ? 0 : HeapSize(q17_heap, 0, big));
    q17_error();
    probe_end();
    if (big != NULL) {
        q17_peek("big_header", big);
        q17_arm();
        probe_start("big_free");
        probe_u32("r", HeapFree(q17_heap, 0, big));
        q17_error();
        probe_end();
    }

    q17_arm();
    big = HeapAlloc(q17_heap, 0, Q17_HUGE);
    probe_start("huge");
    probe_u32("ok", big != NULL);
    q17_error();
    probe_end();
    if (big != NULL) {
        HeapFree(q17_heap, 0, big);
    }
}

static void q17_global_line(const char *tag, HGLOBAL handle)
{
    probe_start(tag);
    probe_hex("off", q17_off(handle));
    probe_u32("in_heap", q17_in_heap(handle));
    probe_u32("low", (DWORD) handle & 15);
    q17_error();
    probe_end();
}

static void q17_flags_line(const char *tag, HGLOBAL handle, DWORD result)
{
    probe_start(tag);
    probe_hex("r", result);
    probe_hex("flags", GlobalFlags(handle));
    probe_end();
}

static void q17_global_fixed(void)
{
    HGLOBAL fixed;
    void *pointer;
    HGLOBAL after;
    HGLOBAL grown;

    q17_arm();
    fixed = GlobalAlloc(GMEM_FIXED, 128);
    q17_global_line("gfixed", fixed);
    if (fixed == NULL) {
        return;
    }
    q17_peek("gfixed_header", fixed);
    pointer = GlobalLock(fixed);
    probe_start("gfixed_lock");
    probe_u32("same", pointer == (void *) fixed);
    probe_u32("size", GlobalSize(fixed));
    probe_u32("heap_size", HeapSize(q17_heap, 0, fixed));
    probe_u32("handle_same", GlobalHandle(pointer) == fixed);
    probe_hex("flags", GlobalFlags(fixed));
    probe_end();
    q17_arm();
    q17_flags_line("gfixed_unlock", fixed, GlobalUnlock(fixed));

    after = GlobalAlloc(GMEM_FIXED, 16);
    q17_arm();
    grown = GlobalReAlloc(fixed, 4096, 0);
    probe_start("gfixed_realloc");
    probe_hex("off", q17_off(grown));
    probe_u32("same", grown == fixed);
    probe_u32("size", grown == NULL ? 0 : GlobalSize(grown));
    q17_error();
    probe_end();
    if (grown != NULL) {
        fixed = grown;
    }
    q17_arm();
    grown = GlobalReAlloc(fixed, 4096, GMEM_MOVEABLE);
    probe_start("gfixed_realloc_moveable");
    probe_hex("off", q17_off(grown));
    probe_u32("same", grown == fixed);
    probe_u32("size", grown == NULL ? 0 : GlobalSize(grown));
    probe_u32("low", (DWORD) grown & 15);
    q17_error();
    probe_end();
    if (grown != NULL) {
        fixed = grown;
    }
    q17_arm();
    probe_start("gfixed_free");
    probe_hex("r", (DWORD) GlobalFree(fixed));
    q17_error();
    probe_end();
    if (after != NULL) {
        GlobalFree(after);
    }
}

static void q17_global_moveable(void)
{
    HGLOBAL moveable;
    HGLOBAL grown;
    HGLOBAL empty;
    unsigned char *pointer;
    unsigned char *second;
    HGLOBAL after;

    q17_arm();
    moveable = GlobalAlloc(GMEM_MOVEABLE, 128);
    q17_global_line("gmove", moveable);
    if (moveable == NULL) {
        return;
    }
    probe_start("gmove_flags");
    probe_hex("flags", GlobalFlags(moveable));
    probe_u32("size", GlobalSize(moveable));
    probe_end();
    if (q17_committed((DWORD) moveable) && q17_committed((DWORD) moveable + 7)) {
        probe_start("gmove_entry");
        probe_hex("w0", ((const DWORD *) moveable)[0]);
        probe_hex("w4", ((const DWORD *) moveable)[1]);
        probe_end();
    }

    q17_arm();
    pointer = (unsigned char *) GlobalLock(moveable);
    probe_start("gmove_lock");
    probe_hex("off", q17_off(pointer));
    probe_hex("delta", (DWORD) pointer - (DWORD) moveable);
    probe_hex("flags", GlobalFlags(moveable));
    probe_u32("handle_same", GlobalHandle(pointer) == moveable);
    probe_u32("heap_size", pointer == NULL ? 0 : HeapSize(q17_heap, 0, pointer));
    q17_error();
    probe_end();
    if (pointer == NULL) {
        return;
    }
    if (q17_committed((DWORD) moveable) && q17_committed((DWORD) moveable + 7)) {
        probe_start("gmove_entry_locked");
        probe_hex("w0_minus_ptr", ((const DWORD *) moveable)[0] - (DWORD) pointer);
        probe_hex("w4", ((const DWORD *) moveable)[1]);
        probe_end();
    }
    q17_peek("gmove_header", pointer);
    q17_fill(pointer, 128, 0x3C);
    second = (unsigned char *) GlobalLock(moveable);
    probe_start("gmove_lock2");
    probe_u32("same", second == pointer);
    probe_hex("flags", GlobalFlags(moveable));
    probe_end();
    q17_arm();
    q17_flags_line("gmove_unlock1", moveable, GlobalUnlock(moveable));
    q17_arm();
    q17_flags_line("gmove_unlock2", moveable, GlobalUnlock(moveable));
    q17_arm();
    probe_start("gmove_unlock3");
    probe_hex("r", GlobalUnlock(moveable));
    q17_error();
    probe_hex("flags", GlobalFlags(moveable));
    probe_end();

    /* Unlocked, with a block after it: does it move, and does the handle? */
    after = GlobalAlloc(GMEM_FIXED, 16);
    q17_arm();
    grown = GlobalReAlloc(moveable, 4096, GMEM_ZEROINIT);
    probe_start("gmove_realloc");
    probe_u32("same_handle", grown == moveable);
    probe_u32("size", grown == NULL ? 0 : GlobalSize(grown));
    q17_error();
    probe_end();
    if (grown != NULL) {
        moveable = grown;
        second = (unsigned char *) GlobalLock(moveable);
        probe_start("gmove_realloc_lock");
        probe_u32("moved", second != pointer);
        probe_u32("kept", second != NULL && q17_holds(second, 128, 0x3C));
        probe_u32("zeroed", second != NULL && q17_holds(second + 128, 4096 - 128, 0));
        probe_end();
        pointer = second;
    } else {
        pointer = (unsigned char *) GlobalLock(moveable);
    }

    /* Locked: may it still move? */
    q17_arm();
    grown = GlobalReAlloc(moveable, 16384, 0);
    probe_start("gmove_realloc_locked");
    probe_u32("same_handle", grown == moveable);
    probe_u32("size", grown == NULL ? 0 : GlobalSize(grown));
    probe_u32("moved", grown != NULL && GlobalLock(grown) != pointer);
    q17_error();
    probe_end();
    if (grown != NULL) {
        moveable = grown;
        GlobalUnlock(moveable);
    }

    q17_arm();
    probe_start("gmove_free_locked");
    probe_hex("flags", GlobalFlags(moveable));
    probe_hex("r", (DWORD) GlobalFree(moveable));
    q17_error();
    probe_end();
    if (after != NULL) {
        GlobalFree(after);
    }

    q17_arm();
    empty = GlobalAlloc(GMEM_MOVEABLE, 0);
    probe_start("gmove_empty");
    probe_u32("ok", empty != NULL);
    probe_u32("low", (DWORD) empty & 15);
    probe_hex("flags", empty == NULL ? 0 : GlobalFlags(empty));
    probe_u32("size", empty == NULL ? 0 : GlobalSize(empty));
    probe_set("lock", empty == NULL ? NULL : GlobalLock(empty));
    q17_error();
    probe_end();
    if (empty != NULL) {
        GlobalFree(empty);
    }
}

static void q17_global_misc(void)
{
    HGLOBAL block;
    unsigned char *pointer;

    block = GlobalAlloc(GMEM_FIXED, 256);
    if (block != NULL) {
        q17_fill((unsigned char *) block, 256, Q17_FILL);
        GlobalFree(block);
    }
    block = GlobalAlloc(GMEM_FIXED, 256);
    probe_start("gzero_without");
    probe_u32("ok", block != NULL);
    probe_hex("w0", block == NULL ? 0 : q17_word((const unsigned char *) block + 8));
    probe_end();
    if (block != NULL) {
        q17_fill((unsigned char *) block, 256, Q17_FILL);
        GlobalFree(block);
    }
    block = GlobalAlloc(GMEM_FIXED | GMEM_ZEROINIT, 256);
    pointer = (unsigned char *) block;
    probe_start("gzero_with");
    probe_u32("zeroed", pointer != NULL && q17_holds(pointer, 256, 0));
    probe_end();
    if (block != NULL) {
        GlobalFree(block);
    }
    block = GlobalAlloc(GMEM_FIXED, 0);
    probe_start("gfixed_empty");
    probe_hex("off", q17_off(block));
    probe_u32("size", block == NULL ? 0 : GlobalSize(block));
    probe_end();
    if (block != NULL) {
        GlobalFree(block);
    }

    q17_arm();
    probe_start("gcompact");
    probe_hex("zero", GlobalCompact(0));
    probe_hex("all", GlobalCompact(0xFFFFFFFFUL));
    q17_error();
    probe_end();

    q17_arm();
    block = GlobalAlloc(GMEM_FIXED, Q17_HUGE);
    probe_start("ghuge");
    probe_u32("ok", block != NULL);
    q17_error();
    probe_end();
    if (block != NULL) {
        GlobalFree(block);
    }

    q17_arm();
    block = GlobalAlloc(0x8000, 16);
    probe_start("gbadflag");
    probe_u32("ok", block != NULL);
    q17_error();
    probe_end();
    if (block != NULL) {
        GlobalFree(block);
    }
}

static void q17_local(void)
{
    HLOCAL fixed;
    HLOCAL moveable;
    HLOCAL grown;
    void *pointer;
    void *global;

    global = GlobalAlloc(GMEM_FIXED, 64);
    q17_arm();
    fixed = LocalAlloc(LMEM_FIXED, 64);
    q17_global_line("lfixed", fixed);
    probe_start("lfixed_rel");
    probe_hex("minus_global", (DWORD) fixed - (DWORD) global);
    probe_u32("gsize", fixed == NULL ? 0 : GlobalSize(fixed));
    probe_u32("lsize", fixed == NULL ? 0 : LocalSize(fixed));
    probe_u32("heap_size", fixed == NULL ? 0 : HeapSize(q17_heap, 0, fixed));
    probe_end();

    q17_arm();
    moveable = LocalAlloc(LMEM_MOVEABLE, 64);
    q17_global_line("lmove", moveable);
    pointer = moveable == NULL ? NULL : LocalLock(moveable);
    probe_start("lmove_lock");
    probe_hex("delta", (DWORD) pointer - (DWORD) moveable);
    probe_hex("lflags", moveable == NULL ? 0 : LocalFlags(moveable));
    probe_hex("gflags", moveable == NULL ? 0 : GlobalFlags(moveable));
    probe_u32("glock_same", moveable != NULL && GlobalLock(moveable) == pointer);
    probe_hex("lflags2", moveable == NULL ? 0 : LocalFlags(moveable));
    probe_end();
    if (moveable != NULL) {
        GlobalUnlock(moveable);
        LocalUnlock(moveable);
    }

    q17_arm();
    grown = fixed == NULL ? NULL : LocalReAlloc(fixed, 1024, LMEM_MOVEABLE);
    probe_start("lrealloc");
    probe_u32("same", grown == fixed);
    probe_u32("size", grown == NULL ? 0 : LocalSize(grown));
    q17_error();
    probe_end();
    if (grown != NULL) {
        fixed = grown;
    }

    q17_arm();
    probe_start("lfree");
    probe_hex("fixed", (DWORD) LocalFree(fixed));
    probe_hex("moveable_by_global", (DWORD) GlobalFree(moveable));
    probe_hex("global_by_local", (DWORD) LocalFree(global));
    q17_error();
    probe_end();
}

static const unsigned char q17_bytes[] = {0x41, 0xE9, 0x82, 0x80, 0x81, 0x9F, 0xFF};

static void q17_mb_line(const char *tag, UINT code_page)
{
    WCHAR wide[8];
    int result;
    DWORD index;
    static const char *const keys[] = {"w0", "w1", "w2", "w3", "w4", "w5", "w6"};

    probe_zero(wide, sizeof(wide));
    q17_arm();
    result = MultiByteToWideChar(code_page, 0, (LPCSTR) q17_bytes, sizeof(q17_bytes), wide, 8);
    probe_start(tag);
    probe_s32("r", result);
    for (index = 0; index < sizeof(q17_bytes); index++) {
        probe_hex(keys[index], wide[index]);
    }
    probe_end();
}

static void q17_multibyte(void)
{
    WCHAR wide[8];
    int result;

    probe_start("codepages");
    probe_u32("acp", GetACP());
    probe_u32("oemcp", GetOEMCP());
    probe_end();
    q17_mb_line("mb_1252", 1252);
    q17_mb_line("mb_437", 437);
    q17_mb_line("mb_acp", CP_ACP);
    q17_mb_line("mb_oem", CP_OEMCP);

    q17_arm();
    result = MultiByteToWideChar(CP_ACP, 0, "abc", -1, NULL, 0);
    probe_start("mb_query_nul");
    probe_s32("r", result);
    q17_error();
    probe_end();
    q17_arm();
    result = MultiByteToWideChar(CP_ACP, 0, "abc", 3, NULL, 0);
    probe_start("mb_query_len");
    probe_s32("r", result);
    q17_error();
    probe_end();
    probe_zero(wide, sizeof(wide));
    q17_arm();
    result = MultiByteToWideChar(CP_ACP, 0, "abc", -1, wide, 8);
    probe_start("mb_nul");
    probe_s32("r", result);
    probe_hex("w3", wide[3]);
    q17_error();
    probe_end();
    probe_zero(wide, sizeof(wide));
    q17_arm();
    result = MultiByteToWideChar(CP_ACP, 0, "abcdef", -1, wide, 2);
    probe_start("mb_small");
    probe_s32("r", result);
    probe_hex("w0", wide[0]);
    probe_hex("w1", wide[1]);
    probe_hex("w2", wide[2]);
    q17_error();
    probe_end();
    q17_arm();
    result = MultiByteToWideChar(CP_ACP, MB_PRECOMPOSED, "abc", 3, wide, 8);
    probe_start("mb_precomposed");
    probe_s32("r", result);
    q17_error();
    probe_end();
    q17_arm();
    result = MultiByteToWideChar(CP_ACP, 0x80, "abc", 3, wide, 8);
    probe_start("mb_badflag");
    probe_s32("r", result);
    q17_error();
    probe_end();
    q17_arm();
    result = MultiByteToWideChar(1250, 0, "abc", 3, wide, 8);
    probe_start("mb_1250");
    probe_s32("r", result);
    q17_error();
    probe_end();
    q17_arm();
    result = MultiByteToWideChar(CP_ACP, 0, "abc", 0, wide, 8);
    probe_start("mb_empty");
    probe_s32("r", result);
    q17_error();
    probe_end();
}

/* Is "Q17VAR=" at the start of an entry of the block? */
static DWORD q17_block_has(const char *block, const char *entry)
{
    const char *cursor = block;

    while (*cursor != '\0') {
        const char *a = cursor;
        const char *b = entry;

        while (*b != '\0' && *a == *b) {
            a++;
            b++;
        }
        if (*b == '\0') {
            return 1;
        }
        while (*cursor != '\0') {
            cursor++;
        }
        cursor++;
    }
    return 0;
}

static void q17_get(const char *tag, const char *name)
{
    char value[16];
    DWORD result;

    probe_zero(value, sizeof(value));
    q17_arm();
    result = GetEnvironmentVariableA(name, value, sizeof(value));
    probe_start(tag);
    probe_u32("r", result);
    probe_str("v", value);
    q17_error();
    probe_end();
}

static void q17_set(const char *tag, const char *name, const char *value)
{
    BOOL result;

    q17_arm();
    result = SetEnvironmentVariableA(name, value);
    probe_start(tag);
    probe_u32("r", (DWORD) result);
    q17_error();
    probe_end();
}

static void q17_environment(void)
{
    char *before = (char *) GetEnvironmentStrings();
    char *after;

    q17_set("env_set", "Q17VAR", "one");
    q17_get("env_get", "Q17VAR");
    q17_get("env_get_lower", "q17var");
    after = (char *) GetEnvironmentStrings();
    probe_start("env_block");
    probe_u32("same_ptr", after == before);
    probe_u32("old_has", q17_block_has(before, "Q17VAR=one"));
    probe_u32("new_has", q17_block_has(after, "Q17VAR=one"));
    probe_end();
    FreeEnvironmentStringsA(after);

    q17_set("env_overwrite", "Q17VAR", "two");
    q17_get("env_get2", "Q17VAR");
    q17_set("env_set_lower", "q17var", "three");
    q17_get("env_get3", "Q17VAR");
    after = (char *) GetEnvironmentStrings();
    probe_start("env_case");
    probe_u32("upper", q17_block_has(after, "Q17VAR="));
    probe_u32("lower", q17_block_has(after, "q17var="));
    probe_end();
    FreeEnvironmentStringsA(after);

    q17_set("env_empty", "Q17VAR", "");
    q17_get("env_get_empty", "Q17VAR");
    q17_set("env_delete", "Q17VAR", NULL);
    q17_get("env_get_deleted", "Q17VAR");
    q17_set("env_delete_missing", "Q17NONE", NULL);
    q17_set("env_equals", "Q17=X", "v");
    q17_get("env_get_equals", "Q17=X");
    q17_set("env_noname", "", "v");
    FreeEnvironmentStringsA(before);
}

void w95t_entry(void)
{
    probe_begin("Q17HEAP");
    q17_where();
    q17_layout();
    q17_reuse();
    q17_realloc();
    q17_limits();
    q17_global_fixed();
    q17_global_moveable();
    q17_global_misc();
    q17_local();
    q17_multibyte();
    q17_environment();
    probe_finish();
}
