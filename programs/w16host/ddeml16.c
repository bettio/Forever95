/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DDEML, conversations between programs, over USER32's. The handles of an
 * instance, a string, a conversation and of data are 32 bits wide in both, so
 * they cross as they are. USER32 calls a program back through a thunk of its
 * instance's.
 *
 * The bytes of data are USER32's: DdeAccessData shows the program a copy, in a
 * block of its own memory. What it changes there, or adds, goes into a new
 * handle, which from then on stands behind the one the program knows. It does
 * so before any call reads the data, and what is added shows in the block: on
 * Windows 95 a program looks at the data themselves (run.w16_ddetalk).
 */

#include "ddeml.h"
#include "w16_win32.h"

#include "dos_calls.h"

/* cbData's value for pData as a data handle. */
#define IS_DATA_HANDLE 0xFFFFFFFFU
/* The longest name of an atom, which a string's handle is, and its NUL. */
#define NAME_BYTES 256U
/* CONVCONTEXT and CONVINFO as 16-bit code has them. */
#define CONTEXT16_BYTES 16U
#define INFO16_BYTES 58U
#define THUNK_BYTES 10U
/* DdeEnableCallback's question, whether a callback waits; the other commands hold them or let them
 * go. */
#define EC_QUERYWAITING 2U

typedef struct DdeInstance
{
    /* mov ecx, the instance; jmp called. */
    uint8_t thunk[THUNK_BYTES];
    W16Host *host;
    uint32_t callback;
    DWORD id;
    struct DdeInstance *next;
} DdeInstance;

/* A data handle of which more is known than its value. */
typedef struct DdeKept
{
    /* The value the program has, and USER32's handle that stands behind it. */
    HDDEDATA given;
    HDDEDATA stands;
    /* What the program made it with; no instance where it came from the other end. */
    DWORD instance;
    HSZ item;
    UINT format;
    UINT flags;
    /* The copy the program looks at, 0 for none, how often it asked for it, and its bytes. */
    uint16_t block;
    uint16_t looks;
    uint32_t seen;
    struct DdeKept *next;
} DdeKept;

static DdeInstance *instances;
static DdeKept *kept_data;

/* The @p size bytes at @p far, for USER32 to read or write; NULL for none or where they are not. */
static void *at_far(W16Host *host, uint32_t far, uint32_t size, bool write)
{
    return far != 0 && size != 0
               ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, size, write)
               : NULL;
}

static bool read_far(W16Host *host, uint32_t far, void *to, uint32_t size)
{
    return cpu_read(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, to, size);
}

static bool write_far(W16Host *host, uint32_t far, const void *from, uint32_t size)
{
    return cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, from, size);
}

static void copy_bytes(uint8_t *to, const void *from, uint32_t count)
{
    const uint8_t *bytes = from;

    for (uint32_t at = 0; at < count; at++) {
        to[at] = bytes[at];
    }
}

static cpu_next_t answer_bool(GuestRegs *regs, BOOL answer)
{
    w16_set_ax(regs, answer ? 1U : 0U);

    return CpuGoOn;
}

static cpu_next_t answer_long(GuestRegs *regs, uint32_t answer)
{
    w16_set_dx_ax(regs, answer);

    return CpuGoOn;
}

static DdeKept *kept_of(HDDEDATA given)
{
    DdeKept *kept = kept_data;

    while (kept != NULL && kept->given != given) {
        kept = kept->next;
    }

    return kept;
}

static DdeKept *keep(HDDEDATA given)
{
    DdeKept *kept =
        given != 0 ? HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(*kept)) : NULL;

    if (kept != NULL) {
        kept->given = given;
        kept->stands = given;
        kept->next = kept_data;
        kept_data = kept;
    }

    return kept;
}

/* What is known of the handle is over, the copy of its data with it. */
static void forget(W16Host *host, HDDEDATA given)
{
    DdeKept **link = &kept_data;

    while (*link != NULL && (*link)->given != given) {
        link = &(*link)->next;
    }
    if (*link != NULL) {
        DdeKept *kept = *link;

        *link = kept->next;
        if (kept->block != 0) {
            (void) w16_global_free(host->global, kept->block);
        }
        (void) HeapFree(GetProcessHeap(), 0, kept);
    }
}

