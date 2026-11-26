/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "gui_dde.h"

static GuiDde dde;

static void instances(void)
{
    gui_dde_init(&dde);

    uint32_t first = gui_dde_instance_new(&dde, 7, 9, 0x401000, 0x10);
    uint32_t second = gui_dde_instance_new(&dde, 7, 9, 0x401000, 0x10);

    host_expect("an id is never 0", first != 0 && second != 0 && first != second);
    host_expect("an id looks like no small integer", (first & 0xFFFFU) >= 0x0220U);
    host_expect("an id names its instance",
                gui_dde_instance(&dde, first) != NULL && gui_dde_instance(&dde, first)->tid == 9);
    host_expect_u32("a new instance has no error", gui_dde_take_error(&dde, first), 0);

    gui_dde_instance(&dde, first)->error = GUI_DMLERR_NO_CONV_ESTABLISHED;
    host_expect_u32("DdeGetLastError answers the error", gui_dde_take_error(&dde, first),
                    GUI_DMLERR_NO_CONV_ESTABLISHED);
    host_expect_u32("and clears it", gui_dde_take_error(&dde, first), 0);

    gui_dde_instance_free(&dde, second);
    host_expect("a freed id names nothing", gui_dde_instance(&dde, second) == NULL);
    host_expect_u32("id 0 is not initialized (Q93DDE hszbad)", gui_dde_take_error(&dde, 0),
                    GUI_DMLERR_DLL_NOT_INITIALIZED);
    host_expect_u32("a freed id is a bad parameter (Q93DDE uninit)",
                    gui_dde_take_error(&dde, second), GUI_DMLERR_INVALIDPARAMETER);

    uint32_t again = gui_dde_instance_new(&dde, 7, 9, 0x401000, 0x10);

    host_expect("its slot again is another id",
                again != second && gui_dde_instance(&dde, second) == NULL);

    for (uint32_t index = 0; index < GUI_DDE_INSTANCES; index++) {
        (void) gui_dde_instance_new(&dde, 7, 9, 0, 0);
    }
    host_expect_u32("none past the last slot", gui_dde_instance_new(&dde, 7, 9, 0, 0), 0);
}

static void strings(void)
{
    gui_dde_init(&dde);

    uint32_t id = gui_dde_instance_new(&dde, 7, 9, 0, 0);
    GuiDdeInstance *instance = gui_dde_instance(&dde, id);

    host_expect("a string is added", gui_dde_string_add(instance, 0xC0C7));
    host_expect("and the same again", gui_dde_string_add(instance, 0xC0C7));
    host_expect("the first free", gui_dde_string_release(instance, 0xC0C7));
    host_expect("the second free", gui_dde_string_release(instance, 0xC0C7));
    host_expect("a third free is FALSE (Q93DDE unhsz c)",
                !gui_dde_string_release(instance, 0xC0C7));
    host_expect("a string never made is FALSE", !gui_dde_string_release(instance, 0xC0CC));
}

static void conversations(void)
{
    gui_dde_init(&dde);

    uint32_t id = gui_dde_instance_new(&dde, 7, 9, 0, 0);
    uint32_t handle = gui_dde_conversation_new(&dde, id);
    GuiDdeConversation *conversation = gui_dde_conversation(&dde, handle);

    host_expect("a conversation of a live instance", handle != 0 && conversation != NULL);
    host_expect("it starts connecting", conversation->state == GuiDdeConnecting);
    host_expect_u32("its handle round trips", gui_dde_conversation_handle(&dde, conversation),
                    handle);
    conversation->client = 0x2A2;
    host_expect("found by its window", gui_dde_conversation_of_window(&dde, 0x2A2) == conversation);
    host_expect("no conversation of a bad instance", gui_dde_conversation_new(&dde, 0) == 0);
    host_expect("handle 0 names nothing", gui_dde_conversation(&dde, 0) == NULL);

    gui_dde_conversation_free(&dde, conversation);
    host_expect("a freed handle names nothing", gui_dde_conversation(&dde, handle) == NULL);
    host_expect("nor does its window", gui_dde_conversation_of_window(&dde, 0x2A2) == NULL);
    host_expect_u32("the instance alone is alive", gui_dde_live(&dde), 1);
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
    static GuiDde dde;
    uint32_t low = 0x93939393U;
    uint32_t high = 0x93939393U;

    gui_dde_init(&dde);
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
}

static void data_handles(void)
{
    static GuiDde dde;
    GuiDdeInstance instance;

    gui_dde_init(&dde);

    uint32_t handle = gui_dde_data_new(&dde, 3, 0x00560010U, 28);

    host_expect("a data handle is neither 0 nor 1", handle > 1);
    host_expect("it names its block",
                gui_dde_data(&dde, handle) != NULL && gui_dde_data(&dde, handle)->size == 28);
    host_expect_u32("it is alive", gui_dde_live(&dde), 1);
    gui_dde_data_free(&dde, gui_dde_data(&dde, handle));
    host_expect("freed, it names nothing", gui_dde_data(&dde, handle) == NULL);
    host_expect("nor does a conversation's handle", gui_dde_data(&dde, 0x00050180U) == NULL);

    memset(&instance, 0, sizeof(instance));
    host_expect_u32("the first transaction (Q97DDE2 req_a)", gui_dde_transaction_id(&instance),
                    0x00010060U);
    host_expect_u32("the second", gui_dde_transaction_id(&instance), 0x00020060U);
}

void test_gui_dde(void)
{
    instances();
    strings();
    conversations();
    answers();
    packing();
    data_handles();
}
