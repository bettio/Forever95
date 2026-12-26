/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdlib.h>
#include <string.h>

#include "gui_dde.h"

static GuiDde dde;

/* The parts' memory, counted so that a test sees what is not given back. */
static size_t dde_room_held;

static void *dde_room(void *old, size_t old_bytes, size_t bytes, size_t *size_out, void *context)
{
    void *room = bytes != 0 ? calloc(1, bytes) : NULL;

    (void) context;
    if (old != NULL) {
        dde_room_held -= old_bytes;
        free(old);
    }
    if (room != NULL) {
        dde_room_held += bytes;
        *size_out = bytes;
    }

    return room;
}

static void start(void)
{
    gui_dde_init(&dde, dde_room, NULL);
}

static void instances(void)
{
    start();

    GuiDdeInstance *first = gui_dde_instance_new(&dde, 7, 9, 0x401000, 0x10);
    GuiDdeInstance *second = gui_dde_instance_new(&dde, 7, 9, 0x401000, 0x10);
    uint32_t id = gui_dde_handle(&first->head);
    uint32_t gone = gui_dde_handle(&second->head);
    uint32_t cursor = 0;

    host_expect("two instances, two ids", id != 0 && gone != 0 && id != gone);
    host_expect("an id looks like no small integer", id > 0xFFFFU);
    host_expect("an id names its instance", gui_dde_instance(&dde, id) == first && first->tid == 9);
    host_expect("a thread's instances, one after the other",
                gui_dde_next_instance(&dde, 9, &cursor) == first &&
                    gui_dde_next_instance(&dde, 9, &cursor) == second &&
                    gui_dde_next_instance(&dde, 9, &cursor) == NULL);
    cursor = 0;
    host_expect("another thread has none", gui_dde_next_instance(&dde, 10, &cursor) == NULL);
    host_expect_u32("a new instance has no error", gui_dde_take_error(&dde, id), 0);

    first->error = GUI_DMLERR_NO_CONV_ESTABLISHED;
    host_expect_u32("DdeGetLastError answers the error", gui_dde_take_error(&dde, id),
                    GUI_DMLERR_NO_CONV_ESTABLISHED);
    host_expect_u32("and clears it", gui_dde_take_error(&dde, id), 0);

    gui_dde_free(&dde, &second->head);
    host_expect("a freed id names nothing", gui_dde_instance(&dde, gone) == NULL);
    host_expect_u32("id 0 is not initialized (Q93DDE hszbad)", gui_dde_take_error(&dde, 0),
                    GUI_DMLERR_DLL_NOT_INITIALIZED);
    host_expect_u32("a freed id is a bad parameter (Q93DDE uninit)", gui_dde_take_error(&dde, gone),
                    GUI_DMLERR_INVALIDPARAMETER);
}

/* Far past what the tables held when each had a number of its own, and all of it given back. */
static void growth(void)
{
    enum
    {
        MANY = 300
    };
    static uint32_t handles[MANY];
    bool named = true;
    bool stale = true;

    start();

    GuiDdeInstance *instance = gui_dde_instance_new(&dde, 7, 9, 0, 0);

    for (uint32_t index = 0; index < MANY; index++) {
        GuiDdeConversation *conversation = gui_dde_conversation_new(&dde, instance);

        conversation->window = 0x282U + index;
        handles[index] = gui_dde_handle(&conversation->head);
        named = named && gui_dde_string_add(&dde, instance, (uint16_t) (0xC000U + index)) &&
                gui_dde_data_new(&dde, 7, index, 28) != NULL;
    }
    host_expect("room for 300 of each", named);
    for (uint32_t index = 0; index < MANY; index++) {
        const GuiDdeConversation *conversation = gui_dde_conversation(&dde, handles[index]);

        named = named && conversation != NULL && conversation->window == 0x282U + index &&
                gui_dde_conversation_of_window(&dde, 0x282U + index) == conversation;
    }
    host_expect("each still what its handle names", named);
    host_expect_u32("all alive", gui_dde_live(&dde), 1U + 3U * MANY);
    host_expect("memory taken for them", dde_room_held != 0);

    gui_dde_release_owner(&dde, 8, NULL, NULL);
    host_expect_u32("another process's end takes none", gui_dde_live(&dde), 1U + 3U * MANY);
    gui_dde_release_owner(&dde, 7, NULL, NULL);
    for (uint32_t index = 0; index < MANY; index++) {
        stale = stale && gui_dde_conversation(&dde, handles[index]) == NULL;
    }
    host_expect("its own takes them all", gui_dde_live(&dde) == 0 && stale);
    host_expect_u32("and their memory", (uint32_t) dde_room_held, 0);
}

