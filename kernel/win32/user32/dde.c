/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 */

#include "user32.h"

#include "atoms.h"
#include "execution_context.h"
#include "global_memory.h"
#include "gui_dde.h"
#include "gui_gateway.h"
#include "libk.h"
#include "phys.h"
#include "process.h"
#include "scheduler.h"
#include "thread.h"
#include "user32_code.h"
#include "user32_internal.h"
#include "user_access.h"

/*
 * The DDEML client (ADR-208), as WinRAR 2.00's installer uses it and Q93DDE
 * measured it: an instance is a hidden DMGClass window on its thread; a
 * conversation a hidden DMGClientClass child of it, which asks the top-level
 * windows with WM_DDE_INITIATE and keeps the first that answers; an execute
 * a GMEM_DDESHARE block posted to the partner and waited for while the
 * thread's own messages are dispatched. String handles are global atoms.
 */

#define APPCMD_CLIENTONLY 0x00000010U
#define CBF_SKIP_DISCONNECTS 0x00200000U

#define XTYP_DISCONNECT 0x80C2U
#define XTYP_EXECUTE 0x4050U
#define XTYP_REQUEST 0x20B0U
#define XTYP_POKE 0x4090U
#define XTYP_ADVSTART 0x1030U
#define XTYP_ADVSTOP 0x8040U
#define XTYP_ADVDATA 0x4010U
#define XTYP_XACT_COMPLETE 0x8080U
/* ADVSTART's own flags: no data with each advise, and an acknowledgement asked for. */
#define XTYPF_NODATA 0x0004U
#define XTYPF_ACKREQ 0x0008U
#define TIMEOUT_ASYNC 0xFFFFFFFFU

/* The flags word of DDEDATA, DDEPOKE and DDEADVISE. */
#define DDE_FACKREQ 0x8000U
#define DDE_FDEFERUPD 0x4000U
#define DDE_FRELEASE 0x2000U
#define DDE_FRESPONSE 0x1000U
/* The flags word and the format before a block's data. */
#define BLOCK_HEADER 4U

#define DMLERR_ADVACKTIMEOUT 0x4000U
#define DMLERR_DATAACKTIMEOUT 0x4002U
#define DMLERR_POKEACKTIMEOUT 0x400BU
#define DMLERR_UNADVACKTIMEOUT 0x4010U

#define WS_POPUP 0x80000000U
#define WS_CHILD 0x40000000U

/* The PIT's period, which a transaction's timeout is counted in. */
#define MILLISECONDS_PER_TICK 10U

/*
 * GMEM_MOVEABLE | GMEM_DDESHARE, rounded as the clipboard's blocks are: 32
 * bytes is what GlobalSize answered for Q93DDE's nine (Q22MEMO likewise).
 */
#define BLOCK_FLAGS (GLOBAL_FLAG_MOVEABLE | 0x2000U)
#define BLOCK_GRANULE 32U
#define BLOCK_MAX 0x10000U
#define COPY_CHUNK 64U

/* The XTYP_ callbacks take eight arguments. */
#define CALLBACK_ARGUMENTS 8U

static GuiDde dde;
static bool dde_ready;

static GuiDde *dde_state(void)
{
    if (!dde_ready) {
        gui_dde_init(&dde);
        dde_ready = true;
    }

    return &dde;
}

static GuiDdeInstance *instance_of(const GuiDdeConversation *conversation)
{
    return &dde_state()->instances[conversation->instance];
}

/* The calling thread's first instance, which an error goes to when no conversation is named. */
static GuiDdeInstance *thread_instance(const GuiCall *call)
{
    GuiDde *state = dde_state();

    for (uint32_t slot = 0; slot < GUI_DDE_INSTANCES; slot++) {
        if (state->instances[slot].used && state->instances[slot].tid == call->context.tid) {
            return &state->instances[slot];
        }
    }

    return NULL;
}

static void set_error(GuiDdeInstance *instance, uint32_t error)
{
    if (instance != NULL) {
        instance->error = error;
    }
}

static void delete_atom(uint16_t atom)
{
    if (atom != 0) {
        (void) atoms_delete(atoms_machine(), ATOMS_GLOBAL, atom);
    }
}

static uint32_t make_window(const GuiCall *call, const char *class_name, uint32_t style,
                            uint32_t parent)
{
    User32Create request = {
        .window_class = gui_class_find(&user32_desktop()->classes, call->context.pid, class_name,
                                       USER32_IMAGE_BASE),
        .style = style,
        .parent = parent,
        .instance = USER32_IMAGE_BASE,
        .name = "",
        .class_name = class_name,
    };

    return request.window_class != NULL ? user32_create_window(call, &request) : 0;
}

static void post(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                 uint32_t lparam)
{
    MSG posted = {hwnd, message, wparam, lparam, 0, {0, 0}};

    (void) user32_post(call, &posted);
}

static void free_block(uint32_t block)
{
    GlobalMemory *global = process_global_memory();

    if (block != 0 && global != NULL) {
        (void) global_free(global, block);
    }
}

/* A conversation gone: its window, the atoms its partner's answer gave, its slot. */
static void drop_conversation(const GuiCall *call, GuiDdeConversation *conversation)
{
    uint32_t client = conversation->client;

    delete_atom(conversation->partner_service);
    delete_atom(conversation->partner_topic);
    free_block(conversation->block);
    free_block(conversation->late_block);
    gui_dde_conversation_free(dde_state(), conversation);
    if (client != 0 && user32_window(client) != NULL) {
        (void) user32_destroy_window(call, client);
    }
}

/* XTYP_DISCONNECT to the instance's callback, unless it asked not to hear of it. */
static void tell_disconnect(const GuiCall *call, GuiDdeInstance *instance, uint32_t handle)
{
    uint32_t arguments[CALLBACK_ARGUMENTS] = {XTYP_DISCONNECT, 0, handle, 0, 0, 0, 0, 0};
    uint32_t result = 0;

    if (instance->callback == 0 || (instance->flags & CBF_SKIP_DISCONNECTS) != 0) {
        return;
    }
    if (!gui_gateway_call_procedure(call, instance->callback, arguments, CALLBACK_ARGUMENTS,
                                    &result)) {
        process_abort("DDE callback depth");
    }
}

