/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DDEML's built entries, as KERNEL's are listed (k16_registry.h), each with
 * the bytes its arguments take (ddeml16.c). Those USER32 has no call for end
 * the task as any entry not built does: the lists of conversations, one taken
 * up again, and callbacks held back.
 */
#ifndef _W16HOST_DD16_REGISTRY_H_
#define _W16HOST_DD16_REGISTRY_H_

#define W16_DDEML_ENTRIES(X)                                                                       \
    X(2, DDEINITIALIZE, W16Pascal, 16, dd16_DdeInitialize)                                         \
    X(3, DDEUNINITIALIZE, W16Pascal, 4, dd16_DdeUninitialize)                                      \
    X(7, DDECONNECT, W16Pascal, 16, dd16_DdeConnect)                                               \
    X(8, DDEDISCONNECT, W16Pascal, 4, dd16_DdeDisconnect)                                          \
    X(9, DDEQUERYCONVINFO, W16Pascal, 12, dd16_DdeQueryConvInfo)                                   \
    X(10, DDESETUSERHANDLE, W16Pascal, 12, dd16_DdeSetUserHandle)                                  \
    X(11, DDECLIENTTRANSACTION, W16Pascal, 28, dd16_DdeClientTransaction)                          \
    X(12, DDEABANDONTRANSACTION, W16Pascal, 12, dd16_DdeAbandonTransaction)                        \
    X(13, DDEPOSTADVISE, W16Pascal, 12, dd16_DdePostAdvise)                                        \
    X(14, DDECREATEDATAHANDLE, W16Pascal, 24, dd16_DdeCreateDataHandle)                            \
    X(15, DDEADDDATA, W16Pascal, 16, dd16_DdeAddData)                                              \
    X(16, DDEGETDATA, W16Pascal, 16, dd16_DdeGetData)                                              \
    X(17, DDEACCESSDATA, W16Pascal, 8, dd16_DdeAccessData)                                         \
    X(18, DDEUNACCESSDATA, W16Pascal, 4, dd16_DdeUnaccessData)                                     \
    X(19, DDEFREEDATAHANDLE, W16Pascal, 4, dd16_DdeFreeDataHandle)                                 \
    X(20, DDEGETLASTERROR, W16Pascal, 4, dd16_DdeGetLastError)                                     \
    X(21, DDECREATESTRINGHANDLE, W16Pascal, 10, dd16_DdeCreateStringHandle)                        \
    X(22, DDEFREESTRINGHANDLE, W16Pascal, 8, dd16_DdeFreeStringHandle)                             \
    X(23, DDEQUERYSTRING, W16Pascal, 18, dd16_DdeQueryString)                                      \
    X(24, DDEKEEPSTRINGHANDLE, W16Pascal, 8, dd16_DdeKeepStringHandle)                             \
    X(26, DDEENABLECALLBACK, W16Pascal, 10, dd16_DdeEnableCallback)                                \
    X(27, DDENAMESERVICE, W16Pascal, 14, dd16_DdeNameService)                                      \
    X(36, DDECMPSTRINGHANDLES, W16Pascal, 8, dd16_DdeCmpStringHandles)

#endif /* _W16HOST_DD16_REGISTRY_H_ */