static void strings(void)
{
    start();

    GuiDdeInstance *instance = gui_dde_instance_new(&dde, 7, 9, 0, 0);

    host_expect("a string is added", gui_dde_string_add(&dde, instance, 0xC0C7));
    host_expect("and the same again", gui_dde_string_add(&dde, instance, 0xC0C7));
    host_expect("and another", gui_dde_string_add(&dde, instance, 0xC0C8));
    host_expect("the first free", gui_dde_string_release(&dde, instance, 0xC0C7));
    host_expect("the second free", gui_dde_string_release(&dde, instance, 0xC0C7));
    host_expect("a third free is FALSE (Q93DDE unhsz c)",
                !gui_dde_string_release(&dde, instance, 0xC0C7));
    host_expect("a string never made is FALSE", !gui_dde_string_release(&dde, instance, 0xC0CC));
    host_expect("the other is still there", gui_dde_string_release(&dde, instance, 0xC0C8));
    host_expect_u32("and nothing is kept of them", gui_dde_live(&dde), 1);
}

static void conversations(void)
{
    start();

    GuiDdeInstance *instance = gui_dde_instance_new(&dde, 7, 9, 0, 0);
    GuiDdeInstance *other = gui_dde_instance_new(&dde, 7, 9, 0, 0);
    GuiDdeConversation *conversation = gui_dde_conversation_new(&dde, instance);
    uint32_t handle = gui_dde_handle(&conversation->head);
    uint32_t cursor = 0;

    host_expect("a conversation of an instance",
                conversation->instance == instance &&
                    gui_dde_next_conversation(&dde, instance, &cursor) == conversation &&
                    gui_dde_next_conversation(&dde, instance, &cursor) == NULL);
    cursor = 0;
    host_expect("and of no other", gui_dde_next_conversation(&dde, other, &cursor) == NULL);
    host_expect("it starts connecting", conversation->state == GuiDdeConnecting);
    host_expect("its handle names it", gui_dde_conversation(&dde, handle) == conversation);
    host_expect("and no instance or data",
                gui_dde_instance(&dde, handle) == NULL && gui_dde_data(&dde, 7, handle) == NULL);
    host_expect("with no window yet, window 0 finds none",
                gui_dde_conversation_of_window(&dde, 0) == NULL);
    conversation->window = 0x2A2;
    host_expect("found by its window", gui_dde_conversation_of_window(&dde, 0x2A2) == conversation);
    host_expect("handle 0 names nothing", gui_dde_conversation(&dde, 0) == NULL);

    gui_dde_free(&dde, &conversation->head);
    host_expect("a freed handle names nothing", gui_dde_conversation(&dde, handle) == NULL);
    host_expect("nor does its window", gui_dde_conversation_of_window(&dde, 0x2A2) == NULL);
    host_expect_u32("the instances alone are alive", gui_dde_live(&dde), 2);
}

