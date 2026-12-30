/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELL's own registry calls, as programs for Windows 3.1 know them, on the
 * root such programs have, and what each says when it cannot; and icons taken
 * out of files: this program's (shreg.rc), a text's and one that is not there.
 */
#include "kit.h"

#include <shellapi.h>

const char w16_name[] = "W16SHREG";

static char text[80];

static void error(const char *key, LONG code)
{
    w16_dec(key, code);
}

static void keys(void)
{
    HKEY key = NULL;
    HKEY inner = NULL;
    LONG size;

    w16_line("open");
    error("missing", RegOpenKey(HKEY_CLASSES_ROOT, "W16SHREG", &key));
    w16_dec("key", key != NULL);
    error("create", RegCreateKey(HKEY_CLASSES_ROOT, "W16SHREG", &key));
    w16_dec("made", key != NULL);
    error("inner", RegCreateKey(key, "shell\\open", &inner));
    error("bad", RegOpenKey((HKEY) 0x12345678L, "x", &inner));
    w16_flush();

    w16_line("set");
    error("value", RegSetValue(HKEY_CLASSES_ROOT, "W16SHREG", REG_SZ, "A document", 10L));
    error("below", RegSetValue(key, "shell\\open\\command", REG_SZ, "w16.exe %1", 0L));
    error("other", RegSetValue(key, "zero", REG_SZ, "", 0L));
    w16_flush();

    size = sizeof(text);
    w16_line("query");
    error("value", RegQueryValue(HKEY_CLASSES_ROOT, "W16SHREG", text, &size));
    w16_dec("size", size);
    w16_text("text", text);
    size = sizeof(text);
    error("own", RegQueryValue(key, NULL, text, &size));
    w16_dec("size", size);
    size = sizeof(text);
    error("below", RegQueryValue(key, "shell\\open\\command", text, &size));
    w16_dec("size", size);
    w16_text("text", text);
    w16_flush();

    w16_line("query2");
    size = 4;
    lstrcpy(text, "before");
    error("short", RegQueryValue(HKEY_CLASSES_ROOT, "W16SHREG", text, &size));
    w16_dec("size", size);
    w16_text("text", text);
    size = sizeof(text);
    error("missing", RegQueryValue(key, "nothing", text, &size));
    size = sizeof(text);
    lstrcpy(text, "before");
    error("none", RegQueryValue(key, "shell", text, &size));
    w16_dec("size", size);
    w16_text("text", text);
    w16_flush();

    w16_line("enum");
    error("first", RegEnumKey(key, 0L, text, sizeof(text)));
    w16_text("name", text);
    error("second", RegEnumKey(key, 1L, text, sizeof(text)));
    w16_text("name", text);
    error("end", RegEnumKey(key, 2L, text, sizeof(text)));
    error("short", RegEnumKey(key, 0L, text, 3L));
    w16_flush();

    w16_line("gone");
    error("close", RegCloseKey(key));
    error("again", RegCloseKey(key));
    error("root", RegCloseKey(HKEY_CLASSES_ROOT));
    error("delete", RegDeleteKey(HKEY_CLASSES_ROOT, "W16SHREG"));
    error("twice", RegDeleteKey(HKEY_CLASSES_ROOT, "W16SHREG"));
    error("open", RegOpenKey(HKEY_CLASSES_ROOT, "W16SHREG\\shell", &key));
    w16_flush();
}

static void icons(HINSTANCE instance)
{
    HDC screen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 40, 40);
    HBITMAP was = SelectObject(hdc, bitmap);
    HICON own = LoadIcon(instance, MAKEINTRESOURCE(1));
    HICON icon;
    OFSTRUCT of;
    HFILE file = OpenFile("C:\\W16SHREG.TXT", &of, OF_CREATE);
    COLORREF expected;

    _lwrite(file, "only text", 9);
    _lclose(file);
    GetModuleFileName(instance, text, sizeof(text));
    icon = ExtractIcon(instance, text, 0);
    w16_line("icons");
    w16_dec("count", (WORD) ExtractIcon(instance, text, (UINT) -1));
    w16_dec("first", (WORD) icon > 1);
    PatBlt(hdc, 0, 0, 40, 40, WHITENESS);
    DrawIcon(hdc, 0, 0, own);
    expected = GetPixel(hdc, 16, 16);
    PatBlt(hdc, 0, 0, 40, 40, WHITENESS);
    w16_dec("drawn", DrawIcon(hdc, 0, 0, icon));
    w16_dec("same", GetPixel(hdc, 16, 16) == expected);
    w16_dec("gone", DestroyIcon(icon));
    w16_dec("past", (WORD) ExtractIcon(instance, text, 9));
    w16_dec("text", (WORD) ExtractIcon(instance, "C:\\W16SHREG.TXT", 0));
    w16_dec("text_count", (WORD) ExtractIcon(instance, "C:\\W16SHREG.TXT", (UINT) -1));
    w16_dec("none", (WORD) ExtractIcon(instance, "C:\\NONE.EXE", 0));
    w16_flush();
    OpenFile("C:\\W16SHREG.TXT", &of, OF_DELETE);
    SelectObject(hdc, was);
    DeleteObject(bitmap);
    DeleteDC(hdc);
    ReleaseDC(NULL, screen);
}

int w16_main(void)
{
    keys();
    icons((HINSTANCE) w16_init[5]);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 29;
}
