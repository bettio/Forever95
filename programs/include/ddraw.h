/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _DDRAW_H_
#define _DDRAW_H_

#include <stddef.h>

#include "ole.h"

/*
 * DirectDraw as DirectX 3 declares it, the DirectX Windows 95's reference has
 * (ADR-480): its names and layouts, as far as our DDRAW.DLL and its tests use
 * them. An object begins with a pointer to its table of methods, each stdcall
 * with the object first. Unions keep the one name we use.
 */

/* clang-format breaks a braced list in a macro over six lines. */
/* clang-format off */
#define DDRAW_GUID(name, d1, d2, d3, b0, b1, b2, b3, b4, b5, b6, b7)                               \
    {d1, d2, d3, {b0, b1, b2, b3, b4, b5, b6, b7}}
/* clang-format on */

#define DDRAW_IID_IUNKNOWN                                                                         \
    DDRAW_GUID(IUnknown, 0x00000000UL, 0x0000, 0x0000, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,   \
               0x46)
#define DDRAW_IID_IDIRECTDRAW                                                                      \
    DDRAW_GUID(IDirectDraw, 0x6C14DB80UL, 0xA733, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF, 0x0B,      \
               0xE5, 0x60)
#define DDRAW_IID_IDIRECTDRAW2                                                                     \
    DDRAW_GUID(IDirectDraw2, 0xB3A6F3E0UL, 0x2B43, 0x11CF, 0xA2, 0xDE, 0x00, 0xAA, 0x00, 0xB9,     \
               0x33, 0x56)
#define DDRAW_IID_IDIRECTDRAWSURFACE                                                               \
    DDRAW_GUID(IDirectDrawSurface, 0x6C14DB81UL, 0xA733, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF,     \
               0x0B, 0xE5, 0x60)
#define DDRAW_IID_IDIRECTDRAWSURFACE2                                                              \
    DDRAW_GUID(IDirectDrawSurface2, 0x57805885UL, 0x6EEC, 0x11CF, 0x94, 0x41, 0xA8, 0x23, 0x03,    \
               0xC1, 0x0E, 0x27)
/* Introduced in DirectX 5; not in Windows 95. */
#define DDRAW_IID_IDIRECTDRAWSURFACE3                                                              \
    DDRAW_GUID(IDirectDrawSurface3, 0xDA044E00UL, 0x69B2, 0x11D0, 0xA1, 0xD5, 0x00, 0xAA, 0x00,    \
               0xB8, 0xDF, 0xBB)
#define DDRAW_IID_IDIRECTDRAWPALETTE                                                               \
    DDRAW_GUID(IDirectDrawPalette, 0x6C14DB84UL, 0xA733, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF,     \
               0x0B, 0xE5, 0x60)
#define DDRAW_IID_IDIRECTDRAWCLIPPER                                                               \
    DDRAW_GUID(IDirectDrawClipper, 0x6C14DB85UL, 0xA733, 0x11CE, 0xA5, 0x21, 0x00, 0x20, 0xAF,     \
               0x0B, 0xE5, 0x60)
#define DDRAW_IID_IDIRECT3D                                                                        \
    DDRAW_GUID(IDirect3D, 0x3BBA0080UL, 0x2421, 0x11CF, 0xA3, 0x1A, 0x00, 0xAA, 0x00, 0xB9, 0x33,  \
               0x56)

/* What DirectDrawCreate takes in place of a GUID, as DirectX 3's DDRAW.DLL does. */
#define DDCREATE_HARDWAREONLY 0x00000001UL
#define DDCREATE_EMULATIONONLY 0x00000002UL

#define DD_OK S_OK
#define DDENUMRET_CANCEL 0
#define DDENUMRET_OK 1

#define DDRAW_ERROR(code) ((HRESULT) (0x88760000UL | (code)))

