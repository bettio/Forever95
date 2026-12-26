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

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "object_pool.h"

/*
 * DDEML's state (ADR-208): its instances, each a thread's, their string
 * handles and conversations, the data handles, and the blocks on their way
 * from one process to another. Each is an object of one pool, which takes
 * more memory as it needs it (ADR-813), so nothing here has a number of its
 * own that a program can use up. Pure: what a call answers and what it keeps,
 * with the windows, atoms and messages left to the kernel's USER32.
 */

/*
 * The objects there is room for from the start, how many more come at a
 * time, and the most: a handle's low word holds an object's index.
 */
#define GUI_DDE_FIRST 64U
#define GUI_DDE_PART 64U
#define GUI_DDE_MOST 0x3F80U
#define GUI_DDE_PARTS ((GUI_DDE_MOST - GUI_DDE_FIRST) / GUI_DDE_PART)
/* The blocks packed into a DDE message's lParam, each under a 16-bit token, the latest kept. */
#define GUI_DDE_TOKENS 512U

/* The DMLERR_ values a call leaves for DdeGetLastError. */
#define GUI_DMLERR_NO_ERROR 0x0000U
#define GUI_DMLERR_BUSY 0x4001U
#define GUI_DMLERR_DLL_NOT_INITIALIZED 0x4003U
#define GUI_DMLERR_DLL_USAGE 0x4004U
#define GUI_DMLERR_EXECACKTIMEOUT 0x4005U
#define GUI_DMLERR_INVALIDPARAMETER 0x4006U
#define GUI_DMLERR_MEMORY_ERROR 0x4008U
#define GUI_DMLERR_NOTPROCESSED 0x4009U
#define GUI_DMLERR_NO_CONV_ESTABLISHED 0x400AU
#define GUI_DMLERR_POSTMSG_FAILED 0x400CU
#define GUI_DMLERR_REENTRANCY 0x400DU
#define GUI_DMLERR_SYS_ERROR 0x400FU
#define GUI_DMLERR_UNFOUND_QUEUE_ID 0x4011U

/* An acknowledgement's status bits. */
#define GUI_DDE_FACK 0x8000U
#define GUI_DDE_FBUSY 0x4000U

/* The transactions whose answer is not one like the others'. */
#define GUI_XTYP_EXECUTE 0x4050U
#define GUI_XTYP_REQUEST 0x20B0U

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
    /* Its window is asking the top-level windows, no partner yet. */
    GuiDdeConnecting,
    GuiDdeConnected,
    /* Its partner ended it, or it was told to end; it takes no transaction. */
    GuiDdeEnded
} gui_dde_state_t;

typedef enum
{
    GuiDdeTypeInstance = 1,
    GuiDdeTypeString,
    GuiDdeTypeConversation,
    GuiDdeTypeTransaction,
    GuiDdeTypeLink,
    GuiDdeTypeName,
    GuiDdeTypeData,
    GuiDdeTypeCarry,
    GuiDdeTypeCopy
} gui_dde_type_t;

/* What every object starts with. An object's owner in the pool is a process. */
typedef struct GuiDdeHead
{
    ObjectPoolRef ref;
    gui_dde_type_t type;
} GuiDdeHead;

/* A string handle, a global atom, and how many times its instance made it. */
typedef struct GuiDdeString
{
    GuiDdeHead head;
    struct GuiDdeString *next;
    uint32_t count;
    uint16_t atom;
} GuiDdeString;

/* A service name that an instance registered, a reference to its global atom. */
typedef struct GuiDdeName
{
    GuiDdeHead head;
    struct GuiDdeName *next;
    uint16_t atom;
} GuiDdeName;

typedef struct GuiDdeInstance
{
    GuiDdeHead head;
    uint32_t pid;
    uint32_t tid;
    uint32_t callback;
    uint32_t flags;
    uint32_t error;
    /* Its DMGClass window, hidden, on its thread. */
    uint32_t window;
    GuiDdeString *strings;
    GuiDdeName *names;
    /* DNS_FILTEROFF: it is asked about services that it has not registered, too. */
    bool any_service;
    /* DdeUninitialize waits for its partners; it takes no new one. */
    bool ending;
    /* How many asynchronous transactions it has begun, which numbers the next. */
    uint16_t transactions;
    /* Its thread waits for a transaction's answer, and may wait for no other meanwhile. */
    bool waiting;
} GuiDdeInstance;

