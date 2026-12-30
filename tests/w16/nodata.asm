; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; W16NODAT.DLL, a library with no data segment of its own: its entry, which
; has nothing to make, and exports with the openings a loader rewrites where
; there is a data segment to name.
        .286
        name    nodata

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT

        public  w16libentry
w16libentry proc far
        mov     ax, 1
        ret
w16libentry endp

; WORD FAR PASCAL W16Data(void): the data segment the opening sets.
        public  W16DATA
W16DATA proc    far
        push    ds
        pop     ax
        nop
        inc     bp
        push    bp
        mov     bp, sp
        push    ds
        mov     ds, ax
        mov     ax, ds
        pop     ds
        pop     bp
        dec     bp
        ret
W16DATA endp

; The other opening compilers write.
        public  W16DATA2
W16DATA2 proc   far
        mov     ax, ds
        nop
        inc     bp
        push    bp
        mov     bp, sp
        push    ds
        mov     ds, ax
        mov     ax, ds
        pop     ds
        pop     bp
        dec     bp
        ret
W16DATA2 endp

_TEXT   ends
        end     w16libentry
