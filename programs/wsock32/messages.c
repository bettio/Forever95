/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

/* The calls that answer by a message to a window (ADR-708). */

#include "network.h"

/* The kernel posts the messages. What is wrong with the window or the events it says too. */
int WINAPI WSAAsyncSelect(SOCKET s, HWND hWnd, UINT wMsg, LONG lEvent)
{
    NetWatch watch = {
        .socket = s, .window = (DWORD) hWnd, .message = wMsg, .events = (DWORD) lEvent};
    NetWaited look;

    return socket_enter(s, &look) != 0 ? socket_answer(network_watch(&watch)) : SOCKET_ERROR;
}
