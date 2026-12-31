/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* A library that imports from the program that loads it, two functions by their names. */
#include <windows.h>

int FAR PASCAL OwnerAdds(int left, int right);
int FAR PASCAL OwnerTells(void);

int w16_lib_main(WORD hInstance);

int w16_lib_main(WORD hInstance)
{
    return hInstance != 0;
}

int FAR PASCAL __export W16AskOwner(int number)
{
    return OwnerAdds(number, 100) + OwnerTells();
}
