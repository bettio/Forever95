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
#include "dde.h"
#include "execution_context.h"
#include "frames.h"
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
 * DDEML (ADR-208, ADR-813): an instance is a hidden DMGClass window on its
 * thread, and a conversation a hidden child of it. A client's is of class
 * DMGClientClass: it asks the top-level windows with WM_DDE_INITIATE and
 * keeps the first that answers; a transaction is a message posted to that
 * partner, waited for while the thread's own messages are dispatched. This
 * file is the client's and what both ends use; the server is in dde_server.c.
 * String handles are global atoms.
 *
 * Windows 95's DDEML was measured from both sides: Q93DDE and Q97DDE2 hold
 * the client against servers that are no DDEML's, Q119DDS both ends, and
 * Q119DDR the server against such a client.
 */

#define XTYP_DISCONNECT 0x80C2U
#define XTYP_ADVDATA 0x4010U
#define XTYP_XACT_COMPLETE 0x8080U
/* ADVSTART's own flags: no data with each advise, and an acknowledgement asked for. */
#define XTYPF_NODATA 0x0004U
#define XTYPF_ACKREQ 0x0008U
#define TIMEOUT_ASYNC 0xFFFFFFFFU

/* DdeCreateDataHandle's flag, and the size that says that the data is a handle's. */
#define HDATA_APPOWNED 1U
#define SIZE_OF_HANDLE 0xFFFFFFFFU

#define DMLERR_ADVACKTIMEOUT 0x4000U
#define DMLERR_DATAACKTIMEOUT 0x4002U
#define DMLERR_POKEACKTIMEOUT 0x400BU
#define DMLERR_UNADVACKTIMEOUT 0x4010U

#define WS_POPUP 0x80000000U

/* The PIT's period, which a transaction's timeout is counted in. */
#define MILLISECONDS_PER_TICK 10U
/* How long DdeUninitialize waits for partners that do not answer (PROVISIONAL). */
#define ENDING_TICKS 200U

/*
 * Blocks are rounded as the clipboard's are: 32 bytes is what GlobalSize
 * answered for Q93DDE's nine (Q22MEMO likewise).
 */
#define BLOCK_FLAGS USER32_DDE_BLOCK_FLAGS
#define BLOCK_GRANULE 32U
/* What no block is as large as: with a header and the rounding it still fits a word. */
#define BLOCK_MAX 0x7FFF0000U
#define COPY_CHUNK 64U

static GuiDde *dde;

bool user32_dde_boot(PhysAllocator *allocator)
{
    dde = user32_take_zeroed(allocator, sizeof(GuiDde));
    if (dde == NULL) {
        return false;
    }
    gui_dde_init(dde, frame_table_room, allocator);
    user32_dde_carry_boot(allocator);

    return true;
}

GuiDde *user32_dde_state(void)
{
    return dde;
}

/* An error goes to it when no conversation is named. */
GuiDdeInstance *user32_dde_thread_instance(const GuiCall *call)
{
    uint32_t cursor = 0;

    return gui_dde_next_instance(dde, call->context.tid, &cursor);
}

void user32_dde_set_error(GuiDdeInstance *instance, uint32_t error)
{
    if (instance != NULL) {
        instance->error = error;
    }
}

uint16_t user32_dde_add_atom(uint16_t atom)
{
    char name[ATOM_NAME_SIZE];

    return atom != 0 && atoms_name(atoms_machine(), ATOMS_GLOBAL, atom, name)
               ? atoms_add(atoms_machine(), ATOMS_GLOBAL, name)
               : 0;
}

void user32_dde_delete_atom(uint16_t atom)
{
    if (atom != 0) {
        (void) atoms_delete(atoms_machine(), ATOMS_GLOBAL, atom);
    }
}