#define DDERR_ALREADYINITIALIZED DDRAW_ERROR(5)
#define DDERR_CANNOTATTACHSURFACE DDRAW_ERROR(10)
#define DDERR_CANNOTDETACHSURFACE DDRAW_ERROR(20)
#define DDERR_CURRENTLYNOTAVAIL DDRAW_ERROR(40)
#define DDERR_GENERIC E_FAIL
#define DDERR_HEIGHTALIGN DDRAW_ERROR(90)
#define DDERR_INVALIDCAPS DDRAW_ERROR(100)
#define DDERR_INVALIDMODE DDRAW_ERROR(120)
#define DDERR_INVALIDOBJECT DDRAW_ERROR(130)
#define DDERR_INVALIDPARAMS E_INVALIDARG
#define DDERR_INVALIDPIXELFORMAT DDRAW_ERROR(145)
#define DDERR_INVALIDRECT DDRAW_ERROR(150)
#define DDERR_LOCKEDSURFACES DDRAW_ERROR(160)
#define DDERR_NOCLIPLIST DDRAW_ERROR(205)
#define DDERR_NOCOOPERATIVELEVELSET DDRAW_ERROR(212)
#define DDERR_NOCOLORKEY DDRAW_ERROR(215)
#define DDERR_NOCOLORKEYHW DDRAW_ERROR(220)
#define DDERR_NODIRECTDRAWSUPPORT DDRAW_ERROR(222)
#define DDERR_NOEXCLUSIVEMODE DDRAW_ERROR(225)
#define DDERR_NOFLIPHW DDRAW_ERROR(230)
#define DDERR_NOTFOUND DDRAW_ERROR(255)
#define DDERR_NOMIRRORHW DDRAW_ERROR(250)
#define DDERR_NORASTEROPHW DDRAW_ERROR(280)
#define DDERR_NOSTRETCHHW DDRAW_ERROR(310)
#define DDERR_OUTOFCAPS DDRAW_ERROR(360)
#define DDERR_OUTOFMEMORY E_OUTOFMEMORY
#define DDERR_OUTOFVIDEOMEMORY DDRAW_ERROR(380)
#define DDERR_SURFACEALREADYATTACHED DDRAW_ERROR(410)
#define DDERR_SURFACEBUSY DDRAW_ERROR(430)
#define DDERR_CANTLOCKSURFACE DDRAW_ERROR(435)
#define DDERR_SURFACELOST DDRAW_ERROR(450)
#define DDERR_SURFACENOTATTACHED DDRAW_ERROR(460)
#define DDERR_TOOBIGHEIGHT DDRAW_ERROR(470)
#define DDERR_TOOBIGSIZE DDRAW_ERROR(480)
#define DDERR_TOOBIGWIDTH DDRAW_ERROR(490)
#define DDERR_UNSUPPORTED E_NOTIMPL
#define DDERR_UNSUPPORTEDFORMAT DDRAW_ERROR(510)
#define DDERR_UNSUPPORTEDMASK DDRAW_ERROR(520)
#define DDERR_WASSTILLDRAWING DDRAW_ERROR(540)
#define DDERR_VERTICALBLANKINPROGRESS DDRAW_ERROR(537)
#define DDERR_INVALIDDIRECTDRAWGUID DDRAW_ERROR(561)
#define DDERR_DIRECTDRAWALREADYCREATED DDRAW_ERROR(562)
#define DDERR_PRIMARYSURFACEALREADYEXISTS DDRAW_ERROR(564)
#define DDERR_REGIONTOOSMALL DDRAW_ERROR(566)
#define DDERR_CLIPPERISUSINGHWND DDRAW_ERROR(567)
#define DDERR_NOCLIPPERATTACHED DDRAW_ERROR(568)
#define DDERR_NOHWND DDRAW_ERROR(569)
#define DDERR_HWNDALREADYSET DDRAW_ERROR(571)
#define DDERR_NOPALETTEATTACHED DDRAW_ERROR(572)
#define DDERR_EXCLUSIVEMODEALREADYSET DDRAW_ERROR(581)
#define DDERR_NOTFLIPPABLE DDRAW_ERROR(582)
#define DDERR_NOTLOCKED DDRAW_ERROR(584)
#define DDERR_NODC DDRAW_ERROR(586)
#define DDERR_WRONGMODE DDRAW_ERROR(587)
#define DDERR_IMPLICITLYCREATED DDRAW_ERROR(588)
#define DDERR_UNSUPPORTEDMODE DDRAW_ERROR(590)
#define DDERR_INVALIDSURFACETYPE DDRAW_ERROR(592)
#define DDERR_DCALREADYCREATED DDRAW_ERROR(620)
#define DDERR_NOTPAGELOCKED DDRAW_ERROR(680)

#define CLASS_E_NOAGGREGATION ((HRESULT) 0x80040110UL)
#define CLASS_E_CLASSNOTAVAILABLE ((HRESULT) 0x80040111UL)

typedef struct DDSCAPS
{
    DWORD dwCaps;
} DDSCAPS;

typedef struct DDCOLORKEY
{
    DWORD dwColorSpaceLowValue;
    DWORD dwColorSpaceHighValue;
} DDCOLORKEY;

typedef struct DDPIXELFORMAT
{
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwFourCC;
    DWORD dwRGBBitCount;
    DWORD dwRBitMask;
    DWORD dwGBitMask;
    DWORD dwBBitMask;
    DWORD dwRGBAlphaBitMask;
} DDPIXELFORMAT;

typedef struct DDSURFACEDESC
{
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwHeight;
    DWORD dwWidth;
    LONG lPitch;
    DWORD dwBackBufferCount;
    DWORD dwRefreshRate;
    DWORD dwAlphaBitDepth;
    DWORD dwReserved;
    void *lpSurface;
    DDCOLORKEY ddckCKDestOverlay;
    DDCOLORKEY ddckCKDestBlt;
    DDCOLORKEY ddckCKSrcOverlay;
    DDCOLORKEY ddckCKSrcBlt;
    DDPIXELFORMAT ddpfPixelFormat;
    DDSCAPS ddsCaps;
} DDSURFACEDESC;

#define DDSD_CAPS 0x00000001UL
#define DDSD_HEIGHT 0x00000002UL
#define DDSD_WIDTH 0x00000004UL
#define DDSD_PITCH 0x00000008UL
#define DDSD_BACKBUFFERCOUNT 0x00000020UL
#define DDSD_ZBUFFERBITDEPTH 0x00000040UL
#define DDSD_ALPHABITDEPTH 0x00000080UL
#define DDSD_LPSURFACE 0x00000800UL
#define DDSD_PIXELFORMAT 0x00001000UL
#define DDSD_CKDESTOVERLAY 0x00002000UL
#define DDSD_CKDESTBLT 0x00004000UL
#define DDSD_CKSRCOVERLAY 0x00008000UL
#define DDSD_CKSRCBLT 0x00010000UL
#define DDSD_MIPMAPCOUNT 0x00020000UL
#define DDSD_REFRESHRATE 0x00040000UL

