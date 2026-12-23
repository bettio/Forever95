/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NETWORK_CALL_H_
#define _NETWORK_CALL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/**
 * @brief Private call 0xF0E0 (forever95/net_call.h), for the current process
 *
 * @param call A NET_CALL_*
 * @param at Where the program has its structure
 * @return 0, a NET_ERROR_* or a NET_CALL_* answer
 */
uint32_t network_call_serve(uint32_t call, uint32_t at);

#ifdef __cplusplus
}
#endif

#endif /* _NETWORK_CALL_H_ */
