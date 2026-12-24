/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "video_window.h"

#include <stddef.h>

#include "abi.h"
#include "handle_table.h"
#include "low.h"
#include "paging.h"
#include "process.h"
#include "shared_objects.h"
#include "user_startup.h"
#include "vm.h"

bool vm86_video_serve(uint32_t handle, uint32_t offset)
{
    Vm86Low *low = process_vm86_low(process_current());
    SharedObject *object = NULL;
    uint32_t frames[VM86_VIDEO_PAGES] = {0};

    if (low->table.size == 0) {
        return false;
    }
    if (handle != VIDEO_WINDOW_CLOSED && handle != VIDEO_WINDOW_OWN) {
        object = handle_table_find_object(process_handles(), handle, Win32HandleMapping);
        if (object == NULL) {
            return false;
        }

        const SharedMapping *mapping = &object->as.mapping;

        if (mapping->protection != PAGE_READWRITE || offset % VM_PAGE_SIZE != 0 ||
            offset >= mapping->size) {
            return false;
        }

        uint32_t first = offset / VM_PAGE_SIZE;

        for (uint32_t page = 0; page < VM86_VIDEO_PAGES && first + page < mapping->pages; page++) {
            vm_lookup(paging_kernel_space(), mapping->base + (first + page) * VM_PAGE_SIZE,
                      &frames[page], NULL);
        }
        shared_objects_hold(object);
    }
    vm86_low_show(process_space(), low, handle == VIDEO_WINDOW_OWN ? NULL : frames, object);

    return true;
}
