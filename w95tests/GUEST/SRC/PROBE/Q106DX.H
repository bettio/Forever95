/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by
 * Visual C++ 2.0 for Win32 and keeps the Windows spelling of the API it calls.
 * It is C89 and links no C runtime.
 */

/*
 * DirectDraw and DirectSound as the Q106 probes call them. VC2's headers
 * predate DirectX, and a probe must start on a system without it, so the
 * DLLs are taken by LoadLibraryA and GetProcAddress and nothing here is
 * linked:
 *
 *   - a method is called by its slot in the object's table, with the object
 *     and up to eight DWORD arguments (Q106_CALLn); the slots are DirectX 3's
 *     (IDirectDraw2 adds GetAvailableVidMem at 23, IDirectDrawSurface2
 *     GetDDInterface at 36);
 *   - a structure is a static DWORD array, its fields at the indexes below;
 *     WAVEFORMATEX, whose fields are words, is a byte array the probes fill;
 *   - an interface's ID is a Q106Guid initializer.
 *
 * Only typedefs and macros, so a probe that uses a part of it compiles clean.
 */

#ifndef W95T_Q106DX_H
#define W95T_Q106DX_H

typedef struct Q106Guid {
    DWORD data1;
    WORD data2;
    WORD data3;
    BYTE data4[8];
} Q106Guid;

typedef long(WINAPI *Q106Any)(void);
typedef long(WINAPI *Q106Call0)(void *self);
typedef long(WINAPI *Q106Call1)(void *self, DWORD a);
typedef long(WINAPI *Q106Call2)(void *self, DWORD a, DWORD b);
typedef long(WINAPI *Q106Call3)(void *self, DWORD a, DWORD b, DWORD c);
typedef long(WINAPI *Q106Call4)(void *self, DWORD a, DWORD b, DWORD c, DWORD d);
typedef long(WINAPI *Q106Call5)(void *self, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e);
typedef long(WINAPI *Q106Call7)(void *self, DWORD a, DWORD b, DWORD c, DWORD d, DWORD e, DWORD f,
                                DWORD g);

/* The exports, as GetProcAddress hands them out. */
typedef BOOL(WINAPI *Q106DriverCallback)(Q106Guid *guid, LPSTR description, LPSTR name,
                                         void *context);
typedef long(WINAPI *Q106DDCreate)(Q106Guid *guid, void **out, void *outer);
typedef long(WINAPI *Q106DDEnumerate)(Q106DriverCallback callback, void *context);
typedef long(WINAPI *Q106DSCreate)(Q106Guid *guid, void **out, void *outer);
typedef long(WINAPI *Q106DSEnumerate)(Q106DriverCallback callback, void *context);
typedef long(WINAPI *Q106CanUnload)(void);

#define Q106_SLOT(o, s) ((*(Q106Any **) (o))[s])
#define Q106_CALL0(o, s) (((Q106Call0) Q106_SLOT(o, s))(o))
#define Q106_CALL1(o, s, a) (((Q106Call1) Q106_SLOT(o, s))(o, (DWORD) (a)))
#define Q106_CALL2(o, s, a, b) (((Q106Call2) Q106_SLOT(o, s))(o, (DWORD) (a), (DWORD) (b)))
#define Q106_CALL3(o, s, a, b, c)                                                                \
    (((Q106Call3) Q106_SLOT(o, s))(o, (DWORD) (a), (DWORD) (b), (DWORD) (c)))
#define Q106_CALL4(o, s, a, b, c, d)                                                             \
    (((Q106Call4) Q106_SLOT(o, s))(o, (DWORD) (a), (DWORD) (b), (DWORD) (c), (DWORD) (d)))
#define Q106_CALL5(o, s, a, b, c, d, e)                                                          \
    (((Q106Call5) Q106_SLOT(o, s))(o, (DWORD) (a), (DWORD) (b), (DWORD) (c), (DWORD) (d),       \
                                   (DWORD) (e)))
#define Q106_CALL7(o, s, a, b, c, d, e, f, g)                                                    \
    (((Q106Call7) Q106_SLOT(o, s))(o, (DWORD) (a), (DWORD) (b), (DWORD) (c), (DWORD) (d),       \
                                   (DWORD) (e), (DWORD) (f), (DWORD) (g)))

#define Q106_QI(o, iid, out) Q106_CALL2(o, 0, iid, out)
#define Q106_ADDREF(o) Q106_CALL0(o, 1)
#define Q106_RELEASE(o) Q106_CALL0(o, 2)

