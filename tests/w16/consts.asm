; Copyright 2026 Davide Bettio <davide@uninstall.it>
;
; SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
;
; KERNEL's constant entries as a program's code holds them: the loader
; writes each one's value where the program refers to it.
        .286
        name    consts

        extrn   __WINFLAGS:abs
        extrn   __AHINCR:abs
        extrn   __AHSHIFT:abs

_TEXT   segment word public 'CODE'
        assume  cs:_TEXT
        public  vers_winflags_, vers_ahincr_, vers_ahshift_

vers_winflags_ proc near
        mov     ax, __WINFLAGS
        ret
vers_winflags_ endp

vers_ahincr_ proc near
        mov     ax, __AHINCR
        ret
vers_ahincr_ endp

vers_ahshift_ proc near
        mov     ax, __AHSHIFT
        ret
vers_ahshift_ endp

_TEXT   ends
        end
