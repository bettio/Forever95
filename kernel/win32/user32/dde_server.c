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
#include "global_memory.h"
#include "gui_dde.h"
#include "gui_gateway.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"
#include "user_access.h"

/*
 * DDEML's server (ADR-813), as Q119DDS and Q119DDR measured it. An
 * instance's window is asked for a service with WM_DDE_INITIATE like any
 * other, and its callback says whether it takes the conversation. That is a
 * DMGServerClass window, whose messages become the callback's transactions
 * and whose answers its messages.
 *
 * An item's atom goes round: the client gives each message a reference to
 * it, and the answer takes the same one back.
 */

#define XTYP_CONNECT_CONFIRM 0x8072U
#define XTYP_REGISTER 0x80A2U
#define XTYP_UNREGISTER 0x80D2U
#define XTYP_WILDCONNECT 0x20E2U
#define XTYP_ADVREQ 0x2022U

/* DdeNameService's commands. */
#define DNS_REGISTER 0x0001U
#define DNS_UNREGISTER 0x0002U
#define DNS_FILTERON 0x0004U
#define DNS_FILTEROFF 0x0008U

/* A callback that wants the conversation held up, which is not built: as if it had no answer. */
#define CBR_BLOCK 0xFFFFFFFFU
/* What XTYP_ADVREQ is told of a change that waited for an acknowledgement. */
#define CADV_LATEACK 0xFFFFU

/* A service and a topic that a wild connection may have. */
typedef struct
{
    uint32_t service;
    uint32_t topic;
} StringPair;

/* ":(XXXX)", which tells an instance's name from another's of the same service. */
#define INSTANCE_SUFFIX 8U

/* The conversation a client's window and an instance's callback have agreed on; false for none. */
static bool open_conversation(GuiCall *call, uint32_t id, uint32_t client, uint16_t service,
                              uint16_t topic)
{
    GuiDde *dde = user32_dde_state();
    GuiDdeInstance *instance = gui_dde_instance(dde, id);
    GuiDdeConversation *conversation =
        instance != NULL ? gui_dde_conversation_new(dde, instance) : NULL;

    if (conversation == NULL) {
        return false;
    }

    uint32_t handle = gui_dde_handle(&conversation->head);
    uint32_t taken = 0;

    conversation->server = true;
    conversation->partner = client;
    conversation->service = user32_dde_add_atom(service);
    conversation->topic = user32_dde_add_atom(topic);
    conversation->partner_service = conversation->service;
    conversation->partner_topic = conversation->topic;

    uint32_t window =
        user32_dde_make_window(call, USER32_DDE_SERVER_CLASS, USER32_DDE_CHILD, instance->window);

    conversation = gui_dde_conversation(dde, handle);
    if (conversation == NULL) {
        return false;
    }
    conversation->window = window;
    if (window == 0) {
        user32_dde_drop_conversation(call, conversation);
        return false;
    }
    conversation->state = GuiDdeConnected;

    uint32_t given =
        (uint32_t) user32_dde_add_atom(service) | ((uint32_t) user32_dde_add_atom(topic) << 16);

    if (!user32_send_any(call, client, GUI_WM_DDE_ACK, window, given, &taken)) {
        user32_dde_delete_atom((uint16_t) given);
        user32_dde_delete_atom((uint16_t) (given >> 16));
        conversation = gui_dde_conversation(dde, handle);
        if (conversation != NULL) {
            user32_dde_drop_conversation(call, conversation);
        }
        return false;
    }
    conversation = gui_dde_conversation(dde, handle);
    if (conversation != NULL && (conversation->instance->flags & CBF_SKIP_CONNECT_CONFIRMS) == 0) {
        (void) user32_dde_call_back(call, conversation, XTYP_CONNECT_CONFIRM, 0,
                                    conversation->service, 0, 0, 0);
    }

    return true;
}