/*
 * The handle's data, at least @p size bytes of it, with @p count of @p bytes
 * put in at @p offset: in a new handle, for USER32 has no call that writes
 * into one.
 */
static bool put_data(DdeKept *kept, const void *bytes, uint32_t count, uint32_t offset)
{
    uint32_t before = DdeGetData(kept->stands, NULL, 0, 0);
    uint32_t size = offset + count > before ? offset + count : before;
    uint8_t *all = offset + count >= count
                       ? HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size != 0 ? size : 1U)
                       : NULL;
    HDDEDATA made = 0;

    if (all != NULL) {
        (void) DdeGetData(kept->stands, all, before, 0);
        copy_bytes(all + offset, bytes, count);
        made = DdeCreateDataHandle(kept->instance, all, size, 0, kept->item, kept->format,
                                   kept->flags);
        (void) HeapFree(GetProcessHeap(), 0, all);
    }
    if (made != 0) {
        (void) DdeFreeDataHandle(kept->stands);
        kept->stands = made;
    }

    return made != 0;
}

/* Where the program looks at the data; NULL while it does not. */
static void *look_of(W16Host *host, const DdeKept *kept, bool write)
{
    return kept->block != 0
               ? cpu_host_at(host->vm, w16_global_selector(kept->block), 0, kept->seen, write)
               : NULL;
}

/* What the program changed where it looks is the data's, if it made them. */
static void take_look(W16Host *host, DdeKept *kept)
{
    const void *look = kept->instance != 0 ? look_of(host, kept, false) : NULL;

    if (look != NULL) {
        (void) put_data(kept, look, kept->seen, 0);
    }
}

/* The data as they are now, where the program looks at them. */
static void show_data(W16Host *host, DdeKept *kept)
{
    uint32_t size = DdeGetData(kept->stands, NULL, 0, 0);
    void *look;

    if (kept->block != 0 && size > kept->seen) {
        uint16_t grown = w16_global_realloc(host->global, kept->block, size, W16_GMEM_MOVEABLE);

        if (grown != 0) {
            kept->block = grown;
            kept->seen = size;
        }
    }
    look = look_of(host, kept, true);
    if (look != NULL) {
        (void) DdeGetData(kept->stands, look, kept->seen, 0);
    }
}

/* USER32's handle behind the one the program knows. */
static HDDEDATA stands_behind(W16Host *host, HDDEDATA given)
{
    DdeKept *kept = kept_of(given);

    if (kept == NULL) {
        return given;
    }
    take_look(host, kept);

    return kept->stands;
}

/* USER32's handle for data that the program hands over, and with it unless it keeps its own. */
static HDDEDATA hand_over(W16Host *host, HDDEDATA given)
{
    const DdeKept *kept = kept_of(given);
    HDDEDATA stands = stands_behind(host, given);

    if (kept != NULL && (kept->flags & HDATA_APPOWNED) == 0) {
        forget(host, given);
    }

    return stands;
}

/* A 16-bit CONVCONTEXT of @p context, in a block for as long as a callback runs. */
static uint16_t context_block(W16Host *host, const CONVCONTEXT *context)
{
    const uint16_t words[CONTEXT16_BYTES / 2U] = {
        CONTEXT16_BYTES,
        (uint16_t) context->wFlags,
        (uint16_t) context->wCountryID,
        (uint16_t) context->iCodePage,
        (uint16_t) context->dwLangID,
        (uint16_t) (context->dwLangID >> 16),
        (uint16_t) context->dwSecurity,
        (uint16_t) (context->dwSecurity >> 16),
    };
    uint16_t block = w16_global_alloc(host->global, W16_GMEM_MOVEABLE, sizeof(words));

    if (block != 0) {
        (void) cpu_write(host->vm, w16_global_selector(block), 0, words, sizeof(words));
    }

    return block;
}

/*
 * USER32's callback, by way of an instance's thunk: the instance in ECX,
 * nothing in EDX, the callback's own arguments where a fastcall routine has
 * its third and later ones. The data it is given is DDEML's again once the
 * program has returned, and so is what the program answers a request with.
 */
