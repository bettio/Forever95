/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The block F95's last step reads once it has left real mode: a descriptor
 * table, the far jump into 32-bit code, the one copy that moves the staged
 * bytes down to the kernel's addresses, the ranges to clear, and the
 * kernel's entry and information block. C writes it at these offsets and
 * go.S reads it at them, relative to the block's linear address, since
 * after the switch nothing else of F95's is where its link addresses say.
 */

#ifndef _F95_GO_H_
#define _F95_GO_H_

/* LGDT's operand: a 16-bit limit, then a 32-bit base. */
#define F95_GO_GDTR 0
/* A far pointer: a 32-bit offset, then the code selector. */
#define F95_GO_JUMP 8
#define F95_GO_ENTRY 16
#define F95_GO_INFO 20
#define F95_GO_SOURCE 24
#define F95_GO_TARGET 28
#define F95_GO_LENGTH 32
#define F95_GO_STACK 36
#define F95_GO_ZERO_COUNT 40
/* Each range to clear: its linear address, then its length. */
#define F95_GO_ZERO 44
#define F95_GO_ZERO_SIZE 8
#define F95_GO_ZEROS_MAX 8
#define F95_GO_GDT (F95_GO_ZERO + F95_GO_ZERO_SIZE * F95_GO_ZEROS_MAX)
#define F95_GO_GDT_ENTRIES 7
#define F95_GO_SIZE (F95_GO_GDT + 8 * F95_GO_GDT_ENTRIES)

#define F95_GO_CODE_SELECTOR 0x08
#define F95_GO_DATA_SELECTOR 0x10
/* VCPI's switch loads a task register, so the table holds a TSS. */
#define F95_GO_TSS_SELECTOR 0x18
/* The first of the three descriptors a VCPI server fills (INT 67h DE01h). */
#define F95_GO_VCPI_SELECTOR 0x20

/* What a Multiboot kernel finds in EAX. */
#define F95_GO_MULTIBOOT_MAGIC 0x2BADB002

#endif
