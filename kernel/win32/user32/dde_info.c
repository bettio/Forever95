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

#include "dde.h"
#include "gui_dde.h"
#include "gui_gateway.h"
#include "libk.h"
#include "user32_internal.h"
#include "user_access.h"

/*
 * What a program asks of a DDE conversation and of the transactions on their
 * way, and the value of its own that it keeps with either (ADR-813).
 */

/* In place of a transaction's id: the conversation, or the transaction that is waited for. */
#define QID_SYNC 0xFFFFFFFFU

/* CONVINFO's status bits. */
#define ST_CONNECTED 0x0001U
#define ST_ADVISE 0x0002U
#define ST_ISLOCAL 0x0004U
#define ST_CLIENT 0x0010U
#define ST_TERMINATED 0x0020U

/* CONVINFO's states: none, connected, and each transaction's, sent and then answered. */
#define XST_NULL 0U
#define XST_CONNECTED 2U
#define XST_REQSENT 5U
#define XST_POKESENT 7U
#define XST_EXECSENT 9U
#define XST_ADVSENT 11U
#define XST_UNADVSENT 12U
#define XST_ADVACKRCVD 13U
#define XST_UNADVACKRCVD 14U

typedef struct
{
    uint32_t cb;
    uint32_t hUser;
    uint32_t hConvPartner;
    uint32_t hszSvcPartner;
    uint32_t hszServiceReq;
    uint32_t hszTopic;
    uint32_t hszItem;
    uint32_t wFmt;
    uint32_t wType;
    uint32_t wStatus;
    uint32_t wConvst;
    uint32_t wLastError;
    uint32_t hConvList;
    User32DdeContext ConvCtxt;
    uint32_t hwnd;
    uint32_t hwndPartner;
} ConversationInfo;

static uint32_t state_of(const GuiDdeConversation *conversation,
                         const GuiDdeTransaction *transaction)
{
    if (transaction == NULL) {
        return conversation->state == GuiDdeConnected ? XST_CONNECTED : XST_NULL;
    }
    switch (transaction->type) {
    case XTYP_REQUEST:
        return XST_REQSENT + (transaction->answered ? 1U : 0U);
    case XTYP_POKE:
        return XST_POKESENT + (transaction->answered ? 1U : 0U);
    case XTYP_EXECUTE:
        return XST_EXECSENT + (transaction->answered ? 1U : 0U);
    case XTYP_ADVSTART:
        return transaction->answered ? XST_ADVACKRCVD : XST_ADVSENT;
    case XTYP_ADVSTOP:
    default:
        return transaction->answered ? XST_UNADVACKRCVD : XST_UNADVSENT;
    }
}

/*
 * A client's with no transaction tells of the one that made it, in text; a
 * server's tells nothing of its client (Q119DDS info, state).
 */
static void describe(const GuiDdeConversation *conversation, const GuiDdeTransaction *transaction,
                     ConversationInfo *info)
{
    const GuiDdeConversation *partner =
        conversation->server
            ? NULL
            : gui_dde_conversation_of_window(user32_dde_state(), conversation->partner);

    memset(info, 0, sizeof(*info));
    info->cb = sizeof(*info);
    info->hUser = transaction != NULL ? transaction->user : conversation->user;
    info->hConvPartner = partner != NULL ? gui_dde_handle(&partner->head) : 0;
    info->hszSvcPartner = conversation->server ? 0 : conversation->partner_service;
    info->hszServiceReq = conversation->service;
    info->hszTopic = conversation->topic;
    if (transaction != NULL) {
        info->hszItem = transaction->item;
        info->wFmt = transaction->format;
        info->wType = transaction->type;
    } else if (!conversation->server) {
        info->wFmt = 1;
        info->wType = XTYP_CONNECT;
    }
    info->wStatus = (conversation->state == GuiDdeConnected ? ST_CONNECTED : ST_TERMINATED) |
                    (conversation->server ? 0U : ST_CLIENT) | (partner != NULL ? ST_ISLOCAL : 0U) |
                    (conversation->links != NULL ? ST_ADVISE : 0U);
    info->wConvst = state_of(conversation, transaction);
    info->wLastError = conversation->instance->error;
    info->ConvCtxt = USER32_DDE_CONTEXT;
    info->hwnd = conversation->window;
    info->hwndPartner = conversation->partner;
}