/* The pair at @p index of a wild connection's data; false past the last or at the empty one. */
static bool read_pair(const GuiCall *call, uint32_t handle, uint32_t index, StringPair *pair_out)
{
    GlobalMemory *global = process_global_memory();
    const GuiDdeData *data = gui_dde_data(user32_dde_state(), call->context.pid, handle);
    uint32_t pointer = 0;
    bool locked;

    if (data == NULL || global == NULL || index >= data->size / sizeof(*pair_out) ||
        global_lock(global, data->block, &pointer) != GlobalOk || pointer == 0) {
        return false;
    }
    pointer += data->offset + index * sizeof(*pair_out);

    bool read = process_copy_in(pair_out, (const void *) (uintptr_t) pointer, sizeof(*pair_out));

    (void) global_unlock(global, data->block, &locked);

    return read && pair_out->service != 0 && pair_out->topic != 0;
}

/*
 * A client that names no service, or no topic, is given those of the
 * callback's list: each pair a conversation, but for a client of DDEML's,
 * which takes one (Q119DDS any topic, anyone).
 */
static void open_each(GuiCall *call, uint32_t id, uint32_t client, uint32_t handle)
{
    StringPair pair;

    for (uint32_t index = 0; read_pair(call, handle, index, &pair); index++) {
        bool open =
            open_conversation(call, id, client, (uint16_t) pair.service, (uint16_t) pair.topic);

        if (open && gui_dde_conversation_of_window(user32_dde_state(), client) != NULL) {
            break;
        }
    }
    user32_dde_forget_data(call, handle);
}

void user32_dde_initiated(GuiCall *call, GuiDdeInstance *instance, uint32_t client, uint32_t lparam)
{
    uint16_t service = (uint16_t) lparam;
    uint16_t topic = (uint16_t) (lparam >> 16);
    const GuiDdeConversation *partner = gui_dde_conversation_of_window(user32_dde_state(), client);
    bool same = partner != NULL && partner->instance == instance;
    bool wild = service == 0 || topic == 0;
    uint32_t id = gui_dde_handle(&instance->head);
    const User32DdeContext context = USER32_DDE_CONTEXT;
    const uint32_t arguments[USER32_DDE_ARGUMENTS] = {
        wild ? XTYP_WILDCONNECT : XTYP_CONNECT, 0, 0, topic, service, 0, 0, same ? 1 : 0};

    if (instance->ending || (instance->flags & (APPCMD_CLIENTONLY | CBF_FAIL_CONNECTIONS)) != 0 ||
        (same && (instance->flags & CBF_FAIL_SELFCONNECTIONS) != 0) ||
        !gui_dde_serves(instance, service)) {
        return;
    }

    uint32_t answer =
        user32_dde_call_instance(call, instance, arguments, partner != NULL ? &context : NULL);

    if (answer == 0 || answer == CBR_BLOCK) {
        return;
    }
    if (wild) {
        open_each(call, id, client, answer);
    } else {
        (void) open_conversation(call, id, client, service, topic);
    }
}

/* A callback's data on its way to the client; false when it gave none. */
static bool send_data(const GuiCall *call, const GuiDdeConversation *conversation, uint32_t handle,
                      uint32_t flags, uint16_t format, uint16_t item, uint32_t *block_out)
{
    uint32_t block =
        handle == 0 || handle == CBR_BLOCK
            ? 0
            : user32_dde_block_of_data(call, handle, true, flags | USER32_DDE_FRELEASE, format);

    *block_out = block;
    if (block == 0) {
        return false;
    }
    user32_dde_post(call, conversation, GUI_WM_DDE_DATA,
                    gui_dde_pack(user32_dde_state(), call->context.pid, GUI_WM_DDE_DATA, block,
                                 item, true, false));

    return true;
}