#define DDPF_ALPHAPIXELS 0x00000001UL
#define DDPF_ALPHA 0x00000002UL
#define DDPF_FOURCC 0x00000004UL
#define DDPF_PALETTEINDEXED4 0x00000008UL
#define DDPF_PALETTEINDEXEDTO8 0x00000010UL
#define DDPF_PALETTEINDEXED8 0x00000020UL
#define DDPF_RGB 0x00000040UL
#define DDPF_COMPRESSED 0x00000080UL
#define DDPF_RGBTOYUV 0x00000100UL
#define DDPF_YUV 0x00000200UL
#define DDPF_ZBUFFER 0x00000400UL
#define DDPF_PALETTEINDEXED1 0x00000800UL
#define DDPF_PALETTEINDEXED2 0x00001000UL

#define DDCAPS_BLT 0x00000040UL
#define DDCAPS_BLTSTRETCH 0x00000200UL
#define DDCAPS_PALETTE 0x00008000UL
#define DDCAPS_READSCANLINE 0x00020000UL
#define DDCAPS_COLORKEY 0x00400000UL
#define DDCAPS_BLTCOLORFILL 0x04000000UL
#define DDCAPS_BANKSWITCHED 0x08000000UL
#define DDCAPS_CANBLTSYSMEM 0x80000000UL

#define DDCAPS2_CERTIFIED 0x00000001UL

#define DDCKEYCAPS_SRCBLT 0x00000200UL
#define DDCKEYCAPS_SRCBLTCLRSPACE 0x00000400UL

#define DDFXCAPS_BLTSHRINKX 0x00000400UL
#define DDFXCAPS_BLTSHRINKY 0x00001000UL
#define DDFXCAPS_BLTSTRETCHX 0x00004000UL
#define DDFXCAPS_BLTSTRETCHY 0x00010000UL

#define DDSCAPS_ALPHA 0x00000002UL
#define DDSCAPS_BACKBUFFER 0x00000004UL
#define DDSCAPS_COMPLEX 0x00000008UL
#define DDSCAPS_FLIP 0x00000010UL
#define DDSCAPS_FRONTBUFFER 0x00000020UL
#define DDSCAPS_OFFSCREENPLAIN 0x00000040UL
#define DDSCAPS_OVERLAY 0x00000080UL
#define DDSCAPS_PALETTE 0x00000100UL
#define DDSCAPS_PRIMARYSURFACE 0x00000200UL
#define DDSCAPS_PRIMARYSURFACELEFT 0x00000400UL
#define DDSCAPS_SYSTEMMEMORY 0x00000800UL
#define DDSCAPS_TEXTURE 0x00001000UL
#define DDSCAPS_3DDEVICE 0x00002000UL
#define DDSCAPS_VIDEOMEMORY 0x00004000UL
#define DDSCAPS_VISIBLE 0x00008000UL
#define DDSCAPS_WRITEONLY 0x00010000UL
#define DDSCAPS_ZBUFFER 0x00020000UL
#define DDSCAPS_OWNDC 0x00040000UL
#define DDSCAPS_LIVEVIDEO 0x00080000UL
#define DDSCAPS_HWCODEC 0x00100000UL
#define DDSCAPS_MODEX 0x00200000UL
#define DDSCAPS_MIPMAP 0x00400000UL
#define DDSCAPS_ALLOCONLOAD 0x04000000UL
/*
 * Introduced in DirectX 5; not in Windows 95.
 * CreateSurface refuses it, as a bit DirectX 3 lacks, and no surface
 * reports it. PROVISIONAL until Q106SURF's video memory cases.
 */
#define DDSCAPS_LOCALVIDMEM 0x10000000UL

#define DDSCL_FULLSCREEN 0x00000001UL
#define DDSCL_ALLOWREBOOT 0x00000002UL
#define DDSCL_NOWINDOWCHANGES 0x00000004UL
#define DDSCL_NORMAL 0x00000008UL
#define DDSCL_EXCLUSIVE 0x00000010UL
#define DDSCL_ALLOWMODEX 0x00000040UL

#define DDLOCK_SURFACEMEMORYPTR 0x00000000UL
#define DDLOCK_WAIT 0x00000001UL
#define DDLOCK_EVENT 0x00000002UL
#define DDLOCK_READONLY 0x00000010UL
#define DDLOCK_WRITEONLY 0x00000020UL

/*
 * Introduced in DirectX 5; not in Windows 95.
 * It asks DirectDraw not to hold the Win16 lock while a surface is locked.
 * Windows 95's DirectX 3 refuses it, as Q106SURF's lock cases show
 * (DDERR_INVALIDPARAMS for 0x800 and 0x801, in system and video memory and
 * on the primary), and DirectX 6 takes it. Programs written for DirectX 5
 * pass it on every lock, so ours takes it; it holds no such lock, so the
 * flag changes nothing.
 */
#define DDLOCK_NOSYSLOCK 0x00000800UL

#define DDBLT_ALPHADEST 0x00000001UL
#define DDBLT_ASYNC 0x00000200UL
#define DDBLT_COLORFILL 0x00000400UL
#define DDBLT_DDFX 0x00000800UL
#define DDBLT_DDROPS 0x00001000UL
#define DDBLT_KEYDEST 0x00002000UL
#define DDBLT_KEYDESTOVERRIDE 0x00004000UL
#define DDBLT_KEYSRC 0x00008000UL
#define DDBLT_KEYSRCOVERRIDE 0x00010000UL
#define DDBLT_ROP 0x00020000UL
#define DDBLT_ROTATIONANGLE 0x00040000UL
#define DDBLT_ZBUFFER 0x00080000UL
#define DDBLT_WAIT 0x01000000UL
#define DDBLT_DEPTHFILL 0x02000000UL