static DWORD __attribute__((fastcall)) called(const DdeInstance *instance, DWORD unused, DWORD type,
                                              DWORD format, HCONV conversation, HSZ first,
                                              HSZ second, HDDEDATA data, DWORD one, DWORD two)
{
    W16Host *host = instance->host;
    bool asks_data = (type & XCLASS_MASK) == XCLASS_DATA;
    GuestRegs regs = {0};
    uint16_t context = 0;

    (void) unused;
    /* Where no window procedure would hear anything either (proc16.c). */
    if (host->live_entries == 0 || host->boxing || host->thrown.on) {
        return 0;
    }
    if ((type == XTYP_CONNECT || type == XTYP_WILDCONNECT) && one != 0) {
        context = context_block(host, (const CONVCONTEXT *) (uintptr_t) one);
        one = context != 0 ? (uint32_t) w16_global_selector(context) << 16 : 0;
    }
    regs.ss = host->vm->stack_ss;
    regs.esp = host->vm->stack_esp;

    const W16Callback callback = w16_callback(host, &regs, instance->callback, 0);
    const uint16_t words[] = {
        (uint16_t) type,           (uint16_t) format,        (uint16_t) (conversation >> 16),
        (uint16_t) conversation,   (uint16_t) (first >> 16), (uint16_t) first,
        (uint16_t) (second >> 16), (uint16_t) second,        (uint16_t) (data >> 16),
        (uint16_t) data,           (uint16_t) (one >> 16),   (uint16_t) one,
        (uint16_t) (two >> 16),    (uint16_t) two,
    };
    DWORD answer = w16_call_back(&callback, words, sizeof(words) / sizeof(words[0]));

    if (context != 0) {
        (void) w16_global_free(host->global, context);
    }
    if (data != 0) {
        forget(host, data);
    }

    return asks_data ? hand_over(host, answer) : answer;
}

static DdeInstance *make_instance(W16Host *host, uint32_t callback)
{
    DdeInstance *made =
        VirtualAlloc(NULL, sizeof(*made), MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);

    if (made != NULL) {
        uint32_t self = (uint32_t) (uintptr_t) made;
        uint32_t jump = (uint32_t) (uintptr_t) called - (self + THUNK_BYTES);

        made->thunk[0] = 0xB9;
        copy_bytes(made->thunk + 1, &self, sizeof(self));
        made->thunk[5] = 0xE9;
        copy_bytes(made->thunk + 6, &jump, sizeof(jump));
        made->host = host;
        made->callback = callback;
    }

    return made;
}

/* DdeInitialize(lpidInst, pfnCallback, afCmd, ulRes). */
cpu_next_t dd16_DdeInitialize(W16Host *host, GuestRegs *regs)
{
    uint32_t id_far = w16_arg32(host, regs, 12);
    DdeInstance *made = NULL;
    DWORD id = 0;
    UINT answer = DMLERR_INVALIDPARAMETER;

    if (read_far(host, id_far, &id, sizeof(id))) {
        /* One that is there already goes on with its callback. */
        made = id == 0 ? make_instance(host, w16_arg32(host, regs, 8)) : NULL;
        answer = id == 0 && made == NULL
                     ? DMLERR_SYS_ERROR
                     : DdeInitializeA(&id, (PFNCALLBACK) (uintptr_t) made, w16_arg32(host, regs, 4),
                                      w16_arg32(host, regs, 0));
    }
    if (made != NULL && answer == DMLERR_NO_ERROR) {
        made->id = id;
        made->next = instances;
        instances = made;
        (void) write_far(host, id_far, &id, sizeof(id));
    } else if (made != NULL) {
        (void) VirtualFree(made, 0, MEM_RELEASE);
    }
    w16_set_ax(regs, (uint16_t) answer);

    return CpuGoOn;
}

