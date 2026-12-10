; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; A DOS call made from a register block, through DOS3CALL, a raw INT 21h or
; a raw INT 2Fh, so that a program can show the three ways answer alike. The
; block is ax bx cx dx si di ds es flags, words, and comes back with what the
; call left in them.
        .286
        name    dos

        extrn   DOS3CALL:far

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT
        public  w16_dos_
; void w16_dos(W16Regs near *block /* AX */, int how /* DX */)
w16_dos_ proc   near
        push    bp
        mov     bp, sp
        push    bx
        push    cx
        push    si
        push    di
        push    ds
        push    es
        push    ax                      ; [bp-14] the block, in DGROUP (SS)
        push    dx                      ; [bp-16] how
        mov     bx, ax
        mov     ax, [bx+0]
        mov     cx, [bx+4]
        mov     dx, [bx+6]
        mov     si, [bx+8]
        mov     di, [bx+10]
        mov     es, [bx+14]
        push    word ptr [bx+12]        ; the call's DS
        mov     bx, [bx+2]
        pop     ds
        cmp     word ptr ss:[bp-16], 1
        je      raw21
        ja      raw2f
        clc                             ; each call starts with the carry clear,
        call    DOS3CALL                ; as W1's probes' did
        jmp     short done
raw21:
        clc
        int     21h
        jmp     short done
raw2f:
        clc
        int     2Fh
done:
        pushf
        push    ds
        push    bx
        mov     bx, ss
        mov     ds, bx
        mov     bx, [bp-14]
        mov     [bx+0], ax
        pop     word ptr [bx+2]         ; BX
        mov     [bx+4], cx
        mov     [bx+6], dx
        mov     [bx+8], si
        mov     [bx+10], di
        pop     word ptr [bx+12]        ; DS
        mov     [bx+14], es
        pop     word ptr [bx+16]        ; FLAGS
        add     sp, 4
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     cx
        pop     bx
        pop     bp
        ret
w16_dos_ endp
_TEXT   ends
        end
