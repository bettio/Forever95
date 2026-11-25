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
 *   /regedit3, /regedit4, /regedit6, /regedit5 (SHOTSR3, R4, R6, R5): the
 *             Registry Editor beyond /regedit's first states, each reaching
 *             HKCU\W95TREG again from a known selection: the String, DWORD
 *             (hexadecimal and decimal) and Binary editors with data and a key
 *             name edited; a value renamed, Edit's New submenu, a new key and
 *             the delete box; Find and Find Next under way; the Print, Connect
 *             and Disconnect boxes.
 * Run 9's Explorer modes, on a copy of the reference that runs Explorer and
 * shows only what this project's shell shows (/prune and HOST/PRUNE.SH made
 * it so). Under Program Manager they find no taskbar, say "noshell" and pass.
 * They list every window, the taskbar's buttons, list views' items and open
 * menus' items at each shot (probe_shot2), aim the pointer at what the shell
 * reports rather than at fixed points, and each starts from the bare desktop:
 *   /prune    (SHOTSP): copy B's setup, under Program Manager and only with
 *             C:\W95T\COPYB.TXT present: Explorer's policies, the desktop's
 *             and My Computer's items we leave out, the printers, File > New's
 *             types, the Start menu's game and Gallery shortcuts and the
 *             fixture folder C:\W95T\FOLD;
 *   /desktop, /desktop2 (SHOTSD, D2): the desktop at rest, an icon selected
 *             (active and not), renaming, the context menus of My Computer,
 *             the Recycle Bin, the desktop (Arrange Icons and New open) and
 *             Start;
 *   /startmouse, /startkeys, /startdocs, /startboxes (SHOTSS, S2, S3, S4):
 *             the Start menu and its cascades by the mouse, by Ctrl+Esc and
 *             the keys, Documents empty and with two entries, Settings, an
 *             empty StartUp, the Run and Shut Down boxes;
 *   /folders, /views (SHOTSW, W2): My Computer's window, its four menus,
 *             Arrange Icons, the toolbar, the four views, no status bar;
 *   /fixture, /fixmenus, /fixview (SHOTSV, V2, V3): the fixture folder:
 *             selections, renaming, the item, folder and background menus,
 *             File's New, details by size, an inactive window, Backspace;
 *   /open, /open2, /save (SHOTSE, E4, E3): Notepad's Open (Look In, the
 *             types, Details, a typed folder, a selection, "not found") and
 *             Save As (the replace prompt), Page Setup with no printer and
 *             the File menu whose Print it grays; /regfiles (SHOTSE2): the
 *             Registry Editor's Import and Export boxes and Print with no
 *             printer;
 *   /taskbar, /taskmenu (SHOTSA, A3): one and two buttons, pressed,
 *             minimized, a button's menu, the taskbar's menu, Minimize All and
 *             its Undo, Cascade and Tile; /tips, /alttab (SHOTSA2, A4): the
 *             tooltips of Start, the clock and a cut button, Alt+Tab's box
 *             twice, and enough windows to shrink the buttons;
 *   /delete, /delete2, /recycle (SHOTSB, B3, B2): New Folder, the delete
 *             boxes for a folder, a file, several (after Select All's warning
 *             about the hidden file) and Shift+Del, the full bin,
 *             its window, menus and Empty box, and what C:\RECYCLED holds
 *             after each step.
 * Run 10's, the states run 9 did not reach (its right clicks on the Start
 * button and in the Open box opened no menu, and a click on the active
 * window's button left it up), taken by keys and messages instead:
 *   /startctx (SHOTSD3): the Start button's own menu, by Ctrl+Esc, Esc and
 *             Shift+F10 (D10);
 *   /taskbar2 (SHOTSA5): two buttons, the first pressed, then pressed and
 *             released again with a pause between (A04), and clicked once more
 *             while its window is minimized (A07);
 *   /open3    (SHOTSE5): Notepad's Open box with Files of type dropped
 *             (E03), the list's own menu by Shift+F10 (E04) and Details by the
 *             toolbar's command (E05);
 *   /taskprops (SHOTSA6): Taskbar Properties from Start, Settings, both of
 *             its tabs, and StuckRects' Settings bytes;
 *   /views2   (SHOTSW3): My Computer's window 600 wide with its toolbar
 *             (W10) and in Details (W11), then the fixture folder in Details
 *             (W12), the toolbar hidden again at the end.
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
 * Run 11's modes change what Explorer keeps (its views, the taskbar's options,
 * Recent, the bin), and a skipped script would leave that in the copy, so they
 * end in a tail (ShotsFinally) that puts it back. At 42 s such a mode lets go
 * of whatever it holds (buttons, keys, menus, the shell's boxes and folder
 * windows) and runs its tail, which has 8 s more. They also read the folder
 * windows' header, toolbar and status bar, a tree view and the tooltips with
 * PROBESH's run 11 readouts, which only they ask for.
 */

#include "PROBEPX.H"
#include "PROBESH.H"
#include "W95X.H"

#define SHOTS_TIMER 1
#define SHOTS_TICK_MS 500
#define SHOTS_DEADLINE_MS 42000
/* What a tail may still take after the deadline: the runner's 60 s stay out of reach. */
#define SHOTS_TAIL_MS 8000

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
    /* The Explorer modes' steps (run 9). */
    ShotsShell,
    ShotsHere,
    ShotsPause,
    ShotsAt,
    ShotsMenuAt,
    ShotsMenuNamed,
    ShotsListAt,
    ShotsTaskAt,
    ShotsKidAt,
    ShotsKidCorner,
    ShotsDown,
    ShotsUp,
    ShotsWaitFor,
    ShotsOpen,
    ShotsCloseAll,
    ShotsFrontOf,
    ShotsRecent,
    ShotsLaunchLine,
    ShotsTree,
    ShotsBin,
    ShotsPrune,
    ShotsDrop,
    ShotsCommand,
    ShotsSizeOf,
    ShotsStuck,
    ShotsDownHere,
    /* Run 11's steps. */
    ShotsFinally,
    ShotsHeader,
    ShotsToolbar,
    ShotsStatus,
    ShotsTreeView,
    ShotsTips,
    ShotsUpHere,
    ShotsRecentMany,
    ShotsRecentClear,
    ShotsDropKey,
    ShotsEnd
} ShotsAct;

/*
 * What a pointer step does where it lands (ShotsAt, ShotsMenuAt, ShotsListAt,
 * ShotsTaskAt, ShotsKidAt, ShotsKidCorner): move only, click, double click or
 * right click.
 */