/* The queue a conversation's transactions are in, and which of them an answer is for. */
static void transactions(void)
{
    start();

    GuiDdeInstance *instance = gui_dde_instance_new(&dde, 7, 9, 0, 0);
    GuiDdeConversation *conversation = gui_dde_conversation_new(&dde, instance);

    host_expect("no transaction, no answer's",
                gui_dde_transaction_for(conversation, 0xC001, false) == NULL);

    GuiDdeTransaction *poke = gui_dde_transaction_new(&dde, conversation, 0x4090, 1, 0xC001);
    GuiDdeTransaction *ask = gui_dde_transaction_new(&dde, conversation, 0x20B0, 1, 0xC002);
    GuiDdeTransaction *again = gui_dde_transaction_new(&dde, conversation, 0x20B0, 1, 0xC002);
    GuiDdeTransaction *execute = gui_dde_transaction_new(&dde, conversation, 0x4050, 0, 0);

    execute->block = 0x00410010U;
    ask->id = gui_dde_transaction_id(instance);
    again->id = gui_dde_transaction_id(instance);
    host_expect_u32("the first id (Q97DDE2 req_a)", ask->id, 0x00010060U);
    host_expect_u32("the second", again->id, 0x00020060U);
    host_expect("an id names its transaction",
                gui_dde_transaction(conversation, again->id) == again);
    host_expect("0 names none, though one has no id", gui_dde_transaction(conversation, 0) == NULL);
    host_expect("a handle names one too",
                gui_dde_transaction_named(&dde, gui_dde_handle(&poke->head)) == poke);

    host_expect("an answer goes to the first of its item",
                gui_dde_transaction_for(conversation, 0xC002, false) == ask);
    host_expect("one that names a block to the execute",
                gui_dde_transaction_for(conversation, 0x00410010U, false) == execute);
    host_expect("one that names nothing known to the first",
                gui_dde_transaction_for(conversation, 0xC009, false) == poke);
    host_expect("data to the first request",
                gui_dde_transaction_for(conversation, 0xC009, true) == ask);
    ask->answered = true;
    host_expect("once that is answered, to the next",
                gui_dde_transaction_for(conversation, 0xC002, true) == again);
    again->given_up = true;
    host_expect("one given up still takes its answer",
                gui_dde_transaction_for(conversation, 0xC002, true) == again);
    host_expect("but its id names nothing", gui_dde_transaction(conversation, again->id) == NULL);

    gui_dde_transaction_free(&dde, conversation, ask);
    gui_dde_transaction_free(&dde, conversation, poke);
    host_expect("the others stay in their order", conversation->transactions == again &&
                                                      again->next == execute &&
                                                      execute->next == NULL);
}

/* What an instance is asked for. */
static void names(void)
{
    start();

    GuiDdeInstance *instance = gui_dde_instance_new(&dde, 7, 9, 0, 0);

    instance->window = 0x2A2;
    host_expect("found by its window", gui_dde_instance_of_window(&dde, 0x2A2) == instance);
    host_expect("window 0 finds none", gui_dde_instance_of_window(&dde, 0) == NULL);
    host_expect("with no name, it serves nothing",
                !gui_dde_serves(instance, 0xC001) && !gui_dde_serves(instance, 0));
    host_expect("a name, and another", gui_dde_name_add(&dde, instance, 0xC001) &&
                                           gui_dde_name_add(&dde, instance, 0xC002));
    host_expect("it serves both, and one not named", gui_dde_serves(instance, 0xC001) &&
                                                         gui_dde_serves(instance, 0xC002) &&
                                                         gui_dde_serves(instance, 0));
    host_expect("no other", !gui_dde_serves(instance, 0xC003));
    instance->any_service = true;
    host_expect("but with its filter off", gui_dde_serves(instance, 0xC003));
    instance->any_service = false;
    host_expect_u32("a name it has not", gui_dde_name_release(&dde, instance, 0xC003), 0);
    host_expect_u32("the first", gui_dde_name_release(&dde, instance, 0xC001), 0xC001);
    host_expect("which it serves no more",
                !gui_dde_serves(instance, 0xC001) && gui_dde_serves(instance, 0xC002));
    host_expect_u32("any", gui_dde_name_release(&dde, instance, 0), 0xC002);
    host_expect_u32("until there is none", gui_dde_name_release(&dde, instance, 0), 0);
    host_expect_u32("and nothing is kept of them", gui_dde_live(&dde), 1);
}