/* IDirectDraw's slots (23), and IDirectDraw2's one more. */
#define Q106_DD_COMPACT 3
#define Q106_DD_CREATECLIPPER 4
#define Q106_DD_CREATEPALETTE 5
#define Q106_DD_CREATESURFACE 6
#define Q106_DD_DUPLICATESURFACE 7
#define Q106_DD_ENUMDISPLAYMODES 8
#define Q106_DD_ENUMSURFACES 9
#define Q106_DD_FLIPTOGDISURFACE 10
#define Q106_DD_GETCAPS 11
#define Q106_DD_GETDISPLAYMODE 12
#define Q106_DD_GETFOURCCCODES 13
#define Q106_DD_GETGDISURFACE 14
#define Q106_DD_GETMONITORFREQUENCY 15
#define Q106_DD_GETSCANLINE 16
#define Q106_DD_GETVERTICALBLANKSTATUS 17
#define Q106_DD_INITIALIZE 18
#define Q106_DD_RESTOREDISPLAYMODE 19
#define Q106_DD_SETCOOPERATIVELEVEL 20
#define Q106_DD_SETDISPLAYMODE 21
#define Q106_DD_WAITFORVERTICALBLANK 22
#define Q106_DD2_GETAVAILABLEVIDMEM 23

/* IDirectDrawSurface's slots (36), and IDirectDrawSurface2's GetDDInterface. */
#define Q106_SF_ADDATTACHEDSURFACE 3
#define Q106_SF_BLT 5
#define Q106_SF_BLTFAST 7
#define Q106_SF_FLIP 11
#define Q106_SF_GETATTACHEDSURFACE 12
#define Q106_SF_GETBLTSTATUS 13
#define Q106_SF_GETCAPS 14
#define Q106_SF_GETCOLORKEY 16
#define Q106_SF_GETDC 17
#define Q106_SF_GETFLIPSTATUS 18
#define Q106_SF_GETPIXELFORMAT 21
#define Q106_SF_GETSURFACEDESC 22
#define Q106_SF_INITIALIZE 23
#define Q106_SF_ISLOST 24
#define Q106_SF_LOCK 25
#define Q106_SF_RESTORE 27
#define Q106_SF_SETCOLORKEY 29
#define Q106_SF_UNLOCK 32
#define Q106_SF2_GETDDINTERFACE 36

/* IDirectSound's slots (11). */
#define Q106_DS_CREATESOUNDBUFFER 3
#define Q106_DS_GETCAPS 4
#define Q106_DS_DUPLICATESOUNDBUFFER 5
#define Q106_DS_SETCOOPERATIVELEVEL 6
#define Q106_DS_COMPACT 7
#define Q106_DS_GETSPEAKERCONFIG 8
#define Q106_DS_SETSPEAKERCONFIG 9
#define Q106_DS_INITIALIZE 10

/* IDirectSoundBuffer's slots (21). */
#define Q106_SB_GETCAPS 3
#define Q106_SB_GETCURRENTPOSITION 4
#define Q106_SB_GETFORMAT 5
#define Q106_SB_GETVOLUME 6
#define Q106_SB_GETPAN 7
#define Q106_SB_GETFREQUENCY 8
#define Q106_SB_GETSTATUS 9
#define Q106_SB_INITIALIZE 10
#define Q106_SB_LOCK 11
#define Q106_SB_PLAY 12
#define Q106_SB_SETCURRENTPOSITION 13
#define Q106_SB_SETFORMAT 14
#define Q106_SB_SETVOLUME 15
#define Q106_SB_SETPAN 16
#define Q106_SB_SETFREQUENCY 17
#define Q106_SB_STOP 18
#define Q106_SB_UNLOCK 19
#define Q106_SB_RESTORE 20

/* DDSURFACEDESC: 27 DWORDs (0x6C bytes); the pixel format is 8 of them. */
#define Q106_SD_DWORDS 27
#define Q106_SD_BYTES 0x6CUL
#define Q106_SD_SIZE 0
#define Q106_SD_FLAGS 1
#define Q106_SD_HEIGHT 2
#define Q106_SD_WIDTH 3
#define Q106_SD_PITCH 4
#define Q106_SD_BACKBUFFERS 5
#define Q106_SD_REFRESH 6
#define Q106_SD_SURFACE 9
#define Q106_SD_CKSRCBLT 16
#define Q106_SD_PF 18
#define Q106_SD_CAPS 26
#define Q106_PF_SIZE 0
#define Q106_PF_FLAGS 1
#define Q106_PF_FOURCC 2
#define Q106_PF_BITS 3
#define Q106_PF_R 4
#define Q106_PF_G 5
#define Q106_PF_B 6
#define Q106_PF_A 7
#define Q106_PF_BYTES 32UL

