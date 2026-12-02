/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Our OLEDLG.DLL (ADR-251): its exports at Windows 95's ordinals, as MFC's
 * dialog layer imports them, and its boxes, none built, answering as if
 * cancelled, each saying so once. It reports through its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) void *__stdcall GetProcAddress(void *hModule, const char *lpProcName);
__declspec(dllimport) unsigned int __stdcall OleUIBusyA(void *lpOBZ);
__declspec(dllimport) int __stdcall OleUIAddVerbMenuA(void *lpOleObj, const char *lpszShortType,
                                                      void *hMenu, unsigned int uPos,
                                                      unsigned int uIDVerbMin,
                                                      unsigned int uIDVerbMax, int bAddConvert,
                                                      unsigned int idConvert, void **lphMenu);
__declspec(dllimport) int __cdecl OleUIPromptUserA(int nTemplate, void *hwndParent, ...);

#define OLEUI_CANCEL 2U
#define IDCANCEL 2

static const struct
{
    unsigned int ordinal;
    const char *name;
} ordinals[] = {
    {1, "OleUIAddVerbMenuA"}, {2, "OleUICanConvertOrActivateAs"}, {3, "OleUIInsertObjectA"},
    {4, "OleUIPasteSpecialA"}, {5, "OleUIEditLinksA"}, {6, "OleUIChangeIconA"},
    {7, "OleUIConvertA"},      {8, "OleUIBusyA"},     {9, "OleUIUpdateLinksA"},
    {10, "OleUIPromptUserA"},  {11, "OleUIObjectPropertiesA"}, {12, "OleUIChangeSourceA"},
};

static unsigned long checks;

void mainCRTStartup(void)
{
    void *oledlg = GetModuleHandleA("OLEDLG.DLL");
    unsigned long busy[8] = {sizeof(busy)};
    void *menu = (void *) 1;
    int every = oledlg != 0;

    for (unsigned int index = 0; index < sizeof(ordinals) / sizeof(ordinals[0]); index++) {
        void *by_number = GetProcAddress(oledlg, (const char *) (unsigned long) ordinals[index].ordinal);

        every = every && by_number != 0 && by_number == GetProcAddress(oledlg, ordinals[index].name);
    }
    if (every) {
        checks |= APP_OLE_DIALOGS_ORDINALS;
    }

    if (OleUIBusyA(busy) == OLEUI_CANCEL && OleUIBusyA(busy) == OLEUI_CANCEL &&
        !OleUIAddVerbMenuA(0, 0, 0, 0, 0, 0, 0, 0, &menu) &&
        OleUIPromptUserA(0, 0, "one", "two") == IDCANCEL) {
        checks |= APP_OLE_DIALOGS_CANCELLED;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
