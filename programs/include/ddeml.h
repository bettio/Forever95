/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The DDE management library's calls, which are USER32's. Its handles are
 * plain numbers here.
 */
#ifndef FOREVER95_PROGRAMS_DDEML_H
#define FOREVER95_PROGRAMS_DDEML_H

#include "win32.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef DWORD HSZ;
typedef DWORD HCONV;
typedef DWORD HCONVLIST;
typedef DWORD HDDEDATA;

typedef struct
{
    UINT cb;
    UINT wFlags;
    UINT wCountryID;
    int iCodePage;
    DWORD dwLangID;
    DWORD dwSecurity;
    /* Windows NT's quality of service. */
    DWORD qos[3];
} CONVCONTEXT;

typedef struct
{
    DWORD cb;
    DWORD hUser;
    HCONV hConvPartner;
    HSZ hszSvcPartner;
    HSZ hszServiceReq;
    HSZ hszTopic;
    HSZ hszItem;
    UINT wFmt;
    UINT wType;
    UINT wStatus;
    UINT wConvst;
    UINT wLastError;
    HCONVLIST hConvList;
    CONVCONTEXT ConvCtxt;
    HWND hwnd;
    HWND hwndPartner;
} CONVINFO;

typedef HDDEDATA(WINAPI *PFNCALLBACK)(UINT uType, UINT uFmt, HCONV hconv, HSZ hsz1, HSZ hsz2,
                                      HDDEDATA hdata, DWORD dwData1, DWORD dwData2);

#define CP_WINANSI 1004

#define XCLASS_MASK 0xFC00U
#define XCLASS_DATA 0x2000U
#define XTYP_CONNECT 0x1062U
#define XTYP_WILDCONNECT 0x20E2U

#define HDATA_APPOWNED 1U

#define DMLERR_NO_ERROR 0U
#define DMLERR_INVALIDPARAMETER 0x4006U
#define DMLERR_SYS_ERROR 0x400FU

__declspec(dllimport) UINT WINAPI DdeInitializeA(DWORD *pidInst, PFNCALLBACK pfnCallback,
                                                 DWORD afCmd, DWORD ulRes);
__declspec(dllimport) BOOL WINAPI DdeUninitialize(DWORD idInst);
__declspec(dllimport) UINT WINAPI DdeGetLastError(DWORD idInst);
__declspec(dllimport) HSZ WINAPI DdeCreateStringHandleA(DWORD idInst, const char *psz,
                                                        int iCodePage);
__declspec(dllimport) BOOL WINAPI DdeFreeStringHandle(DWORD idInst, HSZ hsz);
__declspec(dllimport) DWORD WINAPI DdeQueryStringA(DWORD idInst, HSZ hsz, char *psz, DWORD cchMax,
                                                   int iCodePage);
__declspec(dllimport) int WINAPI DdeCmpStringHandles(HSZ hsz1, HSZ hsz2);
__declspec(dllimport) HDDEDATA WINAPI DdeNameService(DWORD idInst, HSZ hsz1, HSZ hsz2, UINT afCmd);
__declspec(dllimport) HCONV WINAPI DdeConnect(DWORD idInst, HSZ hszService, HSZ hszTopic,
                                              CONVCONTEXT *pCC);
__declspec(dllimport) BOOL WINAPI DdeDisconnect(HCONV hConv);
__declspec(dllimport) UINT WINAPI DdeQueryConvInfo(HCONV hConv, DWORD idTransaction,
                                                   CONVINFO *pConvInfo);
__declspec(dllimport) BOOL WINAPI DdeSetUserHandle(HCONV hConv, DWORD id, DWORD hUser);
__declspec(dllimport) HDDEDATA WINAPI DdeClientTransaction(const void *pData, DWORD cbData,
                                                           HCONV hConv, HSZ hszItem, UINT wFmt,
                                                           UINT wType, DWORD dwTimeout,
                                                           DWORD *pdwResult);
__declspec(dllimport) BOOL WINAPI DdeAbandonTransaction(DWORD idInst, HCONV hConv,
                                                        DWORD idTransaction);
__declspec(dllimport) BOOL WINAPI DdePostAdvise(DWORD idInst, HSZ hszTopic, HSZ hszItem);
__declspec(dllimport) HDDEDATA WINAPI DdeCreateDataHandle(DWORD idInst, const void *pSrc, DWORD cb,
                                                          DWORD cbOff, HSZ hszItem, UINT wFmt,
                                                          UINT afCmd);
__declspec(dllimport) DWORD WINAPI DdeGetData(HDDEDATA hData, void *pDst, DWORD cbMax, DWORD cbOff);
__declspec(dllimport) BOOL WINAPI DdeFreeDataHandle(HDDEDATA hData);

#ifdef __cplusplus
}
#endif

#endif /* FOREVER95_PROGRAMS_DDEML_H */
