/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "muldiv.h"

int WINAPI k32_MulDiv(int nNumber, int nNumerator, int nDenominator)
{
    return muldiv(nNumber, nNumerator, nDenominator);
}
