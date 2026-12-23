; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; The kit's interrupts. dos_int makes a real INT n from a register block,
; through a table of 256 "int n; ret" stubs, so that what answers is what
; an INT reaches. dos_hook puts a handler of the kit's in a vector and keeps
; the old one, which dos_unhook_all puts back at the end. The handlers count
; what they see and chain; INT 9's, INT 15h 4Fh's and the mouse's event
; handler also keep a ring of events for the program to print.
        .8086
        name    ints

RING_SIZE       equ     64              ; events, a power of two
RING_SHIFT      equ     4               ; 16 bytes an event: vector, ax, bx, cx, dx, si, di, ticks

COUNT_08        equ     0
COUNT_09        equ     2
COUNT_15        equ     4
COUNT_1B        equ     6
COUNT_1C        equ     8
COUNT_23        equ     10
COUNT_24        equ     12
COUNT_MOUSE     equ     14
COUNT_74        equ     16

_TEXT   segment word public 'CODE'
_TEXT   ends
_DATA   segment word public 'DATA'
        public  dos_breaks_, dos_critical_, dos_counts_, dos_ring_, dos_ring_next_
        public  dos_asked_again_
dos_breaks_     dw  0                   ; INT 23h calls
dos_asking_     dw  0                   ; whether dos_h23_asks waits for its key
dos_asked_again_ dw 0                   ; the ^C it met there
dos_critical_   dw  0                   ; INT 24h calls
dos_counts_     dw  9 dup (0)           ; INT 8, 9, 15h 4Fh, 1Bh, 1Ch, 23h, 24h, the mouse's handler, 74h
dos_ring_next_  dw  0                   ; events so far; the ring keeps the last RING_SIZE
dos_ring_       dw  RING_SIZE * 8 dup (0)
call_target     dw  0                   ; dos_int's: the stub called, and the caller's block
call_block      dw  0
_DATA   ends
DGROUP  group   _DATA

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT, ds:DGROUP, ss:DGROUP

; In the code segment, so that a handler reaches them whatever DS it finds.
dgroup_seg      dw      0
old_vectors     dd      256 dup (0)
hooked          db      32 dup (0)      ; a bit a vector

; Stub n is at dos_stubs_ + 3n.
        public  dos_stubs_
dos_stubs_ label byte
vec     =       0
        rept    256
        db      0CDh, vec, 0C3h
vec     =       vec + 1
        endm

        public  dos_kit_start_
; void dos_kit_start(void), from the startups with DS = DGROUP: ^C and critical errors recorded.
dos_kit_start_ proc near
        push    ax
        push    dx
        mov     word ptr cs:dgroup_seg, ds
        mov     ax, 23h
        mov     dx, offset dos_h23_
        call    dos_hook_
        mov     ax, 24h
        mov     dx, offset dos_h24_
        call    dos_hook_
        pop     dx
        pop     ax
        ret
dos_kit_start_ endp

        public  dos_int_
; void dos_int(BYTE vector /* AL */, DosRegs near *regs /* DX */)
; It works in real and protected mode alike: what it keeps for after the call is in DGROUP,
; which SS addresses in both, and never in the code segment, which protected mode cannot
; write. The registers' high halves go in zero, as a 32-bit client's calls need them.
        .386
dos_int_ proc   near
        push    bp
        push    bx
        push    cx
        push    dx
        push    si
        push    di
        push    ds
        push    es
        mov     bx, dx
        mov     word ptr call_block, dx
        xor     ah, ah
        mov     si, ax
        shl     si, 1
        add     si, ax
        add     si, offset dos_stubs_
        mov     word ptr call_target, si
        mov     ax, word ptr [bx+18]    ; flags_in
        shr     ax, 1                   ; CF is its carry, which MOV and POP keep
        movzx   eax, word ptr [bx+0]
        movzx   ecx, word ptr [bx+4]
        movzx   edx, word ptr [bx+6]
        movzx   esi, word ptr [bx+8]
        movzx   edi, word ptr [bx+10]
        movzx   ebp, word ptr [bx+12]
        mov     es, word ptr [bx+16]
        push    word ptr [bx+14]
        movzx   ebx, word ptr [bx+2]
        pop     ds
        call    word ptr ss:call_target
        pushf
        push    ds
        push    bx
        push    ss
        pop     ds
        mov     bx, word ptr call_block
        mov     word ptr [bx+0], ax
        pop     word ptr [bx+2]
        mov     word ptr [bx+4], cx
        mov     word ptr [bx+6], dx
        mov     word ptr [bx+8], si
        mov     word ptr [bx+10], di
        mov     word ptr [bx+12], bp
        pop     word ptr [bx+14]
        mov     word ptr [bx+16], es
        pop     word ptr [bx+20]
        pop     es
        pop     ds
        pop     di
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     bp
        ret
dos_int_ endp
        .8086

        public  dos_hook_
