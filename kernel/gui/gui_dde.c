/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_dde.h"

#include "libk.h"

/*
 * Handles that do not look like small integers: Windows 95 gave ids such as
 * 0x00020220 and conversations such as 0x00050180 (Q93DDE). A generation in
 * the high word, from 1 on, and the object's index in the low one.
 */
#define HANDLE_FIRST 0x0180U
#define HANDLE_STEP 4U
/*
 * A carry's mark. A packed lParam with this high word would hold an atom that
 * takes thousands before it to reach, and no program's block is so high.
 */
#define CARRY_MARK 0xDDE00000U
#define CARRY_MARK_MASK 0xFFFF0000U
/*
 * Tokens shaped as Windows 95's selectors (0x115E in Q97DDE2): a local
 * descriptor's index, its table bit and privilege 2.
 */
#define TOKEN_BASE 0x1006U
#define TOKEN_STEP 0x08U
#define TRANSACTION_LOW 0x0060U

void gui_dde_init(GuiDde *dde, object_pool_room_fn room, void *room_context)
{
    memset(dde, 0, sizeof(*dde));
    object_pool_init(&dde->pool, dde->slots, dde->storage, sizeof(GuiDdeObject), GUI_DDE_FIRST);
    object_pool_grow_by(&dde->pool, dde->parts, GUI_DDE_PART, GUI_DDE_MOST, room, room_context);
}

static void *object_new(GuiDde *dde, gui_dde_type_t type, uint32_t pid)
{
    ObjectPoolRef ref;
    GuiDdeHead *head = object_pool_alloc(&dde->pool, type, pid, &ref);

    if (head != NULL) {
        head->ref = ref;
        head->type = type;
    }

    return head;
}

uint32_t gui_dde_handle(const GuiDdeHead *object)
{
    return (((object->ref.generation + 1U) & 0xFFFFU) << 16) |
           (HANDLE_FIRST + object->ref.index * HANDLE_STEP);
}

static void *object_named(const GuiDde *dde, uint32_t handle, gui_dde_type_t type, uint32_t pid)
{
    uint32_t low = handle & 0xFFFFU;
    ObjectPoolRef ref;

    if (low < HANDLE_FIRST || (low - HANDLE_FIRST) % HANDLE_STEP != 0) {
        return NULL;
    }
    ref.index = (low - HANDLE_FIRST) / HANDLE_STEP;
    ref.generation = ((handle >> 16) - 1U) & 0xFFFFU;

    return object_pool_find(&dde->pool, ref, type, pid);
}

/* Whether an object is a process's, which its slot alone knows. */
static bool owned_by(const GuiDde *dde, const GuiDdeHead *object, uint32_t pid)
{
    return object_pool_find(&dde->pool, object->ref, object->type, pid) != NULL;
}

void gui_dde_free(GuiDde *dde, GuiDdeHead *object)
{
    (void) object_pool_free(&dde->pool, object->ref);
}

void gui_dde_release_owner(GuiDde *dde, uint32_t pid, void (*gone)(void *object, void *context),
                           void *context)
{
    (void) object_pool_release_owner(&dde->pool, pid, gone, context);
}

GuiDdeInstance *gui_dde_instance_new(GuiDde *dde, uint32_t pid, uint32_t tid, uint32_t callback,
                                     uint32_t flags)
{
    GuiDdeInstance *instance = object_new(dde, GuiDdeTypeInstance, pid);

    if (instance != NULL) {
        instance->pid = pid;
        instance->tid = tid;
        instance->callback = callback;
        instance->flags = flags;
    }

    return instance;
}

GuiDdeInstance *gui_dde_instance(const GuiDde *dde, uint32_t id)
{
    return object_named(dde, id, GuiDdeTypeInstance, OBJECT_POOL_ANY);
}

GuiDdeInstance *gui_dde_next_instance(const GuiDde *dde, uint32_t tid, uint32_t *cursor)
{
    GuiDdeInstance *instance;

    do {
        instance = object_pool_next(&dde->pool, GuiDdeTypeInstance, cursor);
    } while (instance != NULL && instance->tid != tid);

    return instance;
}

uint32_t gui_dde_take_error(GuiDde *dde, uint32_t id)
{
    if (id == 0) {
        return GUI_DMLERR_DLL_NOT_INITIALIZED;
    }

    GuiDdeInstance *instance = gui_dde_instance(dde, id);

    if (instance == NULL) {
        return GUI_DMLERR_INVALIDPARAMETER;
    }

    uint32_t error = instance->error;

    instance->error = GUI_DMLERR_NO_ERROR;

    return error;
}

/* Where the instance's list names an atom's string, or its end. */
static GuiDdeString **string_link(GuiDdeInstance *instance, uint16_t atom)
{
    GuiDdeString **link = &instance->strings;

    while (*link != NULL && (*link)->atom != atom) {
        link = &(*link)->next;
    }

    return link;
}