static void requested(const GuiCall *call, const GuiDdeConversation *conversation, uint32_t lparam)
{
    uint32_t handle = gui_dde_handle(&conversation->head);
    uint16_t format = (uint16_t) lparam;
    uint16_t item = (uint16_t) (lparam >> 16);
    uint32_t block;
    uint32_t data =
        (conversation->instance->flags & CBF_FAIL_REQUESTS) != 0
            ? 0
            : user32_dde_call_back(call, conversation, XTYP_REQUEST, format, item, 0, 0, 0);

    conversation = gui_dde_conversation(user32_dde_state(), handle);
    if (conversation == NULL) {
        user32_dde_forget_data(call, data);
    } else if (!send_data(call, conversation, data, USER32_DDE_FRESPONSE, format, item, &block)) {
        user32_dde_acknowledge(call, conversation, 0, item, false);
    }
}

/*
 * What a transaction with a block gets from the callback, told of the bytes
 * past @p offset; the block is the message's still.
 */
static uint32_t told_of_block(const GuiCall *call, const GuiDdeConversation *conversation,
                              uint32_t type, uint16_t format, uint16_t item, uint32_t block,
                              uint32_t offset)
{
    uint32_t data = user32_dde_lend_data(call, block, offset);
    uint32_t answer = 0;

    if (data != 0) {
        answer = user32_dde_call_back(call, conversation, type, format, item, data, 0, 0);
        user32_dde_free_data(call, data);
    }

    return answer == CBR_BLOCK ? 0 : answer;
}

static void poked(const GuiCall *call, const GuiDdeConversation *conversation, uint32_t lparam)
{
    uint32_t handle = gui_dde_handle(&conversation->head);
    uint32_t block = 0;
    uint32_t item = lparam >> 16;
    uint32_t flags = 0;
    uint16_t format = 0;
    uint32_t status = 0;

    if (gui_dde_unpack(user32_dde_state(), GUI_WM_DDE_POKE, lparam, &block, &item) &&
        user32_dde_read_header(block, &flags, &format) &&
        (conversation->instance->flags & CBF_FAIL_POKES) == 0) {
        status = told_of_block(call, conversation, XTYP_POKE, format, (uint16_t) item, block,
                               USER32_DDE_HEADER);
    }
    if ((status & GUI_DDE_FACK) != 0 && (flags & USER32_DDE_FRELEASE) != 0) {
        user32_dde_free_block(block);
    }
    conversation = gui_dde_conversation(user32_dde_state(), handle);
    if (conversation != NULL) {
        user32_dde_acknowledge(call, conversation, status, item, false);
    }
}

/* The block stays the client's, which the acknowledgement names it to. */
static void executed(const GuiCall *call, const GuiDdeConversation *conversation, uint32_t block)
{
    uint32_t handle = gui_dde_handle(&conversation->head);
    uint32_t status = (conversation->instance->flags & CBF_FAIL_EXECUTES) != 0
                          ? 0
                          : told_of_block(call, conversation, XTYP_EXECUTE, 0, 0, block, 0);

    conversation = gui_dde_conversation(user32_dde_state(), handle);
    if (conversation != NULL) {
        user32_dde_acknowledge(call, conversation, status, block, true);
    }
}

static void advise_asked(const GuiCall *call, GuiDdeConversation *conversation, uint32_t lparam)
{
    GuiDde *dde = user32_dde_state();
    uint32_t handle = gui_dde_handle(&conversation->head);
    uint32_t block = 0;
    uint32_t item = lparam >> 16;
    uint32_t flags = 0;
    uint16_t format = 0;
    uint32_t taken = 0;

    if (gui_dde_unpack(dde, GUI_WM_DDE_ADVISE, lparam, &block, &item) &&
        user32_dde_read_header(block, &flags, &format) &&
        (conversation->instance->flags & CBF_FAIL_ADVISES) == 0) {
        taken = user32_dde_call_back(call, conversation, XTYP_ADVSTART, format, item, 0, 0, 0);
    }
    conversation = gui_dde_conversation(dde, handle);

    GuiDdeLink *link = conversation != NULL && taken != 0 && taken != CBR_BLOCK
                           ? gui_dde_link_add(dde, conversation, (uint16_t) item, format)
                           : NULL;

    if (link != NULL) {
        link->no_data = (flags & USER32_DDE_FDEFERUPD) != 0;
        link->one_by_one = (flags & USER32_DDE_FACKREQ) != 0;
        if ((flags & USER32_DDE_FRELEASE) != 0) {
            user32_dde_free_block(block);
        }
    }
    if (conversation != NULL) {
        user32_dde_acknowledge(call, conversation, link != NULL ? GUI_DDE_FACK : 0, item, false);
    }
}

