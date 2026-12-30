/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * TOOLHELP's tasks: this one by its handle, with its stack's bounds, and at
 * the end of the walk; a handle that is none, and an entry too small.
 */
#include "kit.h"

#include <toolhelp.h>

const char w16_name[] = "W16TASKS";

static WORD word_at(WORD offset)
{
    return *(WORD FAR *) MAKELP(w16_ds(), offset);
}

static void own(const char *tag, const TASKENTRY *entry)
{
    w16_line(tag);
    w16_dec("task", entry->hTask == GetCurrentTask());
    w16_dec("instance", (WORD) entry->hInst == w16_init[5]);
    w16_dec("module", entry->hModule == GetModuleHandle("W16TASKS"));
    w16_text("name", entry->szModule);
    w16_dec("ss", entry->wSS == w16_ds());
    w16_dec("sp", entry->wSP > entry->wStackTop && entry->wSP <= entry->wStackBottom);
    w16_dec("top", entry->wStackTop == word_at(0x0A));
    w16_dec("bottom", entry->wStackBottom == word_at(0x0E));
    w16_dec("psp", entry->wPSPOffset == GetCurrentPDB());
    w16_dec("last", entry->hNext == NULL);
    w16_flush();
}

int w16_main(void)
{
    TASKENTRY entry;
    BOOL more;
    int seen = 0;
    int mine = 0;

    entry.dwSize = sizeof(entry);
    w16_line("find");
    w16_dec("answer", TaskFindHandle(&entry, GetCurrentTask()));
    w16_flush();
    own("found", &entry);
    w16_line("none");
    w16_dec("answer", TaskFindHandle(&entry, (HTASK) 0x1235));
    entry.dwSize = 10;
    w16_dec("small", TaskFindHandle(&entry, GetCurrentTask()));
    w16_dec("first", TaskFirst(&entry));
    w16_flush();

    entry.dwSize = sizeof(entry);
    for (more = TaskFirst(&entry); more && seen < 100; more = TaskNext(&entry)) {
        seen++;
        mine += entry.hTask == GetCurrentTask();
    }
    w16_line("walk");
    w16_dec("ended", !more);
    w16_dec("mine", mine);
    w16_flush();
    own("last", &entry);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