#define DDBLTFX_ARITHSTRETCHY 0x00000001UL
#define DDBLTFX_MIRRORLEFTRIGHT 0x00000002UL
#define DDBLTFX_MIRRORUPDOWN 0x00000004UL
#define DDBLTFX_NOTEARING 0x00000008UL

#define DDBLTFAST_NOCOLORKEY 0x00000000UL
#define DDBLTFAST_SRCCOLORKEY 0x00000001UL
#define DDBLTFAST_DESTCOLORKEY 0x00000002UL
#define DDBLTFAST_WAIT 0x00000010UL

#define DDCKEY_COLORSPACE 0x00000001UL
#define DDCKEY_DESTBLT 0x00000002UL
#define DDCKEY_DESTOVERLAY 0x00000004UL
#define DDCKEY_SRCBLT 0x00000008UL
#define DDCKEY_SRCOVERLAY 0x00000010UL

#define DDFLIP_WAIT 0x00000001UL

#define DDPCAPS_4BIT 0x00000001UL
#define DDPCAPS_8BIT 0x00000004UL
#define DDPCAPS_INITIALIZE 0x00000008UL
#define DDPCAPS_ALLOW256 0x00000040UL

#define DDGBS_CANBLT 0x00000001UL
#define DDGBS_ISBLTDONE 0x00000002UL
#define DDGFS_CANFLIP 0x00000001UL
#define DDGFS_ISFLIPDONE 0x00000002UL

#define DDEDM_REFRESHRATES 0x00000001UL

#define DDWAITVB_BLOCKBEGIN 0x00000001UL
#define DDWAITVB_BLOCKBEGINEVENT 0x00000002UL
#define DDWAITVB_BLOCKEND 0x00000004UL

typedef struct DDBLTFX
{
    DWORD dwSize;
    DWORD dwDDFX;
    DWORD dwROP;
    DWORD dwDDROP;
    DWORD dwRotationAngle;
    DWORD dwZBufferOpCode;
    DWORD dwZBufferLow;
    DWORD dwZBufferHigh;
    DWORD dwZBufferBaseDest;
    DWORD dwZDestConstBitDepth;
    DWORD dwZDestConst;
    DWORD dwZSrcConstBitDepth;
    DWORD dwZSrcConst;
    DWORD dwAlphaEdgeBlendBitDepth;
    DWORD dwAlphaEdgeBlend;
    DWORD dwReserved;
    DWORD dwAlphaDestConstBitDepth;
    DWORD dwAlphaDestConst;
    DWORD dwAlphaSrcConstBitDepth;
    DWORD dwAlphaSrcConst;
    DWORD dwFillColor;
    DDCOLORKEY ddckDestColorkey;
    DDCOLORKEY ddckSrcColorkey;
} DDBLTFX;

/* A bit for each of the 256 raster operations, in eight words, as DDCAPS keeps them. */
#define DD_ROP_SPACE 8

/*
 * DirectX 3's DDCAPS is 0x13C bytes and ends at dwSVBCaps2, which it calls
 * dwReserved6, after dwMaxVideoPorts and dwCurrVideoPorts, its dwReserved4
 * and 5. The fields after it, to 0x16C, are DirectX 5's:
 * Introduced in DirectX 5; not in Windows 95.
 */
typedef struct DDCAPS
{
    DWORD dwSize;
    DWORD dwCaps;
    DWORD dwCaps2;
    DWORD dwCKeyCaps;
    DWORD dwFXCaps;
    DWORD dwFXAlphaCaps;
    DWORD dwPalCaps;
    DWORD dwSVCaps;
    DWORD dwAlphaBltConstBitDepths;
    DWORD dwAlphaBltPixelBitDepths;
    DWORD dwAlphaBltSurfaceBitDepths;
    DWORD dwAlphaOverlayConstBitDepths;
    DWORD dwAlphaOverlayPixelBitDepths;
    DWORD dwAlphaOverlaySurfaceBitDepths;
    DWORD dwZBufferBitDepths;
    DWORD dwVidMemTotal;
    DWORD dwVidMemFree;
    DWORD dwMaxVisibleOverlays;
    DWORD dwCurrVisibleOverlays;
    DWORD dwNumFourCCCodes;
    DWORD dwAlignBoundarySrc;
    DWORD dwAlignSizeSrc;
    DWORD dwAlignBoundaryDest;
    DWORD dwAlignSizeDest;
    DWORD dwAlignStrideAlign;
    DWORD dwRops[DD_ROP_SPACE];
    DDSCAPS ddsCaps;
    DWORD dwMinOverlayStretch;
    DWORD dwMaxOverlayStretch;
    DWORD dwMinLiveVideoStretch;
    DWORD dwMaxLiveVideoStretch;
    DWORD dwMinHwCodecStretch;
    DWORD dwMaxHwCodecStretch;
    DWORD dwReserved1;
    DWORD dwReserved2;
    DWORD dwReserved3;
    DWORD dwSVBCaps;
    DWORD dwSVBCKeyCaps;
    DWORD dwSVBFXCaps;
    DWORD dwSVBRops[DD_ROP_SPACE];
    DWORD dwVSBCaps;
    DWORD dwVSBCKeyCaps;
    DWORD dwVSBFXCaps;
    DWORD dwVSBRops[DD_ROP_SPACE];
    DWORD dwSSBCaps;
    DWORD dwSSBCKeyCaps;
    DWORD dwSSBFXCaps;
    DWORD dwSSBRops[DD_ROP_SPACE];
    DWORD dwMaxVideoPorts;
    DWORD dwCurrVideoPorts;
    DWORD dwSVBCaps2;
    DWORD dwNLVBCaps;
    DWORD dwNLVBCaps2;
    DWORD dwNLVBCKeyCaps;
    DWORD dwNLVBFXCaps;
    DWORD dwNLVBRops[DD_ROP_SPACE];
} DDCAPS;

