; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; WIN87EM's one call, made from a register block, and what the coprocessor
; holds around it. The call takes its number in BX and answers in registers,
; so C cannot make it. The block is ax bx cx dx si di es ds flags, words, and
; comes back with what the call left in them.
        .286
        .287
        name    fpcall

        extrn   __FPMATH:far

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT

        public  fp_call_
; void fp_call(FpRegs near *block /* AX */)
fp_call_ proc   near
        push    bp
        mov     bp, sp
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    es
        push    ds
        push    ax                      ; [bp-16] the block, in DGROUP (SS)
        mov     si, ax
        mov     ax, [si+0]
        mov     bx, [si+2]
        mov     cx, [si+4]
        mov     dx, [si+6]
        mov     di, [si+10]
        mov     es, [si+12]
        mov     si, [si+8]
        clc
        call    __FPMATH
        pushf
        push    ds
        push    si
        push    ss
        pop     ds
        mov     si, [bp-16]
        mov     [si+0], ax
        mov     [si+2], bx
        mov     [si+4], cx
        mov     [si+6], dx
        pop     word ptr [si+8]
        mov     [si+10], di
        mov     [si+12], es
        pop     word ptr [si+14]
        pop     word ptr [si+16]
        pop     ax
        pop     ds
        pop     es
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     bp
        ret
fp_call_ endp

        public  fp_state_
; void fp_state(WORD near *out /* AX */): the control, the status and the tag word
fp_state_ proc  near
        push    bp
        mov     bp, sp
        push    bx
        sub     sp, 14
        mov     bx, ax
        fnstenv [bp-16]
        fldenv  [bp-16]
        mov     ax, [bp-16]
        mov     [bx+0], ax
        mov     ax, [bp-14]
        mov     [bx+2], ax
        mov     ax, [bp-12]
        mov     [bx+4], ax
        add     sp, 14
        pop     bx
        pop     bp
        ret
fp_state_ endp

        public  fp_load_
; void fp_load(const double near *value /* AX */)
fp_load_ proc   near
        push    bx
        mov     bx, ax
        fld     qword ptr [bx]
        pop     bx
        ret
fp_load_ endp

        public  fp_store_
; void fp_store(double near *value /* AX */): the top of the stack, taken off
fp_store_ proc  near
        push    bx
        mov     bx, ax
        fstp    qword ptr [bx]
        fwait
        pop     bx
        ret
fp_store_ endp

        public  fp_divide_
; void fp_divide(void): ST(1) / ST, one taken off
fp_divide_ proc near
        fdivp   st(1), st
        fwait
        ret
fp_divide_ endp

        public  fp_wait_
; void fp_wait(void): an emulator's FWAIT as compilers write it, which the library
; answers even with a coprocessor in the PC
fp_wait_ proc   near
        int     3Dh
        ret
fp_wait_ endp

_TEXT   ends
        end
