/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stddef.h>

#include "change_watch.h"

/* FILE_NOTIFY_CHANGE_FILE_NAME, DIR_NAME, ATTRIBUTES, SIZE, LAST_WRITE. */
#define NAME 0x01U
#define FOLDER 0x02U
#define WRITE 0x10U

/* Q98WAIT's subtree phase: the work folder with and without its subtree, and SUB's own. */
static void test_subtree(void)
{
    const char *work = "C:\\W95T\\TMP\\Q98W";
    const char *sub = "C:\\W95T\\TMP\\Q98W\\SUB";

    host_expect("a file made here reaches the folder's watch",
                change_watch_hits(work, 0x1F, false, work, NULL, NAME));
    host_expect("one made below does not, without the subtree",
                !change_watch_hits(work, 0x1F, false, sub, NULL, NAME));
    host_expect("with it, it does", change_watch_hits(work, 0x1F, true, sub, NULL, NAME));
    host_expect("two folders down too",
                change_watch_hits(work, 0x1F, true, "C:\\W95T\\TMP\\Q98W\\SUB\\D2", NULL, NAME));
    host_expect("a sibling whose name starts alike is not below it",
                !change_watch_hits(work, 0x1F, true, "C:\\W95T\\TMP\\Q98WX", NULL, NAME));
    host_expect("the folder above is not below it",
                !change_watch_hits(sub, 0x1F, true, work, NULL, NAME));
    host_expect("SUB renamed reaches SUB's own watch",
                change_watch_hits(sub, 0x1F, false, work, sub, FOLDER));
    host_expect("and the folder's, as a change in it",
                change_watch_hits(work, FOLDER, false, work, sub, FOLDER));
}

static void test_filters(void)
{
    const char *work = "C:\\W95T\\TMP\\Q98W";

    host_expect("a write does not reach a names watch",
                !change_watch_hits(work, NAME, false, work, NULL, WRITE));
    host_expect("a folder made does not reach a file names watch",
                !change_watch_hits(work, NAME, false, work, NULL, FOLDER));
    host_expect("a write and a size reach a write watch",
                change_watch_hits(work, WRITE, false, work, NULL, WRITE | 0x08U));
    host_expect("its own folder renamed reaches nothing its filter leaves out",
                !change_watch_hits(work, WRITE, false, "C:\\W95T\\TMP", work, FOLDER | NAME));
}

static void test_roots(void)
{
    host_expect("a root watch sees the root",
                change_watch_hits("D:\\", NAME, false, "D:\\", NULL, NAME));
    host_expect("not a folder in it, without the subtree",
                !change_watch_hits("D:\\", NAME, false, "D:\\Q98W", NULL, NAME));
    host_expect("with it, anything on the drive",
                change_watch_hits("D:\\", NAME, true, "D:\\Q98W", NULL, NAME));
    host_expect("but nothing on another drive",
                !change_watch_hits("D:\\", NAME, true, "C:\\Q98W", NULL, NAME));
}

static void test_folder_of(void)
{
    char out[64];

    host_expect("a name in a folder", change_watch_folder_of("C:\\A\\NAME", out));
    host_expect_string("is in the folder", out, "C:\\A");
    host_expect("a name at the root", change_watch_folder_of("C:\\NAME", out));
    host_expect_string("is in the root, with its backslash", out, "C:\\");
    host_expect("a root is in nothing", !change_watch_folder_of("C:\\", out));
}

void test_change_watch(void)
{
    test_subtree();
    test_filters();
    test_roots();
    test_folder_of();
}