/* What DdePostAdvise has to tell, and to whom. */
static void links(void)
{
    start();

    GuiDdeInstance *instance = gui_dde_instance_new(&dde, 7, 9, 0, 0);
    GuiDdeInstance *other = gui_dde_instance_new(&dde, 7, 9, 0, 0);
    GuiDdeConversation *first = gui_dde_conversation_new(&dde, instance);
    GuiDdeConversation *second = gui_dde_conversation_new(&dde, instance);
    GuiDdeConversation *client = gui_dde_conversation_new(&dde, instance);
    GuiDdeConversation *foreign = gui_dde_conversation_new(&dde, other);
    GuiDdeConversation *in = NULL;

    first->server = second->server = foreign->server = true;
    first->state = second->state = client->state = foreign->state = GuiDdeConnected;
    first->topic = foreign->topic = client->topic = 0xC100;
    second->topic = 0xC200;

    GuiDdeLink *text = gui_dde_link_add(&dde, first, 0xC001, 1);
    GuiDdeLink *picture = gui_dde_link_add(&dde, first, 0xC001, 2);
    GuiDdeLink *silent = gui_dde_link_add(&dde, second, 0xC001, 1);

    (void) gui_dde_link_add(&dde, second, 0xC002, 1);
    (void) gui_dde_link_add(&dde, client, 0xC001, 1);
    (void) gui_dde_link_add(&dde, foreign, 0xC001, 1);
    silent->no_data = true;
    host_expect("a format apart is a link apart", text != picture);
    host_expect("the same again is the same one", gui_dde_link_add(&dde, first, 0xC001, 1) == text);
    host_expect("a link by its item and format", gui_dde_link(first, 0xC001, 2) == picture);
    host_expect("by its item alone", gui_dde_link(first, 0xC001, 0) == text);
    host_expect("none for an item nobody asked of", gui_dde_link(first, 0xC002, 0) == NULL);

    host_expect_u32("one topic's item: two to be told with data",
                    gui_dde_links_due(&dde, instance, 0xC100, 0xC001), 2);
    host_expect("the first of them", gui_dde_next_due(&dde, instance, &in) == text && in == first);
    host_expect("the second", gui_dde_next_due(&dde, instance, &in) == picture && in == first);
    host_expect("and no more: no client's, no other instance's",
                gui_dde_next_due(&dde, instance, &in) == NULL);
    host_expect_u32("any topic: the silent one counts for none",
                    gui_dde_links_due(&dde, instance, 0, 0xC001), 2);
    host_expect_u32("any item too", gui_dde_links_due(&dde, instance, 0, 0), 3);
    second->state = GuiDdeEnded;
    host_expect_u32("an ended conversation has none", gui_dde_links_due(&dde, instance, 0, 0), 2);

    gui_dde_link_free(&dde, first, text);
    host_expect("a link gone, the other stays",
                first->links == picture && gui_dde_link(first, 0xC001, 1) == NULL);
}

/* A block's way to another process, and an execute's copy there. */
static void carries(void)
{
    start();

    GuiDdeCarry *carry = gui_dde_carry_new(&dde, 4);
    uint32_t mark = gui_dde_carry_mark(carry);
    GuiDdeCopy *copy = gui_dde_copy_new(&dde, 4, 0x00410010U);

    host_expect("a mark is no token's and no block's", mark >= 0xDDE00000U && mark < 0xDDE10000U);
    host_expect("the receiver finds it", gui_dde_carry(&dde, 4, mark) == carry);
    host_expect("no other process does", gui_dde_carry(&dde, 3, mark) == NULL);
    host_expect("a lParam that is no mark finds none",
                gui_dde_carry(&dde, 4, carry->head.ref.index) == NULL);
    host_expect("a copy is its receiver's", gui_dde_copy(&dde, 4, 0x00410010U) == copy);
    host_expect("not another's with a block there", gui_dde_copy(&dde, 3, 0x00410010U) == NULL);
    gui_dde_free(&dde, &carry->head);
    host_expect("taken, it is gone", gui_dde_carry(&dde, 4, mark) == NULL);
}

static void answers(void)
{
    uint32_t error = 0x1234;

    host_expect_u32("an acknowledged execute is 1 (Q93DDE ack)",
                    gui_dde_ack_result(GUI_DDE_FACK, &error), 1);
    host_expect_u32("with no error", error, 0);
    host_expect_u32("a refused one 0 (nack)", gui_dde_ack_result(0, &error), 0);
    host_expect_u32("not processed", error, GUI_DMLERR_NOTPROCESSED);
    host_expect_u32("a busy one 0 (busy)", gui_dde_ack_result(GUI_DDE_FBUSY, &error), 0);
    host_expect_u32("busy", error, GUI_DMLERR_BUSY);
}

