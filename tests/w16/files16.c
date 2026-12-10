/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KERNEL's files, directories and profiles (W1: Q101FILE): OpenFile's
 * searches, opens, parse, create and delete with what its OFSTRUCT reports,
 * the _l and _h calls on one file, the drives' kinds, Windows' directories,
 * WIN.INI's and a private profile's strings, numbers and keys. Handles and
 * the files' dates are ours, so they are shown by what they are.
 */
#include "kit.h"

const char w16_name[] = "W16FILE";

static void of(const char *tag, LPCSTR path, UINT mode)
{
    OFSTRUCT o;
    HFILE h;
    unsigned at;

    for (at = 0; at < sizeof(o); at++) {
        ((BYTE *) &o)[at] = 0;
    }
    h = OpenFile(path, &o, mode);
    w16_line("openfile");
    w16_text("case", tag);
    w16_hex("mode", mode, 4);
    w16_dec("h_ok", h != HFILE_ERROR);
    w16_dec("cbytes", o.cBytes);
    w16_dec("fixed", o.fFixedDisk);
    w16_dec("err", o.nErrCode);
    w16_dec("res_set", (o.reserved[0] | o.reserved[1] | o.reserved[2] | o.reserved[3]) != 0);
    w16_text("path", (LPCSTR) o.szPathName);
    w16_flush();
    if (h != HFILE_ERROR && !(mode & (OF_EXIST | OF_PARSE | OF_DELETE))) {
        _lclose(h);
    }
}

int w16_main(void)
{
    static char buf[200];
    static char name[140];
    HFILE h;
    LONG pos;
    UINT n;
    int d;
    int closed;

    of("exist_read", "C:\\W16\\DATA\\EXIST.TXT", OF_READ);
    of("missing_read", "C:\\W16\\DATA\\MISSING.TXT", OF_READ);
    of("bare_exist", "EXIST.TXT", OF_EXIST);
    of("system_exist", "W16HOST.EXE", OF_EXIST);
    of("parse", "c:\\w16\\data\\..\\data\\exist.txt", OF_PARSE);
    of("create", "C:\\W16\\OUT\\OFNEW.TXT", OF_CREATE | OF_WRITE);
    of("delete", "C:\\W16\\OUT\\OFNEW.TXT", OF_DELETE);
    of("delete_again", "C:\\W16\\OUT\\OFNEW.TXT", OF_DELETE);
    of("badpath", "Q:\\NO\\SUCH\\FILE.TXT", OF_READ);

    h = _lcreat("C:\\W16\\OUT\\LC.TXT", 0);
    n = _lwrite(h, "0123456789", 10);
    pos = _llseek(h, 0, 1);
    w16_line("lcreat");
    w16_dec("h_ok", h != HFILE_ERROR);
    w16_dec("wrote", n);
    w16_dec("pos", pos);
    w16_flush();
    pos = _llseek(h, 2, 0);
    n = _lread(h, buf, 5);
    buf[n < 6 ? n : 5] = '\0';
    w16_line("lread_after_lcreat");
    w16_dec("pos", pos);
    w16_dec("read", n);
    w16_text("text", buf);
    w16_flush();
    closed = _lclose(h);
    w16_line("lclose");
    w16_dec("answer", closed);
    w16_flush();
    h = _lopen("C:\\W16\\OUT\\LC.TXT", OF_READ);
    n = _lread(h, buf, 4);
    buf[n < 5 ? n : 4] = '\0';
    w16_line("lopen");
    w16_dec("h_ok", h != HFILE_ERROR);
    w16_dec("read", n);
    w16_text("text", buf);
    w16_flush();
    pos = (LONG) _hread(h, buf, 3);
    w16_line("hread");
    w16_dec("answer", pos);
    w16_dec("end", _llseek(h, 0, 2));
    w16_flush();
    _lclose(h);
    w16_line("lopen_missing");
    w16_dec("answer", _lopen("C:\\W16\\OUT\\NONE.TXT", OF_READ));
    w16_flush();

    for (d = 0; d < 26; d++) {
        UINT t = GetDriveType(d);

        if (t != 0) {
            name[0] = (char) ('A' + d);
            name[1] = '\0';
            w16_line("drivetype");
            w16_text("drive", name);
            w16_dec("type", t);
            w16_flush();
        }
    }
    n = GetWindowsDirectory(name, sizeof(name));
    w16_line("windowsdir");
    w16_dec("len", n);
    w16_text("path", name);
    w16_flush();
    n = GetSystemDirectory(name, sizeof(name));
    w16_line("systemdir");
    w16_dec("len", n);
    w16_text("path", name);
    w16_flush();
    n = GetProfileString("windows", "device", "(none)", buf, sizeof(buf));
    w16_line("profile");
    w16_dec("len", n);
    w16_text("windows.device", buf);
    w16_flush();
    n = GetPrivateProfileString("s1", "k1", "def", buf, sizeof(buf), "C:\\W16\\DATA\\T.INI");
    w16_line("private");
    w16_dec("len", n);
    w16_text("s1.k1", buf);
    w16_flush();
    n = GetPrivateProfileString("s1", "nokey", "def", buf, sizeof(buf), "C:\\W16\\DATA\\T.INI");
    w16_line("private");
    w16_dec("len", n);
    w16_text("s1.nokey", buf);
    w16_flush();
    w16_line("private_int");
    w16_dec("s1.n1", GetPrivateProfileInt("s1", "n1", 7, "C:\\W16\\DATA\\T.INI"));
    w16_dec("s1.none", GetPrivateProfileInt("s1", "none", 7, "C:\\W16\\DATA\\T.INI"));
    w16_flush();
    w16_line("private_write");
    w16_dec("answer", WritePrivateProfileString("s2", "k2", "v2", "C:\\W16\\OUT\\T2.INI"));
    w16_flush();
    n = GetPrivateProfileString("s2", "k2", "def", buf, sizeof(buf), "C:\\W16\\OUT\\T2.INI");
    w16_line("private");
    w16_dec("len", n);
    w16_text("s2.k2", buf);
    w16_flush();
    n = GetPrivateProfileString("s1", NULL, "", buf, sizeof(buf), "C:\\W16\\DATA\\T.INI");
    for (d = 0; d < (int) n; d++) {
        if (buf[d] == '\0') {
            buf[d] = ',';
        }
    }
    w16_line("keys");
    w16_dec("len", n);
    w16_text("names", buf);
    w16_flush();
    return 24;
}
