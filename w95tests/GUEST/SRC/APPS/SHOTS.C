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
 * SHOTS: Windows 95's own programs put in fixed states and photographed
 * (PROBESH), the reference the same states on this project's system are held
 * to pixel for pixel.
 *
 *   /calc     (trace SHOTSC): the Calculator at 40,40: fresh, 12+30=, its
 *             three menus open, the scientific view, the Statistics box, the
 *             system menu, the About box, a button's "What's This?", and an
 *             inactive caption; it is left in the view it was found in;
 *   /notepad  (SHOTSN): Notepad at 40,40 520x360: empty, with typed lines,
 *             all selected, its four menus open, the Find box, word wrap, the
 *             edit's context menu, the system menu, the save prompt, the
 *             About box, maximized;
 *   /extra    (SHOTSX): the Task Manager, CD Player, Volume Control and the
 *             Registry Editor, whatever windows each shows first;
 *   /calc2    (SHOTSC2): the Calculator's scientific view in hexadecimal and
 *             binary, with Inv and Hyp checked, and after a division by zero;
 *   /notepad2 (SHOTSN2): Notepad scrolled half way through a long text, the
 *             "Cannot find" box over the Find box, the Edit menu with a
 *             selection, a long line without and with word wrap;
 *   /freecell (SHOTSF), /winmine (SHOTSM), /sol (SHOTSL): Windows NT 4.0's
 *             FreeCell (game #1 dealt, a card moved, its dialogs), Minesweeper
 *             (its menu, dialogs, a click, the intermediate board) and
 *             Solitaire (a card drawn, a card dragged, its dialogs), run from
 *             C:\W95T\NT4 when the files were copied there (SYNCIN.SH's second
 *             argument); without them the mode says "absent" and passes;
 *   /regedit  (SHOTSR): the Registry Editor at 40,40 560x380: fresh, My
 *             Computer and HKEY_CURRENT_USER expanded, a key of its own
 *             (HKCU\W95TREG, made before and removed after) selected by
 *             typing with its values listed, the list in focus, both context
 *             menus, the String, DWORD and Binary editors, a key's name being
 *             edited; every editor and menu is left with Esc;
 *   /regedit2 (SHOTSR2): its Find box, its four menus, Edit's New submenu and
 *             its About box;
 *   /taskman  (SHOTST): the Task Manager at 40,40: fresh, its three menus,
 *             its system menu, its Run Application box (closed by its title),
 *             its small icons and back. Nothing of the Windows menu or of
 *             Shutdown is ever chosen.
 * The Registry Editor and the Task Manager write their settings when they
 * end (Applets\Regedit, Taskman): those keys are read first and put back as
 * they were found, the Task Manager's printed before and after.
 * The second modes are their own entries because the first ones already use
 * most of the 42 s, and their shots C01-C11 and N01-N14 keep their meaning.
 * A script runs one entry a tick of 500 ms. Keys go out only while the
 * program being driven is in front ("fgmiss" otherwise), clicks only on its
 * windows ("inmiss"). The caret blinks every 10 s while a mode runs, so that
 * shots catch it shown, and is put back at the end. At 42 s whatever is left
 * of the script is skipped and the program is closed, so the runner's 60 s
 * are never reached and nothing is left running.
 */

#include "PROBEPX.H"
#include "PROBESH.H"
#include "W95X.H"

#define SHOTS_TIMER 1
#define SHOTS_TICK_MS 500
#define SHOTS_DEADLINE_MS 42000

typedef enum ShotsAct
{
    ShotsLaunch,
    ShotsPlace,
    ShotsSize,
    ShotsStandard,
    ShotsWait,
    ShotsShot,
    ShotsType,
    ShotsKey,
    ShotsChord,
    ShotsRightClick,
    ShotsCloseTitle,
    ShotsOwnFront,
    ShotsFront,
    ShotsClick,
    ShotsPress,
    ShotsMove,
    ShotsRelease,
    ShotsPark,
    ShotsClose,
    ShotsWaitExit,
    ShotsKeySave,
    ShotsKeyRestore,
    ShotsFixture,
    ShotsFixtureDrop,
    ShotsEnd
} ShotsAct;

typedef struct ShotsEntry
{
    ShotsAct act;
    const char *text;
    const char *extra;
    int a;
    int b;
} ShotsEntry;

static const ShotsEntry shots_calc[] = {
    {ShotsLaunch, "C:\\WINDOWS\\CALC.EXE", "SciCalc", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsStandard, NULL, NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "C01", "fresh", 0, 0},
    {ShotsType, "12+30=", NULL, 0, 0},
    {ShotsShot, "C02", "sum", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsShot, "C03", "edit_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsShot, "C04", "view_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'H'},
    {ShotsShot, "C05", "help_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsKey, NULL, NULL, 'S', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "C06", "scientific", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'S'},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "C07", "statistics", 0, 0},
    {ShotsCloseTitle, "Statistics Box", NULL, 0, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, VK_SPACE},
    {ShotsShot, "C08", "system_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'H'},
    {ShotsKey, NULL, NULL, 'A', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "C09", "about", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsRightClick, NULL, NULL, 459, 101},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "C10", "whats_this", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsOwnFront, NULL, NULL, 0, 0},
    {ShotsShot, "C11", "inactive", 0, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsStandard, NULL, NULL, 1, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_notepad[] = {
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 520, 360},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "N01", "fresh", 0, 0},
    {ShotsType, "Hello from Windows 95\r", NULL, 0, 0},
    {ShotsType, "The quick brown fox jumps over the lazy dog, again and again.\r", NULL, 0, 0},
    {ShotsType, "one\rtwo\rthree\rfour\rfive\rsix\rseven\reight\rnine\rten\r", NULL, 0, 0},
    {ShotsType, "eleven\rtwelve\rthirteen\rfourteen\rfifteen\rsixteen\rthe end", NULL, 0, 0},
    {ShotsShot, "N02", "typed", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsKey, NULL, NULL, 'A', 1},
    {ShotsShot, "N03", "select_all", 0, 0},
    {ShotsKey, NULL, NULL, VK_END, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsShot, "N04", "file_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsShot, "N05", "edit_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'S'},
    {ShotsShot, "N06", "search_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'H'},
    {ShotsShot, "N07", "help_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'S'},
    {ShotsKey, NULL, NULL, 'F', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "N08", "find", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsKey, NULL, NULL, 'W', 1},
    {ShotsShot, "N09", "word_wrap", 0, 0},
    {ShotsRightClick, NULL, "Edit", 0, 0},
    {ShotsShot, "N10", "context_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_MENU, VK_SPACE},
    {ShotsShot, "N11", "system_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "N12", "save_prompt", 0, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'H'},
    {ShotsKey, NULL, NULL, 'A', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "N13", "about", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsChord, NULL, NULL, VK_MENU, VK_SPACE},
    {ShotsKey, NULL, NULL, 'X', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "N14", "maximized", 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_extra[] = {
    {ShotsLaunch, "C:\\WINDOWS\\TASKMAN.EXE", NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "X01", "taskman", 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\CDPLAYER.EXE", NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "X02", "cdplayer", 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\SNDVOL32.EXE", NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "X03", "sndvol32", 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\REGEDIT.EXE", NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "X04", "regedit", 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_calc2[] = {
    {ShotsLaunch, "C:\\WINDOWS\\CALC.EXE", "SciCalc", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsStandard, NULL, NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsKey, NULL, NULL, 'S', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsKey, NULL, NULL, VK_F6, 1},
    {ShotsType, "255", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_F5, 1},
    {ShotsShot, "C12", "hex", 0, 0},
    {ShotsKey, NULL, NULL, VK_F8, 1},
    {ShotsShot, "C13", "bin", 0, 0},
    {ShotsKey, NULL, NULL, VK_F6, 1},
    {ShotsType, "ih", NULL, 0, 0},
    {ShotsShot, "C14", "inv_hyp", 0, 0},
    {ShotsType, "ih", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsType, "1/0=", NULL, 0, 0},
    {ShotsShot, "C15", "div_zero", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsStandard, NULL, NULL, 1, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_notepad2[] = {
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 520, 360},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsType, "Line 01 of a text long enough to scroll\rLine 02 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 03 of a text long enough to scroll\rLine 04 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 05 of a text long enough to scroll\rLine 06 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 07 of a text long enough to scroll\rLine 08 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 09 of a text long enough to scroll\rLine 10 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 11 of a text long enough to scroll\rLine 12 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 13 of a text long enough to scroll\rLine 14 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 15 of a text long enough to scroll\rLine 16 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 17 of a text long enough to scroll\rLine 18 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 19 of a text long enough to scroll\rLine 20 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 21 of a text long enough to scroll\rLine 22 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 23 of a text long enough to scroll\rLine 24 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 25 of a text long enough to scroll\rLine 26 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 27 of a text long enough to scroll\rLine 28 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 29 of a text long enough to scroll\rLine 30 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 31 of a text long enough to scroll\rLine 32 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 33 of a text long enough to scroll\rLine 34 of a text long enough to scroll\r", NULL, 0, 0},
    {ShotsType, "Line 35 of a text long enough to scroll\rLine 36 of a text long enough to scroll", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_HOME},
    {ShotsKey, NULL, NULL, VK_NEXT, 1},
    {ShotsShot, "N15", "scrolled", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'S'},
    {ShotsKey, NULL, NULL, 'F', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsType, "zzz\r", NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "N16", "cannot_find", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "N17", "find_text", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_HOME},
    {ShotsChord, NULL, NULL, VK_SHIFT, VK_END},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsShot, "N18", "edit_menu_sel", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_END},
    {ShotsType, "\rA single line much longer than the window is wide, typed so that the horizontal ", NULL, 0, 0},
    {ShotsType, "scroll bar has somewhere to go, and its thumb moves along the track to the right.", NULL, 0, 0},
    {ShotsShot, "N19", "long_line", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsKey, NULL, NULL, 'W', 1},
    {ShotsShot, "N20", "wrapped_long", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * Points are in the game window's client area. A FreeCell column click takes
 * its bottom card whatever card is under the pointer, and the first free cell
 * is the top left card place.
 */
static const ShotsEntry shots_freecell[] = {
    {ShotsLaunch, "C:\\W95T\\NT4\\FREECELL.EXE", NULL, 1, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "F01", "fresh", 0, 0},
    {ShotsKey, NULL, NULL, VK_F3, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "F02", "select_game", 0, 0},
    {ShotsType, "1\r", NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "F03", "game_1", 0, 0},
    {ShotsClick, NULL, NULL, 40, 160},
    {ShotsShot, "F04", "selected", 0, 0},
    {ShotsClick, NULL, NULL, 40, 40},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "F05", "moved", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'G'},
    {ShotsShot, "F06", "game_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsKey, NULL, NULL, VK_F4, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "F07", "statistics", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    /* The statistics box gone, then the menu up, before its item: run 5 caught the menu. */
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'G'},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "F08", "options", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "F09", "resign", 0, 0},
    {ShotsKey, NULL, NULL, 'Y', 1},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* The beginner board's cells are 16 pixels from 12,55; 84,127 is the middle one. */
static const ShotsEntry shots_winmine[] = {
    {ShotsLaunch, "C:\\W95T\\NT4\\WINMINE.EXE", NULL, 1, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "M01", "fresh", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'G'},
    {ShotsShot, "M02", "game_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'H'},
    {ShotsShot, "M03", "help_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'G'},
    {ShotsKey, NULL, NULL, 'C', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "M04", "custom", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'G'},
    {ShotsKey, NULL, NULL, 'T', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "M05", "best_times", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPress, NULL, NULL, 84, 127},
    {ShotsPark, NULL, NULL, 0, 0},
    {ShotsShot, "M06", "pressed", 0, 0},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "M07", "clicked", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'G'},
    {ShotsKey, NULL, NULL, 'I', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "M08", "intermediate", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'G'},
    {ShotsKey, NULL, NULL, 'B', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* The deck is the top left card place, the waste pile the one right of it. */
static const ShotsEntry shots_sol[] = {
    {ShotsLaunch, "C:\\W95T\\NT4\\SOL.EXE", NULL, 1, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "L01", "fresh", 0, 0},
    {ShotsClick, NULL, NULL, 40, 50},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "L02", "drawn", 0, 0},
    {ShotsPress, NULL, NULL, 125, 50},
    {ShotsMove, NULL, NULL, 200, 150},
    {ShotsMove, NULL, NULL, 300, 250},
    {ShotsShot, "L03", "dragging", 0, 0},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "L04", "dropped", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'G'},
    {ShotsShot, "L05", "game_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'G'},
    {ShotsKey, NULL, NULL, 'C', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "L06", "deck", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'G'},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "L07", "options", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_regedit[] = {
    {ShotsKeySave, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsFixture, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\REGEDIT.EXE", "RegEdit_RegEdit", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R01", "fresh", 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R02", "my_computer", 0, 0},
    {ShotsKey, NULL, NULL, VK_DOWN, 2},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R03", "hkcu", 0, 0},
    {ShotsType, "W95TREG", NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R04", "fixture", 0, 0},
    {ShotsKey, NULL, NULL, VK_TAB, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R05", "list_focus", 0, 0},
    {ShotsChord, NULL, NULL, VK_SHIFT, VK_F10},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R06", "list_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsKey, NULL, NULL, VK_TAB, 1},
    {ShotsChord, NULL, NULL, VK_SHIFT, VK_F10},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R07", "tree_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsKey, NULL, NULL, VK_TAB, 1},
    {ShotsType, "S", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R08", "edit_string", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsType, "D", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R09", "edit_dword", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsType, "B", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R10", "edit_binary", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsKey, NULL, NULL, VK_TAB, 1},
    {ShotsKey, NULL, NULL, VK_F2, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R11", "label_edit", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsKeyRestore, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_regedit2[] = {
    {ShotsKeySave, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\REGEDIT.EXE", "RegEdit_RegEdit", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsKey, NULL, NULL, VK_DOWN, 2},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'F'},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R12", "find", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsShot, "R13", "registry_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsShot, "R14", "edit_menu", 0, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R15", "edit_new", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 3},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsShot, "R16", "view_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'H'},
    {ShotsShot, "R17", "help_menu", 0, 0},
    {ShotsKey, NULL, NULL, 'A', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R18", "about", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsKeyRestore, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_taskman[] = {
    {ShotsKeySave, "Software\\Microsoft\\Windows\\CurrentVersion\\Taskman", NULL, 1, 0},
    {ShotsLaunch, "C:\\WINDOWS\\TASKMAN.EXE", "MSTaskSwWClass", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "T01", "fresh", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsShot, "T02", "file_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'W'},
    {ShotsShot, "T03", "windows_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsShot, "T04", "options_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, VK_SPACE},
    {ShotsShot, "T05", "system_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'R', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "T06", "run", 0, 0},
    {ShotsCloseTitle, "Run Application", NULL, 0, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsKey, NULL, NULL, 'S', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "T07", "small_icons", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsKey, NULL, NULL, 'S', 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "T08", "large_icons", 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsKeyRestore, "Software\\Microsoft\\Windows\\CurrentVersion\\Taskman", NULL, 1, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry *shots_script;
static DWORD shots_entry;
static DWORD shots_repeat;
static HWND shots_timer_window;
static HWND shots_own;
static PROCESS_INFORMATION shots_process;
static HWND shots_subject;
static DWORD shots_pid;
static DWORD shots_started;
static DWORD shots_wait_ticks;
static UINT shots_blink;
static int shots_scientific;
static HWND shots_found;
static const char *shots_find_text;
static const char *shots_find_class;

/* ---- the program being driven ------------------------------------------------- */

static BOOL CALLBACK shots_find_top(HWND window, LPARAM lparam)
{
    DWORD pid = 0;
    char name[32];

    (void) lparam;
    GetWindowThreadProcessId(window, &pid);
    if (pid != shots_pid || !IsWindowVisible(window)) {
        return TRUE;
    }
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (shots_find_class == NULL || lstrcmpA(name, shots_find_class) == 0) {
        shots_found = window;
        return FALSE;
    }
    return TRUE;
}

static HWND shots_top_of_subject(const char *class_name)
{
    shots_found = NULL;
    shots_find_class = class_name;
    EnumWindows(shots_find_top, 0);
    return shots_found;
}

static BOOL CALLBACK shots_find_child(HWND window, LPARAM lparam)
{
    char text[32];
    char name[32];

    (void) lparam;
    text[0] = '\0';
    name[0] = '\0';
    GetWindowTextA(window, text, sizeof(text));
    GetClassNameA(window, name, sizeof(name));
    if ((shots_find_text == NULL || lstrcmpA(text, shots_find_text) == 0) &&
        (shots_find_class == NULL || lstrcmpA(name, shots_find_class) == 0)) {
        shots_found = window;
        return FALSE;
    }
    return TRUE;
}

static int shots_subject_in_front(void)
{
    DWORD pid = 0;
    HWND front = GetForegroundWindow();

    if (front != NULL) {
        GetWindowThreadProcessId(front, &pid);
    }
    if (pid != shots_pid || shots_pid == 0) {
        probe_start("fgmiss");
        probe_u32("entry", shots_entry);
        probe_end();
        return 0;
    }
    return 1;
}

/* ---- input ---------------------------------------------------------------- */

static void shots_vk(BYTE vk, int up)
{
    BYTE scan = (BYTE) MapVirtualKeyA(vk, 0);
    DWORD flags = up ? KEYEVENTF_KEYUP : 0;

    if (vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN || vk == VK_HOME ||
        vk == VK_END || vk == VK_PRIOR || vk == VK_NEXT || vk == VK_INSERT || vk == VK_DELETE) {
        flags |= KEYEVENTF_EXTENDEDKEY;
    }
    keybd_event(vk, scan, flags, 0);
}

static void shots_tap(BYTE vk)
{
    shots_vk(vk, 0);
    shots_vk(vk, 1);
}

static void shots_type(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        SHORT key = VkKeyScanA(text[index]);
        BYTE vk = (BYTE) (key & 0xFF);
        int shift = (key & 0x100) != 0;

        if (text[index] == '\r') {
            vk = VK_RETURN;
            shift = 0;
        }
        if (!shots_subject_in_front()) {
            return;
        }
        if (shift) {
            shots_vk(VK_SHIFT, 0);
        }
        shots_tap(vk);
        if (shift) {
            shots_vk(VK_SHIFT, 1);
        }
    }
}

static int shots_client_point(const ShotsEntry *entry, POINT *point);

/*
 * A right click on the child of the subject that has the entry's text or
 * class, or, when the entry names neither, at its point of the subject's
 * client area. On Windows 95 no Calculator key answered GetWindowTextA with
 * its label (runs 3 and 4 said "inmiss" for C), so its keys go by place.
 */
static void shots_right_click(const ShotsEntry *entry)
{
    RECT rect;
    POINT point;
    DWORD pid = 0;
    HWND under;

    if (entry->text == NULL && entry->extra == NULL) {
        if (!shots_client_point(entry, &point)) {
            return;
        }
    } else {
        shots_found = NULL;
        shots_find_text = entry->text;
        shots_find_class = entry->extra;
        if (shots_subject != NULL) {
            EnumChildWindows(shots_subject, shots_find_child, 0);
        }
        if (shots_found == NULL) {
            probe_start("inmiss");
            probe_str("what", entry->text != NULL ? entry->text : entry->extra);
            probe_end();
            return;
        }
        GetWindowRect(shots_found, &rect);
        point.x = (rect.left + rect.right) / 2;
        point.y = (rect.top + rect.bottom) / 2;
        under = WindowFromPoint(point);
        if (under != NULL) {
            GetWindowThreadProcessId(under, &pid);
        }
        if (pid != shots_pid) {
            probe_start("inmiss");
            probe_point("pt", point.x, point.y);
            probe_end();
            return;
        }
    }
    SetCursorPos(point.x, point.y);
    mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
}

/*
 * The point of an entry in the subject's client area, on the screen; answers
 * 0 (and says "inmiss") when another program's window is there.
 */
static int shots_client_point(const ShotsEntry *entry, POINT *point)
{
    DWORD pid = 0;
    HWND under;

    if (shots_subject == NULL) {
        probe_start("inmiss");
        probe_u32("entry", shots_entry);
        probe_end();
        return 0;
    }
    point->x = entry->a;
    point->y = entry->b;
    ClientToScreen(shots_subject, point);
    under = WindowFromPoint(*point);
    if (under != NULL) {
        GetWindowThreadProcessId(under, &pid);
    }
    if (pid != shots_pid) {
        probe_start("inmiss");
        probe_point("pt", point->x, point->y);
        probe_end();
        return 0;
    }
    return 1;
}

static void shots_mouse(const ShotsEntry *entry)
{
    POINT point;

    if (entry->act == ShotsRelease) {
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
        return;
    }
    if (entry->act == ShotsMove) {
        point.x = entry->a;
        point.y = entry->b;
        if (shots_subject != NULL) {
            ClientToScreen(shots_subject, &point);
        }
        SetCursorPos(point.x, point.y);
        return;
    }
    if (!shots_client_point(entry, &point)) {
        return;
    }
    SetCursorPos(point.x, point.y);
    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
    if (entry->act == ShotsClick) {
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    }
}

static void shots_park(void)
{
    SetCursorPos(GetSystemMetrics(SM_CXSCREEN) - 1, GetSystemMetrics(SM_CYSCREEN) - 1);
}

/* ---- the script --------------------------------------------------------------- */

static const char *shots_file_part(const char *path)
{
    const char *part = path;

    for (; *path != '\0'; path++) {
        if (*path == '\\') {
            part = path + 1;
        }
    }
    return part;
}

static void shots_launch(const ShotsEntry *entry)
{
    STARTUPINFOA startup;
    BOOL started;

    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    probe_zero(&shots_process, sizeof(shots_process));
    started = CreateProcessA(entry->text, NULL, NULL, NULL, FALSE, 0, NULL, "C:\\WINDOWS",
                             &startup, &shots_process);
    shots_pid = started ? shots_process.dwProcessId : 0;
    if (started) {
        WaitForInputIdle(shots_process.hProcess, 5000);
    }
    shots_subject = started ? shots_top_of_subject(entry->extra) : NULL;
    probe_start("launch");
    probe_str("f", shots_file_part(entry->text));
    probe_u32("ok", (DWORD) started);
    probe_set("w", shots_subject);
    probe_end();
}

static void shots_place(const ShotsEntry *entry)
{
    RECT rect;

    if (shots_subject == NULL) {
        return;
    }
    if (entry->act == ShotsSize) {
        SetWindowPos(shots_subject, NULL, 0, 0, entry->a, entry->b, SWP_NOZORDER | SWP_NOMOVE);
    } else {
        SetWindowPos(shots_subject, NULL, entry->a, entry->b, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
    }
    SetForegroundWindow(shots_subject);
    GetWindowRect(shots_subject, &rect);
    probe_start("place");
    probe_rect("r", &rect);
    probe_end();
}

/*
 * The Calculator keeps its view in WIN.INI: it is shown standard first, and
 * put back in the view it was found in at the end (S&tandard, &Scientific).
 */
static void shots_standard(const ShotsEntry *entry)
{
    RECT rect;

    if (shots_subject == NULL || !shots_subject_in_front()) {
        return;
    }
    GetWindowRect(shots_subject, &rect);
    if (entry->a == 0) {
        shots_scientific = rect.right - rect.left > 400;
        probe_start("view");
        probe_u32("scientific", (DWORD) shots_scientific);
        probe_end();
        if (shots_scientific) {
            shots_vk(VK_MENU, 0);
            shots_tap('V');
            shots_vk(VK_MENU, 1);
            shots_tap('T');
        }
    } else {
        shots_vk(VK_MENU, 0);
        shots_tap('V');
        shots_vk(VK_MENU, 1);
        shots_tap((BYTE) (shots_scientific ? 'S' : 'T'));
    }
}

static BOOL CALLBACK shots_close_one(HWND window, LPARAM lparam)
{
    DWORD pid = 0;

    (void) lparam;
    GetWindowThreadProcessId(window, &pid);
    if (pid == shots_pid && shots_pid != 0 && IsWindowVisible(window)) {
        PostMessageA(window, WM_CLOSE, 0, 0);
    }
    return TRUE;
}

/* Every window the program shows is asked to close; shots_wait_exit() makes sure. */
static void shots_close(void)
{
    EnumWindows(shots_close_one, 0);
    shots_wait_ticks = 0;
}

/* Answers 1 when the program is gone, terminating it after 3 s. */
static int shots_wait_exit(void)
{
    DWORD code = 0;

    if (shots_process.hProcess == NULL) {
        return 1;
    }
    if (WaitForSingleObject(shots_process.hProcess, 0) != WAIT_OBJECT_0) {
        shots_wait_ticks++;
        if (shots_wait_ticks < 6) {
            return 0;
        }
        TerminateProcess(shots_process.hProcess, 1);
        WaitForSingleObject(shots_process.hProcess, 2000);
        probe_start("terminated");
        probe_u32("entry", shots_entry);
        probe_end();
    }
    GetExitCodeProcess(shots_process.hProcess, &code);
    probe_start("exit");
    probe_hex("code", code);
    probe_end();
    CloseHandle(shots_process.hProcess);
    CloseHandle(shots_process.hThread);
    probe_zero(&shots_process, sizeof(shots_process));
    shots_subject = NULL;
    shots_pid = 0;
    return 1;
}

static void shots_finish(void)
{
    KillTimer(shots_timer_window, SHOTS_TIMER);
    SetCaretBlinkTime(shots_blink);
    probe_env("end");
    DestroyWindow(shots_own);
    DestroyWindow(shots_timer_window);
}

/* ---- settings a program writes when it ends ---------------------------------------- */

#define SHOTS_SAVED_MAX 24

/* One value of a key as it was found; data past 64 bytes is not kept, and such a value is
 * left as the program leaves it. */
typedef struct ShotsSaved
{
    char name[32];
    DWORD type;
    DWORD size;
    int kept;
    BYTE data[64];
} ShotsSaved;

static ShotsSaved shots_saved[SHOTS_SAVED_MAX];
static DWORD shots_saved_count;
static int shots_saved_existed;
static char shots_names[SHOTS_SAVED_MAX][32];

/* A value as a short field: a DWORD's number, a string's length, other data's CRC. */
static void shots_value_line(const char *when, const char *name, DWORD type, const BYTE *data,
                             DWORD size)
{
    probe_start("keyval");
    probe_str("when", when);
    probe_str("n", name);
    probe_u32("t", type);
    probe_u32("len", size);
    if (type == REG_DWORD && size == 4) {
        probe_hex("v", *(const DWORD *) data);
    } else {
        probe_hex("crc", probe_crc32(0, data, size));
    }
    probe_end();
}

/* The names of a key's values, up to SHOTS_SAVED_MAX of them. */
static DWORD shots_value_names(HKEY key)
{
    DWORD count = 0;
    DWORD index;

    for (index = 0; count < SHOTS_SAVED_MAX; index++) {
        DWORD name_size = sizeof(shots_names[0]);
        DWORD type = 0;

        if (RegEnumValueA(key, index, shots_names[count], &name_size, NULL, &type, NULL, NULL) !=
            ERROR_SUCCESS) {
            break;
        }
        count++;
    }
    return count;
}

static void shots_key_save(const ShotsEntry *entry)
{
    HKEY key;
    DWORD count;
    DWORD index;

    shots_saved_count = 0;
    shots_saved_existed = RegOpenKeyExA(HKEY_CURRENT_USER, entry->text, 0, KEY_ALL_ACCESS,
                                        &key) == ERROR_SUCCESS;
    if (shots_saved_existed) {
        count = shots_value_names(key);
        for (index = 0; index < count; index++) {
            ShotsSaved *one = &shots_saved[shots_saved_count++];

            lstrcpyA(one->name, shots_names[index]);
            one->size = sizeof(one->data);
            one->kept = RegQueryValueExA(key, one->name, NULL, &one->type, one->data,
                                         &one->size) == ERROR_SUCCESS;
            if (entry->a != 0 && one->kept) {
                shots_value_line("before", one->name, one->type, one->data, one->size);
            }
        }
        RegCloseKey(key);
    }
    probe_start("keysave");
    probe_u32("existed", (DWORD) shots_saved_existed);
    probe_u32("n", shots_saved_count);
    probe_end();
}

/* The key back as shots_key_save found it: values it lacked go, the kept ones come back. */
static void shots_key_restore(const ShotsEntry *entry)
{
    HKEY key;
    DWORD count;
    DWORD index;
    DWORD saved;
    DWORD dropped = 0;
    DWORD written = 0;
    BYTE data[64];
    DWORD size;
    DWORD type;

    if (!shots_saved_existed) {
        probe_start("keyrestore");
        probe_u32("existed", 0);
        probe_u32("deleted", RegDeleteKeyA(HKEY_CURRENT_USER, entry->text) == ERROR_SUCCESS);
        probe_end();
        return;
    }
    if (RegOpenKeyExA(HKEY_CURRENT_USER, entry->text, 0, KEY_ALL_ACCESS, &key) != ERROR_SUCCESS) {
        probe_start("keyrestore");
        probe_str("open", "fail");
        probe_end();
        return;
    }
    count = shots_value_names(key);
    for (index = 0; index < count; index++) {
        int found = 0;

        if (entry->a != 0) {
            size = sizeof(data);
            type = 0;
            if (RegQueryValueExA(key, shots_names[index], NULL, &type, data, &size) ==
                ERROR_SUCCESS) {
                shots_value_line("after", shots_names[index], type, data, size);
            }
        }
        for (saved = 0; saved < shots_saved_count; saved++) {
            if (lstrcmpiA(shots_saved[saved].name, shots_names[index]) == 0) {
                found = 1;
            }
        }
        if (!found && RegDeleteValueA(key, shots_names[index]) == ERROR_SUCCESS) {
            dropped++;
        }
    }
    for (saved = 0; saved < shots_saved_count; saved++) {
        ShotsSaved *one = &shots_saved[saved];

        if (one->kept && RegSetValueExA(key, one->name, 0, one->type, one->data, one->size) ==
                             ERROR_SUCCESS) {
            written++;
        }
    }
    RegCloseKey(key);
    probe_start("keyrestore");
    probe_u32("existed", 1);
    probe_u32("dropped", dropped);
    probe_u32("written", written);
    probe_end();
}

/* HKCU\W95TREG, the key /regedit selects: two subkeys and one value of each kind. */
static void shots_fixture(void)
{
    static const BYTE bytes[4] = {0x01, 0x02, 0x03, 0xFE};
    HKEY key;
    HKEY sub;
    DWORD disposition = 0;
    DWORD word = 42;
    BOOL made;

    made = RegCreateKeyExA(HKEY_CURRENT_USER, "W95TREG", 0, "", 0, KEY_ALL_ACCESS, NULL, &key,
                           &disposition) == ERROR_SUCCESS;
    if (made) {
        RegSetValueExA(key, "Str", 0, REG_SZ, (const BYTE *) "Hello W95T", 11);
        RegSetValueExA(key, "Bin", 0, REG_BINARY, bytes, sizeof(bytes));
        RegSetValueExA(key, "Dw", 0, REG_DWORD, (const BYTE *) &word, sizeof(word));
        RegSetValueExA(key, "Empty", 0, REG_BINARY, bytes, 0);
        if (RegCreateKeyExA(key, "Sub One", 0, "", 0, KEY_ALL_ACCESS, NULL, &sub,
                            &disposition) == ERROR_SUCCESS) {
            RegSetValueExA(sub, "Inner", 0, REG_SZ, (const BYTE *) "x", 2);
            RegCloseKey(sub);
        }
        if (RegCreateKeyExA(key, "Sub Two", 0, "", 0, KEY_ALL_ACCESS, NULL, &sub,
                            &disposition) == ERROR_SUCCESS) {
            RegCloseKey(sub);
        }
        RegCloseKey(key);
    }
    probe_start("fixture");
    probe_u32("made", (DWORD) made);
    probe_end();
}

static void shots_fixture_drop(void)
{
    RegDeleteKeyA(HKEY_CURRENT_USER, "W95TREG\\Sub One");
    RegDeleteKeyA(HKEY_CURRENT_USER, "W95TREG\\Sub Two");
    probe_start("fixture");
    probe_u32("dropped", RegDeleteKeyA(HKEY_CURRENT_USER, "W95TREG") == ERROR_SUCCESS);
    probe_end();
}

/* One entry; answers 1 when the script may go on to the next. */
static int shots_run(const ShotsEntry *entry)
{
    switch (entry->act) {
        case ShotsLaunch:
            shots_launch(entry);
            if (shots_pid == 0 && entry->a == 1) {
                /* An optional program that is not on this machine. */
                probe_start("absent");
                probe_str("f", shots_file_part(entry->text));
                probe_end();
                while (shots_script[shots_entry].act != ShotsEnd) {
                    shots_entry++;
                }
                return 0;
            }
            return 1;
        case ShotsPlace:
        case ShotsSize:
            shots_place(entry);
            return 1;
        case ShotsStandard:
            shots_standard(entry);
            return 1;
        case ShotsWait:
            return 1;
        case ShotsShot:
            shots_park();
            probe_start("state");
            probe_str("f", entry->text);
            probe_str("what", entry->extra);
            probe_end();
            probe_shot(entry->text, shots_pid);
            return 1;
        case ShotsType:
            shots_type(entry->text);
            return 1;
        case ShotsKey:
            if (shots_subject_in_front()) {
                shots_tap((BYTE) entry->a);
            }
            shots_repeat++;
            if (shots_repeat < (DWORD) entry->b) {
                return 0;
            }
            shots_repeat = 0;
            return 1;
        case ShotsChord:
            if (shots_subject_in_front()) {
                shots_vk((BYTE) entry->a, 0);
                shots_tap((BYTE) entry->b);
                shots_vk((BYTE) entry->a, 1);
            }
            return 1;
        case ShotsRightClick:
            shots_right_click(entry);
            return 1;
        case ShotsCloseTitle: {
            HWND window = FindWindowA(NULL, entry->text);

            probe_start("closetitle");
            probe_set("w", window);
            probe_end();
            if (window != NULL) {
                PostMessageA(window, WM_CLOSE, 0, 0);
            }
            return 1;
        }
        case ShotsOwnFront:
            SetForegroundWindow(shots_own);
            return 1;
        case ShotsFront:
            if (shots_subject != NULL) {
                SetForegroundWindow(shots_subject);
            }
            return 1;
        case ShotsClick:
        case ShotsPress:
        case ShotsMove:
        case ShotsRelease:
            shots_mouse(entry);
            return 1;
        case ShotsPark:
            shots_park();
            return 1;
        case ShotsClose:
            shots_close();
            return 1;
        case ShotsWaitExit:
            return shots_wait_exit();
        case ShotsKeySave:
            shots_key_save(entry);
            return 1;
        case ShotsKeyRestore:
            shots_key_restore(entry);
            return 1;
        case ShotsFixture:
            shots_fixture();
            return 1;
        case ShotsFixtureDrop:
            shots_fixture_drop();
            return 1;
        case ShotsEnd:
        default:
            shots_finish();
            return 0;
    }
}

static void shots_tick(void)
{
    const ShotsEntry *entry = &shots_script[shots_entry];

    if (entry->act == ShotsEnd) {
        shots_run(entry);
        return;
    }
    if (GetTickCount() - shots_started > SHOTS_DEADLINE_MS && entry->act != ShotsWaitExit) {
        /* Out of time: skip to closing whatever runs. */
        probe_start("deadline");
        probe_u32("entry", shots_entry);
        probe_end();
        shots_close();
        while (shots_script[shots_entry].act != ShotsEnd) {
            shots_entry++;
        }
        while (!shots_wait_exit()) {
            Sleep(SHOTS_TICK_MS);
        }
        return;
    }
    if (shots_run(entry)) {
        shots_entry++;
    }
}

/* ---- program -------------------------------------------------------------------- */

static LRESULT CALLBACK shots_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    if (message == WM_TIMER && wparam == SHOTS_TIMER) {
        shots_tick();
        return 0;
    }
    if (message == WM_DESTROY && window == shots_timer_window) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

void w95t_entry(void)
{
    WNDCLASSA wc;
    MSG message;
    const char *id = "SHOTSC";
    HINSTANCE instance = GetModuleHandleA(NULL);

    probe_no_fault_box();
    shots_script = shots_calc;
    /* probe_has_argument matches a prefix, so /notepad2 is asked before /notepad. */
    if (probe_has_argument("/notepad2")) {
        id = "SHOTSN2";
        shots_script = shots_notepad2;
    } else if (probe_has_argument("/notepad")) {
        id = "SHOTSN";
        shots_script = shots_notepad;
    } else if (probe_has_argument("/extra")) {
        id = "SHOTSX";
        shots_script = shots_extra;
    } else if (probe_has_argument("/calc2")) {
        id = "SHOTSC2";
        shots_script = shots_calc2;
    } else if (probe_has_argument("/freecell")) {
        id = "SHOTSF";
        shots_script = shots_freecell;
    } else if (probe_has_argument("/winmine")) {
        id = "SHOTSM";
        shots_script = shots_winmine;
    } else if (probe_has_argument("/sol")) {
        id = "SHOTSL";
        shots_script = shots_sol;
    } else if (probe_has_argument("/regedit2")) {
        id = "SHOTSR2";
        shots_script = shots_regedit2;
    } else if (probe_has_argument("/regedit")) {
        id = "SHOTSR";
        shots_script = shots_regedit;
    } else if (probe_has_argument("/taskman")) {
        id = "SHOTST";
        shots_script = shots_taskman;
    }
    probe_begin(id);
    probe_env("start");
    shots_blink = GetCaretBlinkTime();
    SetCaretBlinkTime(10000);
    shots_park();

    probe_zero(&wc, sizeof(wc));
    wc.lpfnWndProc = shots_proc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorA(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszClassName = "W95T_SHOTS";
    RegisterClassA(&wc);
    shots_timer_window = CreateWindowExA(0, "W95T_SHOTS", "SHOTS", WS_POPUP, 0, 0, 1, 1, NULL, NULL,
                                         instance, NULL);
    shots_own = CreateWindowExA(WS_EX_TOOLWINDOW, "W95T_SHOTS", "", WS_POPUP | WS_BORDER |
                                WS_VISIBLE, 600, 440, 30, 30, NULL, NULL, instance, NULL);
    shots_started = GetTickCount();
    SetTimer(shots_timer_window, SHOTS_TIMER, SHOTS_TICK_MS, NULL);
    while (GetMessageA(&message, NULL, 0, 0)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    probe_check(shots_process.hProcess == NULL, "closed");
    probe_finish();
}