/* Q93DDE pack and Q97DDE2 pack: what Windows 95's PackDDElParam and UnpackDDElParam answered. */
static void packing(void)
{
    uint32_t low = 0x93939393U;
    uint32_t high = 0x93939393U;

    start();
    host_expect_u32("ack",
                    gui_dde_pack(&dde, 3, GUI_WM_DDE_ACK, GUI_DDE_FACK, 0x1234, false, false),
                    0x12348000U);
    host_expect("ack unpacks", gui_dde_unpack(&dde, GUI_WM_DDE_ACK, 0x12348000U, &low, &high) &&
                                   low == GUI_DDE_FACK && high == 0x1234);
    host_expect_u32("initiate",
                    gui_dde_pack(&dde, 3, GUI_WM_DDE_INITIATE, 0x11, 0x22, false, false),
                    0x00220011U);
    host_expect_u32("execute", gui_dde_pack(&dde, 3, GUI_WM_DDE_EXECUTE, 0, 0x1234, false, true),
                    0x00001234U);
    host_expect_u32("data with no block (data0)",
                    gui_dde_pack(&dde, 3, GUI_WM_DDE_DATA, 0x1234, 0x56, false, false), 0);

    low = 0x93939393U;
    high = 0x93939393U;
    host_expect("nor does a change with an item and no block (Q119DDR)",
                !gui_dde_unpack(&dde, GUI_WM_DDE_DATA, 0xC0990000U, &low, &high) &&
                    low == 0x93939393U && high == 0x93939393U);
    host_expect("data of 0 does not unpack",
                !gui_dde_unpack(&dde, GUI_WM_DDE_DATA, 0, &low, &high) && low == 0x93939393U &&
                    high == 0x93939393U);
    host_expect("a raw value unpacks to its words",
                gui_dde_unpack(&dde, GUI_WM_DDE_ACK, 0x00560034U, &low, &high) && low == 0x34 &&
                    high == 0x56);

    uint32_t data = gui_dde_pack(&dde, 3, GUI_WM_DDE_DATA, 0x00560010U, 0xC099, true, false);

    host_expect_u32("a block's data: the atom high", data >> 16, 0xC099);
    host_expect("its token low, no handle's word",
                (data & 0xFFFFU) != 0 && (data & 0xFFFFU) != 0x0010U);
    host_expect("the token unpacks to the block",
                gui_dde_unpack(&dde, GUI_WM_DDE_POKE, data, &low, &high) && low == 0x00560010U &&
                    high == 0xC099);
    host_expect_u32("the same block, the same token (datanoat)",
                    gui_dde_pack(&dde, 3, GUI_WM_DDE_ADVISE, 0x00560010U, 0, true, false),
                    data & 0xFFFFU);

    uint32_t ack = gui_dde_pack(&dde, 3, GUI_WM_DDE_ACK, GUI_DDE_FACK, 0x00560010U, false, true);

    host_expect_u32("an ack with a block: status low (ackh)", ack & 0xFFFFU, GUI_DDE_FACK);
    host_expect("its block back from the token",
                gui_dde_unpack(&dde, GUI_WM_DDE_ACK, ack, &low, &high) && low == GUI_DDE_FACK &&
                    high == 0x00560010U);
    host_expect("another process's block, another token",
                gui_dde_pack(&dde, 4, GUI_WM_DDE_DATA, 0x00560010U, 0, true, false) !=
                    (data & 0xFFFFU));

    for (uint32_t block = 1; block < GUI_DDE_TOKENS - 1U; block++) {
        (void) gui_dde_pack(&dde, 5, GUI_WM_DDE_DATA, block << 16, 0, true, false);
    }
    host_expect("the token of 512 packs ago is still good",
                gui_dde_unpack(&dde, GUI_WM_DDE_POKE, data, &low, &high) && low == 0x00560010U);
}

static void data_handles(void)
{
    start();

    GuiDdeData *data = gui_dde_data_new(&dde, 3, 0x00560010U, 28);
    uint32_t handle = gui_dde_handle(&data->head);

    host_expect("a data handle is neither 0 nor 1", handle > 1);
    host_expect("it names its block", gui_dde_data(&dde, 3, handle) == data && data->size == 28);
    host_expect("to its own process alone", gui_dde_data(&dde, 4, handle) == NULL);
    host_expect_u32("it is alive", gui_dde_live(&dde), 1);
    gui_dde_free(&dde, &data->head);
    host_expect("freed, it names nothing", gui_dde_data(&dde, 3, handle) == NULL);
}

void test_gui_dde(void)
{
    instances();
    growth();
    strings();
    conversations();
    transactions();
    names();
    links();
    carries();
    answers();
    packing();
    data_handles();
}