/*
 * A transaction a client began, in its conversation's list from its message
 * to its answer. One given up, as its time was over, stays until its answer
 * comes, which nobody hears of but which lets its block go.
 */
typedef struct GuiDdeTransaction
{
    GuiDdeHead head;
    struct GuiDdeTransaction *next;
    /* What names an asynchronous one; 0 for one that is waited for. */
    uint32_t id;
    uint32_t type;
    uint16_t format;
    uint16_t item;
    uint32_t block;
    /* What DdeSetUserHandle gave it. */
    uint32_t user;
    bool given_up;
    bool answered;
    /* The answer: the acknowledgement's status, or a request's data handle. */
    uint16_t status;
    uint32_t data;
} GuiDdeTransaction;

/*
 * An item whose changes a client asked to hear of. The server's conversation
 * has it to tell them by; the client's too, as a change may be told with
 * nothing but the item, and the callback is given the format.
 */
typedef struct GuiDdeLink
{
    GuiDdeHead head;
    struct GuiDdeLink *next;
    uint16_t item;
    uint16_t format;
    /* A change is told with no data (XTYPF_NODATA). */
    bool no_data;
    /* Data waits until the client has acknowledged the last (XTYPF_ACKREQ). */
    bool one_by_one;
    /* Data is on its way that the client has not acknowledged, and its block. */
    bool sent;
    uint32_t block;
    /* It changed since, or DdePostAdvise has yet to come to it. */
    bool changed;
    bool due;
} GuiDdeLink;

typedef struct GuiDdeConversation
{
    GuiDdeHead head;
    GuiDdeInstance *instance;
    gui_dde_state_t state;
    /* This end is the server's. */
    bool server;
    /* What DdeSetUserHandle gave it. */
    uint32_t user;
    /* Its own window, a child of the instance's, and its partner's. */
    uint32_t window;
    uint32_t partner;
    uint16_t service;
    uint16_t topic;
    /* The atoms it deletes at its end: those the partner's acknowledgement gave, or a server's. */
    uint16_t partner_service;
    uint16_t partner_topic;
    /* In the order they were sent in, which is the one they are answered in. */
    GuiDdeTransaction *transactions;
    GuiDdeLink *links;
} GuiDdeConversation;

/* A block a packed lParam names by its token, and the process whose Global memory holds it. */
typedef struct GuiDdeToken
{
    uint32_t handle;
    uint32_t pid;
} GuiDdeToken;

/* A data handle: bytes in a block of its owner's Global memory. */
typedef struct GuiDdeData
{
    GuiDdeHead head;
    uint32_t block;
    uint32_t size;
    /* Where the bytes begin in the block: past a message's header, when it has room for one. */
    uint32_t offset;
    /* Its program's until that frees it (HDATA_APPOWNED). */
    bool owned;
    /* A message's block, which is not the handle's to free. */
    bool lent;
} GuiDdeData;

/*
 * A block posted to another process, whose object this is: the message that
 * brings it, its bytes in memory of the kernel's, and what else the lParam
 * held (the item's atom; nothing for an execute).
 */
typedef struct GuiDdeCarry
{
    GuiDdeHead head;
    uint32_t message;
    uint32_t from_pid;
    uint32_t original;
    uint32_t word;
    uint32_t size;
    void *bytes;
    size_t room;
} GuiDdeCarry;

/* An execute's block as its receiver was given it, and the sender's it was made from. */
typedef struct GuiDdeCopy
{
    GuiDdeHead head;
    uint32_t block;
    uint32_t from_pid;
    uint32_t original;
} GuiDdeCopy;

typedef union GuiDdeObject
{
    GuiDdeHead head;
    GuiDdeInstance instance;
    GuiDdeString string;
    GuiDdeConversation conversation;
    GuiDdeTransaction transaction;
    GuiDdeLink link;
    GuiDdeName name;
    GuiDdeData data;
    GuiDdeCarry carry;
    GuiDdeCopy copy;
} GuiDdeObject;

typedef struct GuiDde
{
    ObjectPool pool;
    ObjectPoolSlot slots[GUI_DDE_FIRST];
    GuiDdeObject storage[GUI_DDE_FIRST];
    ObjectPoolPart parts[GUI_DDE_PARTS];
    GuiDdeToken tokens[GUI_DDE_TOKENS];
    uint32_t next_token;
} GuiDde;

/* Nothing alive; @p room gives the memory for more objects than there are from the start. */
void gui_dde_init(GuiDde *dde, object_pool_room_fn room, void *room_context);