/* The transaction an instance's thread waits for in this conversation, or NULL. */
static GuiDdeTransaction *waited_for(const GuiDdeConversation *conversation)
{
    GuiDdeTransaction *transaction = conversation->transactions;

    while (transaction != NULL && (transaction->id != 0 || transaction->given_up)) {
        transaction = transaction->next;
    }

    return transaction;
}

/*
 * The conversation a call names, and the transaction when it names one:
 * false, with the instance's error set, when there is no such.
 */
static bool find(const GuiCall *call, uint32_t handle, uint32_t id, uint32_t no_conversation,
                 GuiDdeConversation **conversation_out, GuiDdeTransaction **transaction_out)
{
    GuiDdeConversation *conversation = gui_dde_conversation(user32_dde_state(), handle);

    *conversation_out = conversation;
    *transaction_out = NULL;
    if (conversation == NULL) {
        user32_dde_set_error(user32_dde_thread_instance(call), no_conversation);
        return false;
    }
    if (id == QID_SYNC) {
        return true;
    }
    *transaction_out = gui_dde_transaction(conversation, id);
    if (*transaction_out == NULL) {
        user32_dde_set_error(conversation->instance, GUI_DMLERR_UNFOUND_QUEUE_ID);
    }

    return *transaction_out != NULL;
}

/* The bytes written, at most what the caller's structure says it has room for, or 0. */
UINT WINAPI u32_DdeQueryConvInfo(DWORD hConv, DWORD idTransaction, void *pConvInfo)
{
    GuiCall call;
    UINT answer = 0;
    GuiDdeConversation *conversation;
    GuiDdeTransaction *transaction;
    ConversationInfo info;
    uint32_t room = 0;

    gui_gateway_enter(&call, GuiOpDde);

    if (find(&call, hConv, idTransaction, GUI_DMLERR_NO_CONV_ESTABLISHED, &conversation,
             &transaction)) {
        if (pConvInfo == NULL || !process_copy_in(&room, pConvInfo, sizeof(room))) {
            user32_dde_set_error(conversation->instance, GUI_DMLERR_INVALIDPARAMETER);
        } else {
            describe(conversation,
                     idTransaction == QID_SYNC ? waited_for(conversation) : transaction, &info);
            if (idTransaction == QID_SYNC) {
                info.hUser = conversation->user;
            }
            room = room < sizeof(info) ? room : sizeof(info);
            answer = process_copy_out(pConvInfo, &info, room) ? room : 0;
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

BOOL WINAPI u32_DdeSetUserHandle(DWORD hConv, DWORD id, DWORD hUser)
{
    GuiCall call;
    BOOL answer = FALSE;
    GuiDdeConversation *conversation;
    GuiDdeTransaction *transaction;

    gui_gateway_enter(&call, GuiOpDde);

    if (find(&call, hConv, id, GUI_DMLERR_INVALIDPARAMETER, &conversation, &transaction)) {
        if (transaction != NULL) {
            transaction->user = hUser;
        } else {
            conversation->user = hUser;
        }
        answer = TRUE;
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * The program hears no more of an asynchronous transaction, which its server
 * is asked for all the same. The answer is TRUE for one given up before, and
 * for no conversation and no transaction, which gives up none (Q119DDS drop,
 * drop again, drop all). A conversation alone means every one of its own
 * (PROVISIONAL).
 */
BOOL WINAPI u32_DdeAbandonTransaction(DWORD idInst, DWORD hConv, DWORD idTransaction)
{
    GuiCall call;
    BOOL answer = FALSE;

    gui_gateway_enter(&call, GuiOpDde);

    GuiDdeInstance *instance = gui_dde_instance(user32_dde_state(), idInst);
    GuiDdeConversation *conversation = gui_dde_conversation(user32_dde_state(), hConv);

    if (instance == NULL) {
        answer = FALSE;
    } else if (hConv != 0 && conversation == NULL) {
        user32_dde_set_error(instance, GUI_DMLERR_INVALIDPARAMETER);
    } else {
        GuiDdeTransaction *transaction = conversation != NULL ? conversation->transactions : NULL;

        for (; transaction != NULL; transaction = transaction->next) {
            if (transaction->id != 0 && (idTransaction == 0 || transaction->id == idTransaction)) {
                transaction->given_up = true;
            }
        }
        answer = TRUE;
    }

    gui_gateway_leave(&call);

    return answer;
}