/*
 * No item is every link, each stopped and none named in the acknowledgement;
 * the callback is told the message's atom where there is one (Q119DDR
 * unadvise, unadvise all).
 */
static void advise_stopped(const GuiCall *call, GuiDdeConversation *conversation, uint32_t lparam)
{
    GuiDde *dde = user32_dde_state();
    uint32_t handle = gui_dde_handle(&conversation->head);
    uint16_t format = (uint16_t) lparam;
    uint16_t item = (uint16_t) (lparam >> 16);
    uint32_t status = item == 0 ? GUI_DDE_FACK : 0;
    GuiDdeLink *link;

    while (conversation != NULL &&
           (link = item == 0 ? conversation->links : gui_dde_link(conversation, item, format)) !=
               NULL) {
        uint16_t stopped = link->item;
        uint16_t as = link->format;

        user32_dde_free_block(link->block);
        gui_dde_link_free(dde, conversation, link);
        status = GUI_DDE_FACK;
        (void) user32_dde_call_back(call, conversation, XTYP_ADVSTOP, as, stopped, 0, 0, item);
        conversation = gui_dde_conversation(dde, handle);
    }
    if (conversation != NULL) {
        user32_dde_acknowledge(call, conversation, status, item, false);
    }
}

/*
 * The client told that a link's item changed: with the callback's data, @p
 * more the changes still to come, or with nothing but the item when it asked
 * for no more.
 */
static void tell_change(const GuiCall *call, GuiDdeConversation *conversation, GuiDdeLink *link,
                        uint32_t more)
{
    GuiDde *dde = user32_dde_state();
    uint32_t handle = gui_dde_handle(&conversation->head);
    uint16_t item = link->item;
    uint16_t format = link->format;
    uint32_t block = 0;

    if (link->no_data) {
        user32_dde_post(call, conversation, GUI_WM_DDE_DATA,
                        (uint32_t) user32_dde_add_atom(item) << 16);
        return;
    }

    uint32_t data = user32_dde_call_back(call, conversation, XTYP_ADVREQ, format, item, 0, more, 0);

    conversation = gui_dde_conversation(dde, handle);
    link = conversation != NULL ? gui_dde_link(conversation, item, format) : NULL;
    if (link == NULL) {
        user32_dde_forget_data(call, data);
        return;
    }

    uint16_t given = user32_dde_add_atom(item);

    if (!send_data(call, conversation, data, link->one_by_one ? USER32_DDE_FACKREQ : 0, format,
                   given, &block)) {
        user32_dde_delete_atom(given);
    } else if (link->one_by_one) {
        link->sent = true;
        link->block = block;
    }
}

/*
 * The client has had a change's data. Its block was the client's to free
 * when it took it, unless that is in another process, with a block of its
 * own; and a change that came meanwhile goes now (Q119DDS asked).
 */
static void change_acknowledged(const GuiCall *call, GuiDdeConversation *conversation,
                                uint32_t lparam)
{
    uint16_t item = (uint16_t) (lparam >> 16);
    const GuiWindow *client = user32_window(conversation->partner);
    GuiDdeLink *link = conversation->links;

    while (link != NULL && (link->item != item || !link->sent)) {
        link = link->next;
    }
    if (link != NULL) {
        if ((lparam & GUI_DDE_FACK) == 0 ||
            (client != NULL && client->owner_pid != call->context.pid)) {
            user32_dde_free_block(link->block);
        }
        link->block = 0;
        link->sent = false;
        if (link->changed) {
            link->changed = false;
            tell_change(call, conversation, link, CADV_LATEACK);
        }
    }
    user32_dde_delete_atom(item);
}