#define Q106_DDSD_CAPS 0x00000001UL
#define Q106_DDSD_HEIGHT 0x00000002UL
#define Q106_DDSD_WIDTH 0x00000004UL
#define Q106_DDSD_PITCH 0x00000008UL
#define Q106_DDSD_BACKBUFFERCOUNT 0x00000020UL
#define Q106_DDSD_PIXELFORMAT 0x00001000UL
#define Q106_DDSD_CKSRCBLT 0x00010000UL
#define Q106_DDSD_REFRESHRATE 0x00040000UL

#define Q106_DDPF_ALPHAPIXELS 0x00000001UL
#define Q106_DDPF_FOURCC 0x00000004UL
#define Q106_DDPF_PALETTEINDEXED4 0x00000008UL
#define Q106_DDPF_PALETTEINDEXED8 0x00000020UL
#define Q106_DDPF_RGB 0x00000040UL

#define Q106_DDSCAPS_BACKBUFFER 0x00000004UL
#define Q106_DDSCAPS_COMPLEX 0x00000008UL
#define Q106_DDSCAPS_FLIP 0x00000010UL
#define Q106_DDSCAPS_FRONTBUFFER 0x00000020UL
#define Q106_DDSCAPS_OFFSCREENPLAIN 0x00000040UL
#define Q106_DDSCAPS_PRIMARYSURFACE 0x00000200UL
#define Q106_DDSCAPS_SYSTEMMEMORY 0x00000800UL
#define Q106_DDSCAPS_TEXTURE 0x00001000UL
#define Q106_DDSCAPS_3DDEVICE 0x00002000UL
#define Q106_DDSCAPS_VIDEOMEMORY 0x00004000UL
#define Q106_DDSCAPS_LOCALVIDMEM 0x10000000UL

#define Q106_DDSCL_FULLSCREEN 0x00000001UL
#define Q106_DDSCL_ALLOWREBOOT 0x00000002UL
#define Q106_DDSCL_NOWINDOWCHANGES 0x00000004UL
#define Q106_DDSCL_NORMAL 0x00000008UL
#define Q106_DDSCL_EXCLUSIVE 0x00000010UL

#define Q106_DDLOCK_WAIT 0x00000001UL
#define Q106_DDLOCK_READONLY 0x00000010UL
#define Q106_DDLOCK_WRITEONLY 0x00000020UL
#define Q106_DDLOCK_NOSYSLOCK 0x00000800UL

#define Q106_DDBLT_COLORFILL 0x00000400UL
#define Q106_DDBLT_DDFX 0x00000800UL
#define Q106_DDBLT_KEYSRC 0x00008000UL
#define Q106_DDBLT_KEYSRCOVERRIDE 0x00010000UL
#define Q106_DDBLT_ROP 0x00020000UL
#define Q106_DDBLT_WAIT 0x01000000UL
#define Q106_DDBLTFX_MIRRORLEFTRIGHT 0x00000002UL
#define Q106_DDCKEY_COLORSPACE 0x00000001UL
#define Q106_DDCKEY_SRCBLT 0x00000008UL
#define Q106_DDFLIP_WAIT 0x00000001UL
#define Q106_DDWAITVB_BLOCKBEGIN 0x00000001UL
#define Q106_DDENUMRET_CANCEL 0
#define Q106_DDENUMRET_OK 1

/* DDBLTFX: 25 DWORDs (100 bytes). */
#define Q106_FX_DWORDS 25
#define Q106_FX_BYTES 100UL
#define Q106_FX_SIZE 0
#define Q106_FX_DDFX 1
#define Q106_FX_ROP 2
#define Q106_FX_FILL 20
#define Q106_FX_CKSRC 23

/* DDCAPS is 0x13C bytes in DirectX 3, 0x16C in DirectX 5 and 0x17C from 6. */
#define Q106_CAPS_DWORDS 96

/* DSBUFFERDESC (5 DWORDs in DirectX 3), DSCAPS (24), DSBCAPS (5). */
#define Q106_BD_SIZE 0
#define Q106_BD_FLAGS 1
#define Q106_BD_BYTES 2
#define Q106_BD_FORMAT 4
#define Q106_DSCAPS_DWORDS 24
#define Q106_DSBCAPS_DWORDS 5

#define Q106_DSBCAPS_PRIMARYBUFFER 0x00000001UL
#define Q106_DSBCAPS_STATIC 0x00000002UL
#define Q106_DSBCAPS_LOCSOFTWARE 0x00000008UL
#define Q106_DSBCAPS_CTRL3D 0x00000010UL
#define Q106_DSBCAPS_CTRLFREQUENCY 0x00000020UL
#define Q106_DSBCAPS_CTRLPAN 0x00000040UL
#define Q106_DSBCAPS_CTRLVOLUME 0x00000080UL
#define Q106_DSBCAPS_CTRLDEFAULT 0x000000E0UL
#define Q106_DSBCAPS_STICKYFOCUS 0x00004000UL
#define Q106_DSBCAPS_GLOBALFOCUS 0x00008000UL
#define Q106_DSBCAPS_GETCURRENTPOSITION2 0x00010000UL

