; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The coprocessor's errors one by one, the handler WIN87EM tells them to, and
; floating-point places as compilers write them (fpplace.asm).
        .286
        .287
        name    fperr

        extrn   FIDRQQ:abs, FIARQQ:abs, FISRQQ:abs, FICRQQ:abs, FIERQQ:abs, FIWRQQ:abs

DGROUP  group   _DATA
_DATA   segment word public 'DATA'
        public  err_calls_, err_code_, err_leave_, err_seen_
err_calls_ dw   0
err_code_ dw    0
err_leave_ dw   0
err_seen_ dw    24 dup (0)
kept_sp dw      0
kept_bp dw      0
zero    dq      0.0
five    dq      5.0
three   dq      3.0
minus   dq      -1.0
big     dq      1.0e300
small   dq      1.0e-300
denorm  dw      1, 0, 0, 0
result  dq      0.0
_DATA   ends

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT, ds:DGROUP

        public  ERR_HANDLER
; The first call's code, and what it found: AX BX CX DX SI DI ES SS, BP and SP,
; then twelve words of its stack. It comes back, or leaves for err_try for good.
ERR_HANDLER proc far
        push    ds
        push    ax
        mov     ax, DGROUP
        mov     ds, ax
        inc     err_calls_
        cmp     err_calls_, 1
        jne     told
        pop     err_seen_[0]
        push    err_seen_[0]
        mov     err_seen_[2], bx
        mov     err_seen_[4], cx
        mov     err_seen_[6], dx
        mov     err_seen_[8], si
        mov     err_seen_[10], di
        mov     err_seen_[12], es
        mov     err_seen_[14], ss
        mov     err_seen_[16], bp
        mov     ax, err_seen_[0]
        mov     err_code_, ax
        push    bp
        push    bx
        push    si
        mov     bp, sp
        lea     bx, [bp+10]             ; past these three, AX and DS
        mov     err_seen_[18], bx
        xor     si, si
word_at:
        mov     ax, ss:[bx+si]
        mov     err_seen_[si+20], ax
        add     si, 2
        cmp     si, 24
        jb      word_at
        pop     si
        pop     bx
        pop     bp
told:   cmp     err_leave_, 0
        jne     leaves
        pop     ax
        pop     ds
        ret
leaves: mov     ax, DGROUP
        mov     ss, ax
        mov     sp, kept_sp
        mov     bp, kept_bp
        mov     es, ax
        mov     ax, 1
        jmp     tried
ERR_HANDLER endp

        public  err_make_
; void err_make(int kind /* AX */): one error, its number left on the coprocessor's stack
err_make_ proc  near
        push    bx
        mov     bx, ax
        shl     bx, 1
        jmp     word ptr cs:kinds[bx]
kinds   dw      k_zero, k_invalid, k_root, k_over, k_under, k_denormal, k_inexact, k_stack
        dw      k_empty, k_both, k_none
k_zero: fld     five
        fdiv    zero
        jmp     made
k_invalid:
        fldz
        fdiv    zero
        jmp     made
k_root: fld     minus
        fsqrt
        jmp     made
k_over: fld     big
        fmul    big
        fst     result
        jmp     made
k_under:
        fld     small
        fmul    small
        fst     result
        jmp     made
k_denormal:
        fld     qword ptr denorm
        fadd    five
        jmp     made
k_inexact:
        fld1
        fdiv    three
        jmp     made
k_stack:
        fld1
        fld1
        fld1
        fld1
        fld1
        fld1
        fld1
        fld1
        fld1
        jmp     made
k_empty:
        fst     result
        jmp     made
k_both: fld     five
        fdiv    zero
        fld     big
        fmul    big
        fst     result
        jmp     made
k_none: fld1
made:   pop     bx
        ret
err_make_ endp

        public  err_try_
; int err_try(int kind /* AX */): one error and the wait behind it; 1 when the handler left for here
err_try_ proc   near
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    bp
        mov     kept_sp, sp
        mov     kept_bp, bp
        call    err_make_
        int     3Dh
        xor     ax, ax
tried:  pop     bp
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        ret
err_try_ endp

        public  err_watched_
; void err_watched(WORD near *after /* AX */): a zero divide and its wait with registers of their
; own; behind it AX BX CX DX SI DI, how far SP and BP are off, and where the wait was, and BP there
err_watched_ proc near
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    bp
        mov     bp, sp
        push    ax
        fld     five
        fdiv    zero
        mov     ax, 0A1A2h
        mov     bx, 0B1B2h
        mov     cx, 0C1C2h
        mov     dx, 0D1D2h
        mov     si, 05152h
        mov     di, 0D3D4h
        int     3Dh
behind: push    bx
        mov     bx, [bp-2]
        mov     [bx+0], ax
        pop     ax
        mov     [bx+2], ax
        mov     [bx+4], cx
        mov     [bx+6], dx
        mov     [bx+8], si
        mov     [bx+10], di
        lea     ax, [bp-2]
        sub     ax, sp
        mov     [bx+12], ax
        mov     ax, offset _TEXT:behind
        mov     [bx+14], ax
        mov     [bx+16], bp
        mov     [bx+18], sp
        mov     sp, bp
        pop     bp
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        ret
err_watched_ endp

        public  places_
; Places of every kind, never run: what the loader made of them is read.
places_ label   byte
        dw      FIDRQQ + 0D99Bh         ; FWAIT, FLD1
        db      0E8h, 90h
        dw      FIARQQ + 3E9Bh          ; FWAIT, DS:, FLD dword [bx]
        db      0D9h, 07h
        dw      FISRQQ + 369Bh          ; FWAIT, SS:, FLD dword [bx]
        db      0D9h, 07h
        dw      FICRQQ + 2E9Bh          ; FWAIT, CS:, FLD dword [bx]
        db      0D9h, 07h
        dw      FIERQQ + 269Bh          ; FWAIT, ES:, FLD dword [bx]
        db      0D9h, 07h
        dw      FIWRQQ + 9B90h          ; NOP, FWAIT
        db      90h, 90h

        public  err_compiled_
; void err_compiled(double near *out /* AX */): 5 / 0 as a compiler writes it
err_compiled_ proc near
        push    bx
        mov     bx, ax
        dw      FIDRQQ + 0DD9Bh         ; FWAIT, FLD five
        db      06h
        dw      five
        dw      FIDRQQ + 0DC9Bh         ; FWAIT, FDIV zero
        db      36h
        dw      zero
        dw      FIDRQQ + 0DD9Bh         ; FWAIT, FSTP qword [bx]
        db      1Fh
        dw      FIWRQQ + 9B90h          ; NOP, FWAIT
        pop     bx
        ret
err_compiled_ endp
_TEXT   ends
        end
