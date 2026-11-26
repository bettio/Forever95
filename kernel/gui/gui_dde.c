/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_dde.h"

#include "libk.h"

/*
 * Handles that do not look like small integers: Windows 95 gave ids such as
 * 0x00020220 and conversations such as 0x00050180 (Q93DDE); a generation in
 * the high word and the slot in the low one, never 0.
 */
#define INSTANCE_BASE 0x0220U
#define INSTANCE_STEP 0x40U
#define CONVERSATION_BASE 0x0180U
#define CONVERSATION_STEP 0x0CU
/* Data handles as Windows 95's are: well clear of 0 and 1 (Q97DDE2 xdata). */
#define DATA_BASE 0x0340U
#define DATA_STEP 0x10U
/*
 * Tokens shaped as Windows 95's selectors (0x115E in Q97DDE2): a local
 * descriptor's index, its table bit and privilege 2.
 */
#define TOKEN_BASE 0x1006U
#define TOKEN_STEP 0x08U
#define TRANSACTION_LOW 0x0060U

void gui_dde_init(GuiDde *dde)
{
    memset(dde, 0, sizeof(*dde));
    dde->next_generation = 2;
}

static uint16_t next_generation(GuiDde *dde)
{
    uint16_t generation = dde->next_generation;

    dde->next_generation = (uint16_t) (generation == 0x7FFFU ? 2U : generation + 1U);

    return generation;
}

uint32_t gui_dde_instance_new(GuiDde *dde, uint32_t pid, uint32_t tid, uint32_t callback,
                              uint32_t flags)
{
    for (uint32_t slot = 0; slot < GUI_DDE_INSTANCES; slot++) {
        GuiDdeInstance *instance = &dde->instances[slot];

        if (instance->used) {
            continue;
        }
        memset(instance, 0, sizeof(*instance));
        instance->used = true;
        instance->generation = next_generation(dde);
        instance->pid = pid;
        instance->tid = tid;
        instance->callback = callback;
        instance->flags = flags;

        return ((uint32_t) instance->generation << 16) | (INSTANCE_BASE + slot * INSTANCE_STEP);
    }

    return 0;
}

GuiDdeInstance *gui_dde_instance(GuiDde *dde, uint32_t id)
{
    uint32_t low = id & 0xFFFFU;

    if (low < INSTANCE_BASE || (low - INSTANCE_BASE) % INSTANCE_STEP != 0) {
        return NULL;
    }

    uint32_t slot = (low - INSTANCE_BASE) / INSTANCE_STEP;

    if (slot >= GUI_DDE_INSTANCES || !dde->instances[slot].used ||
        dde->instances[slot].generation != (id >> 16)) {
        return NULL;
    }

    return &dde->instances[slot];
}

uint32_t gui_dde_instance_slot(const GuiDde *dde, const GuiDdeInstance *instance)
{
    return (uint32_t) (instance - dde->instances);
}

