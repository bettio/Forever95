/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * LZEXPAND's built entries, all that programs call, as KERNEL's are listed
 * (k16_registry.h), each with the bytes its arguments take (lz16.c).
 */
#ifndef _W16HOST_LZ16_REGISTRY_H_
#define _W16HOST_LZ16_REGISTRY_H_

#define W16_LZEXPAND_ENTRIES(X)                                                                    \
    X(1, LZCOPY, W16Pascal, 4, lz16_LZCopy)                                                        \
    X(2, LZOPENFILE, W16Pascal, 10, lz16_LZOpenFile)                                               \
    X(3, LZINIT, W16Pascal, 2, lz16_LZInit)                                                        \
    X(4, LZSEEK, W16Pascal, 8, lz16_LZSeek)                                                        \
    X(5, LZREAD, W16Pascal, 8, lz16_LZRead)                                                        \
    X(6, LZCLOSE, W16Pascal, 2, lz16_LZClose)                                                      \
    X(7, LZSTART, W16Pascal, 0, lz16_LZStart)                                                      \
    X(8, COPYLZFILE, W16Pascal, 4, lz16_LZCopy)                                                    \
    X(9, LZDONE, W16Pascal, 0, lz16_LZDone)                                                        \
    X(10, GETEXPANDEDNAME, W16Pascal, 8, lz16_GetExpandedName)

#endif /* _W16HOST_LZ16_REGISTRY_H_ */