/**
 * @brief An object's name for a program: an instance's id, a conversation's or a data's handle
 *
 * Never 0 or 1, nor the name of anything again once the object is gone.
 */
uint32_t gui_dde_handle(const GuiDdeHead *object);

/* An object gone, whatever it is; what it named is its caller's to let go first. */
void gui_dde_free(GuiDde *dde, GuiDdeHead *object);

/**
 * @brief Every object of a process gone, @p gone told of each before
 */
void gui_dde_release_owner(GuiDde *dde, uint32_t pid, void (*gone)(void *object, void *context),
                           void *context);

/* A new instance for a thread, or NULL when there is no memory. */
GuiDdeInstance *gui_dde_instance_new(GuiDde *dde, uint32_t pid, uint32_t tid, uint32_t callback,
                                     uint32_t flags);

/* The live instance an id names, or NULL. */
GuiDdeInstance *gui_dde_instance(const GuiDde *dde, uint32_t id);

/* The next instance of a thread, from a cursor that starts at 0, or NULL after the last. */
GuiDdeInstance *gui_dde_next_instance(const GuiDde *dde, uint32_t tid, uint32_t *cursor);

/**
 * @brief What DdeGetLastError answers for an id, and the error cleared
 *
 * Q93DDE: 0 is DMLERR_DLL_NOT_INITIALIZED (hszbad); an id that names no
 * instance any more DMLERR_INVALIDPARAMETER (uninit).
 */
uint32_t gui_dde_take_error(GuiDde *dde, uint32_t id);

/* A string handle made once more: false when there is no memory for it. */
bool gui_dde_string_add(GuiDde *dde, GuiDdeInstance *instance, uint16_t atom);

/**
 * @brief A string handle freed once: false when the instance holds it no more
 *        (Q93DDE unhsz: the third free of a handle made twice)
 */
bool gui_dde_string_release(GuiDde *dde, GuiDdeInstance *instance, uint16_t atom);

/* The instance whose window @p window is, or NULL. */
GuiDdeInstance *gui_dde_instance_of_window(const GuiDde *dde, uint32_t window);

/* A service name registered: false when there is no memory for it. */
bool gui_dde_name_add(GuiDde *dde, GuiDdeInstance *instance, uint16_t atom);

/* A name registered no more, @p atom or, when that is 0, any: its atom, or 0 for none such. */
uint16_t gui_dde_name_release(GuiDde *dde, GuiDdeInstance *instance, uint16_t atom);

/**
 * @brief Whether an instance is asked for a service: one it registered, any
 *        one with its filter off (Q119DDS another), any of its own for 0
 */
bool gui_dde_serves(const GuiDdeInstance *instance, uint16_t service);

/* A new conversation of an instance, or NULL when there is no memory. */
GuiDdeConversation *gui_dde_conversation_new(GuiDde *dde, GuiDdeInstance *instance);

/* The live conversation a handle names, or NULL. */
GuiDdeConversation *gui_dde_conversation(const GuiDde *dde, uint32_t handle);

/* The conversation whose window @p window is, or NULL. */
GuiDdeConversation *gui_dde_conversation_of_window(const GuiDde *dde, uint32_t window);

/* The next conversation of an instance's, from a cursor that starts at 0, or NULL after the last.
 */
GuiDdeConversation *gui_dde_next_conversation(const GuiDde *dde, const GuiDdeInstance *instance,
                                              uint32_t *cursor);

/**
 * @brief An execute's answer from its acknowledgement's status (Q93DDE ack,
 *        nack, busy): 1 and no error when acknowledged, else 0 and the error
 */
uint32_t gui_dde_ack_result(uint16_t status, uint32_t *error_out);

/**
 * @brief PackDDElParam's value (Q93DDE pack, Q97DDE2 pack)
 *
 * A block goes into the lParam as a 16-bit token, as Windows 95 put its
 * selector there: data, a poke and an advise are MAKELONG(token, atom), and
 * 0 with no block; an acknowledgement carrying a block is MAKELONG(status,
 * token); an execute's lParam is its block itself; everything else is
 * MAKELONG of the two. Nothing is allocated, so FreeDDElParam frees nothing.
 *
 * @param low_block @p low is a block of @p pid's Global memory
 * @param high_block @p high is one
 */
uint32_t gui_dde_pack(GuiDde *dde, uint32_t pid, uint32_t message, uint32_t low, uint32_t high,
                      bool low_block, bool high_block);