/* DdeUninitialize(idInst): the data the program made with it goes too. */
cpu_next_t dd16_DdeUninitialize(W16Host *host, GuestRegs *regs)
{
    DWORD id = w16_arg32(host, regs, 0);
    BOOL over = DdeUninitialize(id);
    DdeInstance **link = &instances;
    DdeKept *kept = kept_data;

    while (over && *link != NULL && (*link)->id != id) {
        link = &(*link)->next;
    }
    if (over && *link != NULL) {
        DdeInstance *gone = *link;

        *link = gone->next;
        (void) VirtualFree(gone, 0, MEM_RELEASE);
    }
    while (over && kept != NULL) {
        DdeKept *next = kept->next;

        if (kept->instance == id) {
            forget(host, kept->given);
        }
        kept = next;
    }

    return answer_bool(regs, over);
}

/* DdeGetLastError(idInst). */
cpu_next_t dd16_DdeGetLastError(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) DdeGetLastError(w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

/* DdeCreateStringHandle(idInst, lpszString, codepage). */
cpu_next_t dd16_DdeCreateStringHandle(W16Host *host, GuestRegs *regs)
{
    const char *name = w16_name_at(host, w16_arg32(host, regs, 2));

    return answer_long(regs, name != NULL ? DdeCreateStringHandleA(w16_arg32(host, regs, 6), name,
                                                                   w16_arg16(host, regs, 0))
                                          : 0);
}

/* DdeFreeStringHandle(idInst, hsz). */
cpu_next_t dd16_DdeFreeStringHandle(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs,
                       DdeFreeStringHandle(w16_arg32(host, regs, 4), w16_arg32(host, regs, 0)));
}

/* DdeKeepStringHandle(idInst, hsz): the string made once more, which is the same handle again. */
cpu_next_t dd16_DdeKeepStringHandle(W16Host *host, GuestRegs *regs)
{
    DWORD id = w16_arg32(host, regs, 4);
    HSZ string = w16_arg32(host, regs, 0);
    char name[NAME_BYTES];

    return answer_bool(regs, DdeQueryStringA(id, string, name, sizeof(name), CP_WINANSI) != 0 &&
                                 DdeCreateStringHandleA(id, name, CP_WINANSI) == string);
}

/* DdeQueryString(idInst, hsz, lpsz, cchMax, codepage). */
cpu_next_t dd16_DdeQueryString(W16Host *host, GuestRegs *regs)
{
    uint32_t room = w16_arg32(host, regs, 2);
    char *text = at_far(host, w16_arg32(host, regs, 6), room, true);

    return answer_long(regs, DdeQueryStringA(w16_arg32(host, regs, 14), w16_arg32(host, regs, 10),
                                             text, room, w16_arg16(host, regs, 0)));
}

/* DdeCmpStringHandles(hsz1, hsz2). */
cpu_next_t dd16_DdeCmpStringHandles(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs,
               (uint16_t) DdeCmpStringHandles(w16_arg32(host, regs, 4), w16_arg32(host, regs, 0)));

    return CpuGoOn;
}

/* DdeNameService(idInst, hsz1, hszRes, afCmd). */
cpu_next_t dd16_DdeNameService(W16Host *host, GuestRegs *regs)
{
    return answer_long(regs, DdeNameService(w16_arg32(host, regs, 10), w16_arg32(host, regs, 6),
                                            w16_arg32(host, regs, 2), w16_arg16(host, regs, 0)));
}

/* DdeConnect(idInst, hszService, hszTopic, pCC): USER32 looks at no context. */
cpu_next_t dd16_DdeConnect(W16Host *host, GuestRegs *regs)
{
    return answer_long(regs, DdeConnect(w16_arg32(host, regs, 12), w16_arg32(host, regs, 8),
                                        w16_arg32(host, regs, 4), NULL));
}

/* DdeDisconnect(hConv). */
cpu_next_t dd16_DdeDisconnect(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, DdeDisconnect(w16_arg32(host, regs, 0)));
}

/* DdeSetUserHandle(hConv, id, hUser). */
cpu_next_t dd16_DdeSetUserHandle(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, DdeSetUserHandle(w16_arg32(host, regs, 8), w16_arg32(host, regs, 4),
                                              w16_arg32(host, regs, 0)));
}

/* DdeAbandonTransaction(idInst, hConv, idTransaction). */
cpu_next_t dd16_DdeAbandonTransaction(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs,
                       DdeAbandonTransaction(w16_arg32(host, regs, 8), w16_arg32(host, regs, 4),
                                             w16_arg32(host, regs, 0)));
}