uint32_t user32_dde_make_window(const GuiCall *call, const char *class_name, uint32_t style,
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

void user32_dde_free_block(uint32_t block)
{
    GlobalMemory *global = process_global_memory();

    if (block != 0 && global != NULL) {
        (void) global_free(global, block);
    }
}

void user32_dde_post(const GuiCall *call, const GuiDdeConversation *conversation, uint32_t message,
                     uint32_t lparam)
{
    MSG posted = {conversation->partner, message, conversation->window, lparam, 0, {0, 0}};
    uint32_t low = 0;
    uint32_t high = lparam >> 16;

    if (user32_post(call, &posted)) {
        return;
    }
    (void) gui_dde_unpack(dde, message, lparam, &low, &high);
    if (message == GUI_WM_DDE_DATA) {
        user32_dde_free_block(low);
    }
    if (message != GUI_WM_DDE_EXECUTE && high <= 0xFFFFU) {
        user32_dde_delete_atom((uint16_t) high);
    }
}

void user32_dde_acknowledge(const GuiCall *call, const GuiDdeConversation *conversation,
                            uint32_t status, uint32_t word, bool block)
{
    user32_dde_post(
        call, conversation, GUI_WM_DDE_ACK,
        gui_dde_pack(dde, call->context.pid, GUI_WM_DDE_ACK, status & 0xFFFFU, word, false, block));
}

void user32_dde_free_data(const GuiCall *call, uint32_t handle)
{
    GuiDdeData *data = gui_dde_data(dde, call->context.pid, handle);

    if (data != NULL) {
        if (!data->lent) {
            user32_dde_free_block(data->block);
        }
        gui_dde_free(dde, &data->head);
    }
}

void user32_dde_forget_data(const GuiCall *call, uint32_t handle)
{
    const GuiDdeData *data = gui_dde_data(dde, call->context.pid, handle);

    if (data != NULL && !data->owned) {
        user32_dde_free_data(call, handle);
    }
}

/* A transaction over for good: its block and its answer's data go with it. */
static void drop_transaction(const GuiCall *call, GuiDdeConversation *conversation,
                             GuiDdeTransaction *transaction)
{
    user32_dde_free_block(transaction->block);
    user32_dde_free_data(call, transaction->data);
    gui_dde_transaction_free(dde, conversation, transaction);
}

void user32_dde_drop_conversation(const GuiCall *call, GuiDdeConversation *conversation)
{
    uint32_t window = conversation->window;

    user32_dde_delete_atom(conversation->partner_service);
    user32_dde_delete_atom(conversation->partner_topic);
    while (conversation->transactions != NULL) {
        drop_transaction(call, conversation, conversation->transactions);
    }
    while (conversation->links != NULL) {
        user32_dde_free_block(conversation->links->block);
        gui_dde_link_free(dde, conversation, conversation->links);
    }
    gui_dde_free(dde, &conversation->head);
    if (window != 0 && user32_window(window) != NULL) {
        (void) user32_destroy_window(call, window);
    }
}

uint32_t user32_dde_call_instance(const GuiCall *call, const GuiDdeInstance *instance,
                                  const uint32_t arguments[USER32_DDE_ARGUMENTS],
                                  const User32DdeContext *context)
{
    uint32_t result = 0;

    if (instance->callback == 0) {
        return 0;
    }

    bool called = context != NULL
                      ? gui_gateway_call_procedure_with(call, instance->callback, arguments,
                                                        USER32_DDE_ARGUMENTS, context,
                                                        sizeof(*context), USER32_DDE_DATA1, &result)
                      : gui_gateway_call_procedure(call, instance->callback, arguments,
                                                   USER32_DDE_ARGUMENTS, &result);

    if (!called) {
        process_abort("DDE callback depth");
    }

    return result;
}

uint32_t user32_dde_call_back(const GuiCall *call, const GuiDdeConversation *conversation,
                              uint32_t type, uint32_t format, uint32_t item, uint32_t data,
                              uint32_t data1, uint32_t data2)
{
    const uint32_t arguments[USER32_DDE_ARGUMENTS] = {
        type,  format, gui_dde_handle(&conversation->head), conversation->topic, item, data,
        data1, data2};

    return user32_dde_call_instance(call, conversation->instance, arguments, NULL);
}

/* XTYP_DISCONNECT to the instance's callback, unless it asked not to hear of it. */
static void tell_disconnect(const GuiCall *call, const GuiDdeInstance *instance, uint32_t handle)
{
    const uint32_t arguments[USER32_DDE_ARGUMENTS] = {XTYP_DISCONNECT, 0, handle, 0, 0, 0, 0, 0};

    if ((instance->flags & CBF_SKIP_DISCONNECTS) == 0) {
        (void) user32_dde_call_instance(call, instance, arguments, NULL);
    }
}

/* Bytes from one place in the caller's memory to another. */
static bool copy_bytes(uint32_t to, uint32_t from, uint32_t size)
{
    uint8_t chunk[COPY_CHUNK];
    bool copied = true;

    for (uint32_t offset = 0; copied && offset < size; offset += COPY_CHUNK) {
        uint32_t length = size - offset < COPY_CHUNK ? size - offset : COPY_CHUNK;

        copied = process_copy_in(chunk, (const void *) (uintptr_t) (from + offset), length) &&
                 process_copy_out((void *) (uintptr_t) (to + offset), chunk, length);
    }

    return copied;
}

/* A data handle over @p size bytes copied from @p pointer in the caller's memory; 0 when none. */
static uint32_t make_data(const GuiCall *call, uint32_t pointer, uint32_t size)
{
    GlobalMemory *global = process_global_memory();
    uint32_t block = 0;
    uint32_t target = 0;
    bool locked;

    if (global == NULL ||
        global_alloc(global, BLOCK_FLAGS, size != 0 ? size : 1, &block) != GlobalOk) {
        return 0;
    }
    if (size != 0 && (global_lock(global, block, &target) != GlobalOk || target == 0)) {
        (void) global_free(global, block);
        return 0;
    }

    bool copied = copy_bytes(target, pointer, size);

    if (size != 0) {
        (void) global_unlock(global, block, &locked);
    }

    GuiDdeData *data = copied ? gui_dde_data_new(dde, call->context.pid, block, size) : NULL;

    if (data == NULL) {
        (void) global_free(global, block);
        return 0;
    }

    return gui_dde_handle(&data->head);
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
static void complete(const GuiCall *call, GuiDdeConversation *conversation,
                     const GuiDdeTransaction *transaction)
{
    uint32_t handle = gui_dde_handle(&conversation->head);
    uint32_t id = transaction->id;
    bool data = transaction->data != 0;

    (void) user32_dde_call_back(call, conversation, XTYP_XACT_COMPLETE, transaction->format,
                                transaction->item,
                                data ? transaction->data : 0x10000U | transaction->status, id,
                                data ? 0 : transaction->status);
    conversation = gui_dde_conversation(dde, handle);

    GuiDdeTransaction *over = conversation != NULL ? gui_dde_transaction(conversation, id) : NULL;

    if (over != NULL) {
        drop_transaction(call, conversation, over);
    }
}

/*
 * Whether the partner is another process's, which was given a block of its
 * own in place of each this process posted (dde_carry.c).
 */
static bool partner_elsewhere(const GuiCall *call, const GuiDdeConversation *conversation)
{
    const GuiWindow *window = user32_window(conversation->partner);

    return window != NULL && window->owner_pid != call->context.pid;
}

/* A transaction's answer: its waiter's to take, its program's to hear, or nobody's any more. */
static void answered(const GuiCall *call, GuiDdeConversation *conversation,
                     GuiDdeTransaction *transaction, uint32_t data, uint16_t status)
{
    transaction->answered = true;
    transaction->data = data;
    transaction->status = status;
    if (transaction->given_up) {
        drop_transaction(call, conversation, transaction);
    } else if (transaction->id != 0) {
        complete(call, conversation, transaction);
    }
}

/*
 * The partner's acknowledgement, and the end of its transaction's block: an
 * execute's; a poke's or an advise's when it was refused, as the protocol
 * leaves those to the server once it takes them, or when the server had a
 * block of its own. The atom it names is the client's to delete: a message
 * and its answer pass one reference on.
 */
static void acknowledged(const GuiCall *call, GuiDdeConversation *conversation, uint32_t lparam)
{
    uint32_t status = 0;
    uint32_t word = 0;

    (void) gui_dde_unpack(dde, GUI_WM_DDE_ACK, lparam, &status, &word);

    GuiDdeTransaction *transaction = gui_dde_transaction_for(conversation, word, false);

    if (word <= 0xFFFFU) {
        user32_dde_delete_atom((uint16_t) word);
    }
    if (transaction == NULL) {
        return;
    }
    if (transaction->type == XTYP_EXECUTE || (status & GUI_DDE_FACK) == 0 ||
        partner_elsewhere(call, conversation)) {
        user32_dde_free_block(transaction->block);
    }
    transaction->block = 0;
    if ((status & GUI_DDE_FACK) != 0 && transaction->type == XTYP_ADVSTART) {
        (void) gui_dde_link_add(dde, conversation, transaction->item, transaction->format);
    } else if ((status & GUI_DDE_FACK) != 0 && transaction->type == XTYP_ADVSTOP) {
        GuiDdeLink *link = gui_dde_link(conversation, transaction->item, transaction->format);

        if (link != NULL) {
            gui_dde_link_free(dde, conversation, link);
        }
    }
    answered(call, conversation, transaction, 0, (uint16_t) status);
}

/*
 * WM_DDE_DATA: the answer to a request when it says it is one and one waits
 * (fResponse), else an advise's data for the callback's XTYP_ADVDATA (Q97DDE2
 * advstart). Its bytes become a data handle; its block is freed when it says
 * so (fRelease), and acknowledged when it asks to be. A change may come with
 * no block (XTYPF_NODATA), and is told with the format it was asked for in.
 */
static void data_came(const GuiCall *call, GuiDdeConversation *conversation, uint32_t lparam)
{
    GlobalMemory *global = process_global_memory();
    uint32_t block = 0;
    uint32_t item = 0;
    uint32_t pointer = 0;
    uint32_t size = 0;
    uint8_t head[USER32_DDE_HEADER];
    bool locked;

    if (!gui_dde_unpack(dde, GUI_WM_DDE_DATA, lparam, &block, &item)) {
        uint16_t atom = (uint16_t) (lparam >> 16);
        const GuiDdeLink *link = gui_dde_link(conversation, atom, 0);

        (void) user32_dde_call_back(call, conversation, XTYP_ADVDATA,
                                    link != NULL ? link->format : 0, atom, 0, 0, 0);
        user32_dde_delete_atom(atom);
        return;
    }
    if (global == NULL || global_size(global, block, &size) != GlobalOk ||
        size < USER32_DDE_HEADER || global_lock(global, block, &pointer) != GlobalOk ||
        pointer == 0) {
        return;
    }

    bool read = process_copy_in(head, (const void *) (uintptr_t) pointer, sizeof(head));
    uint32_t flags = (uint32_t) head[0] | ((uint32_t) head[1] << 8);
    uint32_t format = (uint32_t) head[2] | ((uint32_t) head[3] << 8);
    uint32_t data =
        read ? make_data(call, pointer + USER32_DDE_HEADER, size - USER32_DDE_HEADER) : 0;
    uint32_t handle = gui_dde_handle(&conversation->head);

    (void) global_unlock(global, block, &locked);
    if (!read) {
        return;
    }
    if ((flags & USER32_DDE_FRELEASE) != 0) {
        (void) global_free(global, block);
    }

    uint32_t status = GUI_DDE_FACK;

    GuiDdeTransaction *request = (flags & USER32_DDE_FRESPONSE) != 0
                                     ? gui_dde_transaction_for(conversation, item, true)
                                     : NULL;

    if (request != NULL) {
        answered(call, conversation, request, data, data != 0 ? GUI_DDE_FACK : 0);
    } else {
        status = user32_dde_call_back(call, conversation, XTYP_ADVDATA, format, item, data, 0, 0);
        user32_dde_free_data(call, data);
    }
    conversation = gui_dde_conversation(dde, handle);
    if ((flags & USER32_DDE_FACKREQ) != 0 && conversation != NULL) {
        user32_dde_acknowledge(call, conversation, status, item, false);
    } else {
        user32_dde_delete_atom((uint16_t) item);
    }
}

/*
 * The partner's WM_DDE_TERMINATE. One that answers this side's own ends the
 * conversation. Another is answered and the callback told (Q93DDE ended);
 * then a server's conversation is gone at once (Q119DDS info), and a
 * client's keeps its handle until its program disconnects.
 */
static void terminated(const GuiCall *call, GuiDdeConversation *conversation)
{
    uint32_t handle = gui_dde_handle(&conversation->head);
    bool server = conversation->server;

    if (conversation->state == GuiDdeEnded) {
        user32_dde_drop_conversation(call, conversation);
        return;
    }
    user32_dde_post(call, conversation, GUI_WM_DDE_TERMINATE, 0);
    conversation->state = GuiDdeEnded;
    conversation->partner = 0;
    tell_disconnect(call, conversation->instance, handle);
    conversation = gui_dde_conversation(dde, handle);
    if (server && conversation != NULL) {
        user32_dde_drop_conversation(call, conversation);
    }
}

/*
 * The procedure of DDEML's windows. An instance's is asked for services
 * and told of names; a server's takes its client's messages (dde_server.c).
 * At a client's, during DdeConnect's walk, the first WM_DDE_ACK names the
 * partner, and a later one is ended at once; after it, an acknowledgement
 * answers a transaction, or frees one that timed out. Only the partner's
 * messages count then: a window that was refused in the walk answers its own
 * end, which is not the conversation's (gui.dde_carry twice). The walk's
 * acknowledgement is answered 1, as Windows 95's window answered the
 * server's SendMessageA (Q93DDE s1: acki x=1).
 */
uint32_t user32_dde_procedure(GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                              uint32_t lparam)
{
    GuiDdeConversation *conversation = gui_dde_conversation_of_window(dde, hwnd);
    GuiDdeInstance *instance = conversation == NULL ? gui_dde_instance_of_window(dde, hwnd) : NULL;

    if (instance != NULL && message == GUI_WM_DDE_INITIATE) {
        user32_dde_initiated(call, instance, wparam, lparam);
        return 0;
    }
    if (instance != NULL && message == USER32_DDE_WM_NAME) {
        user32_dde_name_told(call, instance, wparam, lparam);
        return 0;
    }
    if (conversation == NULL || message < GUI_WM_DDE_TERMINATE || message > GUI_WM_DDE_EXECUTE) {
        return user32_def_window_proc(call, hwnd, message, wparam, lparam);
    }
    if (message == GUI_WM_DDE_ACK && conversation->state == GuiDdeConnecting) {
        if (conversation->partner == 0) {
            conversation->partner = wparam;
            conversation->partner_service = (uint16_t) (lparam & 0xFFFFU);
            conversation->partner_topic = (uint16_t) (lparam >> 16);
        } else {
            MSG refused = {wparam, GUI_WM_DDE_TERMINATE, hwnd, 0, 0, {0, 0}};

            user32_dde_delete_atom((uint16_t) (lparam & 0xFFFFU));
            user32_dde_delete_atom((uint16_t) (lparam >> 16));
            (void) user32_post(call, &refused);
        }
        return 1;
    }
    if (wparam == 0 || wparam != conversation->partner) {
        return 0;
    }
    if (message == GUI_WM_DDE_TERMINATE) {
        terminated(call, conversation);
    } else if (conversation->server) {
        user32_dde_served(call, conversation, message, lparam);
    } else if (message == GUI_WM_DDE_ACK) {
        acknowledged(call, conversation, lparam);
    } else if (message == GUI_WM_DDE_DATA && conversation->state == GuiDdeConnected) {
        data_came(call, conversation, lparam);
    }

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

    GuiDdeInstance *instance = given != 0 ? gui_dde_instance(dde, given) : NULL;

    if (instance != NULL) {
        /* Initialized again: its flags change (PROVISIONAL). */
        instance->flags = afCmd;
        answer = GUI_DMLERR_NO_ERROR;
    } else if (given == 0) {
        instance =
            gui_dde_instance_new(dde, call.context.pid, call.context.tid, pfnCallback, afCmd);
        answer = GUI_DMLERR_SYS_ERROR;

        uint32_t id = instance != NULL ? gui_dde_handle(&instance->head) : 0;
        uint32_t window =
            instance != NULL ? user32_dde_make_window(&call, USER32_DDE_CLASS, WS_POPUP, 0) : 0;

        instance = gui_dde_instance(dde, id);
        if (instance != NULL && window != 0 && process_copy_out(pidInst, &id, sizeof(id))) {
            instance->window = window;
            answer = GUI_DMLERR_NO_ERROR;
        } else if (instance != NULL) {
            gui_dde_free(dde, &instance->head);
            if (window != 0) {
                (void) user32_destroy_window(&call, window);
            }
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * The instance's conversations are over once each partner has answered its
 * WM_DDE_TERMINATE: the thread's messages are dispatched until then, so a
 * partner of its own hears XTYP_DISCONNECT before DdeUninitialize returns
 * (Q119DDS uninit). One whose window is gone is not waited for, nor is any
 * for ever.
 */
static void wait_for_partners(GuiCall *call, uint32_t id)
{
    uint32_t deadline = scheduler_ticks() + ENDING_TICKS;
    bool waiting = true;

    for (;;) {
        const GuiDdeInstance *instance = gui_dde_instance(dde, id);
        uint32_t cursor = 0;
        GuiDdeConversation *conversation =
            instance != NULL ? gui_dde_next_conversation(dde, instance, &cursor) : NULL;
        MSG message;

        if (conversation == NULL) {
            return;
        }
        waiting = waiting && (int32_t) (scheduler_ticks() - deadline) < 0;
        if (!waiting || conversation->partner == 0 ||
            user32_window(conversation->partner) == NULL) {
            user32_dde_drop_conversation(call, conversation);
        } else if (!user32_take_message(call, &message)) {
            user32_wait_for_input_until(call, deadline);
        } else if (message.message == WM_QUIT) {
            user32_post_quit(call, message.wParam);
            waiting = false;
        } else {
            (void) user32_dispatch(call, &message);
        }
    }
}

/*
 * Every conversation goes, its partner told; then the names, of which nobody
 * hears any more, the string handles' atoms, as many times as each was made,
 * and the instance's window. A later DdeGetLastError of its id answers
 * DMLERR_INVALIDPARAMETER (Q93DDE uninit).
 */
BOOL WINAPI u32_DdeUninitialize(DWORD idInst)
{
    GuiCall call;
    BOOL answer = FALSE;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeInstance *instance = gui_dde_instance(dde, idInst);

    if (instance != NULL && !instance->ending) {
        GuiDdeConversation *conversation;
        uint32_t cursor = 0;

        instance->ending = true;
        while ((conversation = gui_dde_next_conversation(dde, instance, &cursor)) != NULL) {
            if (conversation->state == GuiDdeConnected) {
                conversation->state = GuiDdeEnded;
                user32_dde_post(&call, conversation, GUI_WM_DDE_TERMINATE, 0);
            }
        }
        wait_for_partners(&call, idInst);
        instance = gui_dde_instance(dde, idInst);
    } else {
        instance = NULL;
    }
    if (instance != NULL) {
        uint32_t window = instance->window;

        while (instance->names != NULL) {
            user32_dde_delete_atom(gui_dde_name_release(dde, instance, 0));
        }
        while (instance->strings != NULL) {
            uint16_t atom = instance->strings->atom;

            (void) gui_dde_string_release(dde, instance, atom);
            user32_dde_delete_atom(atom);
        }
        gui_dde_free(dde, &instance->head);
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

    GuiDdeInstance *instance = gui_dde_instance(dde, idInst);

    if (instance == NULL) {
        atom = 0;
    } else if (psz == NULL || process_user_string(name, sizeof(name), psz) != UserAccessOk) {
        user32_dde_set_error(instance, GUI_DMLERR_INVALIDPARAMETER);
    } else if (name[0] != '\0') {
        atom = atoms_add(atoms_machine(), ATOMS_GLOBAL, name);
        if (atom != 0 && !gui_dde_string_add(dde, instance, atom)) {
            user32_dde_delete_atom(atom);
            atom = 0;
        }
        if (atom == 0) {
            user32_dde_set_error(instance, GUI_DMLERR_SYS_ERROR);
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

    GuiDdeInstance *instance = gui_dde_instance(dde, idInst);

    if (instance != NULL && hsz <= 0xFFFFU &&
        gui_dde_string_release(dde, instance, (uint16_t) hsz)) {
        user32_dde_delete_atom((uint16_t) hsz);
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

    GuiDdeInstance *instance = gui_dde_instance(dde, idInst);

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

/* Greater, equal or less as the handles are (Q119DDS cmp, where the texts have the same order). */
int WINAPI u32_DdeCmpStringHandles(DWORD hsz1, DWORD hsz2)
{
    return hsz1 == hsz2 ? 0 : hsz1 < hsz2 ? -1 : 1;
}

/*
 * WM_DDE_INITIATE to each top-level window, DDEML's own hidden ones among
 * them, in Z order, sent and answered before the next is asked, until one answers: the
 * walk stops at the first WM_DDE_ACK (Q93DDE both: s2 answered, and the
 * windows below it were never asked). Another thread's window is sent to as
 * SendMessageA sends between threads (ADR-202), and the answer it sends back
 * meanwhile reaches the conversation's window.
 */
static void ask_windows(GuiCall *call, uint32_t handle, uint32_t initiate)
{
    GuiWindowList list;
    GuiWindows *windows = &user32_desktop()->windows;
    const GuiWindow *window;

    gui_window_list_start(windows, &list);
    for (uint32_t depth = 0; (window = gui_window_at_depth(windows, depth)) != NULL; depth++) {
        if (window->owner_tid != 0) {
            gui_window_list_add(windows, &list, window);
        }
    }
    for (uint32_t index = 0; index < list.count; index++) {
        GuiDdeConversation *conversation = gui_dde_conversation(dde, handle);

        if (conversation == NULL || conversation->partner != 0) {
            return;
        }

        uint32_t client = conversation->window;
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

    GuiDdeInstance *instance = gui_dde_instance(dde, idInst);
    GuiDdeConversation *conversation =
        instance != NULL ? gui_dde_conversation_new(dde, instance) : NULL;
    uint32_t handle = conversation != NULL ? gui_dde_handle(&conversation->head) : 0;

    if (conversation != NULL) {
        uint32_t client = user32_dde_make_window(&call, USER32_DDE_CLIENT_CLASS, USER32_DDE_CHILD,
                                                 instance->window);

        conversation = gui_dde_conversation(dde, handle);
        if (conversation != NULL && client != 0) {
            conversation->window = client;
            conversation->service = (uint16_t) hszService;
            conversation->topic = (uint16_t) hszTopic;
            ask_windows(&call, handle, (hszService & 0xFFFFU) | ((hszTopic & 0xFFFFU) << 16));
        } else if (client != 0) {
            (void) user32_destroy_window(&call, client);
        }
    }

    conversation = gui_dde_conversation(dde, handle);
    instance = gui_dde_instance(dde, idInst);
    if (conversation != NULL && conversation->partner != 0) {
        conversation->state = GuiDdeConnected;
        /* A name it did not give is the one its server answered with. */
        if (conversation->service == 0) {
            conversation->service = conversation->partner_service;
        }
        if (conversation->topic == 0) {
            conversation->topic = conversation->partner_topic;
        }
        user32_dde_set_error(instance, GUI_DMLERR_NO_ERROR);
        answer = handle;
    } else {
        if (conversation != NULL) {
            user32_dde_drop_conversation(&call, conversation);
        }
        user32_dde_set_error(instance, GUI_DMLERR_NO_CONV_ESTABLISHED);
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

    if (global == NULL || total == 0 || cbData > BLOCK_MAX ||
        global_alloc(global, BLOCK_FLAGS | GLOBAL_FLAG_ZEROINIT, rounded, &block) != GlobalOk) {
        return 0;
    }
    if (global_lock(global, block, &pointer) != GlobalOk || pointer == 0) {
        (void) global_free(global, block);
        return 0;
    }

    bool copied =
        (head_size == 0 || process_copy_out((void *) (uintptr_t) pointer, head, head_size)) &&
        copy_bytes(pointer + head_size, pData, cbData);

    (void) global_unlock(global, block, &locked);
    if (!copied) {
        (void) global_free(global, block);
        return 0;
    }

    return block;
}

bool user32_dde_read_header(uint32_t block, uint32_t *flags_out, uint16_t *format_out)
{
    GlobalMemory *global = process_global_memory();
    uint8_t head[USER32_DDE_HEADER];
    uint32_t pointer = 0;
    uint32_t size = 0;
    bool locked;

    if (global == NULL || global_size(global, block, &size) != GlobalOk || size < sizeof(head) ||
        global_lock(global, block, &pointer) != GlobalOk || pointer == 0) {
        return false;
    }

    bool read = process_copy_in(head, (const void *) (uintptr_t) pointer, sizeof(head));

    (void) global_unlock(global, block, &locked);
    *flags_out = read ? (uint32_t) head[0] | ((uint32_t) head[1] << 8) : 0;
    *format_out = read ? (uint16_t) (head[2] | (head[3] << 8)) : 0;

    return read;
}

uint32_t user32_dde_lend_data(const GuiCall *call, uint32_t block, uint32_t offset)
{
    GlobalMemory *global = process_global_memory();
    uint32_t size = 0;

    if (global == NULL || global_size(global, block, &size) != GlobalOk || size < offset) {
        return 0;
    }

    GuiDdeData *data = gui_dde_data_new(dde, call->context.pid, block, size - offset);

    if (data == NULL) {
        return 0;
    }
    data->offset = offset;
    data->lent = true;

    return gui_dde_handle(&data->head);
}

uint32_t user32_dde_block_of_data(const GuiCall *call, uint32_t handle, bool header, uint32_t flags,
                                  uint16_t format)
{
    GlobalMemory *global = process_global_memory();
    GuiDdeData *data = gui_dde_data(dde, call->context.pid, handle);
    const uint8_t head[USER32_DDE_HEADER] = {(uint8_t) flags, (uint8_t) (flags >> 8),
                                             (uint8_t) format, (uint8_t) (format >> 8)};
    uint32_t before = header ? sizeof(head) : 0;
    uint32_t pointer = 0;
    uint32_t block = 0;
    bool locked;

    if (data == NULL || global == NULL || global_lock(global, data->block, &pointer) != GlobalOk ||
        pointer == 0) {
        return 0;
    }
    if (data->owned || data->lent || data->offset != before) {
        block = make_block(head, before, pointer + data->offset, data->size);
        (void) global_unlock(global, data->block, &locked);
        if (!data->owned) {
            user32_dde_free_data(call, handle);
        }
        return block;
    }

    /* Nobody else's, and with room for the header where it is to be: the block itself goes. */
    bool ready = before == 0 || process_copy_out((void *) (uintptr_t) pointer, head, before);

    (void) global_unlock(global, data->block, &locked);
    if (!ready) {
        return 0;
    }
    block = data->block;
    gui_dde_free(dde, &data->head);

    return block;
}

/*
 * The thread's messages are dispatched while it waits (Q93DDE: during=1),
 * until the conversation's window has the transaction's answer or the
 * timeout ends the wait; a WM_QUIT taken meanwhile is put back and ends it
 * too.
 */
static bool wait_for_answer(GuiCall *call, uint32_t conversation_handle,
                            uint32_t transaction_handle, uint32_t deadline)
{
    for (;;) {
        const GuiDdeConversation *conversation = gui_dde_conversation(dde, conversation_handle);
        const GuiDdeTransaction *transaction = gui_dde_transaction_named(dde, transaction_handle);
        MSG message;

        if (conversation == NULL || conversation->state != GuiDdeConnected || transaction == NULL) {
            return false;
        }
        if (transaction->answered) {
            return true;
        }
        if (user32_take_message(call, &message)) {
            if (message.message == WM_QUIT) {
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
 * (Q97DDE2 evb: hd=0x2000), in blocks the lParam carries by token. An
 * execute's and a poke's data may be a data handle. Each message gives its
 * partner a reference to the item's atom, which comes back with the answer.
 * False when its block cannot be made.
 */
static bool send_transaction(const GuiCall *call, const GuiDdeConversation *conversation,
                             GuiDdeTransaction *transaction, uint32_t flags, DWORD pData,
                             DWORD cbData)
{
    uint32_t pid = call->context.pid;
    uint32_t type = transaction->type;
    uint32_t item = transaction->item;
    uint32_t format = transaction->format;
    uint8_t head[USER32_DDE_HEADER] = {0, 0, (uint8_t) format, (uint8_t) (format >> 8)};
    uint32_t message;
    uint32_t lparam;
    uint32_t block = 0;
    uint32_t head_flags = USER32_DDE_FRELEASE;

    switch (type) {
    case XTYP_EXECUTE:
        block = cbData == SIZE_OF_HANDLE ? user32_dde_block_of_data(call, pData, false, 0, 0)
                                         : make_block(NULL, 0, pData, cbData);
        message = GUI_WM_DDE_EXECUTE;
        lparam = block;
        break;
    case XTYP_POKE:
    case XTYP_ADVSTART:
        if (type == XTYP_ADVSTART) {
            head_flags |= ((flags & XTYPF_ACKREQ) != 0 ? USER32_DDE_FACKREQ : 0U) |
                          ((flags & XTYPF_NODATA) != 0 ? USER32_DDE_FDEFERUPD : 0U);
        }
        head[0] = (uint8_t) head_flags;
        head[1] = (uint8_t) (head_flags >> 8);
        if (type == XTYP_POKE && cbData == SIZE_OF_HANDLE) {
            block = user32_dde_block_of_data(call, pData, true, head_flags, (uint16_t) format);
        } else {
            block = make_block(head, USER32_DDE_HEADER, type == XTYP_POKE ? pData : 0,
                               type == XTYP_POKE ? cbData : 0);
        }
        message = type == XTYP_POKE ? GUI_WM_DDE_POKE : GUI_WM_DDE_ADVISE;
        lparam = gui_dde_pack(dde, pid, message, block, item, true, false);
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
    transaction->block = block;
    if (type != XTYP_EXECUTE) {
        (void) user32_dde_add_atom((uint16_t) item);
    }
    user32_dde_post(call, conversation, message, lparam);

    return true;
}

/*
 * A transaction sent is waited for, and answers as DdeClientTransaction does.
 * One whose time is over is given up; so is one whose conversation ends.
 */
static DWORD wait_for_transaction(GuiCall *call, GuiDdeConversation *conversation,
                                  GuiDdeTransaction *transaction, DWORD dwTimeout, DWORD pdwResult)
{
    uint32_t id = gui_dde_handle(&conversation->instance->head);
    uint32_t conversation_handle = gui_dde_handle(&conversation->head);
    uint32_t transaction_handle = gui_dde_handle(&transaction->head);
    uint32_t type = transaction->type;
    uint32_t deadline =
        scheduler_ticks() + (dwTimeout + MILLISECONDS_PER_TICK - 1) / MILLISECONDS_PER_TICK;
    DWORD answer = 0;

    conversation->instance->waiting = true;

    bool answered = wait_for_answer(call, conversation_handle, transaction_handle, deadline);
    GuiDdeInstance *instance = gui_dde_instance(dde, id);

    if (instance != NULL) {
        instance->waiting = false;
    }
    conversation = gui_dde_conversation(dde, conversation_handle);
    transaction = gui_dde_transaction_named(dde, transaction_handle);
    if (conversation == NULL || transaction == NULL) {
        return 0;
    }
    if (!answered) {
        transaction->given_up = true;
        user32_dde_set_error(instance, conversation->state == GuiDdeConnected
                                           ? timeout_error(type)
                                           : GUI_DMLERR_INVALIDPARAMETER);
        return 0;
    }
    if (transaction->data != 0) {
        answer = transaction->data;
        transaction->data = 0;
        user32_dde_set_error(instance, GUI_DMLERR_NO_ERROR);
    } else {
        uint32_t error = 0;
        uint16_t status = transaction->status;

        answer = gui_dde_ack_result(status, &error);
        user32_dde_set_error(instance, error);
        if (pdwResult != 0) {
            (void) process_copy_out((void *) (uintptr_t) pdwResult, &status, sizeof(status));
        }
    }
    drop_transaction(call, conversation, transaction);

    return answer;
}

/*
 * XTYP_EXECUTE, XTYP_REQUEST, XTYP_POKE, XTYP_ADVSTART and XTYP_ADVSTOP.
 * Q93DDE and Q97DDE2: a transaction acknowledged answers 1 and writes the
 * status in *pdwResult's low word, its high word left alone, and so does one
 * refused (Q119DDS nothing); a request answers its data's handle and leaves
 * *pdwResult; refused 0 and DMLERR_NOTPROCESSED, busy 0 and DMLERR_BUSY, unanswered within the
 * timeout 0 and the type's own timeout error with *pdwResult untouched; a conversation its partner
 * ended, or none, DMLERR_INVALIDPARAMETER at once. TIMEOUT_ASYNC answers 1 and the transaction's id
 * in *pdwResult at once, and the callback hears XTYP_XACT_COMPLETE when the answer comes; others
 * may be on their way meanwhile. An instance waits for one transaction at a time, as its
 * documentation says (PROVISIONAL).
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
    bool execute = type == XTYP_EXECUTE;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeConversation *conversation = gui_dde_conversation(dde, hConv);
    GuiDdeInstance *instance =
        conversation != NULL ? conversation->instance : user32_dde_thread_instance(&call);

    if (conversation == NULL || conversation->state != GuiDdeConnected || !known ||
        (!execute && (hszItem == 0 || hszItem > 0xFFFFU))) {
        user32_dde_set_error(instance, GUI_DMLERR_INVALIDPARAMETER);
    } else if (dwTimeout != TIMEOUT_ASYNC && instance->waiting) {
        user32_dde_set_error(instance, GUI_DMLERR_REENTRANCY);
    } else {
        GuiDdeTransaction *transaction =
            gui_dde_transaction_new(dde, conversation, type, execute ? 0 : (uint16_t) wFmt,
                                    execute ? 0 : (uint16_t) hszItem);

        if (transaction == NULL) {
            user32_dde_set_error(instance, GUI_DMLERR_MEMORY_ERROR);
        } else if (!send_transaction(&call, conversation, transaction, wType, pData, cbData)) {
            drop_transaction(&call, conversation, transaction);
            user32_dde_set_error(instance, GUI_DMLERR_MEMORY_ERROR);
        } else if (dwTimeout == TIMEOUT_ASYNC) {
            uint32_t id = gui_dde_transaction_id(instance);

            transaction->id = id;
            user32_dde_set_error(instance, GUI_DMLERR_NO_ERROR);
            if (pdwResult != 0) {
                (void) process_copy_out((void *) (uintptr_t) pdwResult, &id, sizeof(id));
            }
            answer = 1;
        } else {
            answer = wait_for_transaction(&call, conversation, transaction, dwTimeout, pdwResult);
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

    GuiDdeConversation *conversation = gui_dde_conversation(dde, hConv);

    if (conversation != NULL && conversation->state == GuiDdeConnected) {
        conversation->state = GuiDdeEnded;
        user32_dde_post(&call, conversation, GUI_WM_DDE_TERMINATE, 0);
        user32_dde_set_error(conversation->instance, GUI_DMLERR_NO_ERROR);
        answer = TRUE;
    } else if (conversation != NULL) {
        user32_dde_set_error(conversation->instance, GUI_DMLERR_NO_CONV_ESTABLISHED);
        user32_dde_drop_conversation(&call, conversation);
    } else {
        user32_dde_set_error(user32_dde_thread_instance(&call), GUI_DMLERR_NO_CONV_ESTABLISHED);
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * A data handle over a block with room for a message's header before the
 * bytes, which is rounded as every block of DDEML's is, so DdeGetData
 * answers more than was given (Q119DDS make: 28 for 5 bytes and for none).
 * What was not given is whatever the memory held. With no format there is
 * no header, as for an execute (PROVISIONAL).
 */
DWORD WINAPI u32_DdeCreateDataHandle(DWORD idInst, DWORD pSrc, DWORD cb, DWORD cbOff, DWORD hszItem,
                                     DWORD wFmt, DWORD afCmd)
{
    GuiCall call;
    GlobalMemory *global = process_global_memory();
    uint32_t offset = wFmt != 0 ? USER32_DDE_HEADER : 0;
    uint32_t handle = 0;
    uint32_t block = 0;
    uint32_t pointer = 0;
    uint32_t size = 0;
    bool locked;

    (void) hszItem;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeInstance *instance = gui_dde_instance(dde, idInst);

    if (instance == NULL) {
        handle = 0;
    } else if (global == NULL || cb > BLOCK_MAX || cbOff > BLOCK_MAX - cb ||
               global_alloc(global, BLOCK_FLAGS,
                            (offset + cb + cbOff + BLOCK_GRANULE - 1) / BLOCK_GRANULE *
                                BLOCK_GRANULE,
                            &block) != GlobalOk) {
        user32_dde_set_error(instance, GUI_DMLERR_MEMORY_ERROR);
    } else {
        bool copied = global_size(global, block, &size) == GlobalOk &&
                      global_lock(global, block, &pointer) == GlobalOk && pointer != 0 &&
                      (pSrc == 0 || copy_bytes(pointer + offset + cbOff, pSrc, cb));
        GuiDdeData *data =
            copied ? gui_dde_data_new(dde, call.context.pid, block, size - offset) : NULL;

        (void) global_unlock(global, block, &locked);
        if (data != NULL) {
            data->offset = offset;
            data->owned = (afCmd & HDATA_APPOWNED) != 0;
            handle = gui_dde_handle(&data->head);
        } else {
            (void) global_free(global, block);
            user32_dde_set_error(instance,
                                 copied ? GUI_DMLERR_MEMORY_ERROR : GUI_DMLERR_INVALIDPARAMETER);
        }
    }

    gui_gateway_leave(&call);

    return handle;
}

/*
 * A request's data handle goes, its block with it; an execute's answer, 0 or
 * 1, holds nothing to free (Q93DDE freed), and is TRUE too.
 */
BOOL WINAPI u32_DdeFreeDataHandle(DWORD hData)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDde);

    user32_dde_free_data(&call, hData);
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

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeData *data = gui_dde_data(dde, call.context.pid, hData);
    GlobalMemory *global = process_global_memory();
    uint32_t pointer = 0;
    bool locked;

    if (data == NULL || global == NULL) {
        user32_dde_set_error(user32_dde_thread_instance(&call), GUI_DMLERR_INVALIDPARAMETER);
    } else if (pDst == 0) {
        answer = data->size;
    } else if (cbOff < data->size && data->size != 0 &&
               global_lock(global, data->block, &pointer) == GlobalOk && pointer != 0) {
        uint32_t count = data->size - cbOff < cbMax ? data->size - cbOff : cbMax;
        bool copied = copy_bytes(pDst, pointer + data->offset + cbOff, count);

        (void) global_unlock(global, data->block, &locked);
        answer = copied ? count : 0;
    }

    gui_gateway_leave(&call);

    return answer;
}

UINT WINAPI u32_DdeGetLastError(DWORD idInst)
{
    return gui_dde_take_error(dde, idInst);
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

    return gui_dde_pack(dde, pid, msg, uiLo, uiHi, is_block(uiLo), is_block(uiHi));
}

BOOL WINAPI u32_UnpackDDElParam(DWORD msg, DWORD lParam, DWORD *puiLo, DWORD *puiHi)
{
    uint32_t low = 0;
    uint32_t high = 0;

    if (!gui_dde_unpack(dde, msg, lParam, &low, &high)) {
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

/* What an object of a process that ends holds outside its own memory. */
static void object_gone(void *object, void *context)
{
    GuiDdeObject *gone = object;
    const uint32_t *pid = context;
    const GuiWindow *partner = NULL;

    switch (gone->head.type) {
    case GuiDdeTypeString:
        for (; gone->string.count != 0; gone->string.count--) {
            user32_dde_delete_atom(gone->string.atom);
        }
        break;
    case GuiDdeTypeConversation:
        /* Another process's end hears of it; one of its own goes with it. */
        partner = user32_window(gone->conversation.partner);
        if (gone->conversation.state == GuiDdeConnected && partner != NULL &&
            partner->owner_pid != *pid) {
            (void) user32_post_window(gone->conversation.partner, GUI_WM_DDE_TERMINATE,
                                      gone->conversation.window, 0);
        }
        user32_dde_delete_atom(gone->conversation.partner_service);
        user32_dde_delete_atom(gone->conversation.partner_topic);
        break;
    case GuiDdeTypeName:
        user32_dde_delete_atom(gone->name.atom);
        break;
    case GuiDdeTypeCarry:
        user32_dde_carry_gone(&gone->carry);
        break;
    case GuiDdeTypeInstance:
    case GuiDdeTypeTransaction:
    case GuiDdeTypeLink:
    case GuiDdeTypeData:
    case GuiDdeTypeCopy:
    default:
        break;
    }
}

void user32_dde_release_owner(uint32_t pid)
{
    gui_dde_release_owner(dde, pid, object_gone, &pid);
}

uint32_t user32_dde_live(void)
{
    return gui_dde_live(dde);
}