/* An XTYP_ callback of the conversation's instance, unless it has none; its answer. */
static uint32_t call_back(const GuiCall *call, GuiDdeConversation *conversation, uint32_t type,
                          uint32_t format, uint32_t item, uint32_t data, uint32_t data1,
                          uint32_t data2)
{
    GuiDdeInstance *instance = instance_of(conversation);
    uint32_t arguments[CALLBACK_ARGUMENTS] = {
        type,
        format,
        gui_dde_conversation_handle(dde_state(), conversation),
        conversation->topic,
        item,
        data,
        data1,
        data2};
    uint32_t result = 0;

    if (instance->callback == 0) {
        return 0;
    }
    if (!gui_gateway_call_procedure(call, instance->callback, arguments, CALLBACK_ARGUMENTS,
                                    &result)) {
        process_abort("DDE callback depth");
    }

    return result;
}

/* A data handle over @p size bytes copied from @p pointer in the caller's memory; 0 when none. */
static uint32_t make_data(const GuiCall *call, uint32_t pointer, uint32_t size)
{
    GlobalMemory *global = process_global_memory();
    uint32_t block = 0;
    uint32_t target = 0;
    bool locked;
    uint8_t chunk[COPY_CHUNK];
    bool copied = true;

    if (global == NULL ||
        global_alloc(global, BLOCK_FLAGS, size != 0 ? size : 1, &block) != GlobalOk) {
        return 0;
    }
    if (size != 0 && (global_lock(global, block, &target) != GlobalOk || target == 0)) {
        (void) global_free(global, block);
        return 0;
    }
    for (uint32_t offset = 0; copied && offset < size; offset += COPY_CHUNK) {
        uint32_t length = size - offset < COPY_CHUNK ? size - offset : COPY_CHUNK;

        copied = process_copy_in(chunk, (const void *) (uintptr_t) (pointer + offset), length) &&
                 process_copy_out((void *) (uintptr_t) (target + offset), chunk, length);
    }
    if (size != 0) {
        (void) global_unlock(global, block, &locked);
    }

    uint32_t handle = copied ? gui_dde_data_new(dde_state(), call->context.pid, block, size) : 0;

    if (handle == 0) {
        (void) global_free(global, block);
    }

    return handle;
}

static void free_data(uint32_t handle)
{
    GuiDdeData *data = gui_dde_data(dde_state(), handle);

    if (data != NULL) {
        free_block(data->block);
        gui_dde_data_free(dde_state(), data);
    }
}

/*
 * An asynchronous transaction answered: XTYP_XACT_COMPLETE with its id and
 * the status, or a request's data and 0 (Q97DDE2 cbd: d1=xid, d2 0x8000 or
 * 0). The data handle is DDEML's, gone when the callback returns. The others
 * get a value above 1 that is no data handle: the probe's DdeGetData on it
 * failed with DMLERR_INVALIDPARAMETER, which its next DdeGetLastError read
 * (Q97DDE2 reinit skip). Its value was not measured; the status above bit 16
 * stands in (PROVISIONAL).
 */
static void complete(const GuiCall *call, GuiDdeConversation *conversation, uint32_t data,
                     uint32_t status)
{
    uint32_t handle = gui_dde_conversation_handle(dde_state(), conversation);
    bool execute = conversation->type == XTYP_EXECUTE;
    uint32_t given = data != 0 ? data : 0x10000U | status;

    conversation->waiting = false;
    conversation->async = false;
    (void) call_back(call, conversation, XTYP_XACT_COMPLETE, execute ? 0 : conversation->format,
                     execute ? 0 : conversation->item, given, conversation->transaction, status);
    if (data != 0 && gui_dde_conversation(dde_state(), handle) != NULL) {
        free_data(data);
    }
}

/*
 * The partner's acknowledgement: the transaction in flight answered, its
 * execute block freed, and a poke's or an advise's when it was refused, as
 * the protocol leaves those to the server once it takes them; or a block
 * whose transaction timed out freed late.
 */
static void acknowledged(const GuiCall *call, GuiDdeConversation *conversation, uint16_t status)
{
    if (!conversation->waiting || conversation->answered) {
        free_block(conversation->late_block);
        conversation->late_block = 0;
        return;
    }
    conversation->answered = true;
    conversation->status = status;
    if (conversation->type == XTYP_EXECUTE || (status & GUI_DDE_FACK) == 0) {
        free_block(conversation->block);
    }
    conversation->block = 0;
    if (conversation->async) {
        complete(call, conversation, 0, status);
    }
}

/*
 * WM_DDE_DATA: the answer to a request in flight when it says it is one
 * (fResponse), else an advise's data for the callback's XTYP_ADVDATA (Q97DDE2
 * advstart). Its bytes become a data handle; its block is freed when it says
 * so (fRelease), and acknowledged when it asks to be.
 */
