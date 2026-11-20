/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_DDE_H_
#define _GUI_DDE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The DDEML client's state (ADR-208): its instances, each a thread's, and
 * their conversations. Pure: what a call answers and what it keeps, with the
 * windows, atoms and messages left to the kernel's USER32.
 */

#define GUI_DDE_INSTANCES 8U
#define GUI_DDE_CONVERSATIONS 16U
#define GUI_DDE_STRINGS 32U

/* The DMLERR_ values a call leaves for DdeGetLastError. */
#define GUI_DMLERR_NO_ERROR 0x0000U
#define GUI_DMLERR_BUSY 0x4001U
#define GUI_DMLERR_DLL_NOT_INITIALIZED 0x4003U
#define GUI_DMLERR_EXECACKTIMEOUT 0x4005U
#define GUI_DMLERR_INVALIDPARAMETER 0x4006U
#define GUI_DMLERR_MEMORY_ERROR 0x4008U
#define GUI_DMLERR_NOTPROCESSED 0x4009U
#define GUI_DMLERR_NO_CONV_ESTABLISHED 0x400AU
#define GUI_DMLERR_POSTMSG_FAILED 0x400CU
#define GUI_DMLERR_SYS_ERROR 0x400FU

/* An acknowledgement's status bits. */
#define GUI_DDE_FACK 0x8000U
#define GUI_DDE_FBUSY 0x4000U

/* The DDE messages, from WM_DDE_FIRST. */
#define GUI_WM_DDE_INITIATE 0x03E0U
#define GUI_WM_DDE_TERMINATE 0x03E1U
#define GUI_WM_DDE_ADVISE 0x03E2U
#define GUI_WM_DDE_UNADVISE 0x03E3U
#define GUI_WM_DDE_ACK 0x03E4U
#define GUI_WM_DDE_DATA 0x03E5U
#define GUI_WM_DDE_REQUEST 0x03E6U
#define GUI_WM_DDE_POKE 0x03E7U
#define GUI_WM_DDE_EXECUTE 0x03E8U

typedef enum
{
    GuiDdeFree,
    /* Its window is asking the top-level windows, no partner yet. */
    GuiDdeConnecting,
    GuiDdeConnected,
    /* Its partner ended it, or it was told to end; it takes no transaction. */
    GuiDdeEnded
} gui_dde_state_t;

/* A string handle, a global atom, and how many times its instance made it. */
typedef struct GuiDdeString
{
    uint16_t atom;
    uint16_t count;
} GuiDdeString;

typedef struct GuiDdeInstance
{
    bool used;
    uint16_t generation;
    uint32_t pid;
    uint32_t tid;
    uint32_t callback;
    uint32_t flags;
    uint32_t error;
    /* Its DMGClass window, hidden, on its thread. */
    uint32_t window;
    GuiDdeString strings[GUI_DDE_STRINGS];
} GuiDdeInstance;

typedef struct GuiDdeConversation
{
    gui_dde_state_t state;
    uint16_t generation;
    uint32_t instance;
    /* Its DMGClientClass window, a child of the instance's. */
    uint32_t client;
    uint32_t partner;
    uint16_t service;
    uint16_t topic;
    /* The atoms the partner's acknowledgement gave, which the client deletes. */
    uint16_t partner_service;
    uint16_t partner_topic;
    /* The execute in flight: its block, and whether and how it was answered. */
    bool waiting;
    bool answered;
    uint16_t status;
    uint32_t block;
    /* A timed-out execute's block, freed when its acknowledgement comes after all. */
    uint32_t late_block;
} GuiDdeConversation;

typedef struct GuiDde
{
    GuiDdeInstance instances[GUI_DDE_INSTANCES];
    GuiDdeConversation conversations[GUI_DDE_CONVERSATIONS];
    uint16_t next_generation;
} GuiDde;

void gui_dde_init(GuiDde *dde);

/**
 * @brief A new instance for a thread; its id, never 0, or 0 when all are taken
 *
 * An id is a slot and a generation, so a stale one names nothing again.
 */
uint32_t gui_dde_instance_new(GuiDde *dde, uint32_t pid, uint32_t tid, uint32_t callback,
                              uint32_t flags);

/* The live instance an id names, or NULL. */
GuiDdeInstance *gui_dde_instance(GuiDde *dde, uint32_t id);

/* The slot of an instance, for its conversations. */
uint32_t gui_dde_instance_slot(const GuiDde *dde, const GuiDdeInstance *instance);

void gui_dde_instance_free(GuiDde *dde, uint32_t id);

/**
 * @brief What DdeGetLastError answers for an id, and the error cleared
 *
 * Q93DDE: 0 is DMLERR_DLL_NOT_INITIALIZED (hszbad); an id that names no
 * instance any more DMLERR_INVALIDPARAMETER (uninit).
 */
uint32_t gui_dde_take_error(GuiDde *dde, uint32_t id);

/* A string handle made once more: false when the instance holds as many as it can. */
bool gui_dde_string_add(GuiDdeInstance *instance, uint16_t atom);

/**
 * @brief A string handle freed once: false when the instance holds it no more
 *        (Q93DDE unhsz: the third free of a handle made twice)
 */
bool gui_dde_string_release(GuiDdeInstance *instance, uint16_t atom);

/* A new conversation of an instance; its handle, never 0, or 0 when all are taken. */
uint32_t gui_dde_conversation_new(GuiDde *dde, uint32_t instance_id);

/* The conversation a handle names, any state but free, or NULL. */
GuiDdeConversation *gui_dde_conversation(GuiDde *dde, uint32_t handle);

/* The conversation whose window @p client is, or NULL. */
GuiDdeConversation *gui_dde_conversation_of_window(GuiDde *dde, uint32_t client);

/* The handle of a conversation, for a callback. */
uint32_t gui_dde_conversation_handle(const GuiDde *dde, const GuiDdeConversation *conversation);

void gui_dde_conversation_free(GuiDde *dde, GuiDdeConversation *conversation);

/**
 * @brief An execute's answer from its acknowledgement's status (Q93DDE ack,
 *        nack, busy): 1 and no error when acknowledged, else 0 and the error
 */
uint32_t gui_dde_ack_result(uint16_t status, uint32_t *error_out);

/**
 * @brief PackDDElParam's value (Q93DDE pack)
 *
 * Windows 95 packs nothing into memory: an acknowledgement's pair and the
 * rest are MAKELONG of the two, an execute's lParam is its handle, and data,
 * a poke and an advise answer 0 here, as Windows 95 answered for a value
 * that is no handle of its (PROVISIONAL: a real one).
 */
uint32_t gui_dde_pack(uint32_t message, uint32_t low, uint32_t high);

/**
 * @brief UnpackDDElParam: false, the outputs untouched, for data, a poke and
 *        an advise, whose packing gave nothing
 */
bool gui_dde_unpack(uint32_t message, uint32_t packed, uint32_t *low_out, uint32_t *high_out);

/* How many instances and conversations are alive, for the reap's check. */
uint32_t gui_dde_live(const GuiDde *dde);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_DDE_H_ */
