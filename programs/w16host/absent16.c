/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a PC may lack, and this one does: drives and printers on a network, a
 * serial port for programs, outline faces. Each call answers as Windows does
 * where the thing asked for is not there (run.w16_absent), so that a program
 * goes on without it.
 */

#include "w16_win32.h"

#include "dos_calls.h"

/* The network's, for a Windows that has none. */
#define WN_NOT_SUPPORTED 0x0001U
#define WN_NOT_CONNECTED 0x0030U

/* What the serial port's calls say of one that is not open. */
#define NO_SUCH_PORT 0xFFFFU
#define NO_SUCH_MODE 0xFFFDU
#define PORT_FAILURE 0x8000U
/* A NetBIOS request's answer, its second byte, and what it says where nobody takes requests. */
#define NCB_RETCODE 1U
#define NO_NETBIOS 0xFBU
/* EscapeCommFunction's questions that need no port, and the last port of each kind there can be. */
#define GETMAXLPT 8U
#define GETMAXCOM 9U
#define LAST_LPT 0x82U
#define LAST_COM 3U

#define GDI_ERROR16 0xFFFFFFFFUL
#define LANGUAGE_OF_FACES 0x0409U

static cpu_next_t answer(GuestRegs *regs, uint32_t value)
{
    w16_set_ax(regs, (uint16_t) value);

    return CpuGoOn;
}

static cpu_next_t answer_long(GuestRegs *regs, uint32_t value)
{
    w16_set_dx_ax(regs, value);

    return CpuGoOn;
}

/* WNetGetCaps(nIndex): no part of a network is there (PROVISIONAL: the one asked had one). */
cpu_next_t u16_WNetGetCaps(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, 0);
}

/* WNetAddConnection(lpszNetPath, lpszPassword, lpszLocalName). */
cpu_next_t u16_WNetAddConnection(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, WN_NOT_SUPPORTED);
}

/* WNetCancelConnection(lpszName, fForce): none is connected. */
cpu_next_t u16_WNetCancelConnection(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, WN_NOT_CONNECTED);
}

/* WNetConnectDialog and WNetConnectionDialog (hwndParent, iType): boxes a network would show. */
cpu_next_t u16_WNetConnectDialog(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, WN_NOT_SUPPORTED);
}

cpu_next_t u16_WNetConnectionDialog(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, WN_NOT_SUPPORTED);
}

/* OpenComm(lpszDevControl, cbInQueue, cbOutQueue): no port of that name. */
cpu_next_t u16_OpenComm(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, NO_SUCH_PORT);
}

cpu_next_t u16_CloseComm(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, NO_SUCH_PORT);
}

cpu_next_t u16_ReadComm(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, 0);
}

cpu_next_t u16_WriteComm(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, NO_SUCH_PORT);
}

cpu_next_t u16_UngetCommChar(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, NO_SUCH_PORT);
}

cpu_next_t u16_GetCommState(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, NO_SUCH_MODE);
}

cpu_next_t u16_SetCommState(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, NO_SUCH_MODE);
}

cpu_next_t u16_GetCommError(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, PORT_FAILURE);
}

cpu_next_t u16_FlushComm(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, PORT_FAILURE);
}

cpu_next_t u16_TransmitCommChar(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, PORT_FAILURE);
}

cpu_next_t u16_SetCommBreak(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, PORT_FAILURE);
}

cpu_next_t u16_ClearCommBreak(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, PORT_FAILURE);
}

cpu_next_t u16_SetCommEventMask(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer_long(regs, 0);
}

cpu_next_t u16_GetCommEventMask(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, 0);
}

cpu_next_t u16_EnableCommNotification(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, 0);
}

/* EscapeCommFunction(idComDev, nFunction). */
cpu_next_t u16_EscapeCommFunction(W16Host *host, GuestRegs *regs)
{
    switch (w16_arg16(host, regs, 0)) {
    case GETMAXLPT:
        return answer_long(regs, LAST_LPT);

    case GETMAXCOM:
        return answer_long(regs, LAST_COM);

    default:
        return answer_long(regs, PORT_FAILURE);
    }
}

/*
 * GetRasterizerCaps(lprs, cb): the record, which says that there is no
 * TrueType. STAND-IN until GDI32 has it, as the three below.
 */
cpu_next_t g16_GetRasterizerCaps(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 2);
    const uint16_t status[3] = {sizeof(status), 0, LANGUAGE_OF_FACES};

    return answer(regs, w16_arg16(host, regs, 0) >= sizeof(status) &&
                                cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                          status, sizeof(status))
                            ? 1U
                            : 0U);
}

/* GetFontData, GetGlyphOutline and GetKerningPairs: what a raster face has none of. */
cpu_next_t g16_GetFontData(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer_long(regs, GDI_ERROR16);
}

cpu_next_t g16_GetGlyphOutline(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer_long(regs, GDI_ERROR16);
}

cpu_next_t g16_GetKerningPairs(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer(regs, 0);
}

/* EnumObjects(hdc, fnObjectType, lpfn, lParam): a True Color screen lists neither pens nor brushes.
 */
cpu_next_t g16_EnumObjects(W16Host *host, GuestRegs *regs)
{
    uint16_t kind = w16_arg16(host, regs, 8);

    return answer(regs, kind == OBJ_PEN || kind == OBJ_BRUSH ? 0U : 1U);
}

/*
 * NetBIOSCall, ES:BX at a request: AL and the request say that no NetBIOS is
 * installed (PROVISIONAL: the PC that was asked has one, which knows no such
 * adapter).
 */
cpu_next_t k16_NetBIOSCall(W16Host *host, GuestRegs *regs)
{
    const uint8_t none = NO_NETBIOS;

    (void) cpu_write(host->vm, regs->es, (regs->ebx + NCB_RETCODE) & DOS_OFFSET_MASK, &none,
                     sizeof(none));
    regs->eax = (regs->eax & ~0xFFU) | NO_NETBIOS;

    return cpu_far_return(host->vm, regs, 0) ? CpuGoOn : CpuStop;
}

/* SetSwapAreaSize(cCodeParagraphs): -1, for code is never swapped here. */
cpu_next_t k16_SetSwapAreaSize(W16Host *host, GuestRegs *regs)
{
    (void) host;

    return answer_long(regs, 0xFFFFFFFFUL);
}

/* DebugBreak(): nothing, where nobody debugs the program. */
cpu_next_t k16_DebugBreak(W16Host *host, GuestRegs *regs)
{
    (void) host;
    (void) regs;

    return CpuGoOn;
}