typedef struct IDirectDraw IDirectDraw;
typedef struct IDirectDraw2 IDirectDraw2;
typedef struct IDirectDrawSurface IDirectDrawSurface;
typedef struct IDirectDrawSurface2 IDirectDrawSurface2;
typedef struct IDirectDrawSurface3 IDirectDrawSurface3;
typedef struct IDirectDrawPalette IDirectDrawPalette;
typedef struct IDirectDrawClipper IDirectDrawClipper;
typedef struct IDirect3D IDirect3D;

/* wingdi.h's region as GetRegionData writes one, which a clipper's list is. */
typedef struct RGNDATAHEADER
{
    DWORD dwSize;
    DWORD iType;
    DWORD nCount;
    DWORD nRgnSize;
    RECT rcBound;
} RGNDATAHEADER;

typedef struct RGNDATA
{
    RGNDATAHEADER rdh;
    char Buffer[1];
} RGNDATA;

#define RDH_RECTANGLES 1

typedef struct IDirectDrawClipperVtbl
{
    HRESULT(WINAPI *QueryInterface)(IDirectDrawClipper *self, REFIID riid, void **ppvObj);
    ULONG(WINAPI *AddRef)(IDirectDrawClipper *self);
    ULONG(WINAPI *Release)(IDirectDrawClipper *self);
    HRESULT(WINAPI *GetClipList)(IDirectDrawClipper *self, RECT *lpRect, RGNDATA *lpClipList,
                                 DWORD *lpdwSize);
    HRESULT(WINAPI *GetHWnd)(IDirectDrawClipper *self, HWND *lphWnd);
    HRESULT(WINAPI *Initialize)(IDirectDrawClipper *self, IDirectDraw *lpDD, DWORD dwFlags);
    HRESULT(WINAPI *IsClipListChanged)(IDirectDrawClipper *self, BOOL *lpbChanged);
    HRESULT(WINAPI *SetClipList)(IDirectDrawClipper *self, RGNDATA *lpClipList, DWORD dwFlags);
    HRESULT(WINAPI *SetHWnd)(IDirectDrawClipper *self, DWORD dwFlags, HWND hWnd);
} IDirectDrawClipperVtbl;

struct IDirectDrawClipper
{
    const IDirectDrawClipperVtbl *lpVtbl;
};

typedef struct PALETTEENTRY
{
    BYTE peRed;
    BYTE peGreen;
    BYTE peBlue;
    BYTE peFlags;
} PALETTEENTRY;

typedef BOOL(WINAPI *LPDDENUMCALLBACKA)(GUID *lpGUID, char *lpDriverDescription, char *lpDriverName,
                                        void *lpContext);
typedef HRESULT(WINAPI *LPDDENUMMODESCALLBACK)(DDSURFACEDESC *lpDDSurfaceDesc, void *lpContext);
typedef HRESULT(WINAPI *LPDDENUMSURFACESCALLBACK)(IDirectDrawSurface *lpDDSurface,
                                                  DDSURFACEDESC *lpDDSurfaceDesc, void *lpContext);

/* IDirectDraw's methods, in DirectX 3's order. */
typedef struct IDirectDrawVtbl
{
    HRESULT(WINAPI *QueryInterface)(IDirectDraw *self, REFIID riid, void **ppvObj);
    ULONG(WINAPI *AddRef)(IDirectDraw *self);
    ULONG(WINAPI *Release)(IDirectDraw *self);
    HRESULT(WINAPI *Compact)(IDirectDraw *self);
    HRESULT(WINAPI *CreateClipper)(IDirectDraw *self, DWORD dwFlags,
                                   IDirectDrawClipper **lplpDDClipper, IUnknown *pUnkOuter);
    HRESULT(WINAPI *CreatePalette)(IDirectDraw *self, DWORD dwFlags, PALETTEENTRY *lpColorTable,
                                   IDirectDrawPalette **lplpDDPalette, IUnknown *pUnkOuter);
    HRESULT(WINAPI *CreateSurface)(IDirectDraw *self, DDSURFACEDESC *lpDDSurfaceDesc,
                                   IDirectDrawSurface **lplpDDSurface, IUnknown *pUnkOuter);
    HRESULT(WINAPI *DuplicateSurface)(IDirectDraw *self, IDirectDrawSurface *lpDDSurface,
                                      IDirectDrawSurface **lplpDupDDSurface);
    HRESULT(WINAPI *EnumDisplayModes)(IDirectDraw *self, DWORD dwFlags,
                                      DDSURFACEDESC *lpDDSurfaceDesc, void *lpContext,
                                      LPDDENUMMODESCALLBACK lpEnumModesCallback);
    HRESULT(WINAPI *EnumSurfaces)(IDirectDraw *self, DWORD dwFlags, DDSURFACEDESC *lpDDSD,
                                  void *lpContext, LPDDENUMSURFACESCALLBACK lpEnumSurfacesCallback);
    HRESULT(WINAPI *FlipToGDISurface)(IDirectDraw *self);
    HRESULT(WINAPI *GetCaps)(IDirectDraw *self, DDCAPS *lpDDDriverCaps, DDCAPS *lpDDHELCaps);
    HRESULT(WINAPI *GetDisplayMode)(IDirectDraw *self, DDSURFACEDESC *lpDDSurfaceDesc);
    HRESULT(WINAPI *GetFourCCCodes)(IDirectDraw *self, DWORD *lpNumCodes, DWORD *lpCodes);
    HRESULT(WINAPI *GetGDISurface)(IDirectDraw *self, IDirectDrawSurface **lplpGDIDDSSurface);
    HRESULT(WINAPI *GetMonitorFrequency)(IDirectDraw *self, DWORD *lpdwFrequency);
    HRESULT(WINAPI *GetScanLine)(IDirectDraw *self, DWORD *lpdwScanLine);
    HRESULT(WINAPI *GetVerticalBlankStatus)(IDirectDraw *self, BOOL *lpbIsInVB);
    HRESULT(WINAPI *Initialize)(IDirectDraw *self, GUID *lpGUID);
    HRESULT(WINAPI *RestoreDisplayMode)(IDirectDraw *self);
    HRESULT(WINAPI *SetCooperativeLevel)(IDirectDraw *self, HWND hWnd, DWORD dwFlags);
    HRESULT(WINAPI *SetDisplayMode)(IDirectDraw *self, DWORD dwWidth, DWORD dwHeight, DWORD dwBpp);
    HRESULT(WINAPI *WaitForVerticalBlank)(IDirectDraw *self, DWORD dwFlags, HANDLE hEvent);
} IDirectDrawVtbl;