void user32_dde_served(GuiCall *call, GuiDdeConversation *conversation, uint32_t message,
                       uint32_t lparam)
{
    if (conversation->state != GuiDdeConnected) {
        return;
    }
    switch (message) {
    case GUI_WM_DDE_REQUEST:
        requested(call, conversation, lparam);
        break;
    case GUI_WM_DDE_POKE:
        poked(call, conversation, lparam);
        break;
    case GUI_WM_DDE_EXECUTE:
        executed(call, conversation, lparam);
        break;
    case GUI_WM_DDE_ADVISE:
        advise_asked(call, conversation, lparam);
        break;
    case GUI_WM_DDE_UNADVISE:
        advise_stopped(call, conversation, lparam);
        break;
    case GUI_WM_DDE_ACK:
        change_acknowledged(call, conversation, lparam);
        break;
    default:
        break;
    }
}

/*
 * Every link for the item, in every conversation about the topic: 0 is any.
 * One whose client has not acknowledged the last change is told of this one
 * when it has. The answer is TRUE whether anybody listens or not (Q119DDS
 * post other, post none).
 */
BOOL WINAPI u32_DdePostAdvise(DWORD idInst, DWORD hszTopic, DWORD hszItem)
{
    GuiDde *dde = user32_dde_state();
    GuiCall call;
    BOOL answer = FALSE;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeInstance *instance = gui_dde_instance(dde, idInst);

    if (instance != NULL) {
        uint32_t more = gui_dde_links_due(dde, instance, (uint16_t) hszTopic, (uint16_t) hszItem);
        GuiDdeConversation *conversation;
        GuiDdeLink *link;

        answer = TRUE;
        while (instance != NULL &&
               (link = gui_dde_next_due(dde, instance, &conversation)) != NULL) {
            more -= more != 0 && !link->no_data ? 1U : 0U;
            if (link->sent) {
                link->changed = true;
            } else {
                tell_change(&call, conversation, link, more);
            }
            instance = gui_dde_instance(dde, idInst);
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

/* The name with the instance's window's number, as Windows 95 wrote its own: "NAME:(0134)". */
static uint16_t instance_name(uint16_t service, uint32_t window)
{
    static const char digits[] = "0123456789ABCDEF";
    char name[ATOM_NAME_SIZE + INSTANCE_SUFFIX];

    if (!atoms_name(atoms_machine(), ATOMS_GLOBAL, service, name)) {
        return 0;
    }

    size_t length = strlen(name);
    const char suffix[INSTANCE_SUFFIX] = {':',
                                          '(',
                                          digits[(window >> 12) & 0xFU],
                                          digits[(window >> 8) & 0xFU],
                                          digits[(window >> 4) & 0xFU],
                                          digits[window & 0xFU],
                                          ')',
                                          '\0'};

    memcpy(name + length, suffix, sizeof(suffix));

    return length + sizeof(suffix) <= ATOM_NAME_SIZE
               ? atoms_add(atoms_machine(), ATOMS_GLOBAL, name)
               : 0;
}

static void tell_name(const GuiCall *call, const GuiDdeInstance *instance, uint32_t type,
                      uint16_t service, uint16_t name)
{
    const uint32_t arguments[USER32_DDE_ARGUMENTS] = {type, 0, 0, service, name, 0, 0, 0};
    uint32_t skip = type == XTYP_REGISTER ? CBF_SKIP_REGISTRATIONS : CBF_SKIP_UNREGISTRATIONS;

    if ((instance->flags & skip) == 0 && !instance->ending) {
        (void) user32_dde_call_instance(call, instance, arguments, NULL);
    }
}

void user32_dde_name_told(const GuiCall *call, GuiDdeInstance *instance, uint32_t type,
                          uint32_t lparam)
{
    uint16_t service = (uint16_t) lparam;
    uint16_t name = (uint16_t) (lparam >> 16);

    if (type == XTYP_REGISTER || type == XTYP_UNREGISTER) {
        tell_name(call, instance, type, service, name);
        user32_dde_delete_atom(service);
        user32_dde_delete_atom(name);
    }
}

/*
 * Every instance hears of a service that comes or goes, the caller's own
 * too, from the top of the windows' order down: those of this thread before
 * the call returns (Q119DDS name), another's as its thread takes a message.
 */
static void tell_names(const GuiCall *call, uint32_t own, uint32_t type, uint16_t service)
{
    GuiDde *dde = user32_dde_state();
    GuiWindows *windows = &user32_desktop()->windows;
    uint16_t name = instance_name(service, own);
    GuiWindowList list;
    const GuiWindow *window;

    gui_window_list_start(windows, &list);
    for (uint32_t depth = 0; (window = gui_window_at_depth(windows, depth)) != NULL; depth++) {
        if (gui_dde_instance_of_window(dde, window->hwnd) != NULL) {
            gui_window_list_add(windows, &list, window);
        }
    }
    for (uint32_t index = 0; index < list.count; index++) {
        window = gui_window_list_at(windows, &list, index);

        const GuiDdeInstance *instance =
            window != NULL ? gui_dde_instance_of_window(dde, window->hwnd) : NULL;

        if (instance == NULL) {
            continue;
        }
        if (instance->tid == call->context.tid) {
            tell_name(call, instance, type, service, name);
        } else {
            uint32_t given = (uint32_t) user32_dde_add_atom(service) |
                             ((uint32_t) user32_dde_add_atom(name) << 16);

            if (!user32_post_window(window->hwnd, USER32_DDE_WM_NAME, type, given)) {
                user32_dde_delete_atom((uint16_t) given);
                user32_dde_delete_atom((uint16_t) (given >> 16));
            }
        }
    }
    user32_dde_delete_atom(name);
}

/*
 * A service registered or not any more, for every name when none is given,
 * answers 1, and the filter set 0, with no error either way (Q119DDS name).
 */
DWORD WINAPI u32_DdeNameService(DWORD idInst, DWORD hsz1, DWORD hsz2, DWORD afCmd)
{
    GuiDde *dde = user32_dde_state();
    GuiCall call;
    DWORD answer = 0;

    (void) hsz2;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeInstance *instance = gui_dde_instance(dde, idInst);
    uint32_t window = instance != NULL ? instance->window : 0;

    if (instance == NULL) {
        answer = 0;
    } else if ((instance->flags & APPCMD_CLIENTONLY) != 0) {
        user32_dde_set_error(instance, GUI_DMLERR_DLL_USAGE);
    } else if ((afCmd & DNS_REGISTER) != 0) {
        uint16_t service = user32_dde_add_atom((uint16_t) hsz1);

        if (service == 0 || !gui_dde_name_add(dde, instance, service)) {
            user32_dde_delete_atom(service);
            user32_dde_set_error(instance, service == 0 ? GUI_DMLERR_INVALIDPARAMETER
                                                        : GUI_DMLERR_MEMORY_ERROR);
        } else {
            tell_names(&call, window, XTYP_REGISTER, service);
            answer = 1;
        }
    } else if ((afCmd & DNS_UNREGISTER) != 0) {
        uint16_t service;

        answer = 1;
        while (instance != NULL &&
               (service = gui_dde_name_release(dde, instance, (uint16_t) hsz1)) != 0) {
            tell_names(&call, window, XTYP_UNREGISTER, service);
            user32_dde_delete_atom(service);
            instance = hsz1 == 0 ? gui_dde_instance(dde, idInst) : NULL;
        }
    }
    instance = gui_dde_instance(dde, idInst);
    if (instance != NULL && (afCmd & (DNS_FILTERON | DNS_FILTEROFF)) != 0) {
        instance->any_service = (afCmd & DNS_FILTEROFF) != 0;
    }

    gui_gateway_leave(&call);

    return answer;
}