bool gui_dde_string_add(GuiDde *dde, GuiDdeInstance *instance, uint16_t atom)
{
    GuiDdeString *string = *string_link(instance, atom);

    if (string == NULL) {
        string = object_new(dde, GuiDdeTypeString, instance->pid);
        if (string == NULL) {
            return false;
        }
        string->atom = atom;
        string->next = instance->strings;
        instance->strings = string;
    }
    string->count++;

    return true;
}

bool gui_dde_string_release(GuiDde *dde, GuiDdeInstance *instance, uint16_t atom)
{
    GuiDdeString **link = string_link(instance, atom);
    GuiDdeString *string = *link;

    if (string == NULL) {
        return false;
    }
    string->count--;
    if (string->count == 0) {
        *link = string->next;
        gui_dde_free(dde, &string->head);
    }

    return true;
}

GuiDdeInstance *gui_dde_instance_of_window(const GuiDde *dde, uint32_t window)
{
    GuiDdeInstance *instance;
    uint32_t cursor = 0;

    do {
        instance = object_pool_next(&dde->pool, GuiDdeTypeInstance, &cursor);
    } while (instance != NULL && (window == 0 || instance->window != window));

    return instance;
}

bool gui_dde_name_add(GuiDde *dde, GuiDdeInstance *instance, uint16_t atom)
{
    GuiDdeName *name = object_new(dde, GuiDdeTypeName, instance->pid);

    if (name == NULL) {
        return false;
    }
    name->atom = atom;
    name->next = instance->names;
    instance->names = name;

    return true;
}

uint16_t gui_dde_name_release(GuiDde *dde, GuiDdeInstance *instance, uint16_t atom)
{
    GuiDdeName **link = &instance->names;

    while (*link != NULL && atom != 0 && (*link)->atom != atom) {
        link = &(*link)->next;
    }

    GuiDdeName *name = *link;

    if (name == NULL) {
        return 0;
    }
    atom = name->atom;
    *link = name->next;
    gui_dde_free(dde, &name->head);

    return atom;
}

bool gui_dde_serves(const GuiDdeInstance *instance, uint16_t service)
{
    const GuiDdeName *name = instance->names;

    if (service == 0) {
        return name != NULL;
    }
    while (name != NULL && name->atom != service) {
        name = name->next;
    }

    return name != NULL || instance->any_service;
}

GuiDdeConversation *gui_dde_conversation_new(GuiDde *dde, GuiDdeInstance *instance)
{
    GuiDdeConversation *conversation = object_new(dde, GuiDdeTypeConversation, instance->pid);

    if (conversation != NULL) {
        conversation->instance = instance;
        conversation->state = GuiDdeConnecting;
    }

    return conversation;
}

GuiDdeConversation *gui_dde_conversation(const GuiDde *dde, uint32_t handle)
{
    return object_named(dde, handle, GuiDdeTypeConversation, OBJECT_POOL_ANY);
}

GuiDdeConversation *gui_dde_conversation_of_window(const GuiDde *dde, uint32_t window)
{
    GuiDdeConversation *conversation;
    uint32_t cursor = 0;

    do {
        conversation = object_pool_next(&dde->pool, GuiDdeTypeConversation, &cursor);
    } while (conversation != NULL && (window == 0 || conversation->window != window));

    return conversation;
}

GuiDdeConversation *gui_dde_next_conversation(const GuiDde *dde, const GuiDdeInstance *instance,
                                              uint32_t *cursor)
{
    GuiDdeConversation *conversation;

    do {
        conversation = object_pool_next(&dde->pool, GuiDdeTypeConversation, cursor);
    } while (conversation != NULL && conversation->instance != instance);

    return conversation;
}

uint32_t gui_dde_ack_result(uint16_t status, uint32_t *error_out)
{
    if ((status & GUI_DDE_FACK) != 0) {
        *error_out = GUI_DMLERR_NO_ERROR;
        return 1;
    }
    *error_out = (status & GUI_DDE_FBUSY) != 0 ? GUI_DMLERR_BUSY : GUI_DMLERR_NOTPROCESSED;

    return 0;
}

static bool packs_data(uint32_t message)
{
    return message == GUI_WM_DDE_DATA || message == GUI_WM_DDE_POKE || message == GUI_WM_DDE_ADVISE;
}

