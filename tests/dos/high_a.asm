; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; HIGH's instructions that reach past the megabyte, each with a segment
; register of its own, and the timer handler that looks at the program's.
        .386
        name    high_a

WORDS           equ     32

_DATA   segment word public use16 'DATA'
        public  high_ticks_, high_moved_
high_ticks_     dw      0               ; INT 8s that came inside high_loop's LODSB
high_moved_     dw      0               ; those that found another ES than the loop's
high_all        dw      0               ; all of them
_DATA   ends
DGROUP  group   _DATA

_TEXT   segment word public use16 'CODE'
        assume  cs:_TEXT, ds:DGROUP, ss:DGROUP

old_tick        dd      0

        public  high_differs_
; WORD high_differs(void): 1 when 0000:0020 and FFFF:0030 differ, as they do with the line on.
high_differs_ proc near
        push    cx
        push    si
        push    di
        push    ds
        push    es
        xor     ax, ax
        mov     ds, ax
        dec     ax
        mov     es, ax
        mov     si, 20h
        mov     di, 30h
        mov     cx, 8
        cld
        repe cmpsw
        mov     ax, 0
        je      alike
        inc     ax
alike:  pop     es
        pop     ds
        pop     di
        pop     si
        pop     cx
        ret
high_differs_ endp

        public  high_read_
; WORD high_read(WORD segment /* AX */, WORD offset /* DX */, WORD by /* BX */): the word
; there through DS, ES, FS or GS, 0 to 3.
high_read_ proc near
        push    si
        mov     si, dx
        cmp     bx, 1
        jb      by_ds
        je      by_es
        cmp     bx, 2
        je      by_fs
        push    gs
        mov     gs, ax
        mov     ax, gs:[si]
        pop     gs
        jmp     short was_read
by_ds:  push    ds
        mov     ds, ax
        mov     ax, ds:[si]
        pop     ds
        jmp     short was_read
by_es:  push    es
        mov     es, ax
        mov     ax, es:[si]
        pop     es
        jmp     short was_read
by_fs:  push    fs
        mov     fs, ax
        mov     ax, fs:[si]
        pop     fs
was_read:
        pop     si
        ret
high_read_ endp

        public  high_copy_
; WORD high_copy(WORD from_segment /* AX */, WORD from /* DX */, WORD to_segment /* BX */,
; WORD to /* CX */): WORDS words by one REP MOVSW; 1 when every register is as it leaves them.
high_copy_ proc near
        push    si
        push    di
        push    ds
        push    es
        mov     ds, ax
        mov     es, bx
        mov     si, dx
        mov     di, cx
        push    cx
        mov     cx, WORDS
        cld
        rep movsw
        pop     cx
        sub     si, dx                  ; both offsets went past what was copied
        sub     di, cx
        sub     si, WORDS * 2
        sub     di, WORDS * 2
        or      si, di
        mov     cx, ds                  ; and both segments are the ones given
        xor     cx, ax
        or      si, cx
        mov     cx, es
        xor     cx, bx
        or      si, cx
        mov     ax, 0
        jnz     changed
        inc     ax
changed:
        pop     es
        pop     ds
        pop     di
        pop     si
        ret
high_copy_ endp

        public  high_load_
; WORD high_load(WORD offset /* AX */, WORD near *segment_out /* DX */): LES through ES itself.
high_load_ proc near
        push    bx
        push    di
        push    es
        mov     di, ax
        mov     ax, 0FFFFh
        mov     es, ax
        les     di, es:[di]
        mov     bx, dx
        mov     [bx], es
        mov     ax, di
        pop     es
        pop     di
        pop     bx
        ret
high_load_ endp

        public  high_loop_
; void high_loop(WORD count /* AX */): that many bytes read from FFFF:0010 by one instruction.
high_loop_ proc near
        push    cx
        push    si
        push    es
        mov     cx, ax
        mov     ax, 0FFFFh
        mov     es, ax
        mov     si, 10h
        cld
loop_at:
        rep lods byte ptr es:[si]
        pop     es
        pop     si
        pop     cx
        ret
high_loop_ endp

        public  high_chain_
; void high_chain(DWORD old /* DX:AX */): where high_tick goes on.
high_chain_ proc near
        mov     word ptr cs:old_tick, ax
        mov     word ptr cs:old_tick + 2, dx
        ret
high_chain_ endp

        public  high_wait_
; WORD high_wait(void): the INT 8s that came with an STI, one waiting and a word read from
; FFFF:0010 in between: as many as come within two instructions.
high_wait_ proc near
        push    bx
        push    es
        mov     ax, 0FFFFh
        mov     es, ax
        cli
        mov     al, 0Ah                 ; the requests, not yet served, at the next read
        out     20h, al
waits:  in      al, 20h
        test    al, 1
        jz      waits
        mov     bx, high_all
        mov     ax, es:[10h]
        sti
        nop
        nop
        mov     ax, high_all
        sub     ax, bx
        pop     es
        pop     bx
        ret
high_wait_ endp

        public  high_tick_
; INT 8: one that came inside the loop's instruction finds the loop's ES, or is counted.
high_tick_ proc far
        push    bp
        mov     bp, sp
        push    ax
        push    ds
        mov     ax, DGROUP
        mov     ds, ax
        inc     high_all
        cmp     word ptr [bp + 2], offset loop_at
        jne     go_on
        inc     high_ticks_
        mov     ax, es
        inc     ax
        jz      go_on
        inc     high_moved_
go_on:  pop     ds
        pop     ax
        pop     bp
        jmp     dword ptr cs:old_tick
high_tick_ endp

_TEXT   ends
        end