struct IDirectDraw
{
    const IDirectDrawVtbl *lpVtbl;
};

/*
 * IDirectDraw2's: IDirectDraw's, but SetDisplayMode takes a refresh rate and
 * flags, and GetAvailableVidMem comes after.
 */
typedef struct IDirectDraw2Vtbl
{
    HRESULT(WINAPI *QueryInterface)(IDirectDraw2 *self, REFIID riid, void **ppvObj);
    ULONG(WINAPI *AddRef)(IDirectDraw2 *self);
    ULONG(WINAPI *Release)(IDirectDraw2 *self);
    HRESULT(WINAPI *Compact)(IDirectDraw2 *self);
    HRESULT(WINAPI *CreateClipper)(IDirectDraw2 *self, DWORD dwFlags,
                                   IDirectDrawClipper **lplpDDClipper, IUnknown *pUnkOuter);
    HRESULT(WINAPI *CreatePalette)(IDirectDraw2 *self, DWORD dwFlags, PALETTEENTRY *lpColorTable,
                                   IDirectDrawPalette **lplpDDPalette, IUnknown *pUnkOuter);
    HRESULT(WINAPI *CreateSurface)(IDirectDraw2 *self, DDSURFACEDESC *lpDDSurfaceDesc,
                                   IDirectDrawSurface **lplpDDSurface, IUnknown *pUnkOuter);
    HRESULT(WINAPI *DuplicateSurface)(IDirectDraw2 *self, IDirectDrawSurface *lpDDSurface,
                                      IDirectDrawSurface **lplpDupDDSurface);
    HRESULT(WINAPI *EnumDisplayModes)(IDirectDraw2 *self, DWORD dwFlags,
                                      DDSURFACEDESC *lpDDSurfaceDesc, void *lpContext,
                                      LPDDENUMMODESCALLBACK lpEnumModesCallback);
    HRESULT(WINAPI *EnumSurfaces)(IDirectDraw2 *self, DWORD dwFlags, DDSURFACEDESC *lpDDSD,
                                  void *lpContext, LPDDENUMSURFACESCALLBACK lpEnumSurfacesCallback);
    HRESULT(WINAPI *FlipToGDISurface)(IDirectDraw2 *self);
    HRESULT(WINAPI *GetCaps)(IDirectDraw2 *self, DDCAPS *lpDDDriverCaps, DDCAPS *lpDDHELCaps);
    HRESULT(WINAPI *GetDisplayMode)(IDirectDraw2 *self, DDSURFACEDESC *lpDDSurfaceDesc);
    HRESULT(WINAPI *GetFourCCCodes)(IDirectDraw2 *self, DWORD *lpNumCodes, DWORD *lpCodes);
    HRESULT(WINAPI *GetGDISurface)(IDirectDraw2 *self, IDirectDrawSurface **lplpGDIDDSSurface);
    HRESULT(WINAPI *GetMonitorFrequency)(IDirectDraw2 *self, DWORD *lpdwFrequency);
    HRESULT(WINAPI *GetScanLine)(IDirectDraw2 *self, DWORD *lpdwScanLine);
    HRESULT(WINAPI *GetVerticalBlankStatus)(IDirectDraw2 *self, BOOL *lpbIsInVB);
    HRESULT(WINAPI *Initialize)(IDirectDraw2 *self, GUID *lpGUID);
    HRESULT(WINAPI *RestoreDisplayMode)(IDirectDraw2 *self);
    HRESULT(WINAPI *SetCooperativeLevel)(IDirectDraw2 *self, HWND hWnd, DWORD dwFlags);
    HRESULT(WINAPI *SetDisplayMode)(IDirectDraw2 *self, DWORD dwWidth, DWORD dwHeight, DWORD dwBpp,
                                    DWORD dwRefreshRate, DWORD dwFlags);
    HRESULT(WINAPI *WaitForVerticalBlank)(IDirectDraw2 *self, DWORD dwFlags, HANDLE hEvent);
    HRESULT(WINAPI *GetAvailableVidMem)(IDirectDraw2 *self, DDSCAPS *lpDDSCaps, DWORD *lpdwTotal,
                                        DWORD *lpdwFree);
} IDirectDraw2Vtbl;

