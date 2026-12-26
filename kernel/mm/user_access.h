/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _USER_ACCESS_H_
#define _USER_ACCESS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "vm.h"

/*
 * Every pointer a program hands the kernel goes through these first
 * (protected-runtime ABI §9). They answer from the page tables, which are what
 * the program itself would run into: a byte is readable when its page is
 * present and open to user code, and writable when it is also writable. A
 * committed PAGE_NOACCESS page is not present, so it is neither.
 *
 * A check is not a licence to follow the pointer. A call that blocks, or calls
 * back into the program, lets the program (or another of its threads) free,
 * protect or rewrite that memory before the call goes on, so a range is only
 * ever read by copying it in and written by copying out, each checked at the
 * moment it happens. The checks alone are for refusing a call before it has
 * done anything.
 */

typedef enum
{
    UserAccessOk,
    UserAccessFault,
    UserAccessTooLong
} user_access_result_t;

/**
 * @brief Whoever can give a program a page that it has not touched yet
 *
 * @param page The page's first address
 * @return Whether the page is there now
 */
typedef bool (*user_access_page_fn)(const VmSpace *space, uint32_t page);

/**
 * @brief Name who is asked for a page that is not there, before a range that has it is refused
 *
 * A thread's stack gets its pages as they are reached, by its program or by
 * the kernel on its behalf: a call may be given a buffer in one that the
 * program never touched. NULL, as it is at first, asks nobody.
 */
void user_access_ask(user_access_page_fn ask);

/**
 * @brief Whether a program may read every byte of a range
 *
 * Refused when the range wraps around, starts below VM_USER_BASE or reaches
 * VM_USER_LIMIT, whatever the tables say. An empty range touches nothing and
 * is accepted; what an empty buffer means is each API's own business.
 *
 * @param space The program's address space
 * @param address First byte
 * @param size Length in bytes
 */
bool user_range_readable(const VmSpace *space, uint32_t address, uint32_t size);

/**
 * @brief Whether a program may write every byte of a range
 *
 * As user_range_readable, and every page must also be writable.
 */
bool user_range_writable(const VmSpace *space, uint32_t address, uint32_t size);

/**
 * @brief Copy a checked range out of a program's memory
 *
 * The copy goes through the frames behind the range rather than through the
 * program's addresses, so it works whichever space is loaded.
 *
 * @return false, having copied nothing, when the range is not readable
 */
bool user_copy_from(const VmSpace *space, void *dest, uint32_t address, uint32_t size);

/**
 * @brief Copy into a checked range of a program's memory
 *
 * @return false, having written nothing, when the range is not writable
 */
bool user_copy_to(const VmSpace *space, uint32_t address, const void *src, uint32_t size);

/**
 * @brief Copy a NUL-terminated string out of a program's memory
 *
 * Reads byte by byte and stops at the terminator, so a string that ends just
 * before an unreadable page is still accepted.
 *
 * @param space The program's address space
 * @param[out] dest Receives the string, terminated, on success
 * @param dest_size Size of dest, terminator included; at least 1
 * @param address Where the string starts
 * @return UserAccessOk, UserAccessFault when a byte before the terminator is
 *         unreadable, or UserAccessTooLong when no terminator fits in dest
 */
user_access_result_t user_copy_string(const VmSpace *space, char *dest, size_t dest_size,
                                      uint32_t address);

/**
 * @brief Whether a program may read a string, up to its terminator or a limit
 *
 * The range ends at the first NUL when one comes within max bytes, so a
 * string that stops short of an unreadable page is readable whatever lies
 * past it. A limit of 0 touches nothing and is accepted.
 *
 * @param space The program's address space
 * @param address Where the string starts
 * @param max The most bytes to look at, terminator included
 */
bool user_string_readable(const VmSpace *space, uint32_t address, uint32_t max);

/**
 * @brief How long a program's string is, looking at no more than @p most
 *        characters and the byte after them
 *
 * @param length_out the string's length, or @p most + 1 when it is longer
 * @return false when a byte before the terminator, or before that limit,
 *         cannot be read
 */
bool user_string_length(const VmSpace *space, uint32_t address, uint32_t most,
                        uint32_t *length_out);

#ifdef __cplusplus
}
#endif

#endif /* _USER_ACCESS_H_ */