/* A block's token: the one it has, or the oldest slot taken over. */
static uint32_t token_of(GuiDde *dde, uint32_t pid, uint32_t handle)
{
    uint32_t slot;

    for (slot = 0; slot < GUI_DDE_TOKENS; slot++) {
        if (dde->tokens[slot].handle == handle && dde->tokens[slot].pid == pid) {
            return TOKEN_BASE + slot * TOKEN_STEP;
        }
    }
    slot = dde->next_token % GUI_DDE_TOKENS;
    dde->next_token = slot + 1;
    dde->tokens[slot].handle = handle;
    dde->tokens[slot].pid = pid;

    return TOKEN_BASE + slot * TOKEN_STEP;
}

/* The block a word names as a token, or the word itself. */
static uint32_t token_handle(const GuiDde *dde, uint32_t word)
{
    if (word < TOKEN_BASE || (word - TOKEN_BASE) % TOKEN_STEP != 0) {
        return word;
    }

    uint32_t slot = (word - TOKEN_BASE) / TOKEN_STEP;

    return slot < GUI_DDE_TOKENS && dde->tokens[slot].handle != 0 ? dde->tokens[slot].handle : word;
}

uint32_t gui_dde_pack(GuiDde *dde, uint32_t pid, uint32_t message, uint32_t low, uint32_t high,
                      bool low_block, bool high_block)
{
    if (packs_data(message)) {
        return low_block ? token_of(dde, pid, low) | ((high & 0xFFFFU) << 16) : 0;
    }
    if (message == GUI_WM_DDE_EXECUTE) {
        return high;
    }
    if (message == GUI_WM_DDE_ACK && high_block) {
        return (low & 0xFFFFU) | (token_of(dde, pid, high) << 16);
    }

    return (low & 0xFFFFU) | ((high & 0xFFFFU) << 16);
}

bool gui_dde_unpack(const GuiDde *dde, uint32_t message, uint32_t packed, uint32_t *low_out,
                    uint32_t *high_out)
{
    if (packs_data(message)) {
        if ((packed & 0xFFFFU) == 0) {
            return false;
        }
        *low_out = token_handle(dde, packed & 0xFFFFU);
        *high_out = packed >> 16;
        return true;
    }
    if (message == GUI_WM_DDE_EXECUTE) {
        *low_out = 0;
        *high_out = packed;
        return true;
    }
    *low_out = packed & 0xFFFFU;
    *high_out = message == GUI_WM_DDE_ACK ? token_handle(dde, packed >> 16) : packed >> 16;

    return true;
}

GuiDdeData *gui_dde_data_new(GuiDde *dde, uint32_t pid, uint32_t block, uint32_t size)
{
    GuiDdeData *data = object_new(dde, GuiDdeTypeData, pid);

    if (data != NULL) {
        data->block = block;
        data->size = size;
    }

    return data;
}

GuiDdeData *gui_dde_data(const GuiDde *dde, uint32_t pid, uint32_t handle)
{
    return object_named(dde, handle, GuiDdeTypeData, pid);
}

GuiDdeCarry *gui_dde_carry_new(GuiDde *dde, uint32_t to_pid)
{
    return object_new(dde, GuiDdeTypeCarry, to_pid);
}

uint32_t gui_dde_carry_mark(const GuiDdeCarry *carry)
{
    return CARRY_MARK | carry->head.ref.index;
}

GuiDdeCarry *gui_dde_carry(const GuiDde *dde, uint32_t pid, uint32_t mark)
{
    GuiDdeCarry *carry;
    uint32_t cursor = 0;

    if ((mark & CARRY_MARK_MASK) != CARRY_MARK) {
        return NULL;
    }
    do {
        carry = object_pool_next(&dde->pool, GuiDdeTypeCarry, &cursor);
    } while (carry != NULL &&
             (gui_dde_carry_mark(carry) != mark || !owned_by(dde, &carry->head, pid)));

    return carry;
}

GuiDdeCopy *gui_dde_copy_new(GuiDde *dde, uint32_t pid, uint32_t block)
{
    GuiDdeCopy *copy = object_new(dde, GuiDdeTypeCopy, pid);

    if (copy != NULL) {
        copy->block = block;
    }

    return copy;
}

GuiDdeCopy *gui_dde_copy(const GuiDde *dde, uint32_t pid, uint32_t block)
{
    GuiDdeCopy *copy;
    uint32_t cursor = 0;

    do {
        copy = object_pool_next(&dde->pool, GuiDdeTypeCopy, &cursor);
    } while (copy != NULL && (copy->block != block || !owned_by(dde, &copy->head, pid)));

    return copy;
}

uint32_t gui_dde_transaction_id(GuiDdeInstance *instance)
{
    instance->transactions++;

    return ((uint32_t) instance->transactions << 16) | TRANSACTION_LOW;
}

