; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The names compilers give what the loader adds at a floating-point place, by
; what the instruction there is: one of the coprocessor's behind its FWAIT, with
; no segment prefix or with DS's, SS's, CS's or ES's, and an FWAIT of its own
; behind a NOP. The linker knows the names and makes each place a fixup of the
; loader's; the values are what an emulator's interrupts would need.
        .286
        name    fpplace

        public  FIDRQQ, FIARQQ, FISRQQ, FICRQQ, FIERQQ, FIWRQQ
FIDRQQ  equ     5C32h
FIARQQ  equ     0FE32h
FISRQQ  equ     0632h
FICRQQ  equ     0E32h
FIERQQ  equ     1632h
FIWRQQ  equ     0A23Dh
        end
