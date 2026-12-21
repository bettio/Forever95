/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PCI_CONFIG_H_
#define _PCI_CONFIG_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "pci.h"

/*
 * PCI configuration space through mechanism #1 (ADR-570): an address written
 * to CF8h, the register read or written at CFCh. The kernel keeps both ports
 * (ADR-571), so the pair is never split by another owner, and does each pair
 * with interrupts off, so no top half or switch comes between them.
 */

#define PCI_CONFIG_ADDRESS_PORT 0xCF8U
#define PCI_CONFIG_DATA_PORT 0xCFCU
#define PCI_CONFIG_PORTS 8U

/**
 * @brief Whether the machine answers mechanism #1: its address register keeps what is written
 *
 * A machine with no PCI, or an ISA one where CF8h is nothing, reads back
 * something else; the address register is put back as it was either way.
 */
bool pci_config_present(void);

/**
 * @brief Configuration space through mechanism #1, as pci.h's walker and decoders take it
 */
const PciConfig *pci_config_machine(void);

#ifdef __cplusplus
}
#endif

#endif /* _PCI_CONFIG_H_ */
