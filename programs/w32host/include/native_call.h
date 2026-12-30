/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NATIVE_CALL_H_
#define _NATIVE_CALL_H_

/*
 * How i386 code of ours has W32HOST do a function as native code, in the
 * program's own process and with the program's rights (ADR-964). It is for a
 * function that goes over much memory and asks nobody anything. In the place of
 * such a function a DLL made for an engine has no more than
 *
 *     movl $NATIVE_CALL_..., %eax
 *     movl $NATIVE_CALL_MARK, %edx
 *     int $NATIVE_CALL_VECTOR
 *     ret
 *
 * with the arguments on the stack as C's own convention has the caller put them
 * there, and no answer. The DLL that a PC has is another file, and knows nothing
 * of this.
 *
 * An INT of a program's stops an engine in any case, so that looking at which
 * one it was costs no other instruction anything. Without the mark this one is
 * what it is on a PC, a fault of the program's: nobody else's code can come upon
 * it.
 */
#define NATIVE_CALL_VECTOR 0x95
/* "F95!" */
#define NATIVE_CALL_MARK 0x21353946

/* The functions, each with the arguments that its header gives it (programs/ddraw/). */
#define NATIVE_CALL_DDRAW_BLIT_FILL 1
#define NATIVE_CALL_DDRAW_BLIT_COPY 2
#define NATIVE_CALL_DDRAW_BLIT_STRETCH 3
#define NATIVE_CALL_DDRAW_CLIP_COPY 4
#define NATIVE_CALL_DDRAW_ROWS_CHANGED 5
#define NATIVE_CALL_DDRAW_ROWS_DRAWN 6

#endif /* _NATIVE_CALL_H_ */