#define Q106_DSSCL_NORMAL 1
#define Q106_DSSCL_PRIORITY 2
#define Q106_DSSCL_EXCLUSIVE 3
#define Q106_DSBPLAY_LOOPING 0x00000001UL
#define Q106_DSBSTATUS_PLAYING 0x00000001UL
#define Q106_DSBLOCK_FROMWRITECURSOR 0x00000001UL
#define Q106_DSBLOCK_ENTIREBUFFER 0x00000002UL

/* WAVEFORMATEX's 18 bytes, at these offsets of a byte array. */
#define Q106_WF_BYTES 18
#define Q106_WF_TAG 0
#define Q106_WF_CHANNELS 2
#define Q106_WF_RATE 4
#define Q106_WF_AVERAGE 8
#define Q106_WF_ALIGN 12
#define Q106_WF_BITS 14
#define Q106_WF_EXTRA 16

/* The interfaces' IDs. */
#define Q106_IID_UNKNOWN                                                                         \
    {0x00000000UL, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}}
#define Q106_IID_DD                                                                              \
    {0x6C14DB80UL, 0xA733, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}}
#define Q106_IID_DD2                                                                             \
    {0xB3A6F3E0UL, 0x2B43, 0x11CF, {0xA2, 0xDE, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56}}
#define Q106_IID_DD4                                                                             \
    {0x9C59509AUL, 0x39BD, 0x11D1, {0x8C, 0x4A, 0x00, 0xC0, 0x4F, 0xD9, 0x30, 0xC5}}
#define Q106_IID_DD7                                                                             \
    {0x15E65EC0UL, 0x3B9C, 0x11D2, {0xB9, 0x2F, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x5B}}
#define Q106_IID_SURFACE                                                                         \
    {0x6C14DB81UL, 0xA733, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}}
#define Q106_IID_SURFACE2                                                                        \
    {0x57805885UL, 0x6EEC, 0x11CF, {0x94, 0x41, 0xA8, 0x23, 0x03, 0xC1, 0x0E, 0x27}}
#define Q106_IID_SURFACE3                                                                        \
    {0xDA044E00UL, 0x69B2, 0x11D0, {0xA1, 0xD5, 0x00, 0xAA, 0x00, 0xB8, 0xDF, 0xBB}}
#define Q106_IID_SURFACE4                                                                        \
    {0x0B2B8630UL, 0xAD35, 0x11D0, {0x8E, 0xA6, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x5B}}
#define Q106_IID_SURFACE7                                                                        \
    {0x06675A80UL, 0x3B9B, 0x11D2, {0xB9, 0x2F, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x5B}}
#define Q106_IID_PALETTE                                                                         \
    {0x6C14DB84UL, 0xA733, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}}
#define Q106_IID_CLIPPER                                                                         \
    {0x6C14DB85UL, 0xA733, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}}
#define Q106_IID_D3D                                                                             \
    {0x3BBA0080UL, 0x2421, 0x11CF, {0xA3, 0x1A, 0x00, 0xAA, 0x00, 0xB9, 0x33, 0x56}}
#define Q106_IID_DS                                                                              \
    {0x279AFA83UL, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}}
#define Q106_IID_DS8                                                                             \
    {0xC50A7E93UL, 0xF395, 0x4834, {0x9E, 0xF6, 0x7F, 0xA9, 0x9D, 0xE5, 0x09, 0x66}}
#define Q106_IID_LISTENER                                                                        \
    {0x279AFA84UL, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}}
#define Q106_IID_BUFFER                                                                          \
    {0x279AFA85UL, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}}
#define Q106_IID_BUFFER3D                                                                        \
    {0x279AFA86UL, 0x4981, 0x11CE, {0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B, 0xE5, 0x60}}
#define Q106_IID_NOTIFY                                                                          \
    {0xB0210783UL, 0x89CD, 0x11D0, {0xAF, 0x08, 0x00, 0xA0, 0xC9, 0x25, 0xCD, 0x16}}
#define Q106_IID_KSPROPERTY                                                                      \
    {0x31EFAC30UL, 0x515C, 0x11D0, {0xA9, 0xAA, 0x00, 0xAA, 0x00, 0x61, 0xBE, 0x93}}
/* An ID no interface has. */
#define Q106_IID_MADE_UP                                                                         \
    {0x51060000UL, 0x0106, 0x0106, {0x51, 0x06, 0x51, 0x06, 0x51, 0x06, 0x51, 0x06}}

#endif /* W95T_Q106DX_H */
