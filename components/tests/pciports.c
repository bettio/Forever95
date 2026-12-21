/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component given a PCI port grant (ADR-571): a channel's slice of the
 * IDE controller's bus-master register, which the kernel found when it
 * started the list and wrote, with the id, into it. It reads the slice's
 * status register through Microkit's call. The secondary channel's, given
 * id 3, then reads the primary channel's slice, eight ports below its own,
 * which only the primary was given, and the CPU refuses it.
 */

#include "microkit.h"
#include "test_print.h"

/* The grant's id, written by the start list, and its first port, written by the kernel. */
uintptr_t pci_id;
uintptr_t pci_base;

/* The bus master's status register, the third of a channel's eight. */
#define BUS_MASTER_STATUS 2U
/* The secondary channel's grant, whose slice is eight ports past the primary's. */
#define SECONDARY_ID 3U
#define SLICE_PORTS 8U

void init(void)
{
    if (pci_base == 0) {
        microkit_dbg_puts("no bus-master ports\n");
        return;
    }
    (void) microkit_x86_ioport_read_8((microkit_ioport) pci_id, pci_base + BUS_MASTER_STATUS);
    microkit_dbg_puts("read the bus master's status, id ");
    test_print_number((uint32_t) pci_id);
    microkit_dbg_puts(pci_base >= 0x400U ? " above the ISA ports" : " among the ISA ports");
    microkit_dbg_puts("\n");
    if (pci_id == SECONDARY_ID) {
        (void) microkit_x86_ioport_read_8((microkit_ioport) pci_id,
                                          pci_base - SLICE_PORTS + BUS_MASTER_STATUS);
        microkit_dbg_puts("read a port it was not given\n");
    }
}

void notified(microkit_channel ch)
{
    (void) ch;
}