static void data_came(const GuiCall *call, GuiDdeConversation *conversation, uint32_t lparam)
{
    GlobalMemory *global = process_global_memory();
    uint32_t block = 0;
    uint32_t item = 0;
    uint32_t pointer = 0;
    uint32_t size = 0;
    uint8_t head[BLOCK_HEADER];
    bool locked;

    if (global == NULL || !gui_dde_unpack(dde_state(), GUI_WM_DDE_DATA, lparam, &block, &item) ||
        global_size(global, block, &size) != GlobalOk || size < BLOCK_HEADER ||
        global_lock(global, block, &pointer) != GlobalOk || pointer == 0) {
        return;
    }

    bool read = process_copy_in(head, (const void *) (uintptr_t) pointer, sizeof(head));
    uint32_t flags = (uint32_t) head[0] | ((uint32_t) head[1] << 8);
    uint32_t format = (uint32_t) head[2] | ((uint32_t) head[3] << 8);
    uint32_t data = read ? make_data(call, pointer + BLOCK_HEADER, size - BLOCK_HEADER) : 0;
    uint32_t handle = gui_dde_conversation_handle(dde_state(), conversation);

    (void) global_unlock(global, block, &locked);
    if (!read) {
        return;
    }
    if ((flags & DDE_FRELEASE) != 0) {
        (void) global_free(global, block);
    }

    uint32_t status = GUI_DDE_FACK;

    if ((flags & DDE_FRESPONSE) != 0 && conversation->waiting && !conversation->answered &&
        conversation->type == XTYP_REQUEST) {
        conversation->answered = true;
        conversation->status = GUI_DDE_FACK;
        if (conversation->async) {
            complete(call, conversation, data, 0);
        } else {
            conversation->data = data;
        }
    } else {
        status = call_back(call, conversation, XTYP_ADVDATA, format, item, data, 0, 0);
        free_data(data);
    }
    conversation = gui_dde_conversation(dde_state(), handle);
    if ((flags & DDE_FACKREQ) != 0 && conversation != NULL) {
        post(call, conversation->partner, GUI_WM_DDE_ACK, conversation->client,
             gui_dde_pack(dde_state(), call->context.pid, GUI_WM_DDE_ACK, status & 0xFFFFU, item,
                          false, false));
    }
}

/*
 * The conversation window's procedure. During DdeConnect's walk the first
 * WM_DDE_ACK names the partner, and a later one is ended at once; after it,
 * an acknowledgement answers the execute in flight, or frees one that timed
 * out. The walk's acknowledgement is answered 1, as Windows 95's window
 * answered the server's SendMessageA (Q93DDE s1: acki x=1). A
 * WM_DDE_TERMINATE from the partner is answered and the callback told
 * (Q93DDE ended); one answering ours ends the conversation.
 */