struct IDirectDraw2
{
    const IDirectDraw2Vtbl *lpVtbl;
};

typedef struct IDirectDrawSurfaceVtbl
{
    HRESULT(WINAPI *QueryInterface)(IDirectDrawSurface *self, REFIID riid, void **ppvObj);
    ULONG(WINAPI *AddRef)(IDirectDrawSurface *self);
    ULONG(WINAPI *Release)(IDirectDrawSurface *self);
    HRESULT(WINAPI *AddAttachedSurface)(IDirectDrawSurface *self,
                                        IDirectDrawSurface *lpDDSAttachedSurface);
    HRESULT(WINAPI *AddOverlayDirtyRect)(IDirectDrawSurface *self, RECT *lpRect);
    HRESULT(WINAPI *Blt)(IDirectDrawSurface *self, RECT *lpDestRect,
                         IDirectDrawSurface *lpDDSrcSurface, RECT *lpSrcRect, DWORD dwFlags,
                         DDBLTFX *lpDDBltFx);
    HRESULT(WINAPI *BltBatch)(IDirectDrawSurface *self, void *lpDDBltBatch, DWORD dwCount,
                              DWORD dwFlags);
    HRESULT(WINAPI *BltFast)(IDirectDrawSurface *self, DWORD dwX, DWORD dwY,
                             IDirectDrawSurface *lpDDSrcSurface, RECT *lpSrcRect, DWORD dwTrans);
    HRESULT(WINAPI *DeleteAttachedSurface)(IDirectDrawSurface *self, DWORD dwFlags,
                                           IDirectDrawSurface *lpDDSAttachedSurface);
    HRESULT(WINAPI *EnumAttachedSurfaces)(IDirectDrawSurface *self, void *lpContext,
                                          LPDDENUMSURFACESCALLBACK lpEnumSurfacesCallback);
    HRESULT(WINAPI *EnumOverlayZOrders)(IDirectDrawSurface *self, DWORD dwFlags, void *lpContext,
                                        LPDDENUMSURFACESCALLBACK lpfnCallback);
    HRESULT(WINAPI *Flip)(IDirectDrawSurface *self, IDirectDrawSurface *lpDDSurfaceTargetOverride,
                          DWORD dwFlags);
    HRESULT(WINAPI *GetAttachedSurface)(IDirectDrawSurface *self, DDSCAPS *lpDDSCaps,
                                        IDirectDrawSurface **lplpDDAttachedSurface);
    HRESULT(WINAPI *GetBltStatus)(IDirectDrawSurface *self, DWORD dwFlags);
    HRESULT(WINAPI *GetCaps)(IDirectDrawSurface *self, DDSCAPS *lpDDSCaps);
    HRESULT(WINAPI *GetClipper)(IDirectDrawSurface *self, IDirectDrawClipper **lplpDDClipper);
    HRESULT(WINAPI *GetColorKey)(IDirectDrawSurface *self, DWORD dwFlags, DDCOLORKEY *lpDDColorKey);
    HRESULT(WINAPI *GetDC)(IDirectDrawSurface *self, HDC *lphDC);
    HRESULT(WINAPI *GetFlipStatus)(IDirectDrawSurface *self, DWORD dwFlags);
    HRESULT(WINAPI *GetOverlayPosition)(IDirectDrawSurface *self, LONG *lplX, LONG *lplY);
    HRESULT(WINAPI *GetPalette)(IDirectDrawSurface *self, IDirectDrawPalette **lplpDDPalette);
    HRESULT(WINAPI *GetPixelFormat)(IDirectDrawSurface *self, DDPIXELFORMAT *lpDDPixelFormat);
    HRESULT(WINAPI *GetSurfaceDesc)(IDirectDrawSurface *self, DDSURFACEDESC *lpDDSurfaceDesc);
    HRESULT(WINAPI *Initialize)(IDirectDrawSurface *self, IDirectDraw *lpDD,
                                DDSURFACEDESC *lpDDSurfaceDesc);
    HRESULT(WINAPI *IsLost)(IDirectDrawSurface *self);
    HRESULT(WINAPI *Lock)(IDirectDrawSurface *self, RECT *lpDestRect,
                          DDSURFACEDESC *lpDDSurfaceDesc, DWORD dwFlags, HANDLE hEvent);
    HRESULT(WINAPI *ReleaseDC)(IDirectDrawSurface *self, HDC hDC);
    HRESULT(WINAPI *Restore)(IDirectDrawSurface *self);
    HRESULT(WINAPI *SetClipper)(IDirectDrawSurface *self, IDirectDrawClipper *lpDDClipper);
    HRESULT(WINAPI *SetColorKey)(IDirectDrawSurface *self, DWORD dwFlags, DDCOLORKEY *lpDDColorKey);
    HRESULT(WINAPI *SetOverlayPosition)(IDirectDrawSurface *self, LONG lX, LONG lY);
    HRESULT(WINAPI *SetPalette)(IDirectDrawSurface *self, IDirectDrawPalette *lpDDPalette);
    HRESULT(WINAPI *Unlock)(IDirectDrawSurface *self, void *lpSurfaceData);
    HRESULT(WINAPI *UpdateOverlay)(IDirectDrawSurface *self, RECT *lpSrcRect,
                                   IDirectDrawSurface *lpDDDestSurface, RECT *lpDestRect,
                                   DWORD dwFlags, void *lpDDOverlayFx);
    HRESULT(WINAPI *UpdateOverlayDisplay)(IDirectDrawSurface *self, DWORD dwFlags);
    HRESULT(WINAPI *UpdateOverlayZOrder)(IDirectDrawSurface *self, DWORD dwFlags,
                                         IDirectDrawSurface *lpDDSReference);
} IDirectDrawSurfaceVtbl;