#define SHOTS_MOVE 0
#define SHOTS_CLICK 1
#define SHOTS_DOUBLE 2
#define SHOTS_RIGHT 3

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
    /* Run 8's script assumed My Computer collapsed; Home, Left and Right make it expanded and
     * selected whatever REGEDIT remembered, and every step after is checked. */
    {ShotsKey, NULL, NULL, VK_HOME, 1},
    {ShotsKey, NULL, NULL, VK_LEFT, 1},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsTree, "My Computer", NULL, 0, 0},
    {ShotsShot, "R02", "my_computer", 0, 0},
    {ShotsKey, NULL, NULL, VK_DOWN, 2},
    {ShotsTree, "HKEY_CURRENT_USER", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R03", "hkcu", 0, 0},
    {ShotsType, "W95TREG", NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsTree, "W95TREG", NULL, 0, 0},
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

/*
 * Run 9's Explorer modes, on a copy of the reference switched to Explorer and shown only what
 * our shell shows (/prune, then PRUNE.SH). Pointer steps aim at what the shell reports: an
 * open menu's item (level, index; a negative index counts from the end), a list view's item,
 * a taskbar button (-1: the empty part right of the last), or a child window; actions are
 * SHOTS_MOVE, SHOTS_CLICK, SHOTS_DOUBLE and SHOTS_RIGHT ("click", "double", "right" where
 * the entry's extra spells them). ShotsHere photographs without parking the pointer, for
 * hover and tooltip states. Each mode starts from the desktop with nothing open, and stays
 * well inside the 42 s a mode is given.
 */
static const ShotsEntry shots_prune_script[] = {
    {ShotsPrune, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_desktop[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "D01", "desktop", 0, 0},
    {ShotsListAt, "Progman", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D02", "icon_selected", 0, 0},
    {ShotsFrontOf, "Shell_TrayWnd", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D03", "selected_inactive", 0, 0},
    {ShotsListAt, "Progman", NULL, 0, SHOTS_CLICK},
    {ShotsKey, NULL, NULL, VK_F2, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsHere, "D04", "renaming", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsListAt, "Progman", NULL, 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D05", "computer_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsListAt, "Progman", NULL, 1, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D06", "bin_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_desktop2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsAt, NULL, "right", 400, 200},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D07", "desktop_menu", 0, 0},
    {ShotsMenuNamed, "Arrange Icons", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "D08", "arrange_icons", 0, 0},
    {ShotsMenuNamed, "New", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "D09", "new", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsKidAt, "Shell_TrayWnd", "Button", SHOTS_RIGHT, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D10", "start_button_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsAt, NULL, "click", 400, 200},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D11", "desktop_clicked", 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* The Start menu's items by position: Programs, Documents, Settings, Help, Run..., a
 * separator, Shut Down... (NoFind has taken Find away); Run and Shut Down go by their keys. */
static const ShotsEntry shots_start_mouse[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKidAt, "Shell_TrayWnd", "Button", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "S01", "start_menu", 0, 0},
    {ShotsMenuAt, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "S02", "programs", 0, 0},
    {ShotsMenuAt, NULL, NULL, 1, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "S03", "accessories", 0, 0},
    {ShotsMenuAt, NULL, NULL, 2, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "S04", "games", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 4},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_start_keys[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "S05", "ctrl_esc", 0, 0},
    {ShotsKey, NULL, NULL, 'P', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "S06", "programs_key", 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "S07", "accessories_key", 0, 0},
    {ShotsKey, NULL, NULL, VK_DOWN, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "S08", "accessories_down", 0, 0},
    {ShotsKey, NULL, NULL, VK_LEFT, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "S09", "left_closes", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 3},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_start_docs[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKidAt, "Shell_TrayWnd", "Button", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsMenuAt, NULL, NULL, 0, 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "S21", "documents_empty", 0, 0},
    {ShotsMenuAt, NULL, NULL, 0, 2},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "S22", "settings", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 3},
    {ShotsRecent, "C:\\W95T\\FOLD\\Readme.txt", NULL, 0, 0},
    {ShotsRecent, "C:\\W95T\\FOLD\\A long file name for testing.txt", NULL, 0, 0},
    {ShotsKidAt, "Shell_TrayWnd", "Button", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsMenuAt, NULL, NULL, 0, 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "S23", "documents_two", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 3},
    {ShotsKidAt, "Shell_TrayWnd", "Button", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsMenuAt, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsMenuAt, NULL, NULL, 1, 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "S24", "startup_empty", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 4},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_start_boxes[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKey, NULL, NULL, 'R', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "S25", "run_box", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKey, NULL, NULL, 'U', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "S26", "shut_down_box", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_folders[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsListAt, "Progman", NULL, 0, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "W01", "my_computer", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "W02", "file_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "W03", "edit_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "W04", "view_menu", 0, 0},
    {ShotsMenuNamed, "Arrange Icons", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "W05", "arrange_icons", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 3},
    {ShotsChord, NULL, NULL, VK_MENU, 'H'},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "W06", "help_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_views[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsListAt, "Progman", NULL, 0, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Toolbar", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "W07", "toolbar", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Small Icons", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "W08", "small_icons", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "List", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "W09", "list", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Details", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "W10", "details", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Status Bar", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "W11", "no_status_bar", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Status Bar", NULL, 0, SHOTS_CLICK},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Large Icons", NULL, 0, SHOTS_CLICK},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Toolbar", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "W12", "large_again", 0, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* C:\W95T\FOLD by name: Sub Folder, A long file name..., Data.q85, Picture.bmp, Readme.txt,
 * ReadOnly.txt, Shortcut to Readme.lnk, TOOL.EXE (Hidden.txt is not shown). */
static const ShotsEntry shots_fold_window[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsOpen, "C:\\W95T\\FOLD", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "V01", "fold", 0, 0},
    {ShotsListAt, "CabinetWClass", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "V02", "one_selected", 0, 0},
    {ShotsDown, NULL, NULL, VK_CONTROL, 0},
    {ShotsListAt, "CabinetWClass", NULL, 3, SHOTS_CLICK},
    {ShotsUp, NULL, NULL, VK_CONTROL, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "V03", "two_selected", 0, 0},
    {ShotsListAt, "CabinetWClass", NULL, 2, SHOTS_CLICK},
    {ShotsKey, NULL, NULL, VK_F2, 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "V04", "renaming", 0, 0},
    {ShotsType, "Typed name", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHere, "V05", "rename_typed", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsListAt, "CabinetWClass", NULL, 2, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "V06", "item_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsListAt, "CabinetWClass", NULL, 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "V07", "folder_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_fold_menus[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsOpen, "C:\\W95T\\FOLD", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKidCorner, "CabinetWClass", "SysListView32", SHOTS_RIGHT, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "V08", "background_menu", 0, 0},
    {ShotsMenuNamed, "New", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "V09", "background_new", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenuNamed, "New", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "V10", "file_new", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 3},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_fold_view[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsOpen, "C:\\W95T\\FOLD", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Details", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Arrange Icons", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsMenuNamed, "by Size", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "V11", "details_by_size", 0, 0},
    {ShotsFrontOf, "Shell_TrayWnd", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "V12", "inactive", 0, 0},
    {ShotsFrontOf, "CabinetWClass", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Large Icons", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKey, NULL, NULL, VK_BACK, 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "V13", "parent", 0, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_open_box[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 520, 360},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "E01", "open", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'I'},
    {ShotsKey, NULL, NULL, VK_F4, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "E02", "look_in", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'T'},
    {ShotsKey, NULL, NULL, VK_F4, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "E03", "types", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsKidCorner, "#32770", "SysListView32", SHOTS_RIGHT, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "E04", "list_menu", 0, 0},
    {ShotsMenuNamed, "View", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsMenuNamed, "Details", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "E05", "details", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_open_box2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 520, 360},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'N'},
    {ShotsType, "C:\\W95T\\FOLD\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "E06", "folder_typed", 0, 0},
    {ShotsListAt, "#32770", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "E07", "selected", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'N'},
    {ShotsType, "nosuch.txt\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "E08", "not_found", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_save_box[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 520, 360},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'A', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "E09", "save_as", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'N'},
    {ShotsType, "C:\\W95T\\FOLD\\Readme.txt\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "E10", "replace_prompt", 0, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    /* With no printer Print is grayed: its menu is the picture. */
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "E12", "print_grayed", 0, 0},
    {ShotsKey, NULL, NULL, 'T', 1},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "E11", "page_setup", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_reg_files[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsKeySave, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\REGEDIT.EXE", "RegEdit_RegEdit", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'I', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "E21", "import", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'E', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "E22", "export", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'P', 1},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "E23", "print", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsKeyRestore, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_taskbar[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "A01", "one_button", 0, 0},
    {ShotsOpen, "C:\\WINDOWS\\CALC.EXE", NULL, 0, 0},
    {ShotsWaitFor, "SciCalc", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "A02", "two_buttons", 0, 0},
    {ShotsTaskAt, NULL, NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "A03", "first_pressed", 0, 0},
    {ShotsTaskAt, NULL, NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "A04", "first_minimized", 0, 0},
    {ShotsTaskAt, NULL, NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsTaskAt, NULL, NULL, 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "A05", "button_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsCloseAll, "SciCalc", NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_task_menu[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsOpen, "C:\\WINDOWS\\CALC.EXE", NULL, 0, 0},
    {ShotsWaitFor, "SciCalc", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsTaskAt, NULL, NULL, -1, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "A06", "taskbar_menu", 0, 0},
    {ShotsMenuNamed, "Minimize All Windows", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "A07", "minimized_all", 0, 0},
    {ShotsTaskAt, NULL, NULL, -1, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "A08", "taskbar_menu_undo", 0, 0},
    {ShotsMenuNamed, "Undo Minimize All", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "A09", "undone", 0, 0},
    {ShotsTaskAt, NULL, NULL, -1, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Cascade", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "A10", "cascade", 0, 0},
    {ShotsTaskAt, NULL, NULL, -1, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Tile Horizontally", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "A11", "tile", 0, 0},
    {ShotsCloseAll, "SciCalc", NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_tips[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsKidAt, "Shell_TrayWnd", "Button", SHOTS_MOVE, 0},
    {ShotsPause, NULL, NULL, 6, 0},
    {ShotsHere, "A21", "tip_start", 0, 0},
    {ShotsKidAt, "Shell_TrayWnd", "TrayClockWClass", SHOTS_MOVE, 0},
    {ShotsPause, NULL, NULL, 6, 0},
    {ShotsHere, "A22", "tip_clock", 0, 0},
    {ShotsLaunchLine, "C:\\WINDOWS\\NOTEPAD.EXE C:\\W95T\\FOLD\\A long file name for testing.txt",
     "Notepad", 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsTaskAt, NULL, NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 6, 0},
    {ShotsHere, "A23", "tip_button", 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_alt_tab[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsOpen, "C:\\WINDOWS\\CALC.EXE", NULL, 0, 0},
    {ShotsWaitFor, "SciCalc", NULL, 0, 0},
    {ShotsLaunchLine, "C:\\WINDOWS\\NOTEPAD.EXE C:\\W95T\\FOLD\\A long file name for testing.txt",
     "Notepad", 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDown, NULL, NULL, VK_MENU, 0},
    {ShotsKey, NULL, NULL, VK_TAB, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsHere, "A24", "alt_tab_one", 0, 0},
    {ShotsKey, NULL, NULL, VK_TAB, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsHere, "A25", "alt_tab_two", 0, 0},
    {ShotsUp, NULL, NULL, VK_MENU, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "A26", "alt_tab_done", 0, 0},
    {ShotsOpen, "C:\\WINDOWS\\NOTEPAD.EXE", NULL, 0, 0},
    {ShotsOpen, "C:\\WINDOWS\\NOTEPAD.EXE", NULL, 0, 0},
    {ShotsOpen, "C:\\WINDOWS\\NOTEPAD.EXE", NULL, 0, 0},
    {ShotsOpen, "C:\\WINDOWS\\NOTEPAD.EXE", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 6, 0},
    {ShotsShot, "A27", "many_buttons", 0, 0},
    {ShotsCloseAll, "SciCalc", NULL, 0, 0},
    {ShotsCloseAll, "Notepad", NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_delete[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsOpen, "C:\\W95T\\FOLD", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenuNamed, "New", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsMenuNamed, "Folder", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "B01", "new_folder", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKey, NULL, NULL, VK_DELETE, 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B02", "delete_folder_box", 0, 0},
    {ShotsKey, NULL, NULL, 'Y', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsListAt, "CabinetWClass", NULL, 2, SHOTS_CLICK},
    {ShotsKey, NULL, NULL, VK_DELETE, 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B03", "delete_one_box", 0, 0},
    {ShotsKey, NULL, NULL, 'Y', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_delete2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsOpen, "C:\\W95T\\FOLD", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    /* The fixture's hidden file brings Select All's warning first; OK selects the rest. */
    {ShotsChord, NULL, NULL, VK_CONTROL, 'A'},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B13", "select_all_hidden", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKey, NULL, NULL, VK_DELETE, 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B04", "delete_many_box", 0, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsListAt, "CabinetWClass", NULL, 1, SHOTS_CLICK},
    {ShotsDown, NULL, NULL, VK_SHIFT, 0},
    {ShotsKey, NULL, NULL, VK_DELETE, 1},
    {ShotsUp, NULL, NULL, VK_SHIFT, 0},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B05", "shift_delete_box", 0, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_recycle[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B06", "bin_full", 0, 0},
    {ShotsListAt, "Progman", NULL, 1, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "B07", "bin_window", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B08", "bin_file_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsListAt, "CabinetWClass", NULL, 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B09", "bin_item_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenuNamed, "Empty Recycle Bin", NULL, 0, SHOTS_CLICK},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B10", "empty_box", 0, 0},
    {ShotsKey, NULL, NULL, 'Y', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsShot, "B11", "bin_empty", 0, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "B12", "bin_empty_desktop", 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_start_context[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_SHIFT, VK_F10},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "D10", "start_button_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsAt, NULL, "click", 400, 200},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_taskbar2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsOpen, "C:\\WINDOWS\\CALC.EXE", NULL, 0, 0},
    {ShotsWaitFor, "SciCalc", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsTaskAt, NULL, NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 6, 0},
    {ShotsShot, "A03", "first_pressed", 0, 0},
    {ShotsTaskAt, NULL, NULL, 0, SHOTS_MOVE},
    {ShotsDownHere, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 6, 0},
    {ShotsShot, "A04", "first_minimized", 0, 0},
    {ShotsTaskAt, NULL, NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 6, 0},
    {ShotsShot, "A07", "first_restored", 0, 0},
    {ShotsCloseAll, "SciCalc", NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_open_box3[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 520, 360},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsDrop, "#32770", NULL, 1136, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "E03", "types", 0, 0},
    {ShotsDrop, "#32770", NULL, 1136, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKidCorner, "#32770", "SysListView32", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_SHIFT, VK_F10},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "E04", "list_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsCommand, "#32770", NULL, 40964, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "E05", "details", 0, 0},
    {ShotsCommand, "#32770", NULL, 40963, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_task_props[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsStuck, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, 'S', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, 'T', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "T09", "taskbar_options", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_TAB},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "T10", "start_menu_programs", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsStuck, NULL, NULL, 1, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_views2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsListAt, "Progman", NULL, 0, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsSizeOf, "CabinetWClass", NULL, 600, 320},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Toolbar", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "W10", "toolbar_wide", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Details", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "W11", "details_wide", 0, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsOpen, "C:\\W95T\\FOLD", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsSizeOf, "CabinetWClass", NULL, 600, 320},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Details", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "W12", "fold_details_wide", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Toolbar", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * The Registry Editor beyond /regedit's first states, each mode reaching HKCU\W95TREG again
 * from a known start: the String, DWORD and Binary editors with data and a key name edited
 * (/regedit3); a value renamed, Edit's New submenu and a new key, the delete box, Find and
 * Find Next under way (/regedit4); the Print, Connect and Disconnect boxes (/regedit5).
 */
static const ShotsEntry shots_regedit3[] = {
    {ShotsKeySave, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsFixture, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\REGEDIT.EXE", "RegEdit_RegEdit", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_HOME, 1},
    {ShotsKey, NULL, NULL, VK_LEFT, 1},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsTree, "My Computer", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_DOWN, 2},
    {ShotsTree, "HKEY_CURRENT_USER", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsType, "W95TREG", NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsTree, "W95TREG", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_TAB, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsType, "S", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R08", "edit_string", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsType, "D", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R09", "edit_dword", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'D'},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R21", "dword_decimal", 0, 0},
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
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsKeyRestore, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_regedit4[] = {
    {ShotsKeySave, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsFixture, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\REGEDIT.EXE", "RegEdit_RegEdit", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_HOME, 1},
    {ShotsKey, NULL, NULL, VK_LEFT, 1},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsTree, "My Computer", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_DOWN, 2},
    {ShotsTree, "HKEY_CURRENT_USER", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsType, "W95TREG", NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsTree, "W95TREG", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_TAB, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsType, "B", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_F2, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsShot, "R22", "value_rename", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsMenuNamed, "New", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "R23", "edit_new", 0, 0},
    {ShotsMenuNamed, "Key", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "R24", "new_key", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsKey, NULL, NULL, VK_DELETE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "R25", "delete_key_box", 0, 0},
    {ShotsKey, NULL, NULL, 'Y', 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsKeyRestore, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_regedit6[] = {
    {ShotsKeySave, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsFixture, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\REGEDIT.EXE", "RegEdit_RegEdit", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_HOME, 1},
    {ShotsKey, NULL, NULL, VK_LEFT, 1},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsTree, "My Computer", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_DOWN, 2},
    {ShotsTree, "HKEY_CURRENT_USER", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsType, "W95TREG", NULL, 0, 0},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsTree, "W95TREG", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'F'},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsType, "Inner", NULL, 0, 0},
    {ShotsShot, "R26", "find_text", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "R27", "found", 0, 0},
    /* Find Next searches the rest of the registry: photographed under way, then cancelled. */
    {ShotsKey, NULL, NULL, VK_F3, 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "R28", "searching", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsKeyRestore, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_regedit5[] = {
    {ShotsKeySave, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
    {ShotsFixture, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\REGEDIT.EXE", "RegEdit_RegEdit", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'P', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "R29", "print_box", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'C', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "R30", "connect_box", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'D', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "R31", "disconnect_box", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsKeyRestore, "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit", NULL, 0, 0},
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
/* The Explorer modes: the shell is the subject too, shots list every window, and the
 * pointer parks at the screen's right edge, half way down, off the clock's tooltip. */
static int shots_explorer;
static DWORD shots_shell_pid;
static DWORD shots_pause;
/* Run 11's modes end in a tail (ShotsFinally) that puts back what they changed; once it has
 * begun, a deadline no longer skips it. */
static int shots_in_finally;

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
    if (shots_shell_pid != 0 && pid == shots_shell_pid) {
        return 1;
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
    if (shots_explorer) {
        SetCursorPos(GetSystemMetrics(SM_CXSCREEN) - 1, GetSystemMetrics(SM_CYSCREEN) / 2);
        return;
    }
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

/* ---- the Explorer modes' steps (run 9) ------------------------------------------------ */

typedef HINSTANCE(WINAPI *ShotsShellExecute)(HWND window, LPCSTR verb, LPCSTR file,
                                             LPCSTR parameters, LPCSTR directory, INT show);
typedef void(WINAPI *ShotsAddRecent)(UINT flags, LPCVOID path);

#define SHOTS_TVM_GETNEXTITEM 0x110A
#define SHOTS_TVM_GETITEMA 0x110C
#define SHOTS_TVGN_CARET 9
#define SHOTS_TVIF_TEXT_HANDLE 0x0011
#define SHOTS_SHARD_PATH 2

static DWORD shots_closed;
static char shots_line[160];
static BYTE shots_info[4096];

static void shots_put(BYTE *at, DWORD value)
{
    at[0] = (BYTE) value;
    at[1] = (BYTE) (value >> 8);
    at[2] = (BYTE) (value >> 16);
    at[3] = (BYTE) (value >> 24);
}

/* The pointer to a screen point the way a mouse moves it, so that hover, tooltips and
 * menus see the move; the point reached is logged. */
static void shots_pointer_to(long x, long y)
{
    DWORD width = (DWORD) GetSystemMetrics(SM_CXSCREEN);
    DWORD height = (DWORD) GetSystemMetrics(SM_CYSCREEN);
    DWORD dx = ((DWORD) x * 65536UL + width - 1) / width;
    DWORD dy = ((DWORD) y * 65536UL + height - 1) / height;
    POINT got;

    mouse_event(MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE, dx, dy, 0, 0);
    Sleep(30);
    GetCursorPos(&got);
    probe_start("at");
    probe_point("want", x, y);
    probe_point("got", got.x, got.y);
    probe_end();
}

static void shots_button(DWORD action)
{
    if (action == SHOTS_RIGHT) {
        mouse_event(MOUSEEVENTF_RIGHTDOWN, 0, 0, 0, 0);
        mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
        return;
    }
    if (action == SHOTS_CLICK || action == SHOTS_DOUBLE) {
        mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    }
    if (action == SHOTS_DOUBLE) {
        mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
        mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    }
}

/* A pointer step at the middle of a rectangle, or "inmiss" when there is none. */
static void shots_point_rect(int found, const RECT *rect, DWORD action, const char *what)
{
    if (!found) {
        probe_start("inmiss");
        probe_short_text("what", what != NULL ? what : "-");
        probe_u32("entry", shots_entry);
        probe_end();
        return;
    }
    shots_pointer_to((rect->left + rect->right) / 2, (rect->top + rect->bottom) / 2);
    shots_button(action);
}

/* The frontmost visible top-level window of a class, any process's. */
static BOOL CALLBACK shots_find_any_top(HWND window, LPARAM lparam)
{
    char name[32];

    (void) lparam;
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (IsWindowVisible(window) && lstrcmpA(name, shots_find_class) == 0) {
        shots_found = window;
        return FALSE;
    }
    return TRUE;
}

static HWND shots_frontmost(const char *class_name)
{
    shots_found = NULL;
    shots_find_class = class_name;
    EnumWindows(shots_find_any_top, 0);
    return shots_found;
}

/* The shell, which the Explorer modes drive: without one they have nothing to do. */
static int shots_shell(void)
{
    HWND tray = FindWindowA("Shell_TrayWnd", NULL);

    shots_shell_pid = 0;
    if (tray != NULL) {
        GetWindowThreadProcessId(tray, &shots_shell_pid);
    }
    probe_start("shell");
    probe_u32("found", (DWORD) (shots_shell_pid != 0));
    probe_end();
    if (shots_shell_pid == 0) {
        probe_start("noshell");
        probe_end();
        while (shots_script[shots_entry].act != ShotsEnd) {
            shots_entry++;
        }
        return 0;
    }
    return 1;
}

/* An item's text without its '&' marks, compared with a name's length of it, ignoring case. */
static int shots_menu_text_is(const char *text, const char *name)
{
    char plain[64];
    DWORD in;
    DWORD out = 0;
    DWORD length = (DWORD) lstrlenA(name);

    for (in = 0; text[in] != '\0' && out + 1 < sizeof(plain); in++) {
        if (text[in] != '&') {
            plain[out] = text[in];
            out++;
        }
    }
    plain[out] = '\0';
    if (out < length) {
        return 0;
    }
    plain[length] = '\0';
    return lstrcmpiA(plain, name) == 0;
}

static void shots_menu_named(const ShotsEntry *entry)
{
    HMENU menu = probe_menu_handle((DWORD) entry->a);
    int count = menu != NULL ? GetMenuItemCount(menu) : 0;
    int item;
    char text[64];
    RECT rect;

    rect.left = 0;
    rect.top = 0;
    rect.right = 0;
    rect.bottom = 0;
    for (item = 0; item < count; item++) {
        text[0] = '\0';
        GetMenuStringA(menu, (UINT) item, text, sizeof(text), MF_BYPOSITION);
        if (shots_menu_text_is(text, entry->text)) {
            shots_point_rect(probe_menu_item_rect((DWORD) entry->a, (DWORD) item, &rect), &rect,
                             (DWORD) entry->b, entry->text);
            return;
        }
    }
    shots_point_rect(0, &rect, (DWORD) entry->b, entry->text);
}

static void shots_task_at(const ShotsEntry *entry)
{
    RECT rect;
    RECT last;
    DWORD index = 0;
    int found = 0;
    HWND tray;

    if (entry->a >= 0) {
        found = probe_task_rect((DWORD) entry->a, &rect);
    } else {
        /* The taskbar's empty part, right of its last button. */
        while (index < 32 && probe_task_rect(index, &last)) {
            found = 1;
            index++;
        }
        if (found) {
            rect.left = last.right + 16;
            rect.right = rect.left + 8;
            rect.top = last.top;
            rect.bottom = last.bottom;
        } else if ((tray = FindWindowA("Shell_TrayWnd", NULL)) != NULL) {
            GetWindowRect(tray, &last);
            rect.left = last.left + 290;
            rect.right = last.left + 310;
            rect.top = last.top + 4;
            rect.bottom = last.bottom - 4;
            found = 1;
        }
    }
    shots_point_rect(found, &rect, (DWORD) entry->b, "task");
}

/* A child of the frontmost window of a class: its middle, or 10 pixels inside its
 * bottom-right corner (a list view's empty background). */
static void shots_kid_at(const ShotsEntry *entry)
{
    HWND top = shots_frontmost(entry->text);
    RECT rect;

    shots_found = NULL;
    if (top != NULL) {
        shots_find_text = NULL;
        shots_find_class = entry->extra;
        EnumChildWindows(top, shots_find_child, 0);
    }
    if (shots_found != NULL) {
        GetWindowRect(shots_found, &rect);
        if (entry->act == ShotsKidCorner) {
            rect.left = rect.right - 14;
            rect.top = rect.bottom - 14;
            rect.right -= 10;
            rect.bottom -= 10;
        }
    }
    shots_point_rect(shots_found != NULL, &rect, (DWORD) entry->a, entry->extra);
}

/* Answers 1 once a visible window of the class is up, or after entry->a ticks (10 if 0). */
static int shots_wait_for(const ShotsEntry *entry)
{
    DWORD limit = entry->a > 0 ? (DWORD) entry->a : 10;

    if (shots_frontmost(entry->text) != NULL) {
        shots_repeat = 0;
        return 1;
    }
    shots_repeat++;
    if (shots_repeat < limit) {
        return 0;
    }
    shots_repeat = 0;
    probe_start("waitmiss");
    probe_short_text("c", entry->text);
    probe_end();
    return 1;
}

static void shots_open(const ShotsEntry *entry)
{
    HMODULE shell = LoadLibraryA("SHELL32.DLL");
    ShotsShellExecute execute =
        shell != NULL ? (ShotsShellExecute) GetProcAddress(shell, "ShellExecuteA") : NULL;
    DWORD answer = 0;

    if (execute != NULL) {
        answer = (DWORD) execute(NULL, "open", entry->text, entry->extra, NULL, SW_SHOWNORMAL);
    }
    probe_start("open");
    probe_short_text("f", shots_file_part(entry->text));
    probe_u32("ok", (DWORD) (answer > 32));
    probe_end();
}

static BOOL CALLBACK shots_close_class_one(HWND window, LPARAM lparam)
{
    char name[32];

    (void) lparam;
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (IsWindowVisible(window) && lstrcmpA(name, shots_find_class) == 0) {
        PostMessageA(window, WM_CLOSE, 0, 0);
        shots_closed++;
    }
    return TRUE;
}

static void shots_close_all(const ShotsEntry *entry)
{
    shots_closed = 0;
    shots_find_class = entry->text;
    EnumWindows(shots_close_class_one, 0);
    probe_start("closeall");
    probe_short_text("c", entry->text);
    probe_u32("n", shots_closed);
    probe_end();
}

static void shots_front_of(const ShotsEntry *entry)
{
    HWND window = shots_frontmost(entry->text);

    if (window != NULL) {
        SetForegroundWindow(window);
    }
    probe_start("front");
    probe_short_text("c", entry->text);
    probe_u32("ok", (DWORD) (window != NULL));
    probe_end();
}

static void shots_recent(const ShotsEntry *entry)
{
    HMODULE shell = LoadLibraryA("SHELL32.DLL");
    ShotsAddRecent add =
        shell != NULL ? (ShotsAddRecent) GetProcAddress(shell, "SHAddToRecentDocs") : NULL;

    if (add != NULL) {
        add(SHOTS_SHARD_PATH, entry->text);
    }
    probe_start("recent");
    probe_short_text("f", shots_file_part(entry->text));
    probe_u32("ok", (DWORD) (add != NULL));
    probe_end();
}

/* A program started with a command line (a document's name after it), as ShotsLaunch does. */
static void shots_launch_line(const ShotsEntry *entry)
{
    STARTUPINFOA startup;
    BOOL started;

    lstrcpyA(shots_line, entry->text);
    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    probe_zero(&shots_process, sizeof(shots_process));
    started = CreateProcessA(NULL, shots_line, NULL, NULL, FALSE, 0, NULL, "C:\\WINDOWS", &startup,
                             &shots_process);
    shots_pid = started ? shots_process.dwProcessId : 0;
    if (started) {
        WaitForInputIdle(shots_process.hProcess, 5000);
    }
    shots_subject = started ? shots_top_of_subject(entry->extra) : NULL;
    probe_start("launch");
    probe_short_text("f", shots_file_part(entry->text));
    probe_u32("ok", (DWORD) started);
    probe_set("w", shots_subject);
    probe_end();
}

/*
 * The Registry Editor's selected key against the one the script expects: run 8's /regedit
 * went astray unseen, so a mismatch now skips to the script's closing steps.
 */
static void shots_tree(const ShotsEntry *entry)
{
    BYTE *page = probe_shared();
    DWORD item = 0;
    DWORD ignored = 0;
    char text[64];
    DWORD index;
    int same;

    text[0] = '\0';
    shots_found = NULL;
    if (shots_subject != NULL) {
        shots_find_text = NULL;
        shots_find_class = "SysTreeView32";
        EnumChildWindows(shots_subject, shots_find_child, 0);
    }
    if (shots_found != NULL && page != NULL) {
        SendMessageTimeoutA(shots_found, SHOTS_TVM_GETNEXTITEM, SHOTS_TVGN_CARET, 0,
                            SMTO_ABORTIFHUNG, 1000, &item);
        /* TV_ITEM: mask, hItem, state, stateMask, pszText, cchTextMax. */
        shots_put(page + 64, SHOTS_TVIF_TEXT_HANDLE);
        shots_put(page + 68, item);
        shots_put(page + 80, (DWORD) (page + 256));
        shots_put(page + 84, 128);
        page[256] = '\0';
        SendMessageTimeoutA(shots_found, SHOTS_TVM_GETITEMA, 0, (LPARAM) (page + 64),
                            SMTO_ABORTIFHUNG, 1000, &ignored);
        for (index = 0; index + 1 < sizeof(text) && page[256 + index] != '\0'; index++) {
            text[index] = (char) page[256 + index];
        }
        text[index] = '\0';
    }
    same = lstrcmpA(text, entry->text) == 0;
    probe_start("tree");
    probe_short_text("want", entry->text);
    probe_short_text("got", text);
    probe_u32("same", (DWORD) same);
    probe_end();
    if (!same) {
        while (shots_script[shots_entry + 1].act != ShotsClose &&
               shots_script[shots_entry + 1].act != ShotsEnd) {
            shots_entry++;
        }
    }
}

/* What the Recycle Bin holds on C:: its folder's files and INFO's size and CRC. */
static void shots_bin(void)
{
    WIN32_FIND_DATAA found;
    HANDLE search;
    HANDLE file;
    DWORD count = 0;
    DWORD read = 0;

    probe_start("bin");
    probe_hex("attr", GetFileAttributesA("C:\\RECYCLED"));
    probe_end();
    search = FindFirstFileA("C:\\RECYCLED\\*.*", &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (found.cFileName[0] != '.') {
                probe_start("binf");
                probe_short_text("n", found.cFileName);
                probe_hex("a", found.dwFileAttributes);
                probe_u32("sz", found.nFileSizeLow);
                probe_end();
                count++;
            }
        } while (count < 32 && FindNextFileA(search, &found));
        FindClose(search);
    }
    file = CreateFileA("C:\\RECYCLED\\INFO", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                       NULL, OPEN_EXISTING, 0, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        ReadFile(file, shots_info, sizeof(shots_info), &read, NULL);
        CloseHandle(file);
    }
    probe_start("bininfo");
    probe_u32("open", (DWORD) (file != INVALID_HANDLE_VALUE));
    probe_u32("sz", read);
    probe_hex("crc", probe_crc32(0, shots_info, read));
    probe_end();
}

/* ---- copy B's setup (/prune, SHOTSP): the reference shown only what we will show --------- */

#define SHOTS_POLICIES "Software\\Microsoft\\Windows\\CurrentVersion\\Policies\\Explorer"
#define SHOTS_EXPLORER_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer"
#define SHOTS_PRINTER_ALL_ACCESS 0x000F000CUL
#define SHOTS_PRINTER_ENUM_LOCAL 2
#define SHOTS_SHELLNEW_MAX 32

typedef struct ShotsGuid
{
    DWORD d1;
    WORD d2;
    WORD d3;
    BYTE d4[8];
} ShotsGuid;

typedef LONG(WINAPI *ShotsCoInitialize)(LPVOID reserved);
typedef void(WINAPI *ShotsCoUninitialize)(void);
typedef LONG(WINAPI *ShotsCoCreate)(const ShotsGuid *clsid, LPVOID outer, DWORD context,
                                       const ShotsGuid *iid, LPVOID *object);
typedef LONG(WINAPI *ShotsMethodText)(LPVOID self, LPCSTR text);
typedef LONG(WINAPI *ShotsMethodQuery)(LPVOID self, const ShotsGuid *iid, LPVOID *object);
typedef ULONG(WINAPI *ShotsMethodRelease)(LPVOID self);
typedef LONG(WINAPI *ShotsMethodSave)(LPVOID self, const WORD *name, BOOL remember);
typedef BOOL(WINAPI *ShotsEnumPrinters)(DWORD flags, LPSTR name, DWORD level, LPBYTE buffer,
                                        DWORD size, LPDWORD needed, LPDWORD returned);
typedef BOOL(WINAPI *ShotsOpenPrinter)(LPSTR name, LPHANDLE printer, LPVOID defaults);
typedef BOOL(WINAPI *ShotsPrinterCall)(HANDLE printer);

/* CLSID_ShellLink, IID_IShellLinkA and IID_IPersistFile. */
static const ShotsGuid shots_clsid_link = {0x00021401UL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const ShotsGuid shots_iid_link = {0x000214EEUL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};
static const ShotsGuid shots_iid_file = {0x0000010BUL, 0, 0, {0xC0, 0, 0, 0, 0, 0, 0, 0x46}};

/* Inbox, The Microsoft Network, The Internet and Dial-Up Networking. */
static const char *const shots_namespace_gone[] = {
    "{00020D75-0000-0000-C000-000000000046}", "{00028B00-0000-0000-C000-000000000046}",
    "{FBF23B42-E3F0-101B-8488-00AA003E56F8}", "{992CFFA0-F557-101A-88EC-00DD010CCC48}", NULL};

static ShotsCoCreate shots_co_create;
static BYTE shots_printers[4096];
static char shots_shell_new[SHOTS_SHELLNEW_MAX][80];
static BYTE shots_picture[54 + 16 * 16 * 3];

/* One shortcut, made as Windows 95 makes them: IShellLinkA, then IPersistFile::Save. */
static void shots_link(const char *file, const char *target, const char *directory)
{
    LPVOID link = NULL;
    LPVOID persist = NULL;
    WORD wide[MAX_PATH];
    DWORD index;
    LONG saved = (LONG) -1;

    if (shots_co_create != NULL &&
        shots_co_create(&shots_clsid_link, NULL, 1, &shots_iid_link, &link) == 0 && link != NULL) {
        LPVOID *methods = *(LPVOID **) link;

        ((ShotsMethodText) methods[20])(link, target);
        if (directory != NULL) {
            ((ShotsMethodText) methods[9])(link, directory);
        }
        if (((ShotsMethodQuery) methods[0])(link, &shots_iid_file, &persist) == 0 &&
            persist != NULL) {
            LPVOID *file_methods = *(LPVOID **) persist;

            for (index = 0; file[index] != '\0' && index + 1 < MAX_PATH; index++) {
                wide[index] = (WORD) (BYTE) file[index];
            }
            wide[index] = 0;
            saved = ((ShotsMethodSave) file_methods[6])(persist, wide, TRUE);
            ((ShotsMethodRelease) file_methods[2])(persist);
        }
        ((ShotsMethodRelease) methods[2])(link);
    }
    probe_start("link");
    probe_short_text("f", shots_file_part(file));
    probe_hex("hr", (DWORD) saved);
    probe_end();
}

static void shots_policy(HKEY key, const char *name, DWORD value)
{
    DWORD before = 0;
    DWORD size = sizeof(before);
    DWORD type = 0;
    LONG had = RegQueryValueExA(key, (LPSTR) name, NULL, &type, (BYTE *) &before, &size);
    LONG set = RegSetValueExA(key, name, 0, REG_DWORD, (const BYTE *) &value, sizeof(value));

    probe_start("policy");
    probe_str("n", name);
    probe_u32("had", (DWORD) (had == ERROR_SUCCESS));
    probe_hex("was", had == ERROR_SUCCESS ? before : 0);
    probe_u32("t", type);
    probe_u32("set", (DWORD) (set == ERROR_SUCCESS));
    probe_end();
}

static void shots_policies(void)
{
    HKEY key;
    DWORD disposition = 0;

    if (RegCreateKeyExA(HKEY_CURRENT_USER, SHOTS_POLICIES, 0, "", 0, KEY_ALL_ACCESS, NULL, &key,
                        &disposition) != ERROR_SUCCESS) {
        probe_start("policy");
        probe_str("open", "fail");
        probe_end();
        return;
    }
    shots_policy(key, "NoNetHood", 1);
    shots_policy(key, "NoFind", 1);
    shots_policy(key, "NoSetFolders", 1);
    /* Every drive but C:; this machine has no A:, and D: is its empty CD-ROM drive. */
    shots_policy(key, "NoDrives", 0x03FFFFFBUL);
    RegCloseKey(key);
}

/* A namespace key's items listed (their CLSID's first part), then the ones we leave out
 * deleted. */
static void shots_namespace(const char *tag, const char *path)
{
    HKEY key;
    char name[64];
    char brief[9];
    DWORD index;
    DWORD part;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_ALL_ACCESS, &key) != ERROR_SUCCESS) {
        probe_start("ns");
        probe_str("p", tag);
        probe_str("open", "fail");
        probe_end();
        return;
    }
    for (index = 0; RegEnumKeyA(key, index, name, sizeof(name)) == ERROR_SUCCESS; index++) {
        for (part = 0; part < 8 && name[part + 1] != '\0'; part++) {
            brief[part] = name[part + 1];
        }
        brief[part] = '\0';
        probe_start("ns");
        probe_str("p", tag);
        probe_str("k", brief);
        probe_end();
    }
    for (index = 0; shots_namespace_gone[index] != NULL; index++) {
        LONG dropped = RegDeleteKeyA(key, shots_namespace_gone[index]);

        if (dropped != ERROR_FILE_NOT_FOUND) {
            for (part = 0; part < 8; part++) {
                brief[part] = shots_namespace_gone[index][part + 1];
            }
            brief[8] = '\0';
            probe_start("nsdel");
            probe_str("p", tag);
            probe_str("k", brief);
            probe_u32("ok", (DWORD) (dropped == ERROR_SUCCESS));
            probe_end();
        }
    }
    RegCloseKey(key);
}

/* Every printer deleted, as on a machine where none was ever installed. */
static void shots_no_printers(void)
{
    HMODULE spool = LoadLibraryA("WINSPOOL.DRV");
    ShotsEnumPrinters enum_printers =
        spool != NULL ? (ShotsEnumPrinters) GetProcAddress(spool, "EnumPrintersA") : NULL;
    ShotsOpenPrinter open_printer =
        spool != NULL ? (ShotsOpenPrinter) GetProcAddress(spool, "OpenPrinterA") : NULL;
    ShotsPrinterCall delete_printer =
        spool != NULL ? (ShotsPrinterCall) GetProcAddress(spool, "DeletePrinter") : NULL;
    ShotsPrinterCall close_printer =
        spool != NULL ? (ShotsPrinterCall) GetProcAddress(spool, "ClosePrinter") : NULL;
    DWORD needed = 0;
    DWORD returned = 0;
    DWORD index;
    LPVOID defaults[3];

    if (enum_printers == NULL || open_printer == NULL || delete_printer == NULL ||
        close_printer == NULL) {
        probe_start("printers");
        probe_str("spool", "none");
        probe_end();
        return;
    }
    if (enum_printers(SHOTS_PRINTER_ENUM_LOCAL, NULL, 1, shots_printers, sizeof(shots_printers),
                      &needed, &returned)) {
        for (index = 0; index < returned; index++) {
            /* PRINTER_INFO_1A: Flags, pDescription, pName, pComment. */
            LPSTR name = *(LPSTR *) (shots_printers + index * 16 + 8);
            HANDLE printer = NULL;
            BOOL opened;
            BOOL deleted = FALSE;

            /* PRINTER_DEFAULTSA: pDatatype, pDevMode, DesiredAccess. */
            defaults[0] = NULL;
            defaults[1] = NULL;
            defaults[2] = (LPVOID) SHOTS_PRINTER_ALL_ACCESS;
            opened = open_printer(name, &printer, defaults);
            if (opened) {
                deleted = delete_printer(printer);
                close_printer(printer);
            }
            probe_start("printer");
            probe_short_text("n", name);
            probe_u32("open", (DWORD) opened);
            probe_u32("del", (DWORD) deleted);
            probe_end();
        }
    }
    returned = 0;
    enum_printers(SHOTS_PRINTER_ENUM_LOCAL, NULL, 1, shots_printers, sizeof(shots_printers),
                  &needed, &returned);
    probe_start("printers");
    probe_u32("left", returned);
    probe_end();
    if (returned != 0) {
        probe_start("device");
        probe_u32("cleared", (DWORD) WriteProfileStringA("windows", "device", NULL));
        probe_end();
    }
}

static void shots_drop_key(HKEY root, const char *path, const char *tag)
{
    probe_start("keydrop");
    probe_str("n", tag);
    probe_u32("ok", (DWORD) (RegDeleteKeyA(root, path) == ERROR_SUCCESS));
    probe_end();
}

/* A key's values as keyval lines (when=tag), so the reference's settings are on record. */
static void shots_show_values(HKEY root, const char *path, const char *tag)
{
    HKEY key;
    DWORD count;
    DWORD index;
    BYTE data[64];
    DWORD size;
    DWORD type;

    if (RegOpenKeyExA(root, path, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        probe_start("keyval");
        probe_str("when", tag);
        probe_str("open", "fail");
        probe_end();
        return;
    }
    count = shots_value_names(key);
    for (index = 0; index < count; index++) {
        size = sizeof(data);
        type = 0;
        if (RegQueryValueExA(key, shots_names[index], NULL, &type, data, &size) ==
            ERROR_SUCCESS) {
            shots_value_line(tag, shots_names[index], type, data, size);
        }
    }
    RegCloseKey(key);
}

/* File > New's types: every ShellNew key but the text document's goes. */
static void shots_shell_new_prune(void)
{
    char name[64];
    char sub[64];
    char path[80];
    DWORD found = 0;
    DWORD index;
    DWORD inner;
    HKEY key;

    for (index = 0; RegEnumKeyA(HKEY_CLASSES_ROOT, index, name, sizeof(name)) == ERROR_SUCCESS;
         index++) {
        if (name[0] != '.' || lstrlenA(name) > 20) {
            continue;
        }
        lstrcpyA(path, name);
        lstrcatA(path, "\\ShellNew");
        if (RegOpenKeyExA(HKEY_CLASSES_ROOT, path, 0, KEY_READ, &key) == ERROR_SUCCESS) {
            RegCloseKey(key);
            if (found < SHOTS_SHELLNEW_MAX) {
                lstrcpyA(shots_shell_new[found++], path);
            }
        }
        if (RegOpenKeyExA(HKEY_CLASSES_ROOT, name, 0, KEY_READ, &key) != ERROR_SUCCESS) {
            continue;
        }
        for (inner = 0; RegEnumKeyA(key, inner, sub, sizeof(sub)) == ERROR_SUCCESS; inner++) {
            HKEY deeper;

            if (lstrlenA(name) + lstrlenA(sub) + 11 > (int) sizeof(path)) {
                continue;
            }
            lstrcpyA(path, name);
            lstrcatA(path, "\\");
            lstrcatA(path, sub);
            lstrcatA(path, "\\ShellNew");
            if (RegOpenKeyExA(HKEY_CLASSES_ROOT, path, 0, KEY_READ, &deeper) == ERROR_SUCCESS) {
                RegCloseKey(deeper);
                if (found < SHOTS_SHELLNEW_MAX) {
                    lstrcpyA(shots_shell_new[found++], path);
                }
            }
        }
        RegCloseKey(key);
    }
    for (index = 0; index < found; index++) {
        int keep = shots_shell_new[index][1] == 't' && shots_shell_new[index][2] == 'x' &&
                   shots_shell_new[index][3] == 't' && shots_shell_new[index][4] == '\\';

        probe_start("shellnew");
        probe_short_text("k", shots_shell_new[index]);
        if (keep) {
            probe_u32("kept", 1);
        } else {
            probe_u32("del",
                      (DWORD) (RegDeleteKeyA(HKEY_CLASSES_ROOT, shots_shell_new[index]) ==
                               ERROR_SUCCESS));
        }
        probe_end();
    }
}

/* 24 August 1996, 10:30, local time: the fixture's files' stamps. */
static void shots_fold_stamp(FILETIME *stamp)
{
    SYSTEMTIME when;
    FILETIME local;

    probe_zero(&when, sizeof(when));
    when.wYear = 1996;
    when.wMonth = 8;
    when.wDay = 24;
    when.wHour = 10;
    when.wMinute = 30;
    SystemTimeToFileTime(&when, &local);
    LocalFileTimeToFileTime(&local, stamp);
}

static void shots_fold_times(const char *path)
{
    FILETIME stamp;
    HANDLE file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

    if (file != INVALID_HANDLE_VALUE) {
        shots_fold_stamp(&stamp);
        SetFileTime(file, &stamp, &stamp, &stamp);
        CloseHandle(file);
    }
}

static void shots_fold_file(const char *name, const BYTE *data, DWORD size, DWORD attributes)
{
    char path[MAX_PATH];
    HANDLE file;
    DWORD written = 0;

    lstrcpyA(path, "C:\\W95T\\FOLD\\");
    lstrcatA(path, name);
    /* Made again over an earlier run's: a read-only file refuses CREATE_ALWAYS. */
    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, data, size, &written, NULL);
        CloseHandle(file);
        shots_fold_times(path);
        if (attributes != 0) {
            SetFileAttributesA(path, attributes);
        }
    }
    probe_start("fold");
    probe_short_text("f", name);
    probe_u32("sz", written);
    probe_end();
}

/* A 16x16 picture of our own: a teal and white checkerboard of 4-pixel squares. */
static void shots_fold_picture(void)
{
    DWORD x;
    DWORD y;
    BYTE *pixel = shots_picture + 54;

    shots_picture[0] = 'B';
    shots_picture[1] = 'M';
    shots_put(shots_picture + 2, sizeof(shots_picture));
    shots_put(shots_picture + 10, 54);
    shots_put(shots_picture + 14, 40);
    shots_put(shots_picture + 18, 16);
    shots_put(shots_picture + 22, 16);
    shots_picture[26] = 1;
    shots_picture[28] = 24;
    shots_put(shots_picture + 34, 16 * 16 * 3);
    for (y = 0; y < 16; y++) {
        for (x = 0; x < 16; x++) {
            int teal = ((x / 4) + (y / 4)) % 2 == 0;

            pixel[0] = (BYTE) (teal ? 0x80 : 0xFF);
            pixel[1] = (BYTE) (teal ? 0x80 : 0xFF);
            pixel[2] = (BYTE) (teal ? 0x00 : 0xFF);
            pixel += 3;
        }
    }
    shots_fold_file("Picture.bmp", shots_picture, sizeof(shots_picture), 0);
}

/* C:\W95T\FOLD: one of each kind of entry, with fixed sizes and stamps. */
static void shots_fold_make(void)
{
    static const char readme[] = "Forever95 fixture folder.\r\n";
    static const char other[] = "Another text.\r\n";
    static const BYTE data[8] = {'Q', '8', '5', 0, 1, 2, 3, 4};

    probe_start("fold");
    probe_u32("dir", (DWORD) CreateDirectoryA("C:\\W95T\\FOLD", NULL));
    probe_u32("sub", (DWORD) CreateDirectoryA("C:\\W95T\\FOLD\\Sub Folder", NULL));
    probe_end();
    shots_fold_file("Readme.txt", (const BYTE *) readme, sizeof(readme) - 1, 0);
    shots_fold_file("A long file name for testing.txt", (const BYTE *) other,
                    sizeof(other) - 1, 0);
    shots_fold_file("Data.q85", data, sizeof(data), 0);
    shots_fold_file("Hidden.txt", (const BYTE *) other, sizeof(other) - 1,
                    FILE_ATTRIBUTE_HIDDEN);
    shots_fold_file("ReadOnly.txt", (const BYTE *) other, sizeof(other) - 1,
                    FILE_ATTRIBUTE_READONLY);
    shots_fold_picture();
    probe_start("fold");
    probe_str("f", "TOOL.EXE");
    probe_u32("copied", (DWORD) CopyFileA("C:\\W95T\\OUT\\BIN\\Q01CREAT.EXE",
                                          "C:\\W95T\\FOLD\\TOOL.EXE", FALSE));
    probe_end();
    shots_fold_times("C:\\W95T\\FOLD\\TOOL.EXE");
    shots_link("C:\\W95T\\FOLD\\Shortcut to Readme.lnk", "C:\\W95T\\FOLD\\Readme.txt",
               "C:\\W95T\\FOLD");
    shots_fold_times("C:\\W95T\\FOLD\\Shortcut to Readme.lnk");
}

static void shots_prune(void)
{
    HMODULE ole;
    ShotsCoInitialize co_initialize;
    ShotsCoUninitialize co_uninitialize;

    if (GetFileAttributesA("C:\\W95T\\COPYB.TXT") == 0xFFFFFFFFUL) {
        /* Not the copy made for Explorer's pictures: the reference itself stays as it is. */
        probe_start("prune");
        probe_u32("marker", 0);
        probe_end();
        return;
    }
    shots_policies();
    shots_namespace("desktop", SHOTS_EXPLORER_KEY "\\Desktop\\NameSpace");
    shots_namespace("computer", SHOTS_EXPLORER_KEY "\\MyComputer\\NameSpace");
    shots_no_printers();
    shots_drop_key(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY "\\RunMRU", "RunMRU");
    shots_drop_key(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY "\\RecentDocs", "RecentDocs");
    shots_drop_key(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY "\\Streams", "Streams");
    shots_show_values(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY, "explorer");
    shots_show_values(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY "\\StuckRects", "stuckrects");
    shots_show_values(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY "\\Shell Folders", "folders");
    shots_show_values(HKEY_CURRENT_USER, "Control Panel\\Desktop", "desktop");
    shots_shell_new_prune();
    ole = LoadLibraryA("OLE32.DLL");
    co_initialize = ole != NULL ? (ShotsCoInitialize) GetProcAddress(ole, "CoInitialize") : NULL;
    co_uninitialize =
        ole != NULL ? (ShotsCoUninitialize) GetProcAddress(ole, "CoUninitialize") : NULL;
    shots_co_create = ole != NULL ? (ShotsCoCreate) GetProcAddress(ole, "CoCreateInstance") : NULL;
    if (co_initialize != NULL) {
        co_initialize(NULL);
    }
    CreateDirectoryA("C:\\WINDOWS\\Start Menu\\Programs\\Accessories\\Games", NULL);
    shots_link("C:\\WINDOWS\\Start Menu\\Programs\\Accessories\\Games\\FreeCell.lnk",
               "C:\\GAMES\\FREECELL.EXE", "C:\\GAMES");
    shots_link("C:\\WINDOWS\\Start Menu\\Programs\\Accessories\\Games\\Minesweeper.lnk",
               "C:\\GAMES\\WINMINE.EXE", "C:\\GAMES");
    shots_link("C:\\WINDOWS\\Start Menu\\Programs\\Accessories\\Games\\Solitaire.lnk",
               "C:\\GAMES\\SOL.EXE", "C:\\GAMES");
    shots_link("C:\\WINDOWS\\Start Menu\\Programs\\Gallery.lnk", "C:\\GALLERY\\GALLERY.EXE",
               "C:\\GALLERY");
    shots_fold_make();
    if (co_uninitialize != NULL) {
        co_uninitialize();
    }
    probe_start("prune");
    probe_str("done", "1");
    probe_end();
}

/* A pointer step's action, spelt in the entry: NULL moves only. */
/* ---- run 11: readouts, documents, keys, and what a deadline leaves ------------------- */

/* A readout of the control inside the frontmost window of class entry->text, labelled with
 * entry->extra (the shot it goes with). */
static void shots_readout(const ShotsEntry *entry)
{
    switch (entry->act) {
        case ShotsHeader:
            probe_header_lines(entry->extra, probe_kid_of(entry->text, "SysHeader32"));
            break;
        case ShotsToolbar:
            probe_toolbar_lines(entry->extra, probe_kid_of(entry->text, "ToolbarWindow32"));
            break;
        case ShotsStatus:
            probe_status_lines(entry->extra, probe_kid_of(entry->text, "msctls_statusbar32"));
            break;
        case ShotsTreeView:
            probe_tree_lines(entry->extra, probe_kid_of(entry->text, "SysTreeView32"));
            break;
        default:
            probe_tip_lines(entry->extra);
            break;
    }
}

/* Document entry->text followed by two digits and .TXT. */
static void shots_document_name(const ShotsEntry *entry, DWORD number, char *name)
{
    char digits[3];

    digits[0] = (char) ('0' + number / 10 % 10);
    digits[1] = (char) ('0' + number % 10);
    digits[2] = '\0';
    lstrcpyA(name, entry->text);
    lstrcatA(name, digits);
    lstrcatA(name, ".TXT");
}

/* entry->a documents made empty and added to Recent, one after the other. */
static void shots_recent_many(const ShotsEntry *entry)
{
    HMODULE shell = LoadLibraryA("SHELL32.DLL");
    ShotsAddRecent add =
        shell != NULL ? (ShotsAddRecent) GetProcAddress(shell, "SHAddToRecentDocs") : NULL;
    DWORD number;
    DWORD made = 0;
    char name[MAX_PATH];

    for (number = 1; number <= (DWORD) entry->a; number++) {
        HANDLE file;

        shots_document_name(entry, number, name);
        file = CreateFileA(name, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE) {
            CloseHandle(file);
            made++;
        }
        if (add != NULL) {
            add(SHOTS_SHARD_PATH, name);
        }
    }
    probe_start("recentn");
    probe_short_text("f", shots_file_part(entry->text));
    probe_u32("n", (DWORD) entry->a);
    probe_u32("made", made);
    probe_u32("ok", (DWORD) (add != NULL));
    probe_end();
}

/* Recent emptied, as SHAddToRecentDocs(0, NULL) does, and shots_recent_many's files gone. */
static void shots_recent_clear(const ShotsEntry *entry)
{
    HMODULE shell = LoadLibraryA("SHELL32.DLL");
    ShotsAddRecent add =
        shell != NULL ? (ShotsAddRecent) GetProcAddress(shell, "SHAddToRecentDocs") : NULL;
    DWORD number;
    DWORD gone = 0;
    char name[MAX_PATH];

    if (add != NULL) {
        add(0, NULL);
    }
    for (number = 1; number <= (DWORD) entry->a; number++) {
        shots_document_name(entry, number, name);
        if (DeleteFileA(name)) {
            gone++;
        }
    }
    probe_start("recentx");
    probe_u32("ok", (DWORD) (add != NULL));
    probe_u32("gone", gone);
    probe_end();
}

/* The first ShotsFinally after the current entry, or 0 when the script has none. */
static DWORD shots_finally_entry(void)
{
    DWORD index;

    for (index = shots_entry + 1; shots_script[index].act != ShotsEnd; index++) {
        if (shots_script[index].act == ShotsFinally) {
            return index;
        }
    }
    return 0;
}

static BOOL CALLBACK shots_let_go_one(HWND window, LPARAM lparam)
{
    DWORD pid = 0;
    char name[32];

    GetWindowThreadProcessId(window, &pid);
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (shots_shell_pid != 0 && pid == shots_shell_pid && IsWindowVisible(window) &&
        (lstrcmpA(name, "#32770") == 0 || lstrcmpA(name, "CabinetWClass") == 0)) {
        PostMessageA(window, WM_CLOSE, 0, 0);
        (*(DWORD *) lparam)++;
    }
    return TRUE;
}

/* What a mode cut short by the deadline may leave: buttons and keys held, a menu open, the
 * shell's boxes and folder windows, the driven program. */
static void shots_let_go(void)
{
    DWORD closed = 0;

    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
    mouse_event(MOUSEEVENTF_RIGHTUP, 0, 0, 0, 0);
    shots_vk(VK_SHIFT, 1);
    shots_vk(VK_CONTROL, 1);
    shots_vk(VK_MENU, 1);
    shots_tap(VK_ESCAPE);
    shots_tap(VK_ESCAPE);
    EnumWindows(shots_let_go_one, (LPARAM) &closed);
    shots_close();
    probe_start("letgo");
    probe_u32("entry", shots_entry);
    probe_u32("closed", closed);
    probe_end();
}

static DWORD shots_action(const char *word)
{
    if (word == NULL) {
        return SHOTS_MOVE;
    }
    if (word[0] == 'c') {
        return SHOTS_CLICK;
    }
    if (word[0] == 'd') {
        return SHOTS_DOUBLE;
    }
    return word[0] == 'r' ? SHOTS_RIGHT : SHOTS_MOVE;
}

/* One entry; answers 1 when the script may go on to the next. */

/* A control of the frontmost window of a class, its list dropped or folded. */
static void shots_drop(const ShotsEntry *entry)
{
    HWND window = shots_frontmost(entry->text);
    HWND control = window != NULL ? GetDlgItem(window, entry->a) : NULL;
    LRESULT answer = 0;

    if (control != NULL) {
        answer = SendMessageA(control, CB_SHOWDROPDOWN, (WPARAM) entry->b, 0);
    }
    probe_start("drop");
    probe_s32("id", entry->a);
    probe_u32("found", (DWORD) (control != NULL));
    probe_s32("r", (long) answer);
    probe_end();
}

/* A command posted to the frontmost window of a class, as a toolbar button's click is. */
static void shots_command(const ShotsEntry *entry)
{
    HWND window = shots_frontmost(entry->text);

    if (window != NULL) {
        PostMessageA(window, WM_COMMAND, (WPARAM) entry->a, 0);
    }
    probe_start("command");
    probe_s32("id", entry->a);
    probe_u32("found", (DWORD) (window != NULL));
    probe_end();
}

/* The frontmost window of a class made a given size, where it is. */
static void shots_size_of(const ShotsEntry *entry)
{
    HWND window = shots_frontmost(entry->text);
    RECT rect;

    probe_zero(&rect, sizeof(rect));
    if (window != NULL) {
        SetWindowPos(window, NULL, 0, 0, entry->a, entry->b, SWP_NOZORDER | SWP_NOMOVE);
        GetWindowRect(window, &rect);
    }
    probe_start("sizeof");
    probe_u32("found", (DWORD) (window != NULL));
    probe_rect("r", &rect);
    probe_end();
}

/* StuckRects' Settings, every byte, twelve to a field. */
static void shots_stuck(const ShotsEntry *entry)
{
    static const char digits[] = "0123456789ABCDEF";
    HKEY key;
    BYTE data[96];
    char hex[28];
    DWORD size = sizeof(data);
    DWORD type = 0;
    DWORD offset;
    DWORD index;

    probe_start("stuck");
    probe_u32("when", (DWORD) entry->a);
    if (RegOpenKeyExA(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY "\\StuckRects", 0, KEY_READ, &key) !=
        ERROR_SUCCESS) {
        probe_str("open", "fail");
        probe_end();
        return;
    }
    if (RegQueryValueExA(key, "Settings", NULL, &type, data, &size) != ERROR_SUCCESS) {
        size = 0;
    }
    RegCloseKey(key);
    probe_u32("type", type);
    probe_u32("size", size);
    probe_end();
    for (offset = 0; offset < size; offset += 12) {
        for (index = 0; index < 12 && offset + index < size; index++) {
            hex[2 * index] = digits[data[offset + index] >> 4];
            hex[2 * index + 1] = digits[data[offset + index] & 15];
        }
        hex[2 * index] = '\0';
        probe_start("stuckb");
        probe_u32("when", (DWORD) entry->a);
        probe_u32("at", offset);
        probe_str("b", hex);
        probe_end();
    }
}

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
        case ShotsHere:
            if (entry->act == ShotsShot) {
                shots_park();
            }
            probe_start("state");
            probe_str("f", entry->text);
            probe_str("what", entry->extra);
            probe_end();
            if (shots_explorer) {
                probe_shot2(entry->text, shots_shell_pid, shots_pid, PROBE_SHOT_EVERY);
            } else {
                probe_shot(entry->text, shots_pid);
            }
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
        case ShotsShell:
            return shots_shell();
        case ShotsPause:
            shots_pause++;
            if (shots_pause < (DWORD) entry->a) {
                return 0;
            }
            shots_pause = 0;
            return 1;
        case ShotsAt:
            shots_pointer_to(entry->a, entry->b);
            shots_button(shots_action(entry->extra));
            return 1;
        case ShotsMenuAt: {
            RECT rect;
            DWORD index = (DWORD) entry->b;

            if (entry->b < 0) {
                HMENU menu = probe_menu_handle((DWORD) entry->a);
                int count = menu != NULL ? GetMenuItemCount(menu) : 0;

                index = (DWORD) (count + entry->b);
            }
            shots_point_rect(probe_menu_item_rect((DWORD) entry->a, index, &rect), &rect,
                             shots_action(entry->extra), "menu");
            return 1;
        }
        case ShotsMenuNamed:
            shots_menu_named(entry);
            return 1;
        case ShotsListAt: {
            RECT rect;

            shots_point_rect(probe_list_item_rect(entry->text, (DWORD) entry->a, &rect), &rect,
                             (DWORD) entry->b, entry->text);
            return 1;
        }
        case ShotsTaskAt:
            shots_task_at(entry);
            return 1;
        case ShotsKidAt:
        case ShotsKidCorner:
            shots_kid_at(entry);
            return 1;
        case ShotsDown:
            if (shots_subject_in_front()) {
                shots_vk((BYTE) entry->a, 0);
            }
            return 1;
        case ShotsUp:
            shots_vk((BYTE) entry->a, 1);
            return 1;
        case ShotsWaitFor:
            return shots_wait_for(entry);
        case ShotsOpen:
            shots_open(entry);
            return 1;
        case ShotsCloseAll:
            shots_close_all(entry);
            return 1;
        case ShotsFrontOf:
            shots_front_of(entry);
            return 1;
        case ShotsRecent:
            shots_recent(entry);
            return 1;
        case ShotsLaunchLine:
            shots_launch_line(entry);
            return 1;
        case ShotsTree:
            shots_tree(entry);
            return 1;
        case ShotsBin:
            shots_bin();
            return 1;
        case ShotsPrune:
            shots_prune();
            return 1;
        case ShotsDrop:
            shots_drop(entry);
            return 1;
        case ShotsCommand:
            shots_command(entry);
            return 1;
        case ShotsSizeOf:
            shots_size_of(entry);
            return 1;
        case ShotsStuck:
            shots_stuck(entry);
            return 1;
        case ShotsDownHere:
            mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
            return 1;
        case ShotsFinally:
            shots_in_finally = 1;
            return 1;
        case ShotsHeader:
        case ShotsToolbar:
        case ShotsStatus:
        case ShotsTreeView:
        case ShotsTips:
            shots_readout(entry);
            return 1;
        case ShotsUpHere:
            mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);
            return 1;
        case ShotsRecentMany:
            shots_recent_many(entry);
            return 1;
        case ShotsRecentClear:
            shots_recent_clear(entry);
            return 1;
        case ShotsDropKey:
            shots_drop_key(HKEY_CURRENT_USER, entry->text, entry->extra);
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
    if (GetTickCount() - shots_started > SHOTS_DEADLINE_MS && entry->act != ShotsWaitExit &&
        !shots_in_finally && shots_finally_entry() != 0) {
        /* Out of time in a mode with a tail: let go of everything, then run the tail. */
        DWORD tail = shots_finally_entry();

        probe_start("deadline");
        probe_u32("entry", shots_entry);
        probe_u32("tail", tail);
        probe_end();
        shots_let_go();
        shots_in_finally = 1;
        shots_entry = tail;
        return;
    }
    if (GetTickCount() - shots_started >
            (shots_in_finally ? SHOTS_DEADLINE_MS + SHOTS_TAIL_MS : SHOTS_DEADLINE_MS) &&
        entry->act != ShotsWaitExit) {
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
    } else if (probe_has_argument("/regedit6")) {
        id = "SHOTSR6";
        shots_script = shots_regedit6;
    } else if (probe_has_argument("/regedit5")) {
        id = "SHOTSR5";
        shots_script = shots_regedit5;
    } else if (probe_has_argument("/regedit4")) {
        id = "SHOTSR4";
        shots_script = shots_regedit4;
    } else if (probe_has_argument("/regedit3")) {
        id = "SHOTSR3";
        shots_script = shots_regedit3;
    } else if (probe_has_argument("/regedit2")) {
        id = "SHOTSR2";
        shots_script = shots_regedit2;
    } else if (probe_has_argument("/regedit")) {
        id = "SHOTSR";
        shots_script = shots_regedit;
    } else if (probe_has_argument("/taskman")) {
        id = "SHOTST";
        shots_script = shots_taskman;
    } else if (probe_has_argument("/prune")) {
        id = "SHOTSP";
        shots_script = shots_prune_script;
    } else {
        shots_explorer = 1;
        if (probe_has_argument("/startctx")) {
            id = "SHOTSD3";
            shots_script = shots_start_context;
        } else if (probe_has_argument("/taskbar2")) {
            id = "SHOTSA5";
            shots_script = shots_taskbar2;
        } else if (probe_has_argument("/open3")) {
            id = "SHOTSE5";
            shots_script = shots_open_box3;
        } else if (probe_has_argument("/taskprops")) {
            id = "SHOTSA6";
            shots_script = shots_task_props;
        } else if (probe_has_argument("/views2")) {
            id = "SHOTSW3";
            shots_script = shots_views2;
        } else if (probe_has_argument("/desktop2")) {
            id = "SHOTSD2";
            shots_script = shots_desktop2;
        } else if (probe_has_argument("/desktop")) {
            id = "SHOTSD";
            shots_script = shots_desktop;
        } else if (probe_has_argument("/startmouse")) {
            id = "SHOTSS";
            shots_script = shots_start_mouse;
        } else if (probe_has_argument("/startkeys")) {
            id = "SHOTSS2";
            shots_script = shots_start_keys;
        } else if (probe_has_argument("/startdocs")) {
            id = "SHOTSS3";
            shots_script = shots_start_docs;
        } else if (probe_has_argument("/startboxes")) {
            id = "SHOTSS4";
            shots_script = shots_start_boxes;
        } else if (probe_has_argument("/folders")) {
            id = "SHOTSW";
            shots_script = shots_folders;
        } else if (probe_has_argument("/views")) {
            id = "SHOTSW2";
            shots_script = shots_views;
        } else if (probe_has_argument("/fixture")) {
            id = "SHOTSV";
            shots_script = shots_fold_window;
        } else if (probe_has_argument("/fixmenus")) {
            id = "SHOTSV2";
            shots_script = shots_fold_menus;
        } else if (probe_has_argument("/fixview")) {
            id = "SHOTSV3";
            shots_script = shots_fold_view;
        } else if (probe_has_argument("/open2")) {
            id = "SHOTSE4";
            shots_script = shots_open_box2;
        } else if (probe_has_argument("/open")) {
            id = "SHOTSE";
            shots_script = shots_open_box;
        } else if (probe_has_argument("/regfiles")) {
            id = "SHOTSE2";
            shots_script = shots_reg_files;
        } else if (probe_has_argument("/save")) {
            id = "SHOTSE3";
            shots_script = shots_save_box;
        } else if (probe_has_argument("/taskbar")) {
            id = "SHOTSA";
            shots_script = shots_taskbar;
        } else if (probe_has_argument("/tips")) {
            id = "SHOTSA2";
            shots_script = shots_tips;
        } else if (probe_has_argument("/taskmenu")) {
            id = "SHOTSA3";
            shots_script = shots_task_menu;
        } else if (probe_has_argument("/alttab")) {
            id = "SHOTSA4";
            shots_script = shots_alt_tab;
        } else if (probe_has_argument("/delete2")) {
            id = "SHOTSB3";
            shots_script = shots_delete2;
        } else if (probe_has_argument("/delete")) {
            id = "SHOTSB";
            shots_script = shots_delete;
        } else if (probe_has_argument("/recycle")) {
            id = "SHOTSB2";
            shots_script = shots_recycle;
        } else {
            shots_explorer = 0;
        }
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
    if (!shots_explorer) {
        /* The Explorer modes' screen has a taskbar where this would sit, on its clock. */
        shots_own = CreateWindowExA(WS_EX_TOOLWINDOW, "W95T_SHOTS", "", WS_POPUP | WS_BORDER |
                                    WS_VISIBLE, 600, 440, 30, 30, NULL, NULL, instance, NULL);
    }
    shots_started = GetTickCount();
    SetTimer(shots_timer_window, SHOTS_TIMER, SHOTS_TICK_MS, NULL);
    while (GetMessageA(&message, NULL, 0, 0)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    probe_check(shots_process.hProcess == NULL, "closed");
    probe_finish();
}