uint32_t user32_dde_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                              uint32_t lparam)
{
    GuiDde *state = dde_state();
    GuiDdeConversation *conversation = gui_dde_conversation_of_window(state, hwnd);

    if (conversation == NULL || (message != GUI_WM_DDE_ACK && message != GUI_WM_DDE_TERMINATE &&
                                 message != GUI_WM_DDE_DATA)) {
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
    if (message == GUI_WM_DDE_ACK && conversation->state == GuiDdeConnecting) {
        if (conversation->partner == 0) {
            conversation->partner = wparam;
            conversation->partner_service = (uint16_t) (lparam & 0xFFFFU);
            conversation->partner_topic = (uint16_t) (lparam >> 16);
        } else {
            delete_atom((uint16_t) (lparam & 0xFFFFU));
            delete_atom((uint16_t) (lparam >> 16));
            post(call, wparam, GUI_WM_DDE_TERMINATE, hwnd, 0);
        }
        return 1;
    }
    if (message == GUI_WM_DDE_ACK) {
        if (wparam == conversation->partner) {
            acknowledged(call, conversation, (uint16_t) (lparam & 0xFFFFU));
        }
        return 0;
    }
    if (message == GUI_WM_DDE_DATA) {
        if (wparam == conversation->partner && conversation->state == GuiDdeConnected) {
            data_came(call, conversation, lparam);
        }
        return 0;
    }
    if (conversation->state == GuiDdeEnded) {
        drop_conversation(call, conversation);
        return 0;
    }

    uint32_t handle = gui_dde_conversation_handle(state, conversation);

    post(call, conversation->partner, GUI_WM_DDE_TERMINATE, hwnd, 0);
    conversation->state = GuiDdeEnded;
    tell_disconnect(call, instance_of(conversation), handle);

    return 0;
}

UINT WINAPI u32_DdeInitializeA(DWORD *pidInst, DWORD pfnCallback, DWORD afCmd, DWORD ulRes)
{
    DWORD given = 0;
    GuiCall call;
    UINT answer = GUI_DMLERR_INVALIDPARAMETER;

    if (pidInst == NULL || ulRes != 0 || !process_copy_in(&given, pidInst, sizeof(given))) {
        return GUI_DMLERR_INVALIDPARAMETER;
    }

    gui_gateway_enter(&call, GuiOpDde);

    GuiDde *state = dde_state();
    GuiDdeInstance *existing = given != 0 ? gui_dde_instance(state, given) : NULL;

    if (existing != NULL) {
        /* Initialized again: its flags change (PROVISIONAL). */
        existing->flags = afCmd;
        answer = GUI_DMLERR_NO_ERROR;
    } else if (given == 0) {
        uint32_t id =
            gui_dde_instance_new(state, call.context.pid, call.context.tid, pfnCallback, afCmd);
        GuiDdeInstance *instance = gui_dde_instance(state, id);
        uint32_t window = instance != NULL ? make_window(&call, USER32_DDE_CLASS, WS_POPUP, 0) : 0;

        instance = gui_dde_instance(state, id);
        if (instance != NULL && window != 0 && process_copy_out(pidInst, &id, sizeof(id))) {
            instance->window = window;
            answer = GUI_DMLERR_NO_ERROR;
        } else if (instance != NULL) {
            gui_dde_instance_free(state, id);
            if (window != 0) {
                (void) user32_destroy_window(&call, window);
            }
            answer = GUI_DMLERR_SYS_ERROR;
        } else {
            answer = GUI_DMLERR_SYS_ERROR;
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * Every conversation goes, its partner told; then the string handles' atoms,
 * as many times as each was made, and the instance's window. A later
 * DdeGetLastError of its id answers DMLERR_INVALIDPARAMETER (Q93DDE uninit).
 */
BOOL WINAPI u32_DdeUninitialize(DWORD idInst)
{
    GuiCall call;
    BOOL answer = FALSE;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDde *state = dde_state();
    GuiDdeInstance *instance = gui_dde_instance(state, idInst);

    if (instance != NULL) {
        uint32_t slot = gui_dde_instance_slot(state, instance);
        uint32_t window = instance->window;

        for (uint32_t index = 0; index < GUI_DDE_CONVERSATIONS; index++) {
            GuiDdeConversation *conversation = &state->conversations[index];

            if (conversation->state == GuiDdeFree || conversation->instance != slot) {
                continue;
            }
            if (conversation->state == GuiDdeConnected && conversation->partner != 0) {
                post(&call, conversation->partner, GUI_WM_DDE_TERMINATE, conversation->client, 0);
            }
            drop_conversation(&call, conversation);
        }
        for (uint32_t index = 0; index < GUI_DDE_STRINGS; index++) {
            while (instance->strings[index].count != 0) {
                instance->strings[index].count--;
                delete_atom(instance->strings[index].atom);
            }
        }
        gui_dde_instance_free(state, idInst);
        if (window != 0 && user32_window(window) != NULL) {
            (void) user32_destroy_window(&call, window);
        }
        answer = TRUE;
    }

    gui_gateway_leave(&call);

    return answer;
}

/* Q93DDE hsz: a global atom, the same for the same text; "" is 0 with no error. */
DWORD WINAPI u32_DdeCreateStringHandleA(DWORD idInst, const char *psz, int iCodePage)
{
    char name[ATOM_NAME_SIZE];
    GuiCall call;
    uint16_t atom = 0;

    (void) iCodePage;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeInstance *instance = gui_dde_instance(dde_state(), idInst);

    if (instance == NULL) {
        atom = 0;
    } else if (psz == NULL || process_user_string(name, sizeof(name), psz) != UserAccessOk) {
        set_error(instance, GUI_DMLERR_INVALIDPARAMETER);
    } else if (name[0] != '\0') {
        atom = atoms_add(atoms_machine(), ATOMS_GLOBAL, name);
        if (atom != 0 && !gui_dde_string_add(instance, atom)) {
            delete_atom(atom);
            atom = 0;
        }
        if (atom == 0) {
            set_error(instance, GUI_DMLERR_SYS_ERROR);
        }
    }

    gui_gateway_leave(&call);

    return atom;
}

/* TRUE while the instance holds the handle, each free one less (Q93DDE unhsz). */
BOOL WINAPI u32_DdeFreeStringHandle(DWORD idInst, DWORD hsz)
{
    GuiCall call;
    BOOL answer = FALSE;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeInstance *instance = gui_dde_instance(dde_state(), idInst);

    if (instance != NULL && hsz <= 0xFFFFU && gui_dde_string_release(instance, (uint16_t) hsz)) {
        delete_atom((uint16_t) hsz);
        answer = TRUE;
    }

    gui_gateway_leave(&call);

    return answer;
}

/* The handle's text and its length; with no buffer, the length alone (Q93DDE query). */
DWORD WINAPI u32_DdeQueryStringA(DWORD idInst, DWORD hsz, char *psz, DWORD cchMax, int iCodePage)
{
    char name[ATOM_NAME_SIZE];
    GuiCall call;
    DWORD answer = 0;

    (void) iCodePage;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeInstance *instance = gui_dde_instance(dde_state(), idInst);

    if (instance != NULL && hsz != 0 && hsz <= 0xFFFFU &&
        atoms_name(atoms_machine(), ATOMS_GLOBAL, (uint16_t) hsz, name)) {
        uint32_t length = (uint32_t) strlen(name);

        if (psz == NULL) {
            answer = length;
        } else if (cchMax != 0) {
            uint32_t kept = length < cchMax - 1 ? length : cchMax - 1;

            name[kept] = '\0';
            answer = process_copy_out(psz, name, kept + 1) ? kept : 0;
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * WM_DDE_INITIATE to each top-level window but the instance's own, in Z
 * order, sent and answered before the next is asked, until one answers: the
 * walk stops at the first WM_DDE_ACK (Q93DDE both: s2 answered, and the
 * windows below it were never asked). Another thread's window is sent to as
 * SendMessageA sends between threads (ADR-202), and the answer it sends back
 * meanwhile reaches the conversation's window.
 */
static void ask_windows(GuiCall *call, uint32_t handle, uint32_t own, uint32_t initiate)
{
    GuiWindowList list;
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window;

    gui_window_list_start(windows, &list);
    for (uint32_t depth = 0; (window = gui_window_at_depth(windows, depth)) != NULL; depth++) {
        if (window->hwnd != own && window->owner_tid != 0) {
            gui_window_list_add(windows, &list, window);
        }
    }
    for (uint32_t index = 0; index < list.count; index++) {
        GuiDdeConversation *conversation = gui_dde_conversation(dde_state(), handle);

        if (conversation == NULL || conversation->partner != 0) {
            return;
        }

        uint32_t client = conversation->client;
        uint32_t answer = 0;

        window = gui_window_list_at(windows, &list, index);
        if (window == NULL) {
            continue;
        }
        if (window->owner_tid == call->context.tid) {
            (void) user32_send(call, window->hwnd, GUI_WM_DDE_INITIATE, client, initiate, &answer);
        } else {
            (void) user32_send_between(call, window, GUI_WM_DDE_INITIATE, client, initiate, 0,
                                       false, 0, &answer);
        }
    }
}

DWORD WINAPI u32_DdeConnect(DWORD idInst, DWORD hszService, DWORD hszTopic, DWORD pCC)
{
    GuiCall call;
    DWORD answer = 0;

    (void) pCC;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDde *state = dde_state();
    GuiDdeInstance *instance = gui_dde_instance(state, idInst);
    uint32_t handle = instance != NULL ? gui_dde_conversation_new(state, idInst) : 0;
    GuiDdeConversation *conversation = gui_dde_conversation(state, handle);

    if (conversation != NULL) {
        uint32_t own = instance->window;
        uint32_t client = make_window(&call, USER32_DDE_CLIENT_CLASS, WS_CHILD, own);

        conversation = gui_dde_conversation(state, handle);
        if (conversation != NULL && client != 0) {
            conversation->client = client;
            conversation->service = (uint16_t) hszService;
            conversation->topic = (uint16_t) hszTopic;
            ask_windows(&call, handle, own, (hszService & 0xFFFFU) | ((hszTopic & 0xFFFFU) << 16));
        } else if (client != 0) {
            (void) user32_destroy_window(&call, client);
        }
    }

    conversation = gui_dde_conversation(state, handle);
    instance = gui_dde_instance(state, idInst);
    if (conversation != NULL && conversation->partner != 0) {
        conversation->state = GuiDdeConnected;
        set_error(instance, GUI_DMLERR_NO_ERROR);
        answer = handle;
    } else {
        if (conversation != NULL) {
            drop_conversation(&call, conversation);
        }
        set_error(instance, GUI_DMLERR_NO_CONV_ESTABLISHED);
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * A block of the caller's Global memory, GMEM_MOVEABLE | GMEM_DDESHARE and
 * rounded to 32 bytes (Q97DDE2 evb: sz=32): @p head_size bytes of @p head,
 * then @p cbData bytes from @p pData.
 */
static uint32_t make_block(const uint8_t *head, uint32_t head_size, DWORD pData, DWORD cbData)
{
    GlobalMemory *global = process_global_memory();
    uint32_t total = head_size + cbData;
    uint32_t rounded = (total + BLOCK_GRANULE - 1) / BLOCK_GRANULE * BLOCK_GRANULE;
    uint32_t block = 0;
    uint32_t pointer = 0;
    bool locked;
    uint8_t chunk[COPY_CHUNK];
    bool copied = true;

    if (global == NULL || total == 0 || cbData > BLOCK_MAX ||
        global_alloc(global, BLOCK_FLAGS | GLOBAL_FLAG_ZEROINIT, rounded, &block) != GlobalOk) {
        return 0;
    }
    if (global_lock(global, block, &pointer) != GlobalOk || pointer == 0) {
        (void) global_free(global, block);
        return 0;
    }
    if (head_size != 0) {
        copied = process_copy_out((void *) (uintptr_t) pointer, head, head_size);
    }
    for (uint32_t offset = 0; copied && offset < cbData; offset += COPY_CHUNK) {
        uint32_t length = cbData - offset < COPY_CHUNK ? cbData - offset : COPY_CHUNK;

        copied =
            process_copy_in(chunk, (const void *) (uintptr_t) (pData + offset), length) &&
            process_copy_out((void *) (uintptr_t) (pointer + head_size + offset), chunk, length);
    }
    (void) global_unlock(global, block, &locked);
    if (!copied) {
        (void) global_free(global, block);
        return 0;
    }

    return block;
}

/*
 * The thread's messages are dispatched while it waits (Q93DDE: during=1),
 * until the conversation's window has the answer or the timeout ends the
 * wait; a WM_QUIT taken meanwhile is put back and ends it too.
 */
static bool wait_for_answer(GuiCall *call, uint32_t handle, uint32_t deadline)
{
    for (;;) {
        GuiDdeConversation *conversation = gui_dde_conversation(dde_state(), handle);
        MSG message;

        if (conversation == NULL || conversation->state != GuiDdeConnected) {
            return false;
        }
        if (conversation->answered) {
            return true;
        }
        if (user32_take_message(call, &message)) {
            if (message.message == 0x0012U) {
                user32_post_quit(call, message.wParam);
                return false;
            }
            (void) user32_dispatch(call, &message);
            continue;
        }
        if ((int32_t) (scheduler_ticks() - deadline) >= 0) {
            return false;
        }
        user32_wait_for_input_until(call, deadline);
    }
}

static uint32_t timeout_error(uint32_t type)
{
    switch (type) {
    case XTYP_REQUEST:
        return DMLERR_DATAACKTIMEOUT;
    case XTYP_POKE:
        return DMLERR_POKEACKTIMEOUT;
    case XTYP_ADVSTART:
        return DMLERR_ADVACKTIMEOUT;
    case XTYP_ADVSTOP:
        return DMLERR_UNADVACKTIMEOUT;
    default:
        return GUI_DMLERR_EXECACKTIMEOUT;
    }
}

/*
 * The transaction's message to the partner: an execute's block; a request's
 * and an unadvise's format and item; a poke's DDEPOKE and an advise's
 * DDEADVISE, each with fRelease in its flags as Windows 95 wrote them
 * (Q97DDE2 evb: hd=0x2000), in blocks the lParam carries by token. False
 * when its block cannot be made.
 */
static bool send_transaction(const GuiCall *call, GuiDdeConversation *conversation, uint32_t type,
                             uint32_t flags, DWORD pData, DWORD cbData)
{
    uint32_t pid = call->context.pid;
    uint32_t item = conversation->item;
    uint32_t format = conversation->format;
    uint8_t head[BLOCK_HEADER] = {0, 0, (uint8_t) format, (uint8_t) (format >> 8)};
    uint32_t message;
    uint32_t lparam;
    uint32_t block = 0;
    uint32_t head_flags = DDE_FRELEASE;

    switch (type) {
    case XTYP_EXECUTE:
        block = make_block(NULL, 0, pData, cbData);
        message = GUI_WM_DDE_EXECUTE;
        lparam = block;
        break;
    case XTYP_POKE:
    case XTYP_ADVSTART:
        if (type == XTYP_ADVSTART) {
            head_flags |= ((flags & XTYPF_ACKREQ) != 0 ? DDE_FACKREQ : 0U) |
                          ((flags & XTYPF_NODATA) != 0 ? DDE_FDEFERUPD : 0U);
        }
        head[0] = (uint8_t) head_flags;
        head[1] = (uint8_t) (head_flags >> 8);
        block = make_block(head, BLOCK_HEADER, type == XTYP_POKE ? pData : 0,
                           type == XTYP_POKE ? cbData : 0);
        message = type == XTYP_POKE ? GUI_WM_DDE_POKE : GUI_WM_DDE_ADVISE;
        lparam = gui_dde_pack(dde_state(), pid, message, block, item, true, false);
        break;
    case XTYP_REQUEST:
    case XTYP_ADVSTOP:
    default:
        message = type == XTYP_REQUEST ? GUI_WM_DDE_REQUEST : GUI_WM_DDE_UNADVISE;
        lparam = (format & 0xFFFFU) | (item << 16);
        break;
    }
    if (block == 0 && (type == XTYP_EXECUTE || type == XTYP_POKE || type == XTYP_ADVSTART)) {
        return false;
    }
    conversation->block = block;
    post(call, conversation->partner, message, conversation->client, lparam);

    return true;
}

/*
 * XTYP_EXECUTE, XTYP_REQUEST, XTYP_POKE, XTYP_ADVSTART and XTYP_ADVSTOP.
 * Q93DDE and Q97DDE2: a transaction acknowledged answers 1 and writes the
 * status in *pdwResult's low word, its high word left alone; a request
 * answers its data's handle and leaves *pdwResult; refused 0 and
 * DMLERR_NOTPROCESSED, busy 0 and DMLERR_BUSY, unanswered within the timeout
 * 0 and the type's own timeout error with *pdwResult untouched; a
 * conversation its partner ended, or none, DMLERR_INVALIDPARAMETER at once.
 * TIMEOUT_ASYNC answers 1 and the transaction's id in *pdwResult at once,
 * and the callback hears XTYP_XACT_COMPLETE when the answer comes.
 */
DWORD WINAPI u32_DdeClientTransaction(DWORD pData, DWORD cbData, DWORD hConv, DWORD hszItem,
                                      DWORD wFmt, DWORD wType, DWORD dwTimeout, DWORD pdwResult)
{
    GuiCall call;
    DWORD answer = 0;
    uint32_t type =
        wType == (XTYP_ADVSTART | (wType & (XTYPF_NODATA | XTYPF_ACKREQ))) ? XTYP_ADVSTART : wType;
    bool known = type == XTYP_EXECUTE || type == XTYP_REQUEST || type == XTYP_POKE ||
                 type == XTYP_ADVSTART || type == XTYP_ADVSTOP;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDde *state = dde_state();
    GuiDdeConversation *conversation = gui_dde_conversation(state, hConv);
    GuiDdeInstance *instance =
        conversation != NULL ? instance_of(conversation) : thread_instance(&call);

    if (conversation == NULL || conversation->state != GuiDdeConnected || conversation->waiting ||
        !known || (type != XTYP_EXECUTE && (hszItem == 0 || hszItem > 0xFFFFU))) {
        set_error(instance, GUI_DMLERR_INVALIDPARAMETER);
    } else {
        conversation->type = type;
        conversation->format = (uint16_t) wFmt;
        conversation->item = type == XTYP_EXECUTE ? 0 : (uint16_t) hszItem;
        conversation->waiting = true;
        conversation->answered = false;
        conversation->async = dwTimeout == TIMEOUT_ASYNC;
        conversation->data = 0;
        if (!send_transaction(&call, conversation, type, wType, pData, cbData)) {
            conversation->waiting = false;
            conversation->async = false;
            set_error(instance, GUI_DMLERR_MEMORY_ERROR);
        } else if (conversation->async) {
            uint32_t id = gui_dde_transaction_id(instance);

            conversation->transaction = id;
            set_error(instance, GUI_DMLERR_NO_ERROR);
            if (pdwResult != 0) {
                (void) process_copy_out((void *) (uintptr_t) pdwResult, &id, sizeof(id));
            }
            answer = 1;
        } else {
            uint32_t deadline =
                scheduler_ticks() + (dwTimeout + MILLISECONDS_PER_TICK - 1) / MILLISECONDS_PER_TICK;
            bool answered = wait_for_answer(&call, hConv, deadline);

            conversation = gui_dde_conversation(state, hConv);
            if (conversation != NULL) {
                instance = instance_of(conversation);
                conversation->waiting = false;
                if (answered && type == XTYP_REQUEST && conversation->data != 0) {
                    answer = conversation->data;
                    conversation->data = 0;
                    set_error(instance, GUI_DMLERR_NO_ERROR);
                } else if (answered) {
                    uint32_t error = 0;
                    uint16_t status = conversation->status;

                    answer = gui_dde_ack_result(status, &error);
                    set_error(instance, error);
                    if (pdwResult != 0 && type != XTYP_REQUEST) {
                        (void) process_copy_out((void *) (uintptr_t) pdwResult, &status,
                                                sizeof(status));
                    }
                } else {
                    conversation->late_block = conversation->block;
                    conversation->block = 0;
                    set_error(instance, conversation->state == GuiDdeConnected
                                            ? timeout_error(type)
                                            : GUI_DMLERR_INVALIDPARAMETER);
                }
            }
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * The partner is told and the conversation takes nothing more; its window
 * goes when the partner's own WM_DDE_TERMINATE comes back (Q93DDE bothend).
 * One its partner ended already is FALSE with DMLERR_NO_CONV_ESTABLISHED.
 */
BOOL WINAPI u32_DdeDisconnect(DWORD hConv)
{
    GuiCall call;
    BOOL answer = FALSE;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeConversation *conversation = gui_dde_conversation(dde_state(), hConv);

    if (conversation != NULL && conversation->state == GuiDdeConnected) {
        conversation->state = GuiDdeEnded;
        post(&call, conversation->partner, GUI_WM_DDE_TERMINATE, conversation->client, 0);
        set_error(instance_of(conversation), GUI_DMLERR_NO_ERROR);
        answer = TRUE;
    } else if (conversation != NULL) {
        set_error(instance_of(conversation), GUI_DMLERR_NO_CONV_ESTABLISHED);
        drop_conversation(&call, conversation);
    } else {
        set_error(thread_instance(&call), GUI_DMLERR_NO_CONV_ESTABLISHED);
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * A request's data handle goes, its block with it; an execute's answer, 0 or
 * 1, holds nothing to free (Q93DDE freed), and is TRUE too.
 */
BOOL WINAPI u32_DdeFreeDataHandle(DWORD hData)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeData *data = gui_dde_data(dde_state(), hData);

    if (data != NULL && data->pid == call.context.pid) {
        free_data(hData);
    }

    gui_gateway_leave(&call);

    return TRUE;
}

/*
 * The data's bytes from @p cbOff on, at most @p cbMax, into @p pDst; with no
 * buffer, the data's size (Q97DDE2 xdata: 15 of a block's 28).
 */
DWORD WINAPI u32_DdeGetData(DWORD hData, DWORD pDst, DWORD cbMax, DWORD cbOff)
{
    GuiCall call;
    DWORD answer = 0;
    uint8_t chunk[COPY_CHUNK];

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeData *data = gui_dde_data(dde_state(), hData);
    GlobalMemory *global = process_global_memory();
    uint32_t pointer = 0;
    bool locked;

    if (data == NULL || data->pid != call.context.pid || global == NULL) {
        set_error(thread_instance(&call), GUI_DMLERR_INVALIDPARAMETER);
    } else if (pDst == 0) {
        answer = data->size;
    } else if (cbOff < data->size && data->size != 0 &&
               global_lock(global, data->block, &pointer) == GlobalOk && pointer != 0) {
        uint32_t count = data->size - cbOff < cbMax ? data->size - cbOff : cbMax;
        bool copied = true;

        for (uint32_t offset = 0; copied && offset < count; offset += COPY_CHUNK) {
            uint32_t length = count - offset < COPY_CHUNK ? count - offset : COPY_CHUNK;

            copied = process_copy_in(chunk, (const void *) (uintptr_t) (pointer + cbOff + offset),
                                     length) &&
                     process_copy_out((void *) (uintptr_t) (pDst + offset), chunk, length);
        }
        (void) global_unlock(global, data->block, &locked);
        answer = copied ? count : 0;
    }

    gui_gateway_leave(&call);

    return answer;
}

UINT WINAPI u32_DdeGetLastError(DWORD idInst)
{
    return gui_dde_take_error(dde_state(), idInst);
}

/* A value that names a live block of the caller's Global memory. */
static bool is_block(uint32_t value)
{
    GlobalMemory *global = process_global_memory();
    uint32_t size = 0;

    return value > 0xFFFFU && global != NULL && global_size(global, value, &size) == GlobalOk &&
           size != 0;
}

DWORD WINAPI u32_PackDDElParam(DWORD msg, DWORD uiLo, DWORD uiHi)
{
    uint32_t pid = process_id(process_current());

    return gui_dde_pack(dde_state(), pid, msg, uiLo, uiHi, is_block(uiLo), is_block(uiHi));
}

BOOL WINAPI u32_UnpackDDElParam(DWORD msg, DWORD lParam, DWORD *puiLo, DWORD *puiHi)
{
    uint32_t low = 0;
    uint32_t high = 0;

    if (!gui_dde_unpack(dde_state(), msg, lParam, &low, &high)) {
        return FALSE;
    }
    if ((puiLo != NULL && !process_copy_out(puiLo, &low, sizeof(low))) ||
        (puiHi != NULL && !process_copy_out(puiHi, &high, sizeof(high)))) {
        return FALSE;
    }

    return TRUE;
}

/*
 * Packing allocates nothing (Q97DDE2), so nothing is reused or freed: the
 * answer is the outgoing message's own packing.
 */
DWORD WINAPI u32_ReuseDDElParam(DWORD lParam, DWORD msgIn, DWORD msgOut, DWORD uiLo, DWORD uiHi)
{
    (void) lParam;
    (void) msgIn;

    return u32_PackDDElParam(msgOut, uiLo, uiHi);
}

/* Packing allocates nothing, so nothing is freed (Q97DDE2 pack: alive=1). */
BOOL WINAPI u32_FreeDDElParam(DWORD msg, DWORD lParam)
{
    (void) msg;
    (void) lParam;

    return TRUE;
}

/*
 * DDE between processes (ADR-208's amendment). A GMEM_DDESHARE block is an
 * ordinary block of its process's Global memory, which another process
 * cannot read (Q93SHR), so a message posted to another process's window
 * carries its block's bytes: kept here at the post, the lParam a mark of
 * them, and made into a block of the receiver's Global memory when its
 * thread takes the message. The acknowledgement that names such a copy goes
 * back naming the block it was made from, and the copy goes, as the protocol
 * leaves the receiver nothing to do with it once acknowledged.
 */
#define CARRY_SLOTS 16U
#define CARRY_BYTES 4096U
#define CARRY_COPIES 32U
/* A mark the receiver's queue holds instead of the lParam: this word and the slot. */
#define CARRY_MARK 0xDDE00000U

typedef struct
{
    bool used;
    uint32_t message;
    uint32_t to_pid;
    uint32_t from_pid;
    uint32_t original;
    /* What else the lParam held: the item's atom; none for an execute. */
    uint32_t word;
    uint32_t size;
    uint8_t bytes[CARRY_BYTES];
} DdeCarry;

/* A copy a receiver was given, and the block in the sender's memory it was made from. */
typedef struct
{
    uint32_t pid;
    uint32_t copy;
    uint32_t from_pid;
    uint32_t original;
} DdeCopy;

typedef struct
{
    DdeCarry carries[CARRY_SLOTS];
    DdeCopy copies[CARRY_COPIES];
    uint32_t next_copy;
} DdeCarries;

static DdeCarries *carries;

bool user32_dde_boot(PhysAllocator *allocator)
{
    carries = user32_take_zeroed(allocator, sizeof(DdeCarries));

    return carries != NULL;
}

static bool carries_block(uint32_t message)
{
    return message == GUI_WM_DDE_EXECUTE || message == GUI_WM_DDE_DATA ||
           message == GUI_WM_DDE_POKE || message == GUI_WM_DDE_ADVISE;
}

/* A slot free, or one whose receiver has ended since. */
static DdeCarry *free_carry(uint32_t *slot_out)
{
    for (uint32_t slot = 0; slot < CARRY_SLOTS; slot++) {
        DdeCarry *carry = &carries->carries[slot];

        if (!carry->used || process_find_running(carry->to_pid) == NULL) {
            *slot_out = slot;
            return carry;
        }
    }

    return NULL;
}

/* An acknowledgement naming a copy its sender was given: the original, and the copy freed. */
static void carry_back(MSG *message)
{
    uint32_t status = 0;
    uint32_t high = 0;
    uint32_t pid = process_id(process_current());

    if (!gui_dde_unpack(dde_state(), GUI_WM_DDE_ACK, message->lParam, &status, &high) ||
        high <= 0xFFFFU) {
        return;
    }
    for (uint32_t index = 0; index < CARRY_COPIES; index++) {
        DdeCopy *copy = &carries->copies[index];

        if (copy->copy == high && copy->pid == pid && copy->copy != 0) {
            message->lParam = gui_dde_pack(dde_state(), copy->from_pid, GUI_WM_DDE_ACK, status,
                                           copy->original, false, true);
            free_block(copy->copy);
            copy->copy = 0;
            return;
        }
    }
}

bool user32_dde_carry_post(const GuiCall *call, MSG *message, uint32_t to_pid)
{
    GlobalMemory *global = process_global_memory();
    uint32_t block = 0;
    uint32_t word = 0;
    uint32_t size = 0;
    uint32_t pointer = 0;
    uint32_t slot = 0;
    bool locked;

    (void) call;
    if (message->message == GUI_WM_DDE_ACK) {
        carry_back(message);
        return true;
    }
    if (!carries_block(message->message) || global == NULL) {
        return true;
    }
    if (message->message == GUI_WM_DDE_EXECUTE) {
        block = message->lParam;
    } else if (!gui_dde_unpack(dde_state(), message->message, message->lParam, &block, &word)) {
        return true;
    }
    if (global_size(global, block, &size) != GlobalOk || size == 0) {
        /* No block of the sender's: the lParam goes as it is, as it would on Windows 95. */
        return true;
    }

    DdeCarry *carry = free_carry(&slot);

    if (carry == NULL || size > CARRY_BYTES || global_lock(global, block, &pointer) != GlobalOk ||
        pointer == 0) {
        return false;
    }

    bool copied = process_copy_in(carry->bytes, (const void *) (uintptr_t) pointer, size);

    (void) global_unlock(global, block, &locked);
    if (!copied) {
        return false;
    }
    carry->used = true;
    carry->message = message->message;
    carry->to_pid = to_pid;
    carry->from_pid = process_id(process_current());
    carry->original = block;
    carry->word = word;
    carry->size = size;
    message->lParam = CARRY_MARK | slot;

    return true;
}

void user32_dde_carry_take(const GuiCall *call, MSG *message)
{
    if (!carries_block(message->message) || (message->lParam & ~0xFFU) != CARRY_MARK ||
        (message->lParam & 0xFFU) >= CARRY_SLOTS) {
        return;
    }

    DdeCarry *carry = &carries->carries[message->lParam & 0xFFU];
    GlobalMemory *global = process_global_memory();
    uint32_t block = 0;
    uint32_t pointer = 0;
    bool locked;

    if (!carry->used || carry->to_pid != call->context.pid || carry->message != message->message) {
        return;
    }
    carry->used = false;
    if (global == NULL || global_alloc(global, BLOCK_FLAGS, carry->size, &block) != GlobalOk) {
        message->lParam = 0;
        return;
    }
    if (global_lock(global, block, &pointer) != GlobalOk || pointer == 0 ||
        !process_copy_out((void *) (uintptr_t) pointer, carry->bytes, carry->size)) {
        (void) global_free(global, block);
        message->lParam = 0;
        return;
    }
    (void) global_unlock(global, block, &locked);

    DdeCopy *copy = &carries->copies[carries->next_copy % CARRY_COPIES];

    carries->next_copy = (carries->next_copy + 1) % CARRY_COPIES;
    copy->pid = call->context.pid;
    copy->copy = block;
    copy->from_pid = carry->from_pid;
    copy->original = carry->original;
    message->lParam = message->message == GUI_WM_DDE_EXECUTE
                          ? block
                          : gui_dde_pack(dde_state(), call->context.pid, message->message, block,
                                         carry->word, true, false);
}

void user32_dde_release_owner(uint32_t pid)
{
    GuiDde *state = dde_state();

    for (uint32_t slot = 0; slot < GUI_DDE_INSTANCES; slot++) {
        GuiDdeInstance *instance = &state->instances[slot];

        if (!instance->used || instance->pid != pid) {
            continue;
        }
        for (uint32_t index = 0; index < GUI_DDE_CONVERSATIONS; index++) {
            GuiDdeConversation *conversation = &state->conversations[index];

            if (conversation->state != GuiDdeFree && conversation->instance == slot) {
                delete_atom(conversation->partner_service);
                delete_atom(conversation->partner_topic);
                gui_dde_conversation_free(state, conversation);
            }
        }
        for (uint32_t index = 0; index < GUI_DDE_STRINGS; index++) {
            while (instance->strings[index].count != 0) {
                instance->strings[index].count--;
                delete_atom(instance->strings[index].atom);
            }
        }
        instance->used = false;
    }
    for (uint32_t slot = 0; slot < GUI_DDE_DATA; slot++) {
        if (state->data[slot].used && state->data[slot].pid == pid) {
            gui_dde_data_free(state, &state->data[slot]);
        }
    }
}

uint32_t user32_dde_live(void)
{
    return gui_dde_live(dde_state());
}