; DWORD dos_hook(BYTE vector /* AL */, handler's offset in this segment /* DX */): the old
; vector. A vector hooked already keeps its first old vector, so the end restores the real one.
dos_hook_ proc  near
        push    bx
        push    cx
        push    si
        push    es
        push    ds
        xor     ah, ah
        mov     si, ax
        mov     cl, 3
        shr     si, cl                  ; the byte of the vector's bit
        mov     cl, al
        and     cl, 7
        mov     ch, 1
        shl     ch, cl                  ; the bit
        mov     cl, al                  ; CL: the vector, from here on
        mov     bx, ax
        shl     bx, 1
        shl     bx, 1                   ; BX: its old vector's offset
        test    byte ptr cs:hooked[si], ch
        jnz     already
        or      byte ptr cs:hooked[si], ch
        push    bx
        push    dx
        mov     al, cl
        mov     ah, 35h
        int     21h                     ; ES:BX, the vector now
        mov     ax, bx
        pop     dx
        pop     bx
        mov     word ptr cs:old_vectors[bx], ax
        mov     word ptr cs:old_vectors[bx+2], es
        push    cs
        pop     ds
        mov     al, cl
        mov     ah, 25h                 ; DS:DX, the handler
        int     21h
already:
        mov     ax, word ptr cs:old_vectors[bx]
        mov     dx, word ptr cs:old_vectors[bx+2]
        pop     ds
        pop     es
        pop     si
        pop     cx
        pop     bx
        ret
dos_hook_ endp

        public  dos_unhook_all_
; void dos_unhook_all(void)
dos_unhook_all_ proc near
        push    ax
        push    bx
        push    cx
        push    dx
        push    si
        push    ds
        xor     bx, bx                  ; the vector
unhook_next:
        mov     si, bx
        mov     cl, 3
        shr     si, cl
        mov     cl, bl
        and     cl, 7
        mov     ch, 1
        shl     ch, cl
        test    byte ptr cs:hooked[si], ch
        jz      unhook_skip
        not     ch
        and     byte ptr cs:hooked[si], ch
        mov     si, bx
        shl     si, 1
        shl     si, 1
        lds     dx, dword ptr cs:old_vectors[si]
        mov     al, bl
        mov     ah, 25h
        int     21h
unhook_skip:
        inc     bx
        cmp     bx, 256
        jb      unhook_next
        pop     ds
        pop     si
        pop     dx
        pop     cx
        pop     bx
        pop     ax
        ret
dos_unhook_all_ endp

        public  dos_h08_, dos_h09_, dos_h15_, dos_h1b_, dos_h1c_, dos_h23_, dos_h24_, dos_hmouse_
        public  dos_h74_, dos_h23_clear_, dos_h23_carry_, dos_h23_found_, dos_h23_asks_
        public  dos_h21_
; INT 8, 1Bh and 1Ch: counted, then chained.
dos_h08_ proc   far
        push    ds
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_counts_+COUNT_08
        pop     ds
        jmp     dword ptr cs:old_vectors+08h*4
dos_h08_ endp

dos_h1b_ proc   far
        push    ds
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_counts_+COUNT_1B
        pop     ds
        jmp     dword ptr cs:old_vectors+1Bh*4
dos_h1b_ endp

dos_h1c_ proc   far
        push    ds
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_counts_+COUNT_1C
        pop     ds
        jmp     dword ptr cs:old_vectors+1Ch*4
dos_h1c_ endp

; INT 74h, the PS/2 mouse's IRQ 12: counted, then chained.
dos_h74_ proc   far
        push    ds
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_counts_+COUNT_74
        pop     ds
        jmp     dword ptr cs:old_vectors+74h*4
dos_h74_ endp

; INT 21h as a resident program chains it: its own compare leaves CF set and ZF clear, and its
; jump the caller's frame as it was.
dos_h21_ proc   far
        cmp     ah, 0FFh
        jmp     dword ptr cs:old_vectors+21h*4
dos_h21_ endp

; INT 9: the byte port 60h holds is kept, then the handler before it runs as it would have.
dos_h09_ proc   far
        push    ds
        push    ax
        push    bx
        push    cx
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_counts_+COUNT_09
        in      al, 60h
        mov     bl, al
        xor     bh, bh
        xor     cx, cx
        mov     al, 09h
        call    ring_put
        pop     cx
        pop     bx
        pop     ax
        pop     ds
        jmp     dword ptr cs:old_vectors+09h*4
dos_h09_ endp

; INT 15h: AH=4Fh's AX and carry going in, and as the handler before it answered; the rest chained.
dos_h15_ proc   far
        push    cx
        sbb     cx, cx                  ; CX: the carry going in, 0 or FFFFh, before the compare
        cmp     ah, 4Fh
        je      h15_intercept
        shr     cx, 1                   ; CF: the caller's carry, for the vector before
        pop     cx
        jmp     dword ptr cs:old_vectors+15h*4
h15_intercept:
        push    ds
        push    bx
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_counts_+COUNT_15
        push    ax
        mov     bx, ax
        mov     al, 15h
        call    ring_put
        pop     ax
        shr     cx, 1                   ; CF: the carry going in again
        pushf
        call    dword ptr cs:old_vectors+15h*4
        sbb     cx, cx                  ; CX: the carry it answered
        push    ax
        mov     bx, ax
        mov     al, 0F5h                ; 15h's answer
        call    ring_put
        pop     ax
        shr     cx, 1                   ; CF: that carry, for the caller
        pop     bx
        pop     ds
        pop     cx
        retf    2
dos_h15_ endp

; ^C: counted, and the program goes on, as an IRET from INT 23h asks.
dos_h23_ proc   far
        push    ds
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_breaks_
        inc     word ptr dos_counts_+COUNT_23
        pop     ds
        iret
dos_h23_ endp

; ^C counted, then a far return that leaves the FLAGS to DOS: with the carry clear, DOS makes
; the call again; with it set, DOS ends the program.
dos_h23_clear_ proc far
        push    ds
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_breaks_
        pop     ds
        clc
        retf
dos_h23_clear_ endp

dos_h23_carry_ proc far
        push    ds
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_breaks_
        pop     ds
        stc
        retf
dos_h23_carry_ endp

; ^C counted, then a far return with the carry as DOS gave it, which INC keeps.
dos_h23_found_ proc far
        push    ds
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_breaks_
        pop     ds
        retf
dos_h23_found_ endp

; A handler with a question of its own (PROVISIONAL): it asks for a key, and a ^C there enters
; it again, which drops INT 23h's frame and returns from the call that asked, the carry set, for
; the question to be asked again. The key decides the far return: 'y' sets the carry, which ends
; the program, and any other clears it.
dos_h23_asks_ proc far
        push    ds
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_breaks_
        cmp     word ptr dos_asking_, 0
        pop     ds
        jne     asks_inside
        push    ax
        push    ds
        mov     ds, word ptr cs:dgroup_seg
        mov     word ptr dos_asking_, 1
asks:
        mov     ah, 1
        clc
        int     21h
        jnc     asks_told
        inc     word ptr dos_asked_again_
        jmp     asks
asks_told:
        mov     word ptr dos_asking_, 0
        cmp     al, 'y'
        pop     ds
        pop     ax
        stc
        je      asks_yes
        clc
asks_yes:
        retf
asks_inside:
        add     sp, 6
        stc
        retf    2
dos_h23_asks_ endp

; A critical error: counted, and failed (AL=3).
dos_h24_ proc   far
        push    ds
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_critical_
        inc     word ptr dos_counts_+COUNT_24
        pop     ds
        mov     al, 3
        iret
dos_h24_ endp

; INT 33h 000Ch's handler: AX the events, BX the buttons, CX and DX the position, SI and DI
; the mickeys.
dos_hmouse_ proc far
        push    ds
        push    ax
        push    bp
        mov     bp, ax
        mov     ds, word ptr cs:dgroup_seg
        inc     word ptr dos_counts_+COUNT_MOUSE
        mov     al, 33h
        call    ring_put_all
        pop     bp
        pop     ax
        pop     ds
        retf
dos_hmouse_ endp

; An event of vector AL with BX its value and CX a second; DS = DGROUP; every register kept.
ring_put proc   near
        push    si
        push    ax
        call    ring_slot
        xor     ah, ah
        mov     word ptr dos_ring_[si+0], ax
        mov     word ptr dos_ring_[si+2], bx
        mov     word ptr dos_ring_[si+4], cx
        call    ring_ticks
        pop     ax
        pop     si
        ret
ring_put endp

; An event of vector AL with BP the caller's AX, then BX CX DX SI DI; DS = DGROUP; all kept.
ring_put_all proc near
        push    ax
        push    si
        push    si                      ; SI as it came, read back below
        call    ring_slot
        xor     ah, ah
        mov     word ptr dos_ring_[si+0], ax
        mov     word ptr dos_ring_[si+2], bp
        mov     word ptr dos_ring_[si+4], bx
        mov     word ptr dos_ring_[si+6], cx
        mov     word ptr dos_ring_[si+8], dx
        pop     ax
        mov     word ptr dos_ring_[si+10], ax
        mov     word ptr dos_ring_[si+12], di
        call    ring_ticks
        pop     si
        pop     ax
        ret
ring_put_all endp

; SI: the next slot's byte offset in dos_ring_, the count advanced. Flags not kept.
ring_slot proc  near
        push    cx
        mov     si, word ptr dos_ring_next_
        inc     word ptr dos_ring_next_
        and     si, RING_SIZE - 1
        mov     cl, RING_SHIFT
        shl     si, cl
        pop     cx
        ret
ring_slot endp

; The slot's last word: the BIOS tick count's low word, at 0040:006C.
ring_ticks proc near
        push    es
        push    ax
        mov     ax, 40h
        mov     es, ax
        mov     ax, word ptr es:[6Ch]
        mov     word ptr dos_ring_[si+14], ax
        pop     ax
        pop     es
        ret
ring_ticks endp

_TEXT   ends
        end
