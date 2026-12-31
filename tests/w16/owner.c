/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* A program whose library calls it back through imports from the program's own module. */
#include "kit.h"

const char w16_name[] = "W16OWNER";

static int told = 7000;

int FAR PASCAL __export OwnerAdds(int left, int right)
{
    return left + right;
}

int FAR PASCAL __export OwnerTells(void)
{
    return told;
}

int w16_main(void)
{
    HINSTANCE library = LoadLibrary("W16OWNLB.DLL");
    int(FAR PASCAL * ask)(int) =
        (int(FAR PASCAL *)(int)) GetProcAddress(library, "W16AskOwner");

    w16_line("library");
    w16_dec("loaded", (UINT) library >= 32);
    w16_dec("asks", ask != NULL);
    w16_dec("answer", ask != NULL ? ask(23) : 0);
    told = 8000;
    w16_dec("then", ask != NULL ? ask(1) : 0);
    w16_flush();
    FreeLibrary(library);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
