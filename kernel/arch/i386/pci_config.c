/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "pci_config.h"

#include <stddef.h>

#include "cpu.h"
#include "ioport.h"

#define CONFIG_ENABLE 0x80000000U

static uint32_t config_read(void *context, uint32_t address)
{
    (void) context;

    uint32_t flags = cpu_interrupts_save();
    uint32_t value;

    ioport_outl(PCI_CONFIG_ADDRESS_PORT, CONFIG_ENABLE | address);
    value = ioport_inl(PCI_CONFIG_DATA_PORT);
    cpu_interrupts_restore(flags);

    return value;
}

static void config_write(void *context, uint32_t address, uint32_t value)
{
    (void) context;

    uint32_t flags = cpu_interrupts_save();

    ioport_outl(PCI_CONFIG_ADDRESS_PORT, CONFIG_ENABLE | address);
    ioport_outl(PCI_CONFIG_DATA_PORT, value);
    cpu_interrupts_restore(flags);
}

static const PciConfig machine = {config_read, config_write, NULL};

bool pci_config_present(void)
{
    uint32_t flags = cpu_interrupts_save();
    uint32_t saved = ioport_inl(PCI_CONFIG_ADDRESS_PORT);
    bool present;

    ioport_outl(PCI_CONFIG_ADDRESS_PORT, CONFIG_ENABLE);
    present = ioport_inl(PCI_CONFIG_ADDRESS_PORT) == CONFIG_ENABLE;
    ioport_outl(PCI_CONFIG_ADDRESS_PORT, saved);
    cpu_interrupts_restore(flags);

    return present;
}

const PciConfig *pci_config_machine(void)
{
    return &machine;
}