/**
 * @brief UnpackDDElParam: a token back to its block, the rest as packed
 *
 * Data, a poke and an advise with no token answer false, the outputs
 * untouched (Q97DDE2 data0; Q119DDR's change told with no data, which has an
 * item). A token no pack gave comes back as it is.
 */
bool gui_dde_unpack(const GuiDde *dde, uint32_t message, uint32_t packed, uint32_t *low_out,
                    uint32_t *high_out);

/* A new data handle of a process's, or NULL when there is no memory. */
GuiDdeData *gui_dde_data_new(GuiDde *dde, uint32_t pid, uint32_t block, uint32_t size);

/* The live data a handle of the process's names, or NULL. */
GuiDdeData *gui_dde_data(const GuiDde *dde, uint32_t pid, uint32_t handle);

/* A new carry for a process, or NULL when there is no memory. */
GuiDdeCarry *gui_dde_carry_new(GuiDde *dde, uint32_t to_pid);

/* What the receiver's queue holds in place of the lParam: no block's handle or token. */
uint32_t gui_dde_carry_mark(const GuiDdeCarry *carry);

/* The carry of a process's that a queued lParam marks, or NULL. */
GuiDdeCarry *gui_dde_carry(const GuiDde *dde, uint32_t pid, uint32_t mark);

/* A new copy of a process's, or NULL when there is no memory. */
GuiDdeCopy *gui_dde_copy_new(GuiDde *dde, uint32_t pid, uint32_t block);

/* The copy a process was given as @p block, or NULL. */
GuiDdeCopy *gui_dde_copy(const GuiDde *dde, uint32_t pid, uint32_t block);

/**
 * @brief The id of an instance's next asynchronous transaction: its count in
 *        the high word, 0x60 in the low (Q97DDE2: 0x00010060 to 0x00050060)
 */
uint32_t gui_dde_transaction_id(GuiDdeInstance *instance);

/* A new transaction, the last of its conversation's, or NULL when there is no memory. */
GuiDdeTransaction *gui_dde_transaction_new(GuiDde *dde, GuiDdeConversation *conversation,
                                           uint32_t type, uint16_t format, uint16_t item);

/* The conversation's transaction an id names, one given up left out, or NULL. */
GuiDdeTransaction *gui_dde_transaction(const GuiDdeConversation *conversation, uint32_t id);

/* The live transaction a handle of gui_dde_handle's names, or NULL. */
GuiDdeTransaction *gui_dde_transaction_named(const GuiDde *dde, uint32_t handle);

/**
 * @brief The transaction an answer is for: the first unanswered one whose
 *        item it names, or an execute's block, else the first unanswered
 *
 * @param word What the answer names: an item's atom, or a block's handle
 * @param request Data came, which answers nothing but a request
 */
GuiDdeTransaction *gui_dde_transaction_for(const GuiDdeConversation *conversation, uint32_t word,
                                           bool request);

/* A transaction out of its conversation's list, and gone. */
void gui_dde_transaction_free(GuiDde *dde, GuiDdeConversation *conversation,
                              GuiDdeTransaction *transaction);

/* The conversation's link for an item, in any format when @p format is 0, or NULL. */
GuiDdeLink *gui_dde_link(const GuiDdeConversation *conversation, uint16_t item, uint16_t format);

/* The link for an item in a format, made when there is none yet, or NULL when there is no memory.
 */
GuiDdeLink *gui_dde_link_add(GuiDde *dde, GuiDdeConversation *conversation, uint16_t item,
                             uint16_t format);

/* A link out of its conversation's list, and gone. */
void gui_dde_link_free(GuiDde *dde, GuiDdeConversation *conversation, GuiDdeLink *link);

/**
 * @brief Mark an instance's links for an item as due to be told that it changed
 *
 * @param topic The conversations' topic, or 0 for every one
 * @param item The item, or 0 for every one
 * @return How many of them are told with data
 */
uint32_t gui_dde_links_due(const GuiDde *dde, const GuiDdeInstance *instance, uint16_t topic,
                           uint16_t item);

/* The next link of an instance's that is due, no longer so, and its conversation, or NULL. */
GuiDdeLink *gui_dde_next_due(const GuiDde *dde, const GuiDdeInstance *instance,
                             GuiDdeConversation **conversation_out);

/* How many objects are alive, for the reap's check. */
uint32_t gui_dde_live(const GuiDde *dde);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_DDE_H_ */
