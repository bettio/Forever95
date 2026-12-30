; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; Catch called with known registers, so that each of a CATCHBUF's nine words
; can be told; and Throw with a buffer made by hand, as a runtime does.
        .286
        name    catchr

        extrn   CATCH:far, THROW:far

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT
        public  catch_known_, throw_made_

; void catch_known(WORD near *buffer /* AX */, WORD near *known /* DX */): the buffer
; filled with SI 1111h and DI 2222h; known: the return's IP and CS, SP, BP, DS, SS.
catch_known_ proc near
        push    bx
        push    cx
        push    si
        push    di
        push    es
        push    bp
        mov     bp, sp
        push    dx
        mov     si, 1111h
        mov     di, 2222h
        push    ds
        push    ax
        call    CATCH
back:   mov     cx, sp
        pop     bx
        push    bx
        mov     word ptr [bx], offset back
        mov     [bx+2], cs
        mov     [bx+4], cx
        mov     [bx+6], bp
        mov     [bx+8], ds
        mov     [bx+10], ss
        mov     sp, bp
        pop     bp
        pop     es
        pop     di
        pop     si
        pop     cx
        pop     bx
        ret
catch_known_ endp

; WORD throw_made(WORD near *buffer /* AX */): fills it by hand for the label
; below and throws 77; answers what arrives there.
throw_made_ proc near
        push    bx
        push    dx
        push    si
        push    di
        push    bp
        mov     bp, sp
        mov     bx, ax
        mov     word ptr [bx], offset landed
        mov     [bx+2], cs
        mov     dx, sp
        sub     dx, 16                  ; where Catch's own frame would be
        mov     [bx+4], dx
        mov     [bx+6], bp
        mov     [bx+8], si
        mov     [bx+10], di
        mov     [bx+12], ds
        mov     word ptr [bx+14], 0
        mov     [bx+16], ss
        push    ds
        push    bx
        push    77
        call    THROW
        mov     ax, 0FFFFh
landed: mov     bx, sp
        sub     bx, bp                  ; 0 when the stack is as it was
        jz      right
        mov     ax, bx
right:  mov     sp, bp
        pop     bp
        pop     di
        pop     si
        pop     dx
        pop     bx
        ret
throw_made_ endp

_TEXT   ends
        end
