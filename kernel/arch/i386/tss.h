/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _TSS_H_
#define _TSS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Install the one task-state segment and load the task register
 *
 * PRABI-1 section 5: one TSS for the CPU, used only for the ring 0 stack an
 * entry from ring 3 switches to. Its I/O permission map refuses a program
 * every port, but for those that tss_set_io_ports opens to a driver.
 */
void tss_init(void);

/**
 * @brief Name the stack the next entry from ring 3 lands on
 *
 * @param top Initial ESP: the top of the current thread's kernel stack
 */
void tss_set_kernel_stack(uint32_t top);

/**
 * @brief The stack the next entry from ring 3 lands on
 */
uint32_t tss_kernel_stack(void);

/*
 * The ports a component may be given (ADR-193, ADR-571): all of them, one
 * bit each in a map that follows the task state, a bit set for a port
 * refused. The first 0x400 are a process's own map, copied in whenever
 * another owner's is wanted; the ports above, which PCI devices' registers
 * use, are opened and closed as a few ranges, so that a change of owner
 * never copies the whole map.
 */
#define TSS_IO_PORTS 0x10000U
#define TSS_IO_MAP_BYTES (TSS_IO_PORTS / 8U)
#define TSS_LOW_PORTS 0x400U
#define TSS_LOW_MAP_BYTES (TSS_LOW_PORTS / 8U)
#define TSS_HIGH_RANGES_MAX 16U

/* Ports at or above TSS_LOW_PORTS, opened together. */
typedef struct
{
    uint16_t base;
    uint16_t size;
} TssPortRange;

/* The ports a process reaches: its low map, a bit clear for each, and its ranges above it. */
typedef struct TssPorts
{
    uint8_t low[TSS_LOW_MAP_BYTES];
    uint32_t high_count;
    TssPortRange high[TSS_HIGH_RANGES_MAX];
} TssPorts;

/**
 * @brief Let ring 3 reach the ports @p ports opens, for the process @p owner,
 *        or no port at all when @p ports is NULL
 *
 * The map changes only when another owner's is wanted: the last owner's
 * ranges are closed, the low map copied and the new ranges opened. A PID is
 * never given twice, so an owner's ports are never confused with an earlier
 * one's. With NULL the map's base is put past the segment's limit, so every
 * port is refused whatever the map holds: a process without ports, a
 * virtual-8086 host among them, never reaches one (ADR-571).
 */
void tss_set_io_ports(uint32_t owner, const TssPorts *ports);

/**
 * @brief Whether ring 3 would reach a port now, as the CPU reads the map (for the tests)
 */
bool tss_port_open(uint32_t port);

#ifdef __cplusplus
}
#endif

#endif /* _TSS_H_ */
