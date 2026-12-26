/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DDE_H_
#define _DDE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "global_memory.h"
#include "gui_dde.h"
#include "gui_gateway.h"
#include "phys.h"

/*
 * What DDEML's files share: dde.c, a conversation's client and what both its
 * ends use; dde_server.c, its server; dde_info.c, what a program asks and
 * keeps of one; and dde_carry.c, the blocks that go to another process.
 *
 * Whatever calls the program back may find the instance, the conversation or
 * the link gone when it returns, and looks them up again by their handles.
 */

/* GMEM_MOVEABLE | GMEM_DDESHARE. */
#define USER32_DDE_BLOCK_FLAGS (GLOBAL_FLAG_MOVEABLE | 0x2000U)

/* The flags word of DDEDATA, DDEPOKE and DDEADVISE, and the bytes it and the format take. */
#define USER32_DDE_FACKREQ 0x8000U
#define USER32_DDE_FDEFERUPD 0x4000U
#define USER32_DDE_FRELEASE 0x2000U
#define USER32_DDE_FRESPONSE 0x1000U
#define USER32_DDE_HEADER 4U

/* DdeInitializeA's flags: what an instance is not to be asked, or told. */
#define APPCMD_CLIENTONLY 0x00000010U
#define CBF_FAIL_SELFCONNECTIONS 0x00001000U
#define CBF_FAIL_CONNECTIONS 0x00002000U
#define CBF_FAIL_ADVISES 0x00004000U
#define CBF_FAIL_EXECUTES 0x00008000U
#define CBF_FAIL_POKES 0x00010000U
#define CBF_FAIL_REQUESTS 0x00020000U
#define CBF_SKIP_CONNECT_CONFIRMS 0x00040000U
#define CBF_SKIP_REGISTRATIONS 0x00080000U
#define CBF_SKIP_UNREGISTRATIONS 0x00100000U
#define CBF_SKIP_DISCONNECTS 0x00200000U

/* The transactions both ends know. */
#define XTYP_EXECUTE GUI_XTYP_EXECUTE
#define XTYP_REQUEST GUI_XTYP_REQUEST
#define XTYP_POKE 0x4090U
#define XTYP_ADVSTART 0x1030U
#define XTYP_ADVSTOP 0x8040U
#define XTYP_CONNECT 0x1062U

/* A callback's arguments: type, format, conversation, two strings, data, and two words. */
#define USER32_DDE_ARGUMENTS 8U
#define USER32_DDE_DATA1 6U

/* CONVCONTEXT, and what DDEML puts in it for a client of its own (Q119DDS state). */
typedef struct User32DdeContext
{
    uint32_t cb;
    uint32_t wFlags;
    uint32_t wCountryID;
    int32_t iCodePage;
    uint32_t dwLangID;
    uint32_t dwSecurity;
    uint32_t qos[3];
} User32DdeContext;

#define USER32_DDE_CONTEXT ((User32DdeContext) {.cb = sizeof(User32DdeContext), .iCodePage = 1004})

GuiDde *user32_dde_state(void);

/** @brief The calling thread's first instance, or NULL */
GuiDdeInstance *user32_dde_thread_instance(const GuiCall *call);

/** @brief What DdeGetLastError answers next for an instance; NULL is none */
void user32_dde_set_error(GuiDdeInstance *instance, uint32_t error);

/** @brief One reference more to a global atom, and the atom again; 0 is none */
uint16_t user32_dde_add_atom(uint16_t atom);

/** @brief One reference less to a global atom; 0 is none */
void user32_dde_delete_atom(uint16_t atom);

#define USER32_DDE_CHILD 0x40000000U

/** @brief A hidden window of one of DDEML's classes on the caller's thread, or 0 */
uint32_t user32_dde_make_window(const GuiCall *call, const char *class_name, uint32_t style,
                                uint32_t parent);

/**
 * @brief An instance's callback, its answer; 0 when it has none
 *
 * @param context What data1 is the address of during the call, or NULL
 */
uint32_t user32_dde_call_instance(const GuiCall *call, const GuiDdeInstance *instance,
                                  const uint32_t arguments[USER32_DDE_ARGUMENTS],
                                  const User32DdeContext *context);

/** @brief The callback of a conversation's instance, told its handle and its topic */
uint32_t user32_dde_call_back(const GuiCall *call, const GuiDdeConversation *conversation,
                              uint32_t type, uint32_t format, uint32_t item, uint32_t data,
                              uint32_t data1, uint32_t data2);

/** @brief A message to the conversation's partner; what it gave goes again when it is not posted */
void user32_dde_post(const GuiCall *call, const GuiDdeConversation *conversation, uint32_t message,
                     uint32_t lparam);

/** @brief WM_DDE_ACK with a status, for an item's atom or an execute's block */
void user32_dde_acknowledge(const GuiCall *call, const GuiDdeConversation *conversation,
                            uint32_t status, uint32_t word, bool block);

/** @brief A conversation gone at once, and all that it holds */
void user32_dde_drop_conversation(const GuiCall *call, GuiDdeConversation *conversation);

/** @brief A block of the caller's Global memory freed; 0 is none */
void user32_dde_free_block(uint32_t block);

/** @brief The header of a message's block: false when the block has none */
bool user32_dde_read_header(uint32_t block, uint32_t *flags_out, uint16_t *format_out);

/** @brief A data handle over a message's block, from @p offset on, which leaves the block; 0 for
 * none */
uint32_t user32_dde_lend_data(const GuiCall *call, uint32_t block, uint32_t offset);

/** @brief A data handle gone, with its block unless that is a message's */
void user32_dde_free_data(const GuiCall *call, uint32_t handle);

/** @brief A callback's data that goes nowhere: gone too, unless its program keeps it */
void user32_dde_forget_data(const GuiCall *call, uint32_t handle);

/**
 * @brief A data handle's bytes as a message's block, and the handle gone
 *        unless its program keeps it; 0 when it names no data
 *
 * @param header With @p flags and @p format before the bytes
 */
uint32_t user32_dde_block_of_data(const GuiCall *call, uint32_t handle, bool header, uint32_t flags,
                                  uint16_t format);

/**
 * @brief A window's DDE message that an instance's window or a server's takes (dde_server.c)
 */
void user32_dde_initiated(GuiCall *call, GuiDdeInstance *instance, uint32_t client,
                          uint32_t lparam);
void user32_dde_served(GuiCall *call, GuiDdeConversation *conversation, uint32_t message,
                       uint32_t lparam);

/* An instance of another thread is to tell its program that a name came or went. */
#define USER32_DDE_WM_NAME 0x0400U
void user32_dde_name_told(const GuiCall *call, GuiDdeInstance *instance, uint32_t type,
                          uint32_t lparam);

/** @brief Where the bytes of the blocks between processes are kept, at boot */
void user32_dde_carry_boot(PhysAllocator *allocator);

/** @brief A carry's bytes given back, before the carry itself goes */
void user32_dde_carry_gone(GuiDdeCarry *carry);

#ifdef __cplusplus
}
#endif

#endif /* _DDE_H_ */
