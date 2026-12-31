/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * NetBIOS asked for as programs ask whether it is there, with a command that
 * it has not, and DDEML's callbacks held and let go.
 */
#include "kit.h"

#include <ddeml.h>

const char w16_name[] = "W16NETB";

void FAR PASCAL NetBIOSCall(void);

BYTE netbios(void FAR *block);
#pragma aux netbios = "call far ptr NetBIOSCall" parm[es bx] value[al] modify[ax bx cx dx si di es];

HDDEDATA FAR PASCAL __export told(UINT type, UINT format, HCONV conv, HSZ one, HSZ two, HDDEDATA data, DWORD first,
                                  DWORD second)
{
    /* Nobody is talked to, so nothing is told. */
    return type + format + (WORD) conv + (WORD) one + (WORD) two + (WORD) data + first + second == 1 ? NULL : NULL;
}

int w16_main(void)
{
    static BYTE block[64];
    DWORD instance = 0;

    block[0] = 0x7F;
    block[1] = 0x55;
    w16_line("netbios");
    w16_hex("answer", netbios(block), 2);
    w16_hex("block", block[1], 2);
    w16_flush();
    w16_line("init");
    w16_dec("init", DdeInitialize(&instance, (PFNCALLBACK) told, APPCMD_CLIENTONLY, 0));
    w16_flush();
    w16_line("query");
    w16_dec("waiting", DdeEnableCallback(instance, NULL, EC_QUERYWAITING));
    w16_flush();
    w16_line("disable");
    w16_dec("disable", DdeEnableCallback(instance, NULL, EC_DISABLE));
    w16_flush();
    w16_line("rest");
    w16_dec("waiting2", DdeEnableCallback(instance, NULL, EC_QUERYWAITING));
    w16_dec("one", DdeEnableCallback(instance, NULL, EC_ENABLEONE));
    w16_dec("all", DdeEnableCallback(instance, NULL, EC_ENABLEALL));
    w16_dec("error", DdeGetLastError(instance));
    w16_flush();
    w16_line("gone");
    w16_dec("end", DdeUninitialize(instance));
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