/*
 * DdeEnableCallback(idInst, hConv, wCmd): whether something is held back, or
 * done. STAND-IN: USER32's DDEML holds nothing back, so a program that asks
 * it to is called all the same.
 */
cpu_next_t dd16_DdeEnableCallback(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, w16_arg16(host, regs, 0) != EC_QUERYWAITING);
}

/* DdePostAdvise(idInst, hszTopic, hszItem). */
cpu_next_t dd16_DdePostAdvise(W16Host *host, GuestRegs *regs)
{
    return answer_bool(regs, DdePostAdvise(w16_arg32(host, regs, 8), w16_arg32(host, regs, 4),
                                           w16_arg32(host, regs, 0)));
}

/* DdeQueryConvInfo(hConv, idTransaction, lpConvInfo): as much as its cb says there is room for. */
cpu_next_t dd16_DdeQueryConvInfo(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    CONVINFO info;
    uint8_t info16[INFO16_BYTES];
    uint32_t room = 0;

    info.cb = sizeof(info);
    w16_set_ax(regs, 0);
    if (!read_far(host, far, &room, sizeof(room)) ||
        DdeQueryConvInfo(w16_arg32(host, regs, 8), w16_arg32(host, regs, 4), &info) == 0) {
        return CpuGoOn;
    }
    room = room < INFO16_BYTES ? room : INFO16_BYTES;

    const uint16_t words[] = {
        (uint16_t) info.wFmt,
        (uint16_t) info.wType,
        (uint16_t) info.wStatus,
        (uint16_t) info.wConvst,
        (uint16_t) info.wLastError,
        (uint16_t) info.hConvList,
        (uint16_t) (info.hConvList >> 16),
        CONTEXT16_BYTES,
        (uint16_t) info.ConvCtxt.wFlags,
        (uint16_t) info.ConvCtxt.wCountryID,
        (uint16_t) info.ConvCtxt.iCodePage,
        (uint16_t) info.ConvCtxt.dwLangID,
        (uint16_t) (info.ConvCtxt.dwLangID >> 16),
        (uint16_t) info.ConvCtxt.dwSecurity,
        (uint16_t) (info.ConvCtxt.dwSecurity >> 16),
    };

    /* Seven doublewords that are the same in both, then the rest as words. */
    info.cb = INFO16_BYTES;
    copy_bytes(info16, &info, INFO16_BYTES - sizeof(words));
    copy_bytes(info16 + INFO16_BYTES - sizeof(words), words, sizeof(words));
    w16_set_ax(regs, write_far(host, far, info16, room) ? (uint16_t) room : 0U);

    return CpuGoOn;
}

/*
 * DdeClientTransaction(lpvData, cbData, hConv, hszItem, uFmt, uType, uTimeout,
 * lpuResult). The result is written where the call has one: after a request it
 * is what it was.
 */
cpu_next_t dd16_DdeClientTransaction(W16Host *host, GuestRegs *regs)
{
    uint32_t result_far = w16_arg32(host, regs, 0);
    uint32_t count = w16_arg32(host, regs, 20);
    uint32_t data = w16_arg32(host, regs, 24);
    const void *bytes = count == IS_DATA_HANDLE ? (const void *) (uintptr_t) hand_over(host, data)
                                                : at_far(host, data, count, false);
    DWORD result = 0;
    bool tells = result_far != 0 && read_far(host, result_far, &result, sizeof(result));
    HDDEDATA answer;

    answer =
        DdeClientTransaction(bytes, count, w16_arg32(host, regs, 16), w16_arg32(host, regs, 12),
                             w16_arg16(host, regs, 10), w16_arg16(host, regs, 8),
                             w16_arg32(host, regs, 4), tells ? &result : NULL);
    if (tells) {
        (void) write_far(host, result_far, &result, sizeof(result));
    }

    return answer_long(regs, answer);
}

