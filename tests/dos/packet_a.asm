; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; packet.c's receiver, which the packet driver calls twice for a frame: for room, which is the
; next of sixteen, and with the frame in it. What it is called with is kept for the program to print.
        .8086
        name    packet_a

ROOMS           equ     16
ROOM_SIZE       equ     1514

_TEXT   segment word public 'CODE'
_TEXT   ends
_DATA   segment word public 'DATA'
        public  packet_came_, packet_asked_, packet_refuses_, packet_seen_, packet_flags_
        public  packet_lengths_, packet_handles_
packet_came_    dw      0                       ; frames there have been
packet_asked_   dw      0                       ; calls for room that got none
packet_refuses_ dw      0                       ; no room is given for a frame of this type
packet_seen_    dw      4 dup (0)               ; the last of them: bx, cx, dx, the frame's type
packet_flags_   dw      0                       ; and its flags
packet_lengths_ dw      ROOMS dup (0)           ; the second call's cx, and its bx
packet_handles_ dw      ROOMS dup (0)
_DATA   ends
_BSS    segment word public 'BSS'
        public  packet_rooms_
packet_rooms_   db      ROOMS * ROOM_SIZE dup (?)
_BSS    ends
DGROUP  group   _DATA, _BSS

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT, ds:DGROUP, ss:nothing

data_seg        dw      0

; void packet_ready(void): the receiver learns where the data is.
        public  packet_ready_
packet_ready_ proc near
        mov     cs:data_seg, ds
        ret
packet_ready_ endp

        public  packet_receiver_
packet_receiver_ proc far
        push    ds
        push    ax
        push    bx
        push    dx
        pushf
        cmp     ax, 0
        jne     given
        mov     ax, [si + 12]
        mov     ds, cs:data_seg
        xor     di, di
        mov     es, di
        cmp     word ptr packet_refuses_, ax
        jne     room
        pop     word ptr packet_flags_
        push    word ptr packet_flags_
        mov     word ptr packet_seen_[0], bx
        mov     word ptr packet_seen_[2], cx
        mov     word ptr packet_seen_[4], dx
        mov     word ptr packet_seen_[6], ax
        inc     word ptr packet_asked_
        jmp     over
room:   mov     ax, word ptr packet_came_
        and     ax, ROOMS - 1
        mov     dx, ROOM_SIZE
        mul     dx
        add     ax, offset DGROUP:packet_rooms_
        mov     di, ax
        push    ds
        pop     es
        jmp     over
given:  mov     ds, cs:data_seg
        mov     ax, word ptr packet_came_
        and     ax, ROOMS - 1
        shl     ax, 1
        push    si
        mov     si, ax
        mov     word ptr packet_lengths_[si], cx
        mov     word ptr packet_handles_[si], bx
        pop     si
        inc     word ptr packet_came_
over:   popf
        pop     dx
        pop     bx
        pop     ax
        pop     ds
        retf
packet_receiver_ endp
_TEXT   ends
        end