struct IDirectDrawSurface
{
    const IDirectDrawSurfaceVtbl *lpVtbl;
};

/* IDirectDrawSurface2's: the first one's, which take and give surfaces of its own kind, and three. */
typedef struct IDirectDrawSurface2Vtbl
{
    IDirectDrawSurfaceVtbl first;
    HRESULT(WINAPI *GetDDInterface)(IDirectDrawSurface2 *self, void **lplpDD);
    HRESULT(WINAPI *PageLock)(IDirectDrawSurface2 *self, DWORD dwFlags);
    HRESULT(WINAPI *PageUnlock)(IDirectDrawSurface2 *self, DWORD dwFlags);
} IDirectDrawSurface2Vtbl;

struct IDirectDrawSurface2
{
    const IDirectDrawSurface2Vtbl *lpVtbl;
};

/*
 * IDirectDrawSurface3's: the second one's, and one more.
 *
 * Introduced in DirectX 5; not in Windows 95.
 */
typedef struct IDirectDrawSurface3Vtbl
{
    IDirectDrawSurface2Vtbl second;
    HRESULT(WINAPI *SetSurfaceDesc)(IDirectDrawSurface3 *self, DDSURFACEDESC *lpddsd,
                                    DWORD dwFlags);
} IDirectDrawSurface3Vtbl;

struct IDirectDrawSurface3
{
    const IDirectDrawSurface3Vtbl *lpVtbl;
};

/* IDirectDrawPalette's methods, in DirectX 3's order. */
typedef struct IDirectDrawPaletteVtbl
{
    HRESULT(WINAPI *QueryInterface)(IDirectDrawPalette *self, REFIID riid, void **ppvObj);
    ULONG(WINAPI *AddRef)(IDirectDrawPalette *self);
    ULONG(WINAPI *Release)(IDirectDrawPalette *self);
    HRESULT(WINAPI *GetCaps)(IDirectDrawPalette *self, DWORD *lpdwCaps);
    HRESULT(WINAPI *GetEntries)(IDirectDrawPalette *self, DWORD dwFlags, DWORD dwBase,
                                DWORD dwNumEntries, PALETTEENTRY *lpEntries);
    HRESULT(WINAPI *Initialize)(IDirectDrawPalette *self, IDirectDraw *lpDD, DWORD dwFlags,
                                PALETTEENTRY *lpDDColorTable);
    HRESULT(WINAPI *SetEntries)(IDirectDrawPalette *self, DWORD dwFlags, DWORD dwStartingEntry,
                                DWORD dwCount, PALETTEENTRY *lpEntries);
} IDirectDrawPaletteVtbl;

struct IDirectDrawPalette
{
    const IDirectDrawPaletteVtbl *lpVtbl;
};

/* d3d.h's: the structures it takes are named by no one here, since there is no device. */
typedef struct IDirect3DVtbl
{
    HRESULT(WINAPI *QueryInterface)(IDirect3D *self, REFIID riid, void **ppvObj);
    ULONG(WINAPI *AddRef)(IDirect3D *self);
    ULONG(WINAPI *Release)(IDirect3D *self);
    HRESULT(WINAPI *Initialize)(IDirect3D *self, REFIID riid);
    HRESULT(WINAPI *EnumDevices)(IDirect3D *self, void *lpEnumDevicesCallback, void *lpUserArg);
    HRESULT(WINAPI *CreateLight)(IDirect3D *self, void **lplpDirect3DLight, IUnknown *pUnkOuter);
    HRESULT(WINAPI *CreateMaterial)(IDirect3D *self, void **lplpDirect3DMaterial,
                                    IUnknown *pUnkOuter);
    HRESULT(WINAPI *CreateViewport)(IDirect3D *self, void **lplpD3DViewport, IUnknown *pUnkOuter);
    HRESULT(WINAPI *FindDevice)(IDirect3D *self, void *lpD3DFDS, void *lpD3DFDR);
} IDirect3DVtbl;

struct IDirect3D
{
    const IDirect3DVtbl *lpVtbl;
};

_Static_assert(sizeof(DDPIXELFORMAT) == 32, "DDPIXELFORMAT is DirectX's 32 bytes");
_Static_assert(sizeof(DDSURFACEDESC) == 108, "DDSURFACEDESC is DirectX's 108 bytes");
_Static_assert(sizeof(DDBLTFX) == 100, "DDBLTFX is DirectX's 100 bytes");
_Static_assert(sizeof(DDCAPS) == 0x16C, "DDCAPS runs to DirectX 5's dwNLVBRops");
_Static_assert(sizeof(IDirectDrawVtbl) == 23 * 4, "IDirectDraw has 23 methods");
_Static_assert(sizeof(IDirectDraw2Vtbl) == 24 * 4, "IDirectDraw2 has 24 methods");
_Static_assert(sizeof(IDirect3DVtbl) == 9 * 4, "IDirect3D has 9 methods");
_Static_assert(sizeof(IDirectDrawSurfaceVtbl) == 36 * 4, "IDirectDrawSurface has 36 methods");
_Static_assert(sizeof(IDirectDrawSurface2Vtbl) == 39 * 4, "IDirectDrawSurface2 has 39 methods");
_Static_assert(sizeof(IDirectDrawSurface3Vtbl) == 40 * 4, "IDirectDrawSurface3 has 40 methods");

#endif /* _DDRAW_H_ */