GuiDdeTransaction *gui_dde_transaction_new(GuiDde *dde, GuiDdeConversation *conversation,
                                           uint32_t type, uint16_t format, uint16_t item)
{
    GuiDdeTransaction *transaction =
        object_new(dde, GuiDdeTypeTransaction, conversation->instance->pid);
    GuiDdeTransaction **link = &conversation->transactions;

    if (transaction == NULL) {
        return NULL;
    }
    while (*link != NULL) {
        link = &(*link)->next;
    }
    *link = transaction;
    transaction->type = type;
    transaction->format = format;
    transaction->item = item;

    return transaction;
}

GuiDdeTransaction *gui_dde_transaction(const GuiDdeConversation *conversation, uint32_t id)
{
    GuiDdeTransaction *transaction = conversation->transactions;

    while (transaction != NULL && (transaction->id != id || id == 0 || transaction->given_up)) {
        transaction = transaction->next;
    }

    return transaction;
}

GuiDdeTransaction *gui_dde_transaction_named(const GuiDde *dde, uint32_t handle)
{
    return object_named(dde, handle, GuiDdeTypeTransaction, OBJECT_POOL_ANY);
}

GuiDdeTransaction *gui_dde_transaction_for(const GuiDdeConversation *conversation, uint32_t word,
                                           bool request)
{
    GuiDdeTransaction *first = NULL;

    for (GuiDdeTransaction *transaction = conversation->transactions; transaction != NULL;
         transaction = transaction->next) {
        if (transaction->answered || (request && transaction->type != GUI_XTYP_REQUEST)) {
            continue;
        }
        if (word == (transaction->type == GUI_XTYP_EXECUTE ? transaction->block
                                                           : (uint32_t) transaction->item)) {
            return transaction;
        }
        if (first == NULL) {
            first = transaction;
        }
    }

    return first;
}

void gui_dde_transaction_free(GuiDde *dde, GuiDdeConversation *conversation,
                              GuiDdeTransaction *transaction)
{
    GuiDdeTransaction **link = &conversation->transactions;

    while (*link != transaction) {
        link = &(*link)->next;
    }
    *link = transaction->next;
    gui_dde_free(dde, &transaction->head);
}

GuiDdeLink *gui_dde_link(const GuiDdeConversation *conversation, uint16_t item, uint16_t format)
{
    GuiDdeLink *link = conversation->links;

    while (link != NULL && (link->item != item || (format != 0 && link->format != format))) {
        link = link->next;
    }

    return link;
}

GuiDdeLink *gui_dde_link_add(GuiDde *dde, GuiDdeConversation *conversation, uint16_t item,
                             uint16_t format)
{
    GuiDdeLink **last = &conversation->links;

    while (*last != NULL && ((*last)->item != item || (*last)->format != format)) {
        last = &(*last)->next;
    }
    if (*last == NULL) {
        GuiDdeLink *link = object_new(dde, GuiDdeTypeLink, conversation->instance->pid);

        if (link != NULL) {
            link->item = item;
            link->format = format;
        }
        *last = link;
    }

    return *last;
}

void gui_dde_link_free(GuiDde *dde, GuiDdeConversation *conversation, GuiDdeLink *link)
{
    GuiDdeLink **at = &conversation->links;

    while (*at != link) {
        at = &(*at)->next;
    }
    *at = link->next;
    gui_dde_free(dde, &link->head);
}

/* The next conversation an instance serves in, from a cursor that starts at 0. */
static GuiDdeConversation *next_served(const GuiDde *dde, const GuiDdeInstance *instance,
                                       uint32_t *cursor)
{
    GuiDdeConversation *conversation;

    do {
        conversation = gui_dde_next_conversation(dde, instance, cursor);
    } while (conversation != NULL &&
             (!conversation->server || conversation->state != GuiDdeConnected));

    return conversation;
}

uint32_t gui_dde_links_due(const GuiDde *dde, const GuiDdeInstance *instance, uint16_t topic,
                           uint16_t item)
{
    const GuiDdeConversation *conversation;
    uint32_t cursor = 0;
    uint32_t count = 0;

    while ((conversation = next_served(dde, instance, &cursor)) != NULL) {
        for (GuiDdeLink *link = conversation->links; link != NULL; link = link->next) {
            link->due =
                (topic == 0 || conversation->topic == topic) && (item == 0 || link->item == item);
            count += link->due && !link->no_data ? 1U : 0U;
        }
    }

    return count;
}

GuiDdeLink *gui_dde_next_due(const GuiDde *dde, const GuiDdeInstance *instance,
                             GuiDdeConversation **conversation_out)
{
    uint32_t cursor = 0;

    while ((*conversation_out = next_served(dde, instance, &cursor)) != NULL) {
        for (GuiDdeLink *link = (*conversation_out)->links; link != NULL; link = link->next) {
            if (link->due) {
                link->due = false;
                return link;
            }
        }
    }

    return NULL;
}

uint32_t gui_dde_live(const GuiDde *dde)
{
    return object_pool_live(&dde->pool);
}