void gui_dde_instance_free(GuiDde *dde, uint32_t id)
{
    GuiDdeInstance *instance = gui_dde_instance(dde, id);

    if (instance != NULL) {
        instance->used = false;
    }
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

static GuiDdeString *string_of(GuiDdeInstance *instance, uint16_t atom)
{
    for (uint32_t index = 0; index < GUI_DDE_STRINGS; index++) {
        if (instance->strings[index].count != 0 && instance->strings[index].atom == atom) {
            return &instance->strings[index];
        }
    }

    return NULL;
}

bool gui_dde_string_add(GuiDdeInstance *instance, uint16_t atom)
{
    GuiDdeString *string = string_of(instance, atom);

    if (string != NULL) {
        string->count++;
        return true;
    }
    for (uint32_t index = 0; index < GUI_DDE_STRINGS; index++) {
        if (instance->strings[index].count == 0) {
            instance->strings[index].atom = atom;
            instance->strings[index].count = 1;
            return true;
        }
    }

    return false;
}

bool gui_dde_string_release(GuiDdeInstance *instance, uint16_t atom)
{
    GuiDdeString *string = string_of(instance, atom);

    if (string == NULL) {
        return false;
    }
    string->count--;

    return true;
}

uint32_t gui_dde_conversation_new(GuiDde *dde, uint32_t instance_id)
{
    GuiDdeInstance *instance = gui_dde_instance(dde, instance_id);

    if (instance == NULL) {
        return 0;
    }
    for (uint32_t slot = 0; slot < GUI_DDE_CONVERSATIONS; slot++) {
        GuiDdeConversation *conversation = &dde->conversations[slot];

        if (conversation->state != GuiDdeFree) {
            continue;
        }
        memset(conversation, 0, sizeof(*conversation));
        conversation->state = GuiDdeConnecting;
        conversation->generation = next_generation(dde);
        conversation->instance = gui_dde_instance_slot(dde, instance);

        return gui_dde_conversation_handle(dde, conversation);
    }

    return 0;
}

GuiDdeConversation *gui_dde_conversation(GuiDde *dde, uint32_t handle)
{
    uint32_t low = handle & 0xFFFFU;

    if (low < CONVERSATION_BASE || (low - CONVERSATION_BASE) % CONVERSATION_STEP != 0) {
        return NULL;
    }

    uint32_t slot = (low - CONVERSATION_BASE) / CONVERSATION_STEP;

    if (slot >= GUI_DDE_CONVERSATIONS || dde->conversations[slot].state == GuiDdeFree ||
        dde->conversations[slot].generation != (handle >> 16)) {
        return NULL;
    }

    return &dde->conversations[slot];
}

GuiDdeConversation *gui_dde_conversation_of_window(GuiDde *dde, uint32_t client)
{
    for (uint32_t slot = 0; slot < GUI_DDE_CONVERSATIONS; slot++) {
        if (dde->conversations[slot].state != GuiDdeFree &&
            dde->conversations[slot].client == client) {
            return &dde->conversations[slot];
        }
    }

    return NULL;
}

uint32_t gui_dde_conversation_handle(const GuiDde *dde, const GuiDdeConversation *conversation)
{
    uint32_t slot = (uint32_t) (conversation - dde->conversations);

    return ((uint32_t) conversation->generation << 16) |
           (CONVERSATION_BASE + slot * CONVERSATION_STEP);
}

void gui_dde_conversation_free(GuiDde *dde, GuiDdeConversation *conversation)
{
    (void) dde;
    conversation->state = GuiDdeFree;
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
        if (packed == 0) {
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

uint32_t gui_dde_data_new(GuiDde *dde, uint32_t pid, uint32_t block, uint32_t size)
{
    for (uint32_t slot = 0; slot < GUI_DDE_DATA; slot++) {
        GuiDdeData *data = &dde->data[slot];

        if (data->used) {
            continue;
        }
        data->used = true;
        data->generation = next_generation(dde);
        data->pid = pid;
        data->block = block;
        data->size = size;

        return ((uint32_t) data->generation << 16) | (DATA_BASE + slot * DATA_STEP);
    }

    return 0;
}

GuiDdeData *gui_dde_data(GuiDde *dde, uint32_t handle)
{
    uint32_t low = handle & 0xFFFFU;

    if (low < DATA_BASE || (low - DATA_BASE) % DATA_STEP != 0) {
        return NULL;
    }

    uint32_t slot = (low - DATA_BASE) / DATA_STEP;

    if (slot >= GUI_DDE_DATA || !dde->data[slot].used ||
        dde->data[slot].generation != (handle >> 16)) {
        return NULL;
    }

    return &dde->data[slot];
}

void gui_dde_data_free(GuiDde *dde, GuiDdeData *data)
{
    (void) dde;
    data->used = false;
}

uint32_t gui_dde_transaction_id(GuiDdeInstance *instance)
{
    instance->transactions++;

    return ((uint32_t) instance->transactions << 16) | TRANSACTION_LOW;
}

uint32_t gui_dde_live(const GuiDde *dde)
{
    uint32_t live = 0;

    for (uint32_t slot = 0; slot < GUI_DDE_INSTANCES; slot++) {
        live += dde->instances[slot].used ? 1U : 0U;
    }
    for (uint32_t slot = 0; slot < GUI_DDE_CONVERSATIONS; slot++) {
        live += dde->conversations[slot].state != GuiDdeFree ? 1U : 0U;
    }
    for (uint32_t slot = 0; slot < GUI_DDE_DATA; slot++) {
        live += dde->data[slot].used ? 1U : 0U;
    }

    return live;
}