/* DdeCreateDataHandle(idInst, lpvSrcBuf, cbInitData, offSrcBuf, hszItem, uFmt, afCmd). */
cpu_next_t dd16_DdeCreateDataHandle(W16Host *host, GuestRegs *regs)
{
    DWORD id = w16_arg32(host, regs, 20);
    uint32_t count = w16_arg32(host, regs, 12);
    HSZ item = w16_arg32(host, regs, 4);
    UINT format = w16_arg16(host, regs, 2);
    UINT flags = w16_arg16(host, regs, 0);
    HDDEDATA made = DdeCreateDataHandle(id, at_far(host, w16_arg32(host, regs, 16), count, false),
                                        count, w16_arg32(host, regs, 8), item, format, flags);
    DdeKept *kept = keep(made);

    if (kept != NULL) {
        kept->instance = id;
        kept->item = item;
        kept->format = format;
        kept->flags = flags;
    }

    return answer_long(regs, made);
}

/* DdeAddData(hData, lpvSrcBuf, cbAddData, offObj): the handle stays the one it was. */
cpu_next_t dd16_DdeAddData(W16Host *host, GuestRegs *regs)
{
    HDDEDATA given = w16_arg32(host, regs, 12);
    uint32_t count = w16_arg32(host, regs, 4);
    const void *bytes = at_far(host, w16_arg32(host, regs, 8), count, false);
    DdeKept *kept = kept_of(given);
    bool added = kept != NULL && kept->instance != 0 && (bytes != NULL || count == 0);

    if (added) {
        take_look(host, kept);
        added = put_data(kept, bytes, count, w16_arg32(host, regs, 0));
        show_data(host, kept);
    }

    return answer_long(regs, added ? given : 0);
}

/* DdeGetData(hData, pDest, cbMax, offSrc). */
cpu_next_t dd16_DdeGetData(W16Host *host, GuestRegs *regs)
{
    uint32_t room = w16_arg32(host, regs, 4);

    return answer_long(regs, DdeGetData(stands_behind(host, w16_arg32(host, regs, 12)),
                                        at_far(host, w16_arg32(host, regs, 8), room, true), room,
                                        w16_arg32(host, regs, 0)));
}

/* DdeAccessData(hData, lpcbData): the data in the program's own memory, until it is left. */
cpu_next_t dd16_DdeAccessData(W16Host *host, GuestRegs *regs)
{
    HDDEDATA given = w16_arg32(host, regs, 4);
    uint32_t size_far = w16_arg32(host, regs, 0);
    uint32_t size = DdeGetData(stands_behind(host, given), NULL, 0, 0);
    DdeKept *kept = kept_of(given);

    if (kept == NULL && size != 0) {
        kept = keep(given);
    }
    if (kept != NULL && kept->block == 0 && size != 0) {
        kept->block = w16_global_alloc(host->global, W16_GMEM_MOVEABLE, size);
        kept->seen = size;
        show_data(host, kept);
    }
    if (kept == NULL || kept->block == 0) {
        return answer_long(regs, 0);
    }
    kept->looks++;
    if (size_far != 0) {
        (void) write_far(host, size_far, &kept->seen, sizeof(kept->seen));
    }

    return answer_long(regs, (uint32_t) w16_global_selector(kept->block) << 16);
}

/* DdeUnaccessData(hData): what the program changed of data that it made is the data's. */
cpu_next_t dd16_DdeUnaccessData(W16Host *host, GuestRegs *regs)
{
    DdeKept *kept = kept_of(w16_arg32(host, regs, 0));

    if (kept == NULL || kept->block == 0) {
        return answer_bool(regs, FALSE);
    }
    take_look(host, kept);
    if (--kept->looks == 0) {
        (void) w16_global_free(host->global, kept->block);
        kept->block = 0;
        if (kept->instance == 0) {
            forget(host, kept->given);
        }
    }

    return answer_bool(regs, TRUE);
}

/* DdeFreeDataHandle(hData). */
cpu_next_t dd16_DdeFreeDataHandle(W16Host *host, GuestRegs *regs)
{
    HDDEDATA given = w16_arg32(host, regs, 0);
    BOOL freed = DdeFreeDataHandle(stands_behind(host, given));

    forget(host, given);

    return answer_bool(regs, freed);
}
