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
#include "global_memory.h"
#include "gui_dde.h"
#include "gui_gateway.h"
#include "libk.h"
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
#define TIMEOUT_ASYNC 0xFFFFFFFFU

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
        .window_class = gui_class_find(&user32_desktop()->classes, call->context.pid, class_name),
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

    if (conversation == NULL || (message != GUI_WM_DDE_ACK && message != GUI_WM_DDE_TERMINATE)) {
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
        if (wparam != conversation->partner) {
            return 0;
        }
        if (conversation->waiting && !conversation->answered) {
            conversation->answered = true;
            conversation->status = (uint16_t) (lparam & 0xFFFFU);
            free_block(conversation->block);
            conversation->block = 0;
        } else if (conversation->late_block != 0) {
            free_block(conversation->late_block);
            conversation->late_block = 0;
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

/* The bytes of an execute, in a block of the caller's Global memory. */
static uint32_t make_block(DWORD pData, DWORD cbData)
{
    GlobalMemory *global = process_global_memory();
    uint32_t rounded = (cbData + BLOCK_GRANULE - 1) / BLOCK_GRANULE * BLOCK_GRANULE;
    uint32_t block = 0;
    uint32_t pointer = 0;
    bool locked;
    uint8_t chunk[COPY_CHUNK];
    bool copied = true;

    if (global == NULL || cbData == 0 || cbData > BLOCK_MAX ||
        global_alloc(global, BLOCK_FLAGS, rounded, &block) != GlobalOk) {
        return 0;
    }
    if (global_lock(global, block, &pointer) != GlobalOk || pointer == 0) {
        (void) global_free(global, block);
        return 0;
    }
    for (uint32_t offset = 0; copied && offset < cbData; offset += COPY_CHUNK) {
        uint32_t length = cbData - offset < COPY_CHUNK ? cbData - offset : COPY_CHUNK;

        copied = process_copy_in(chunk, (const void *) (uintptr_t) (pData + offset), length) &&
                 process_copy_out((void *) (uintptr_t) (pointer + offset), chunk, length);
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
 * until the conversation's window has the acknowledgement or the timeout
 * ends the wait; a WM_QUIT taken meanwhile is put back and ends it too.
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

/*
 * XTYP_EXECUTE alone (PROVISIONAL: the other transactions are refused with
 * DMLERR_INVALIDPARAMETER, and TIMEOUT_ASYNC too). Q93DDE: acknowledged, 1
 * and the status in *pdwResult's low word, its high word left alone; refused
 * 0 and DMLERR_NOTPROCESSED, busy 0 and DMLERR_BUSY, unanswered within the
 * timeout 0 and DMLERR_EXECACKTIMEOUT with *pdwResult untouched; a
 * conversation its partner ended, or none, DMLERR_INVALIDPARAMETER at once.
 */
DWORD WINAPI u32_DdeClientTransaction(DWORD pData, DWORD cbData, DWORD hConv, DWORD hszItem,
                                      DWORD wFmt, DWORD wType, DWORD dwTimeout, DWORD pdwResult)
{
    GuiCall call;
    DWORD answer = 0;

    (void) hszItem;
    (void) wFmt;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDde *state = dde_state();
    GuiDdeConversation *conversation = gui_dde_conversation(state, hConv);
    GuiDdeInstance *instance =
        conversation != NULL ? instance_of(conversation) : thread_instance(&call);
    uint32_t block = 0;

    if (conversation == NULL || conversation->state != GuiDdeConnected || conversation->waiting ||
        wType != XTYP_EXECUTE || dwTimeout == TIMEOUT_ASYNC) {
        set_error(instance, GUI_DMLERR_INVALIDPARAMETER);
    } else if ((block = make_block(pData, cbData)) == 0) {
        set_error(instance, GUI_DMLERR_MEMORY_ERROR);
    } else {
        uint32_t deadline =
            scheduler_ticks() + (dwTimeout + MILLISECONDS_PER_TICK - 1) / MILLISECONDS_PER_TICK;

        conversation->waiting = true;
        conversation->answered = false;
        conversation->block = block;
        post(&call, conversation->partner, GUI_WM_DDE_EXECUTE, conversation->client, block);

        bool answered = wait_for_answer(&call, hConv, deadline);

        conversation = gui_dde_conversation(state, hConv);
        if (conversation != NULL) {
            instance = instance_of(conversation);
            conversation->waiting = false;
            if (answered) {
                uint32_t error = 0;
                uint16_t status = conversation->status;

                answer = gui_dde_ack_result(status, &error);
                set_error(instance, error);
                if (pdwResult != 0) {
                    (void) process_copy_out((void *) (uintptr_t) pdwResult, &status,
                                            sizeof(status));
                }
            } else {
                conversation->late_block = conversation->block;
                conversation->block = 0;
                set_error(instance, conversation->state == GuiDdeConnected
                                        ? GUI_DMLERR_EXECACKTIMEOUT
                                        : GUI_DMLERR_INVALIDPARAMETER);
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

/* An execute's answer is 0 or 1 and holds nothing to free (Q93DDE freed). */
BOOL WINAPI u32_DdeFreeDataHandle(DWORD hData)
{
    (void) hData;

    return TRUE;
}

UINT WINAPI u32_DdeGetLastError(DWORD idInst)
{
    return gui_dde_take_error(dde_state(), idInst);
}

DWORD WINAPI u32_PackDDElParam(DWORD msg, DWORD uiLo, DWORD uiHi)
{
    return gui_dde_pack(msg, uiLo, uiHi);
}

BOOL WINAPI u32_UnpackDDElParam(DWORD msg, DWORD lParam, DWORD *puiLo, DWORD *puiHi)
{
    uint32_t low = 0;
    uint32_t high = 0;

    if (!gui_dde_unpack(msg, lParam, &low, &high)) {
        return FALSE;
    }
    if ((puiLo != NULL && !process_copy_out(puiLo, &low, sizeof(low))) ||
        (puiHi != NULL && !process_copy_out(puiHi, &high, sizeof(high)))) {
        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI u32_FreeDDElParam(DWORD msg, DWORD lParam)
{
    (void) msg;
    (void) lParam;

    return TRUE;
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
}

uint32_t user32_dde_live(void)
{
    return gui_dde_live(dde_state());
}
