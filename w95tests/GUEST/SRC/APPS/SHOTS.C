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
 * Run 11's modes for the desktop, the Start menu, the taskbar and the Registry
 * Editor, each with what it puts back in its tail:
 *   /prune2   (SHOTSP2): the rest of copy B's setup, after /prune and only with
 *             C:\W95T\COPYB.TXT: the fixtures C:\W95T\FIX11 (files of 1023 bytes
 *             to 1 MB, folders of 0 to 40 items, the bin's odd files), Recent
 *             emptied, StuckRects deleted, Start's Suspend hidden;
 *   /desktop4, /desktop5 (SHOTSD4, D5): desktop labels across the wrap limit in
 *             each state; icons moved off the grid, then Line up Icons;
 *   /startdocs2, /startwide (SHOTSS5, S6): Documents with 25 documents; the
 *             cascades' widths, two chains of folders opened level by level;
 *   /taskmenu2 (SHOTSA7): the band's menu after Minimize All and a window's
 *             return, the clock's menu, a minimized and a maximized window's
 *             button menus;
 *   /taskprops2, /smallicons, /autohide (SHOTSA8, A10, A9): Taskbar
 *             Properties' options applied one at a time and read back, the
 *             small-icon Start menu and Run box, the hidden bar watched as the
 *             pointer leaves and comes back;
 *   /regbrowse (SHOTSR12): the Registry Editor's Browse... under NoNetHood;
 *   /regconnect, /regexport, /regimport, /regvalues, /regbinary, /regnames,
 *             /regfind (SHOTSR7, R8, R9, R10, R13, R14, R11), under Program
 *             Manager: Connect Network Registry's refusals and Browse...; Export
 *             and REGEDIT /e; Import and REGEDIT /s; the value editors; the binary
 *             editor and the value delete box; a rename onto a taken name and New
 *             String Value; Copy Key Name, and Find run to the registry's end.
 *   /regdword (SHOTSR15, run 12): the DWORD editor in decimal with eleven nines typed, then
 *             4294967296, each read and photographed before Enter, the value read back after.
 * Run 11's folder, Open box and bin modes, on copy B with SHOTSP2's fixtures under
 * C:\W95T\FIX11. Each drops Explorer's Streams first, so that its folders open as they would
 * the first time, and gives the folder window the bars a fresh one has; its scratch folders it
 * makes and removes itself, and its tail puts back what it changed. Without C:\W95T\COPYB.TXT
 * they say "skip|nocopyb" and pass:
 *   /firstopen (SHOTSV4): folders of 40 down to 0 items opened one after another, and Notepad
 *             after them: each window's first size and the cascade they share;
 *   /views3, /views4 (SHOTSW4, W13): the fixture folder 600 wide in small icons, list and
 *             details, its header and columns read, its header clicked, Name's divider dragged
 *             and double-clicked; C:\W95T in small icons, list and details;
 *   /toolbar, /tbtips (SHOTSW5, W14): the folder toolbar read with nothing and with an item
 *             selected, its view buttons, the address box by F4, dropped and picked; each
 *             button's tooltip;
 *   /sizes (SHOTSW6): My Computer's drive beside GetDiskFreeSpaceA, then the sizes fixture:
 *             the status bar with nothing, each file and everything selected, its Size column;
 *   /rename, /rename2, /rename3 (SHOTSW7, W15, W16): a name taken, a colon, a slow second
 *             click; the edit growing as a long name is typed, an empty name, an extension
 *             dropped; New Text Document, and New Folder twice;
 *   /typeahead (SHOTSW8): F, then 2 after 0.5 to 2 s;
 *   /arrange, /arrange2 (SHOTSW9, W17): by type, date, size and name; Line up Icons after an
 *             icon is put off the grid, a new file without and with Auto Arrange;
 *   /rubber (SHOTSW10): a rubber band in each view photographed while dragged, and with Ctrl;
 *   /selmenus, /selmenus2 (SHOTSW11, W18): an item's own menu and the File menu for a
 *             document (Edit too), a program, a shortcut, a picture, a folder, two documents
 *             and My Computer's drive;
 *   /binmenus (SHOTSW12): the Recycle Bin's File, Edit and View menus and the About box;
 *   /windows, /windows2, /windows3 (SHOTSV5, W19, W20): seventeen folder windows,
 *             ShellExecuteA's answers and times and the shell's threads; a folder already
 *             open opened five more ways; Backspace and My Computer's drive onto windows
 *             already open;
 *   /open4, /open5, /open6 (SHOTSE6, E7, W21): Notepad's Open box: an item's, the list's and
 *             Shift+F10's menus, Create New Folder and Up One Level; details, its header read
 *             and clicked, kept or not for the next box; the toolbar's tooltips, Look In;
 *   /streams (SHOTSV6): the fixture folder changed every way a stream keeps, closed, Streams
 *             and Explorer's values read, opened again;
 *   /restore, /bin2, /bin3 (SHOTSB4, B5, W22): Restore plainly, into a folder gone and onto a
 *             name taken; a read-only file and a program deleted together, files without and
 *             with a four-letter extension, C:\RECYCLED's names and INFO's bytes, the bin wide
 *             in details, the files restored; Shift+Del answered Yes, the numbering after
 *             Explorer's Empty, and the bin's DefaultIcon around it.
 * Run 12's WordPad modes, from SHOTS12.EXE on copy B's boot M (Program Manager, no printer,
 * Paint's modes before them); without C:\W95T\COPYB.TXT each says "skip|nocopyb" and passes,
 * since WordPad writes HKCR at every start. Each traces the printers first, closes any
 * WordPad left over, keeps Recent, the clipboard and Applets\WordPad (the clipboard then
 * emptied, whatever it held), starts C:\Program Files\Accessories\WORDPAD.EXE by its quoted path
 * and puts its frame at 40,40 560x380; its tail closes WordPad (a "Save changes" box answered
 * No), puts the key, the clipboard and Recent back, and removes the folder it saved in:
 *   /wpmenus  (SHOTSWP): WordPad as it starts, its six menus, the Edit menu with text selected,
 *             Exit's "Save changes" box, and what WordPad writes to its key when it ends;
 *   /wpboxes  (SHOTSWP2): the format bar's font and size lists dropped and read, Format's Font,
 *             Paragraph and Tabs boxes (the Tabs box empty and with a position typed), Insert's
 *             Date and Time list read;
 *   /wppreview (SHOTSWP3): Print Preview with no printer, and View's Options on its six tabs;
 *   /wpobjects (SHOTSWP4): Paste Special with WordPad's own text on the clipboard, Insert
 *             Object with Paint registered, File's New box and the Open box's types, each list
 *             read;
 *   /wprtf, /wptext (SHOTSWP5, WP6): "Alpha Beta" with Beta bold, a 1" indent, a 2" tab stop
 *             and a bullet, saved as RTF; then saved as a Text Document, and saved again
 *             through the box WordPad shows for a text document that holds formatting; each
 *             file's bytes read.
 * Run 12's Paint modes, from SHOTS12.EXE on copy B (Paint rewrites HKCR at every start, so
 * never on the reference copy: without C:\W95T\COPYB.TXT they say "skip|nocopyb" and pass).
 * Each starts "C:\Program Files\Accessories\MSPAINT.EXE" (quoted) at its first start, with
 * Applets\Paint kept and put back after Paint's exit, the clipboard kept, emptied unless it
 * holds text, and put back, and Recent kept where a file box is used; its frame at 20,20
 * 560x410; it draws with the tool box, the colour box and the canvas at points of the frame's
 * client, and its close answers Paint's "Save changes" box No. On copy B's boot M, under
 * Program Manager:
 *   /paintmenus (SHOTSPA): the launch between two laps, the fresh window, its six menus and
 *             View's Zoom, a line drawn, the File menu again and Set As Wallpaper's "save
 *             first" box answered Cancel; what Paint wrote at its exit;
 *   /paintimage (SHOTSPA2): Attributes as it opens, then 160x120; Flip and Rotate as it
 *             opens, applied; Stretch and Skew at 50% and 20 degrees; Black and white and
 *             its question answered Yes;
 *   /paintzoom (SHOTSPA3): 400% with the thumbnail at its first show, Zoom's menu there,
 *             Custom Zoom, the grid; Invert Colors, F4, Undo and F4 again, the Edit menu
 *             between;
 *   /painttools (SHOTSPA4): the rounded rectangle, curve, polygon, ellipse and line; the
 *             eraser across a filled shape and a short spray of the airbrush;
 *   /painttext (SHOTSPA5): a text box with the Fonts toolbar and View's Text Toolbar, a second
 *             box after Draw Opaque, the Options menu, Edit Colors folded and unfolded;
 *   /paintformats (SHOTSPA6): an orange picture saved as 24-bit, 256 colours, 16 colours and
 *             monochrome, each type picked from the dropped list, each file's size, CRC and
 *             first bytes, the picture after the monochrome save;
 *   /paintundo (SHOTSPA7): Undo after a save and F4 after it; a piece written by Copy To and
 *             put back by Paste From, and where it lands.
 * And on copy B's Explorer boot:
 *   /paintbitmap (SHOTSPA8): View Bitmap with the taskbar up, for a picture as big as the
 *             screen and for a small one.
 * Run 12's folder modes, on copy B as run 11's, each dropping Streams first and putting
 * back what it changed (StreamMRU too where it drops it):
 *   /fdbars (SHOTSFD): three folders never shown since, each closed with other bars: the
 *             toolbar on, then neither bar, then the toolbar alone; Streams read after each
 *             close; the first two opened again from their streams; each window's children
 *             in their order; StreamMRU at the end;
 *   /fdflow (SHOTSFD2): N05 with F04 focused, View > Refresh; resized in details, then back
 *             in large icons; sorted by size and then the other way, Streams read after;
 *   /fdminmax (SHOTSFD3): N07 closed minimized, then closed maximized, Streams read after
 *             each, and how it opens again;
 *   /fdids (SHOTSFD4): an unregistered file's own menu and File menu, File > New, and My
 *             Computer's toolbar with nothing and with its drive selected;
 *   /fdbin (SHOTSFD5): three files in the bin: its toolbar, its File menu and an item's own
 *             menu with one selected, the focus after Restore and after View > Refresh;
 *   /fdheads (SHOTSFD6): the bin fixture's four files deleted together: every headline of
 *             each special file's box read whole, and the window's items between the boxes;
 *   /fdcentre (SHOTSFD7): the address box's tooltip at two places, its list dropped by F4
 *             and with (C:) under the pointer, and a folder opened from Run and by
 *             ShellExecuteA, each by a path in lower case.
 *   /dkline1, /dkline2 (SHOTSDK, SHOTSDK2): Line up Icons with two icons in each of three slots,
 *             placed so that the later of each pair is the nearer, the higher, the righter or the
 *             last moved in a pattern no two of those rules share, three pairs a mode: which keeps
 *             the slot and where the other goes (icon_layout.h:82).
 * V1's display modes (run 13), from SHOTS13.EXE on a copy of the reference under Program
 * Manager, each starting CONTROL.EXE from C:\WINDOWS and changing nothing: every list box,
 * combo box, trackbar and up-down of a box found by enumeration, their ids being what is
 * measured, and the shots named DP<n>:
 *   /display (SHOTSDP): Display Properties from CONTROL.EXE DESK.CPL, each of its four tabs
 *             photographed with its controls and their lists, then Cancel; pages picked and
 *             boxes closed by message (PSM_SETCURSEL, IDCANCEL), since keybd_event's keys never
 *             reached its pages in V1's first boot;
 *   /display2 (SHOTSDP2): its opened lists and boxes: the fourth tab's two combo boxes dropped
 *             and Change Display Type's box; the first tab's Browse box, its first list's
 *             second item picked and Edit Pattern's box; the second and third tabs' first combo
 *             box dropped; then Cancel;
 *   /cpanel (SHOTSCP): the Control Panel's window from CONTROL.EXE, its list view's items.
 */

#include "PROBEPX.H"
#include "PROBESH.H"
#include "W95X.H"

#define SHOTS_TIMER 1
#define SHOTS_TICK_MS 500
#define SHOTS_DEADLINE_MS 42000
/* What a tail may still take after the deadline: the runner's 60 s stay out of reach. */
#define SHOTS_TAIL_MS 8000
/* Explorer's own key: copy B's setup and the folder modes name its values and subkeys. */
#define SHOTS_EXPLORER_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer"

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
    /* Run 11's desktop, Start menu, taskbar and Registry Editor modes. */
    ShotsPrune2,
    ShotsDeskFiles,
    ShotsListNamed,
    ShotsItemPos,
    ShotsItemMove,
    ShotsRecentList,
    ShotsWide,
    ShotsBarState,
    ShotsBarWatch,
    ShotsOption,
    ShotsOptionsBack,
    ShotsKidNamed,
    ShotsBoxText,
    ShotsTypeName,
    ShotsRunWait,
    ShotsWriteFile,
    ShotsDeleteFile,
    ShotsFileDump,
    ShotsKeyShow,
    ShotsOddValue,
    ShotsRecentKeep,
    ShotsClip,
    /* Run 11's folder, Open box and bin modes' steps (shots_folder_step). */
    ShotsCopyB,
    ShotsBars,
    ShotsWaitCount,
    ShotsExec,
    ShotsWins,
    ShotsProcs,
    ShotsSysCmd,
    ShotsPlaceOf,
    ShotsBy,
    ShotsListSpot,
    ShotsFoldNamed,
    ShotsHeadAt,
    ShotsToolAt,
    ShotsItems,
    ShotsListSel,
    ShotsMenus,
    ShotsCloseMenus,
    ShotsKidRect,
    ShotsCombo,
    ShotsComboPick,
    ShotsAnswer,
    ShotsFoldPos,
    ShotsTypeLap,
    ShotsFree,
    ShotsMkdir,
    ShotsMkfile,
    ShotsRmtree,
    ShotsDir,
    ShotsRecycle,
    ShotsFileBytes,
    ShotsDumpKey,
    /* Run 12's steps: Paint's and WordPad's settings, files and texts, and shots with lists. */
    ShotsTreeSave,
    ShotsTreeRestore,
    ShotsFileCrc,
    ShotsFileText,
    ShotsListText,
    ShotsKidText,
    ShotsShotWith,
    ShotsPrinters,
    ShotsAttrib,
    /* V1's steps (run 13): a box's lists, combo boxes, trackbars and up-downs found by
     * enumeration, their ids being what is measured, and a combo box dropped by its place. */
    ShotsLists,
    ShotsCombos,
    ShotsTracks,
    ShotsDropNth,
    ShotsListPick,
    ShotsSheetPage,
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

/* V1's lists in every shot of a box: the windows, the box's controls with their texts and the
 * tab control's tabs. */
#define SHOTS_V1_SHOT (PROBE_SHOT_TOPS | PROBE_SHOT_KIDS | PROBE_SHOT_TABS | PROBE_SHOT_KIDTEXT)

/* /display: Display Properties from CONTROL.EXE DESK.CPL, each of its four tabs photographed
 * with its controls listed, its pages picked by message, then cancelled the same way. */
static const ShotsEntry shots_display[] = {
    {ShotsLaunchLine, "CONTROL.EXE DESK.CPL", NULL, 0, 0},
    {ShotsWaitFor, "#32770", NULL, 20, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShotWith, "DP01", "first_tab", SHOTS_V1_SHOT, 0},
    {ShotsLists, NULL, "first_tab", 0, 48},
    {ShotsCombos, NULL, "first_tab", 0, 0},
    {ShotsTracks, NULL, "first_tab", 0, 0},
    {ShotsSheetPage, "#32770", NULL, 1, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShotWith, "DP02", "second_tab", SHOTS_V1_SHOT, 0},
    {ShotsCombos, NULL, "second_tab", 0, 0},
    {ShotsTracks, NULL, "second_tab", 0, 0},
    {ShotsSheetPage, "#32770", NULL, 2, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShotWith, "DP03", "third_tab", SHOTS_V1_SHOT, 0},
    {ShotsCombos, NULL, "third_tab", 0, 0},
    {ShotsTracks, NULL, "third_tab", 0, 0},
    {ShotsSheetPage, "#32770", NULL, 3, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShotWith, "DP04", "fourth_tab", SHOTS_V1_SHOT, 0},
    {ShotsLists, NULL, "fourth_tab", 0, 48},
    {ShotsCombos, NULL, "fourth_tab", 0, 0},
    {ShotsTracks, NULL, "fourth_tab", 0, 0},
    {ShotsCommand, "#32770", NULL, IDCANCEL, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShotWith, "DP05", "cancelled", PROBE_SHOT_TOPS, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* /display2: Display Properties' opened lists and boxes, nothing applied, every page picked and
 * every box closed by message: the fourth tab's two combo boxes dropped and Change Display
 * Type; the first tab's Browse and, with its first list's second item picked, Edit Pattern;
 * the second and third tabs' first combo box dropped. */
static const ShotsEntry shots_display2[] = {
    {ShotsLaunchLine, "CONTROL.EXE DESK.CPL", NULL, 0, 0},
    {ShotsWaitFor, "#32770", NULL, 20, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsSheetPage, "#32770", NULL, 3, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsDropNth, "#32770", NULL, 0, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShotWith, "DP06", "fourth_combo1", SHOTS_V1_SHOT, 0},
    {ShotsDropNth, "#32770", NULL, 0, 0},
    {ShotsDropNth, "#32770", NULL, 1, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShotWith, "DP07", "fourth_combo2", SHOTS_V1_SHOT, 0},
    {ShotsDropNth, "#32770", NULL, 1, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKidNamed, "#32770", "Change Display Type", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShotWith, "DP08", "display_type", SHOTS_V1_SHOT, 0},
    {ShotsBoxText, NULL, NULL, 0, 0},
    {ShotsCommand, "#32770", NULL, IDCANCEL, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsSheetPage, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKidNamed, "#32770", "Browse", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShotWith, "DP09", "browse", SHOTS_V1_SHOT, 0},
    {ShotsCommand, "#32770", NULL, IDCANCEL, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsListPick, "#32770", NULL, 0, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShotWith, "DP10", "pattern_picked", SHOTS_V1_SHOT, 0},
    {ShotsKidNamed, "#32770", "Edit Pattern", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShotWith, "DP11", "edit_pattern", SHOTS_V1_SHOT, 0},
    {ShotsCommand, "#32770", NULL, IDCANCEL, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsSheetPage, "#32770", NULL, 1, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsDropNth, "#32770", NULL, 0, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShotWith, "DP12", "second_combo1", SHOTS_V1_SHOT, 0},
    {ShotsDropNth, "#32770", NULL, 0, 0},
    {ShotsSheetPage, "#32770", NULL, 2, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsDropNth, "#32770", NULL, 0, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShotWith, "DP13", "third_combo1", SHOTS_V1_SHOT, 0},
    {ShotsDropNth, "#32770", NULL, 0, 0},
    {ShotsCommand, "#32770", NULL, IDCANCEL, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShotWith, "DP14", "cancelled", PROBE_SHOT_TOPS, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* /cpanel: the Control Panel's window from CONTROL.EXE, its list view's items, then closed. */
static const ShotsEntry shots_cpanel[] = {
    {ShotsLaunchLine, "CONTROL.EXE", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 20, 0},
    {ShotsPause, NULL, NULL, 6, 0},
    {ShotsShotWith, "DP20", "control_panel", PROBE_SHOT_TOPS | PROBE_SHOT_KIDS | PROBE_SHOT_LISTS, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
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
 * Run 11's folder, Open box and bin modes. SHOTSP2 made their fixtures under C:\W95T\FIX11:
 * folders N00-N40 holding that many empty files F01.TXT..., SIZES (files of 1023 bytes to
 * 1 MiB and a hidden one) and BIN (the files the bin modes delete). The scratch folders REN,
 * ARR, OPN and RST each mode makes and removes itself, and C:\W95T\FOLD is only looked at:
 * the older modes click its items by place. Every folder mode first drops Explorer's Streams,
 * so that each folder opens as it would the first time, and gives the folder window the bars
 * a fresh one has (ShotsBars), whose values it logs first: whether a window inherits the last
 * one's toolbar is itself a question. What a mode changes its tail puts back.
 */
#define SHOTS_FIX "C:\\W95T\\FIX11"
#define SHOTS_STREAMS SHOTS_EXPLORER_KEY "\\Streams"
/* The folder window's View > Toolbar and View > Status Bar. */
#define SHOTS_CMD_TOOLBAR 41058
#define SHOTS_CMD_STATUS 41059
/* COMDLG32's Open box toolbar: Up One Level, Create New Folder, List, Details. */
#define SHOTS_OPEN_UP 40961
#define SHOTS_OPEN_NEW 40962
#define SHOTS_OPEN_LIST 40963
#define SHOTS_OPEN_DETAILS 40964
/* The Open box's Look In, COMDLG32's cmb2. */
#define SHOTS_OPEN_LOOK_IN 1137
/* The folder window's view commands, which its toolbar buttons carry too. */
#define SHOTS_VIEW_LARGE 28713
#define SHOTS_VIEW_SMALL 28714
#define SHOTS_VIEW_DETAILS 28716
/* The folder window's address box (FCIDM_DRIVELIST), inside its toolbar. */
#define SHOTS_ADDRESS 40962
/* The Recycle Bin's class key, whose DefaultIcon the shell switches between full and empty. */
#define SHOTS_BIN_ICON "CLSID\\{645FF040-5081-101B-9F08-00AA002F954E}\\DefaultIcon"
/*
 * Run 12's folder modes: Explorer's folder-to-stream map, which /fdbars drops
 * and reads (values 'a' and on, each a folder's ID list, and MRUList), and
 * View > Refresh.
 */
#define SHOTS_STREAM_MRU SHOTS_EXPLORER_KEY "\\StreamMRU"
#define SHOTS_CMD_REFRESH 41061

/* Twelve folders opened one after another, the largest first, while the cascade is still near
 * the top left; Notepad last, placed by the same CW_USEDEFAULT cascade. */
static const ShotsEntry shots_first_open[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    /* The bars set in a window of their own, closed before the measured ones open. */
    {ShotsExec, SHOTS_FIX, NULL, 0, 0},
    {ShotsWaitCount, "CabinetWClass", NULL, 1, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsExec, SHOTS_FIX "\\N40", NULL, 0, 0},
    {ShotsWaitCount, "CabinetWClass", NULL, 1, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "V14", "first_open_40", 0, 0},
    {ShotsExec, SHOTS_FIX "\\N26", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N17", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N13", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N10", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N07", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N05", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N04", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N03", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N02", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N01", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N00", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsWins, "CabinetWClass", "first", 0, 0},
    {ShotsExec, "C:\\WINDOWS\\NOTEPAD.EXE", NULL, 0, 0},
    {ShotsWaitFor, "Notepad", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsWins, "Notepad", "notepad", 0, 0},
    {ShotsShot, "V15", "cascade", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsCloseAll, "Notepad", NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* The fixture folder 600 wide in small icons, list and details: the header and the columns
 * read, the header clicked (Size twice, then Name), Name's divider dragged and
 * double-clicked. Column widths may be Explorer's own values, so its key is put back. */
static const ShotsEntry shots_views3[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsKeySave, SHOTS_EXPLORER_KEY, NULL, 1, 0},
    {ShotsExec, "C:\\W95T\\FOLD", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsSizeOf, "CabinetWClass", NULL, 600, 320},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Small Icons", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "W13", "fold_small_icons", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "List", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "W14", "fold_list", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Details", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHeader, "CabinetWClass", "W15", 0, 0},
    {ShotsItems, "CabinetWClass", "W15", 8, 3},
    {ShotsShot, "W15", "fold_details", 0, 0},
    {ShotsHeadAt, "CabinetWClass", "click", 1, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "size1", 8, 0},
    {ShotsShot, "W16", "header_size", 0, 0},
    {ShotsHeadAt, "CabinetWClass", "click", 1, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "size2", 8, 0},
    {ShotsHeadAt, "CabinetWClass", "click", 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "name", 8, 0},
    {ShotsHeadAt, "CabinetWClass", NULL, 0, 1},
    {ShotsDownHere, NULL, NULL, 0, 0},
    {ShotsBy, NULL, NULL, 40, 0},
    {ShotsUpHere, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHeader, "CabinetWClass", "drag", 0, 0},
    {ShotsHere, "W17", "divider_dragged", 0, 0},
    {ShotsHeadAt, "CabinetWClass", "double", 0, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHeader, "CabinetWClass", "double", 0, 0},
    {ShotsShot, "W18", "divider_double", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKeyRestore, SHOTS_EXPLORER_KEY, NULL, 1, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* C:\W95T at its first-open size in small icons, list and details. */
static const ShotsEntry shots_views4[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsKeySave, SHOTS_EXPLORER_KEY, NULL, 1, 0},
    {ShotsExec, "C:\\W95T", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Small Icons", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "W19", "w95t_small_icons", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "List", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "W20", "w95t_list", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Details", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHeader, "CabinetWClass", "W21", 0, 0},
    {ShotsItems, "CabinetWClass", "W21", 4, 3},
    {ShotsShot, "W21", "w95t_details", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKeyRestore, SHOTS_EXPLORER_KEY, NULL, 1, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* A folder 600 wide with its toolbar: the buttons read with nothing and with one item
 * selected; the view buttons clicked, found by their commands, so that a wrong guess clicks
 * nothing; the address box by F4, then dropped and its fourth entry clicked. */
static const ShotsEntry shots_toolbar[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsExec, SHOTS_FIX "\\N03", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsSizeOf, "CabinetWClass", NULL, 600, 320},
    {ShotsCommand, "CabinetWClass", NULL, SHOTS_CMD_TOOLBAR, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsToolbar, "CabinetWClass", "none", 0, 0},
    {ShotsShot, "W22", "toolbar", 0, 0},
    {ShotsFoldNamed, "CabinetWClass", "F01", 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsToolbar, "CabinetWClass", "one", 0, 0},
    {ShotsShot, "W23", "toolbar_selected", 0, 0},
    {ShotsToolAt, "CabinetWClass", "click", SHOTS_VIEW_SMALL, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsToolbar, "CabinetWClass", "small", 0, 0},
    {ShotsShot, "W24", "toolbar_small_icons", 0, 0},
    {ShotsToolAt, "CabinetWClass", "click", SHOTS_VIEW_DETAILS, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsToolbar, "CabinetWClass", "details", 0, 0},
    {ShotsShot, "W25", "toolbar_details", 0, 0},
    {ShotsToolAt, "CabinetWClass", "click", SHOTS_VIEW_LARGE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsToolbar, "CabinetWClass", "large", 0, 0},
    {ShotsKey, NULL, NULL, VK_F4, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCombo, "CabinetWClass", "f4", SHOTS_ADDRESS, 0},
    {ShotsShot, "W26", "address_f4", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCombo, "CabinetWClass", "drop", SHOTS_ADDRESS, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "W27", "address_dropped", 0, 0},
    {ShotsComboPick, NULL, "click", 3, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsWins, "CabinetWClass", "picked", 0, 0},
    {ShotsShot, "W28", "address_picked", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* Each toolbar button's tooltip, the pointer resting on one button a second and the shown
 * tooltips read half way; separators and missing buttons say so. */
static const ShotsEntry shots_toolbar_tips[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsExec, SHOTS_FIX "\\N03", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsSizeOf, "CabinetWClass", NULL, 600, 320},
    {ShotsCommand, "CabinetWClass", NULL, SHOTS_CMD_TOOLBAR, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsToolbar, "CabinetWClass", "tips", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsTips, NULL, "b00", 0, 0},
    {ShotsHere, "W29", "tip_address", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 1, 0},
    {ShotsTips, NULL, "b01", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 2, 0},
    {ShotsTips, NULL, "b02", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 3, 0},
    {ShotsTips, NULL, "b03", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 4, 0},
    {ShotsTips, NULL, "b04", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 5, 0},
    {ShotsTips, NULL, "b05", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 6, 0},
    {ShotsTips, NULL, "b06", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 7, 0},
    {ShotsTips, NULL, "b07", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 8, 0},
    {ShotsTips, NULL, "b08", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 9, 0},
    {ShotsTips, NULL, "b09", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 10, 0},
    {ShotsTips, NULL, "b10", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 11, 0},
    {ShotsTips, NULL, "b11", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 12, 0},
    {ShotsTips, NULL, "b12", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 13, 0},
    {ShotsTips, NULL, "b13", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 14, 0},
    {ShotsTips, NULL, "b14", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 15, 0},
    {ShotsTips, NULL, "b15", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 16, 0},
    {ShotsTips, NULL, "b16", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 17, 0},
    {ShotsTips, NULL, "b17", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 18, 0},
    {ShotsTips, NULL, "b18", 0, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 19, 0},
    {ShotsTips, NULL, "b19", 0, 0},
    {ShotsHere, "W30", "tip_last", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* My Computer's drive selected, beside what GetDiskFreeSpaceA says, then in details; the
 * sizes fixture's status bar with nothing, each file and Select All selected, and its Size
 * column: how bytes become KB and MB, and whether the hidden file counts. */
static const ShotsEntry shots_sizes[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsFree, "C:\\", NULL, 0, 0},
    {ShotsListAt, "Progman", NULL, 0, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsStatus, "CabinetWClass", "computer", 0, 0},
    {ShotsListAt, "CabinetWClass", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsStatus, "CabinetWClass", "drive", 0, 0},
    {ShotsShot, "W31", "drive_selected", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Details", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHeader, "CabinetWClass", "computer", 0, 0},
    {ShotsItems, "CabinetWClass", "computer", 4, 3},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsExec, SHOTS_FIX "\\SIZES", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsStatus, "CabinetWClass", "sizes", 0, 0},
    {ShotsShot, "W32", "sizes", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Details", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "sizes", 8, 3},
    {ShotsFoldNamed, "CabinetWClass", "S1023", 0, SHOTS_CLICK},
    {ShotsStatus, "CabinetWClass", "1023", 0, 0},
    {ShotsFoldNamed, "CabinetWClass", "S1024", 0, SHOTS_CLICK},
    {ShotsStatus, "CabinetWClass", "1024", 0, 0},
    {ShotsFoldNamed, "CabinetWClass", "S1025", 0, SHOTS_CLICK},
    {ShotsStatus, "CabinetWClass", "1025", 0, 0},
    {ShotsFoldNamed, "CabinetWClass", "S10239", 0, SHOTS_CLICK},
    {ShotsStatus, "CabinetWClass", "10239", 0, 0},
    {ShotsFoldNamed, "CabinetWClass", "S10240", 0, SHOTS_CLICK},
    {ShotsStatus, "CabinetWClass", "10240", 0, 0},
    {ShotsFoldNamed, "CabinetWClass", "S1M", 0, SHOTS_CLICK},
    {ShotsStatus, "CabinetWClass", "1m", 0, 0},
    /* The hidden file brings Select All's warning first; OK selects the rest. */
    {ShotsChord, NULL, NULL, VK_CONTROL, 'A'},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsAnswer, NULL, NULL, VK_RETURN, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsStatus, "CabinetWClass", "all", 0, 0},
    {ShotsShot, "W33", "selected_all", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* Renaming in a scratch folder: Beta to "Alpha" (Alpha.txt is there, so the hidden extension
 * is added before the name is checked), then to a name with a colon; a slow second click on
 * a selected item, which starts the edit after the double-click time. */
static const ShotsEntry shots_rename[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsMkdir, SHOTS_FIX "\\REN", NULL, 0, 0},
    {ShotsMkfile, SHOTS_FIX "\\REN\\Alpha.txt", NULL, 10, 1},
    {ShotsMkfile, SHOTS_FIX "\\REN\\Beta.txt", NULL, 20, 2},
    {ShotsMkfile, SHOTS_FIX "\\REN\\Gamma.dat", NULL, 30, 3},
    {ShotsExec, SHOTS_FIX "\\REN", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsFoldNamed, "CabinetWClass", "Beta", 0, SHOTS_CLICK},
    {ShotsKey, NULL, NULL, VK_F2, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsType, "Alpha", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "W34", "name_taken", 0, 0},
    {ShotsAnswer, NULL, NULL, VK_RETURN, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKidRect, "CabinetWClass", "Edit", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFoldNamed, "CabinetWClass", "Beta", 0, SHOTS_CLICK},
    {ShotsKey, NULL, NULL, VK_F2, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsType, "Bad:name", NULL, 0, 0},
    {ShotsKidRect, "CabinetWClass", "Edit", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "W35", "bad_name", 0, 0},
    {ShotsAnswer, NULL, NULL, VK_RETURN, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKidRect, "CabinetWClass", "Edit", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFoldNamed, "CabinetWClass", "Gamma.dat", 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsFoldNamed, "CabinetWClass", "Gamma.dat", 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKidRect, "CabinetWClass", "Edit", 0, 0},
    {ShotsHere, "W36", "slow_click", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsDir, SHOTS_FIX "\\REN", "end", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsRmtree, SHOTS_FIX "\\REN", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsRmtree, SHOTS_FIX "\\REN", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* The rename edit as a long name is typed into it, read after each piece, then Enter (the
 * extension kept?); an empty name; Gamma.dat, whose extension shows, renamed without one. */
static const ShotsEntry shots_rename2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsMkdir, SHOTS_FIX "\\REN", NULL, 0, 0},
    {ShotsMkfile, SHOTS_FIX "\\REN\\Alpha.txt", NULL, 10, 1},
    {ShotsMkfile, SHOTS_FIX "\\REN\\Beta.txt", NULL, 20, 2},
    {ShotsMkfile, SHOTS_FIX "\\REN\\Gamma.dat", NULL, 30, 3},
    {ShotsExec, SHOTS_FIX "\\REN", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsFoldNamed, "CabinetWClass", "Alpha", 0, SHOTS_CLICK},
    {ShotsKey, NULL, NULL, VK_F2, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKidRect, "CabinetWClass", "Edit", 0, 0},
    {ShotsType, "T", NULL, 0, 0},
    {ShotsKidRect, "CabinetWClass", "Edit", 0, 0},
    {ShotsType, "yped name", NULL, 0, 0},
    {ShotsKidRect, "CabinetWClass", "Edit", 0, 0},
    {ShotsType, " that grows", NULL, 0, 0},
    {ShotsKidRect, "CabinetWClass", "Edit", 0, 0},
    {ShotsType, " longer and longer", NULL, 0, 0},
    {ShotsKidRect, "CabinetWClass", "Edit", 0, 0},
    {ShotsHere, "W37", "rename_grown", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDir, SHOTS_FIX "\\REN", "grown", 0, 0},
    {ShotsFoldNamed, "CabinetWClass", "Beta", 0, SHOTS_CLICK},
    {ShotsKey, NULL, NULL, VK_F2, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKey, NULL, NULL, VK_DELETE, 1},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "W38", "empty_name", 0, 0},
    {ShotsAnswer, NULL, NULL, VK_RETURN, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFoldNamed, "CabinetWClass", "Gamma.dat", 0, SHOTS_CLICK},
    {ShotsKey, NULL, NULL, VK_F2, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsType, "Delta", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "W39", "extension_dropped", 0, 0},
    /* A box asking whether to change the extension is answered No. */
    {ShotsAnswer, NULL, NULL, 'N', 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsDir, SHOTS_FIX "\\REN", "end", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsRmtree, SHOTS_FIX "\\REN", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsRmtree, SHOTS_FIX "\\REN", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* File > New > Text Document, then New Folder twice: the second is "New Folder (2)". */
static const ShotsEntry shots_rename3[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsMkdir, SHOTS_FIX "\\REN", NULL, 0, 0},
    {ShotsMkfile, SHOTS_FIX "\\REN\\Alpha.txt", NULL, 10, 1},
    {ShotsExec, SHOTS_FIX "\\REN", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenuNamed, "New", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 2, 0},
    /* Text Document is an owner-drawn row with no text to find it by: the submenu's last. */
    {ShotsMenuAt, NULL, "click", 1, -1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKidRect, "CabinetWClass", "Edit", 0, 0},
    {ShotsHere, "W40", "new_text_document", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenuNamed, "New", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Folder", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenuNamed, "New", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Folder", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKidRect, "CabinetWClass", "Edit", 0, 0},
    {ShotsHere, "W41", "new_folder_2", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsDir, SHOTS_FIX "\\REN", "end", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsRmtree, SHOTS_FIX "\\REN", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsRmtree, SHOTS_FIX "\\REN", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * Type-ahead in a folder of F01-F26: F, then 2 after a gap of one to four ticks (0.5-2 s).
 * Within the search's time F2 selects F20; after it, 2 alone finds nothing and the selection
 * stays. Each trial starts from Home, 3 s after the last key; the laps time the gaps.
 */
static const ShotsEntry shots_typeahead[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsExec, SHOTS_FIX "\\N26", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsFoldNamed, "CabinetWClass", "F01", 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKey, NULL, NULL, VK_HOME, 1},
    {ShotsTypeLap, "F", "g1f", 0, 0},
    {ShotsTypeLap, "2", "g1", 0, 0},
    {ShotsListSel, "CabinetWClass", "g1", 0, 0},
    {ShotsPause, NULL, NULL, 5, 0},
    {ShotsKey, NULL, NULL, VK_HOME, 1},
    {ShotsTypeLap, "F", "g2f", 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsTypeLap, "2", "g2", 0, 0},
    {ShotsListSel, "CabinetWClass", "g2", 0, 0},
    {ShotsPause, NULL, NULL, 5, 0},
    {ShotsKey, NULL, NULL, VK_HOME, 1},
    {ShotsTypeLap, "F", "g3f", 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsTypeLap, "2", "g3", 0, 0},
    {ShotsListSel, "CabinetWClass", "g3", 0, 0},
    {ShotsPause, NULL, NULL, 5, 0},
    {ShotsKey, NULL, NULL, VK_HOME, 1},
    {ShotsTypeLap, "F", "g4f", 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsTypeLap, "2", "g4", 0, 0},
    {ShotsListSel, "CabinetWClass", "g4", 0, 0},
    {ShotsShot, "W42", "typeahead", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* A scratch folder whose four files sort differently by each key: by name Alpha, Bravo,
 * Charlie, Delta; by type Charlie ("ABC File"), Alpha (bitmap), Bravo ("File"), Delta (text);
 * by size Delta, Charlie, Bravo, Alpha; by date Bravo, Delta, Alpha, Charlie (oldest first). */
static const ShotsEntry shots_arrange[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsMkdir, SHOTS_FIX "\\ARR", NULL, 0, 0},
    {ShotsMkfile, SHOTS_FIX "\\ARR\\Alpha.bmp", NULL, 400, 3},
    {ShotsMkfile, SHOTS_FIX "\\ARR\\Bravo", NULL, 300, 1},
    {ShotsMkfile, SHOTS_FIX "\\ARR\\Charlie.abc", NULL, 200, 4},
    {ShotsMkfile, SHOTS_FIX "\\ARR\\Delta.txt", NULL, 100, 2},
    {ShotsExec, SHOTS_FIX "\\ARR", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsItems, "CabinetWClass", "start", 8, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Arrange Icons", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "by Type", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "type", 8, 0},
    {ShotsShot, "W43", "by_type", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Arrange Icons", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "by Date", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "date", 8, 0},
    {ShotsShot, "W44", "by_date", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Arrange Icons", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "by Size", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "size", 8, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Arrange Icons", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "by Name", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "name", 8, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsRmtree, SHOTS_FIX "\\ARR", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsRmtree, SHOTS_FIX "\\ARR", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* The same folder: an icon put off the grid, then Line up Icons; a file made while the window
 * is open, without and then with Auto Arrange (Aardvark sorts first). */
static const ShotsEntry shots_arrange2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsMkdir, SHOTS_FIX "\\ARR", NULL, 0, 0},
    {ShotsMkfile, SHOTS_FIX "\\ARR\\Alpha.bmp", NULL, 400, 3},
    {ShotsMkfile, SHOTS_FIX "\\ARR\\Bravo", NULL, 300, 1},
    {ShotsMkfile, SHOTS_FIX "\\ARR\\Charlie.abc", NULL, 200, 4},
    {ShotsMkfile, SHOTS_FIX "\\ARR\\Delta.txt", NULL, 100, 2},
    {ShotsExec, SHOTS_FIX "\\ARR", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsItems, "CabinetWClass", "start", 8, 0},
    {ShotsFoldPos, "CabinetWClass", NULL, 0, 60090},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "moved", 8, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Line up Icons", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "lined", 8, 0},
    {ShotsShot, "W45", "lined_up", 0, 0},
    {ShotsMkfile, SHOTS_FIX "\\ARR\\Echo.txt", NULL, 50, 5},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsItems, "CabinetWClass", "new", 8, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Arrange Icons", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Auto Arrange", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "auto", 8, 0},
    {ShotsMkfile, SHOTS_FIX "\\ARR\\Aardvark.txt", NULL, 60, 6},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsItems, "CabinetWClass", "autonew", 8, 0},
    {ShotsShot, "W46", "auto_arranged_new", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsRmtree, SHOTS_FIX "\\ARR", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsRmtree, SHOTS_FIX "\\ARR", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * Rubber-band selection in a folder of five files and no folders, so that nothing can be
 * dropped anywhere: from the list's empty bottom right up over the items, photographed with
 * the button still down, in each view; then in details with Ctrl, F01 selected first. The
 * start is a share of the list's client area, which leaves its scroll bars out.
 */
static const ShotsEntry shots_rubber[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsExec, SHOTS_FIX "\\N05", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsListSpot, "CabinetWClass", NULL, 950, 900},
    {ShotsDownHere, NULL, NULL, 0, 0},
    {ShotsBy, NULL, NULL, -10, -10},
    {ShotsListSpot, "CabinetWClass", NULL, 80, 60},
    {ShotsHere, "W47", "rubber_large", 0, 0},
    {ShotsUpHere, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Small Icons", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsListSpot, "CabinetWClass", NULL, 950, 900},
    {ShotsDownHere, NULL, NULL, 0, 0},
    {ShotsBy, NULL, NULL, -10, -10},
    {ShotsListSpot, "CabinetWClass", NULL, 80, 60},
    {ShotsHere, "W48", "rubber_small", 0, 0},
    {ShotsUpHere, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "List", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsListSpot, "CabinetWClass", NULL, 950, 900},
    {ShotsDownHere, NULL, NULL, 0, 0},
    {ShotsBy, NULL, NULL, -10, -10},
    {ShotsListSpot, "CabinetWClass", NULL, 80, 60},
    {ShotsHere, "W49", "rubber_list", 0, 0},
    {ShotsUpHere, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Details", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsListSpot, "CabinetWClass", NULL, 950, 900},
    {ShotsDownHere, NULL, NULL, 0, 0},
    {ShotsBy, NULL, NULL, -10, -10},
    {ShotsListSpot, "CabinetWClass", NULL, 80, 60},
    {ShotsHere, "W50", "rubber_details", 0, 0},
    {ShotsUpHere, NULL, NULL, 0, 0},
    {ShotsFoldNamed, "CabinetWClass", "F01", 0, SHOTS_CLICK},
    {ShotsDown, NULL, NULL, VK_CONTROL, 0},
    {ShotsListSpot, "CabinetWClass", NULL, 950, 900},
    {ShotsDownHere, NULL, NULL, 0, 0},
    {ShotsBy, NULL, NULL, -10, -10},
    {ShotsListSpot, "CabinetWClass", NULL, 300, 500},
    {ShotsHere, "W51", "rubber_ctrl", 0, 0},
    {ShotsUpHere, NULL, NULL, 0, 0},
    {ShotsUp, NULL, NULL, VK_CONTROL, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsListSel, "CabinetWClass", "ctrl", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* The fixture folder: each kind's own menu (a right click, which selects it), then the File
 * menu for that selection, read without a picture but for the ones named; Edit once. */
static const ShotsEntry shots_sel_menus[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsExec, "C:\\W95T\\FOLD", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsFoldNamed, "CabinetWClass", "Readme", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "txt", 0, 0},
    {ShotsCloseMenus, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenus, NULL, "txtfile", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsMenus, NULL, "txtedit", 0, 0},
    {ShotsShot, "W52", "edit_menu_one", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsFoldNamed, "CabinetWClass", "Tool", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "exe", 0, 0},
    {ShotsShot, "W53", "program_menu", 0, 0},
    {ShotsCloseMenus, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenus, NULL, "exefile", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsFoldNamed, "CabinetWClass", "Shortcut to Readme", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "lnk", 0, 0},
    {ShotsShot, "W54", "shortcut_menu", 0, 0},
    {ShotsCloseMenus, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenus, NULL, "lnkfile", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsFoldNamed, "CabinetWClass", "Picture", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "bmp", 0, 0},
    {ShotsCloseMenus, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenus, NULL, "bmpfile", 0, 0},
    {ShotsShot, "W55", "picture_file_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* The same for a folder and for two documents (Edit too), then My Computer's drive. */
static const ShotsEntry shots_sel_menus2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsExec, "C:\\W95T\\FOLD", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsFoldNamed, "CabinetWClass", "Sub Folder", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "dir", 0, 0},
    {ShotsCloseMenus, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenus, NULL, "dirfile", 0, 0},
    {ShotsShot, "W56", "folder_file_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsFoldNamed, "CabinetWClass", "Readme", 0, SHOTS_CLICK},
    {ShotsDown, NULL, NULL, VK_CONTROL, 0},
    {ShotsFoldNamed, "CabinetWClass", "A long file name for testing", 0, SHOTS_CLICK},
    {ShotsUp, NULL, NULL, VK_CONTROL, 0},
    {ShotsFoldNamed, "CabinetWClass", "Readme", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "two", 0, 0},
    {ShotsShot, "W57", "two_items_menu", 0, 0},
    {ShotsCloseMenus, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenus, NULL, "twofile", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsMenus, NULL, "twoedit", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsListAt, "Progman", NULL, 0, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsListAt, "CabinetWClass", NULL, 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "drive", 0, 0},
    {ShotsShot, "W58", "drive_menu", 0, 0},
    {ShotsCloseMenus, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenus, NULL, "drivefile", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* The Recycle Bin's window: its File, Edit and View menus, View's Arrange Icons, and Help's
 * About box, closed by its OK. */
static const ShotsEntry shots_bin_menus[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsListAt, "Progman", NULL, 1, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenus, NULL, "binfile", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsMenus, NULL, "binedit", 0, 0},
    {ShotsShot, "W59", "bin_edit_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenus, NULL, "binview", 0, 0},
    {ShotsShot, "W60", "bin_view_menu", 0, 0},
    {ShotsMenuNamed, "Arrange Icons", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "binarr", 0, 0},
    {ShotsHere, "W61", "bin_arrange_icons", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 3},
    {ShotsChord, NULL, NULL, VK_MENU, 'H'},
    {ShotsMenus, NULL, "binhelp", 0, 0},
    {ShotsMenuNamed, "About Windows 95", NULL, 0, SHOTS_CLICK},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "W62", "about", 0, 0},
    {ShotsAnswer, NULL, NULL, VK_RETURN, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* Seventeen folder windows, each by ShellExecuteA: its answer and time, the windows' threads,
 * and the shell's thread count before, with all of them open, and after. */
static const ShotsEntry shots_windows[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsProcs, NULL, "before", 0, 0},
    {ShotsExec, SHOTS_FIX "\\N00", NULL, 0, 0},
    {ShotsWaitCount, "CabinetWClass", NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsExec, SHOTS_FIX "\\N01", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N02", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N03", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N04", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N05", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N07", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N10", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N13", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N17", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N26", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\N40", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\SIZES", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\BIN", NULL, 0, 0},
    {ShotsExec, SHOTS_FIX, NULL, 0, 0},
    {ShotsExec, "C:\\W95T", NULL, 0, 0},
    {ShotsExec, "C:\\W95T\\FOLD", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsWins, "CabinetWClass", "all", 0, 0},
    {ShotsProcs, NULL, "all", 0, 0},
    {ShotsShot, "V16", "seventeen", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsWins, "CabinetWClass", "after", 0, 0},
    {ShotsProcs, NULL, "after", 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* A folder already open, opened again: in other case, by its 8.3 name, with a trailing
 * backslash, from behind another window and minimized. */
static const ShotsEntry shots_windows2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsExec, "C:\\W95T\\FOLD\\Sub Folder", NULL, 0, 0},
    {ShotsWaitCount, "CabinetWClass", NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsExec, "c:\\w95t\\fold\\sub folder", NULL, 0, 0},
    {ShotsWins, "CabinetWClass", "case", 0, 0},
    {ShotsExec, "C:\\W95T\\FOLD\\SUBFOL~1", NULL, 0, 0},
    {ShotsWins, "CabinetWClass", "short", 0, 0},
    {ShotsExec, "C:\\W95T\\FOLD\\Sub Folder\\", NULL, 0, 0},
    {ShotsWins, "CabinetWClass", "slash", 0, 0},
    {ShotsExec, SHOTS_FIX "\\N01", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsExec, "C:\\W95T\\FOLD\\Sub Folder", NULL, 0, 0},
    {ShotsWins, "CabinetWClass", "behind", 0, 0},
    {ShotsShot, "V17", "open_behind", 0, 0},
    {ShotsSysCmd, "CabinetWClass", "Sub Folder", SC_MINIMIZE, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsExec, "C:\\W95T\\FOLD\\Sub Folder", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsWins, "CabinetWClass", "iconic", 0, 0},
    {ShotsShot, "V18", "open_minimized", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* Backspace in a folder whose parent is open already, and My Computer's drive opened while
 * the drive's own window is open. */
static const ShotsEntry shots_windows3[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsExec, SHOTS_FIX, NULL, 0, 0},
    {ShotsWaitCount, "CabinetWClass", NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsExec, SHOTS_FIX "\\N02", NULL, 0, 0},
    {ShotsWaitCount, "CabinetWClass", NULL, 2, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsWins, "CabinetWClass", "two", 0, 0},
    {ShotsKey, NULL, NULL, VK_BACK, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsWins, "CabinetWClass", "back", 0, 0},
    {ShotsShot, "V19", "backspace_parent_open", 0, 0},
    {ShotsExec, "C:\\", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsListAt, "Progman", NULL, 0, SHOTS_DOUBLE},
    {ShotsWaitCount, "CabinetWClass", NULL, 4, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsWins, "CabinetWClass", "computer", 0, 0},
    {ShotsListAt, "CabinetWClass", NULL, 0, SHOTS_DOUBLE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsWins, "CabinetWClass", "drive", 0, 0},
    {ShotsShot, "V20", "drive_open", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * Notepad's Open box in a scratch folder: an item's menu, the list's own menu on an empty
 * spot (SHOTSE5's E04 was the File name box's: its click fell on the list's scroll bar) and
 * its View submenu, Shift+F10 on an item; Create New Folder, then Up One Level.
 */
static const ShotsEntry shots_open_box4[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsMkdir, SHOTS_FIX "\\OPN", NULL, 0, 0},
    {ShotsMkfile, SHOTS_FIX "\\OPN\\One.txt", NULL, 12, 5},
    {ShotsMkfile, SHOTS_FIX "\\OPN\\Two.txt", NULL, 24, 6},
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 520, 360},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'N'},
    {ShotsType, SHOTS_FIX "\\OPN\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsFoldNamed, "#32770", "One", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "item", 0, 0},
    {ShotsShot, "E24", "item_menu", 0, 0},
    {ShotsCloseMenus, NULL, NULL, 0, 0},
    {ShotsListSpot, "#32770", "right", 900, 600},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "list", 0, 0},
    {ShotsShot, "E25", "list_menu", 0, 0},
    {ShotsMenuNamed, "View", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "listview", 0, 0},
    {ShotsCloseMenus, NULL, NULL, 0, 0},
    {ShotsFoldNamed, "#32770", "Two", 0, SHOTS_CLICK},
    {ShotsChord, NULL, NULL, VK_SHIFT, VK_F10},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "keys", 0, 0},
    {ShotsCloseMenus, NULL, NULL, 0, 0},
    {ShotsToolAt, "#32770", "click", SHOTS_OPEN_NEW, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKidRect, "#32770", "Edit", 0, 0},
    {ShotsHere, "E27", "new_folder", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsToolAt, "#32770", "click", SHOTS_OPEN_UP, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsItems, "#32770", "up", 16, 0},
    {ShotsShot, "E28", "up_one_level", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsRmtree, SHOTS_FIX "\\OPN", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsRmtree, SHOTS_FIX "\\OPN", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * The Open box in details on the sizes fixture: the header and the columns read, Size's
 * header clicked twice; then the box opened again by the same Notepad and by a new one, to see
 * whether details is kept; List put back last.
 */
static const ShotsEntry shots_open_box5[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsKeySave, SHOTS_EXPLORER_KEY, NULL, 1, 0},
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 520, 360},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'N'},
    {ShotsType, SHOTS_FIX "\\SIZES\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsToolAt, "#32770", "click", SHOTS_OPEN_DETAILS, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHeader, "#32770", "details", 0, 0},
    {ShotsItems, "#32770", "details", 8, 3},
    {ShotsShot, "E29", "details", 0, 0},
    {ShotsHeadAt, "#32770", "click", 1, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "#32770", "size1", 8, 0},
    {ShotsShot, "E30", "by_size", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsItems, "#32770", "again", 4, 0},
    {ShotsShot, "E31", "details_again", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsItems, "#32770", "next", 4, 0},
    {ShotsShot, "E32", "next_notepad", 0, 0},
    {ShotsToolAt, "#32770", "click", SHOTS_OPEN_LIST, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsKeyRestore, SHOTS_EXPLORER_KEY, NULL, 1, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* The Open box's toolbar read and each button's tooltip, then Look In's entries read and the
 * list dropped. */
static const ShotsEntry shots_open_box6[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 520, 360},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsToolbar, "#32770", "open", 0, 0},
    {ShotsToolAt, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsTips, NULL, "up", 0, 0},
    {ShotsHere, "E33", "tip_up", 0, 0},
    {ShotsToolAt, "#32770", NULL, 2, 0},
    {ShotsTips, NULL, "new", 0, 0},
    {ShotsToolAt, "#32770", NULL, 4, 0},
    {ShotsTips, NULL, "list", 0, 0},
    {ShotsToolAt, "#32770", NULL, 5, 0},
    {ShotsTips, NULL, "details", 0, 0},
    {ShotsHere, "E34", "tip_details", 0, 0},
    {ShotsCombo, "#32770", "lookin", SHOTS_OPEN_LOOK_IN, 0},
    {ShotsCombo, "#32770", "dropped", SHOTS_OPEN_LOOK_IN, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "E35", "look_in", 0, 0},
    {ShotsCombo, "#32770", "folded", SHOTS_OPEN_LOOK_IN, 2},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * The last folder mode. The fixture folder changed every way a stream can keep (details,
 * sorted by size, Name widened, moved, sized, the toolbar on), closed, Streams and Explorer's
 * own values read, then opened again to see what came back. Streams is dropped at the end.
 */
static const ShotsEntry shots_streams[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsKeySave, SHOTS_EXPLORER_KEY, NULL, 1, 0},
    {ShotsExec, "C:\\W95T\\FOLD", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsWins, "CabinetWClass", "fresh", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsMenuNamed, "Details", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHeadAt, "CabinetWClass", "click", 1, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHeadAt, "CabinetWClass", NULL, 0, 1},
    {ShotsDownHere, NULL, NULL, 0, 0},
    {ShotsBy, NULL, NULL, 50, 0},
    {ShotsUpHere, NULL, NULL, 0, 0},
    {ShotsPlaceOf, "CabinetWClass", NULL, 100, 60},
    {ShotsSizeOf, "CabinetWClass", NULL, 520, 300},
    {ShotsCommand, "CabinetWClass", NULL, SHOTS_CMD_TOOLBAR, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsHeader, "CabinetWClass", "set", 0, 0},
    {ShotsWins, "CabinetWClass", "set", 0, 0},
    {ShotsItems, "CabinetWClass", "set", 8, 0},
    {ShotsShot, "V21", "streams_set", 0, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsDumpKey, SHOTS_STREAMS, "streams", 1, 0},
    {ShotsDumpKey, SHOTS_EXPLORER_KEY, "explorer", 0, 0},
    {ShotsExec, "C:\\W95T\\FOLD", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsHeader, "CabinetWClass", "again", 0, 0},
    {ShotsWins, "CabinetWClass", "again", 0, 0},
    {ShotsItems, "CabinetWClass", "again", 8, 0},
    {ShotsShot, "V22", "streams_again", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsKeyRestore, SHOTS_EXPLORER_KEY, NULL, 1, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * Three files of a scratch folder sent to the bin; then the folder of one removed and a new
 * file given the name of another, before each is restored from the bin's window: plainly,
 * into the folder that is gone, onto the name that is taken (Yes to its box).
 */
static const ShotsEntry shots_restore[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsMkdir, SHOTS_FIX "\\RST", NULL, 0, 0},
    {ShotsMkfile, SHOTS_FIX "\\RST\\One.txt", NULL, 10, 1},
    {ShotsMkfile, SHOTS_FIX "\\RST\\Two.txt", NULL, 20, 2},
    {ShotsMkdir, SHOTS_FIX "\\RST\\Gone", NULL, 0, 0},
    {ShotsMkfile, SHOTS_FIX "\\RST\\Gone\\Inner.txt", NULL, 30, 3},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsRecycle, SHOTS_FIX "\\RST\\One.txt", NULL, 0, 0},
    {ShotsRecycle, SHOTS_FIX "\\RST\\Two.txt", NULL, 0, 0},
    {ShotsRecycle, SHOTS_FIX "\\RST\\Gone\\Inner.txt", NULL, 0, 0},
    {ShotsRmtree, SHOTS_FIX "\\RST\\Gone", NULL, 0, 0},
    {ShotsMkfile, SHOTS_FIX "\\RST\\Two.txt", NULL, 5, 9},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsListAt, "Progman", NULL, 1, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsItems, "CabinetWClass", "bin", 8, 4},
    {ShotsFoldNamed, "CabinetWClass", "One", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Restore", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDir, SHOTS_FIX "\\RST", "one", 0, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsFoldNamed, "CabinetWClass", "Inner", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Restore", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B14", "restore_folder_gone", 0, 0},
    {ShotsAnswer, NULL, NULL, VK_RETURN, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDir, SHOTS_FIX "\\RST\\Gone", "gone", 0, 0},
    {ShotsFoldNamed, "CabinetWClass", "Two", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Restore", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B15", "restore_name_taken", 0, 0},
    {ShotsAnswer, NULL, NULL, 'Y', 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDir, SHOTS_FIX "\\RST", "two", 0, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsRmtree, SHOTS_FIX "\\RST", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsRmtree, SHOTS_FIX "\\RST", NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * The bin fixture: the read-only file and the program deleted together (Yes, then each one's
 * box, and Yes to All), the file without an extension and the one with four letters sent
 * after them; C:\RECYCLED's names, INFO's and desktop.ini's bytes; the bin 600 wide in
 * details; the four restored, which puts the fixture back.
 */
static const ShotsEntry shots_bin2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsExec, SHOTS_FIX "\\BIN", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsFoldNamed, "CabinetWClass", "ReadOnly", 0, SHOTS_CLICK},
    {ShotsDown, NULL, NULL, VK_CONTROL, 0},
    {ShotsFoldNamed, "CabinetWClass", "Tool", 0, SHOTS_CLICK},
    {ShotsUp, NULL, NULL, VK_CONTROL, 0},
    {ShotsKey, NULL, NULL, VK_DELETE, 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsAnswer, NULL, NULL, 'Y', 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B16", "special_file_box", 0, 0},
    {ShotsAnswer, NULL, NULL, 'A', 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "B17", "after_yes_to_all", 0, 0},
    /* A second special file's box takes Yes to All too; any other box left is cancelled. */
    {ShotsAnswer, NULL, NULL, 'A', 0},
    {ShotsAnswer, NULL, NULL, VK_ESCAPE, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsRecycle, SHOTS_FIX "\\BIN\\Noext", NULL, 0, 0},
    {ShotsRecycle, SHOTS_FIX "\\BIN\\Long.ABCD", NULL, 0, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsFileBytes, "C:\\RECYCLED\\INFO", "info", 0, 0},
    {ShotsFileBytes, "C:\\RECYCLED\\desktop.ini", "ini", 0, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsListAt, "Progman", NULL, 1, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsSizeOf, "CabinetWClass", NULL, 600, 320},
    {ShotsHeader, "CabinetWClass", "bin", 0, 0},
    {ShotsItems, "CabinetWClass", "bin", 8, 4},
    {ShotsShot, "B18", "bin_details_wide", 0, 0},
    {ShotsFoldNamed, "CabinetWClass", "ReadOnly", 0, SHOTS_CLICK},
    {ShotsDown, NULL, NULL, VK_CONTROL, 0},
    {ShotsFoldNamed, "CabinetWClass", "Tool", 0, SHOTS_CLICK},
    {ShotsFoldNamed, "CabinetWClass", "Noext", 0, SHOTS_CLICK},
    {ShotsFoldNamed, "CabinetWClass", "Long.ABCD", 0, SHOTS_CLICK},
    {ShotsUp, NULL, NULL, VK_CONTROL, 0},
    {ShotsFoldNamed, "CabinetWClass", "Long.ABCD", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Restore", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDir, SHOTS_FIX "\\BIN", "back", 0, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * Shift+Del answered Yes (gone, not binned); a file sent to the bin, the bin emptied by
 * Explorer, another sent: its DCn number after the Empty; the bin's DefaultIcon read before,
 * after each. The tail empties the bin again, as the mode found it after its own Empty.
 */
static const ShotsEntry shots_bin3[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsDumpKey, SHOTS_BIN_ICON, "icon0", 0, 1},
    {ShotsMkfile, SHOTS_FIX "\\BIN\\Scratch.txt", NULL, 33, 7},
    {ShotsMkfile, SHOTS_FIX "\\BIN\\E1.txt", NULL, 10, 8},
    {ShotsExec, SHOTS_FIX "\\BIN", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsFoldNamed, "CabinetWClass", "Scratch", 0, SHOTS_CLICK},
    {ShotsDown, NULL, NULL, VK_SHIFT, 0},
    {ShotsKey, NULL, NULL, VK_DELETE, 1},
    {ShotsUp, NULL, NULL, VK_SHIFT, 0},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsAnswer, NULL, NULL, 'Y', 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDir, SHOTS_FIX "\\BIN", "shiftdel", 0, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsRecycle, SHOTS_FIX "\\BIN\\E1.txt", NULL, 0, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsDumpKey, SHOTS_BIN_ICON, "icon1", 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsListAt, "Progman", NULL, 1, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenuNamed, "Empty Recycle Bin", NULL, 0, SHOTS_CLICK},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsAnswer, NULL, NULL, 'Y', 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsDumpKey, SHOTS_BIN_ICON, "icon2", 0, 1},
    {ShotsMkfile, SHOTS_FIX "\\BIN\\E2.txt", NULL, 10, 9},
    {ShotsRecycle, SHOTS_FIX "\\BIN\\E2.txt", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsDumpKey, SHOTS_BIN_ICON, "icon3", 0, 1},
    {ShotsShot, "B19", "bin_refilled", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenuNamed, "Empty Recycle Bin", NULL, 0, SHOTS_CLICK},
    {ShotsWaitFor, "#32770", NULL, 3, 0},
    {ShotsAnswer, NULL, NULL, 'Y', 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * Run 12's folder modes. A folder window keeps its bars in its stream (CabView's flags, run 11's
 * 0xC0 with both shown), and a window opened from a stream makes its bars before its view: which
 * bit is which bar, whether a folder never shown takes the bars of the window closed last, and
 * which of a stream's settings puts the status bar first among the children. N01-N04 are
 * FIX11's; Streams and StreamMRU go first, so each opens as if never shown, and again at the
 * end, after one more window closed with a fresh window's bars.
 */
static const ShotsEntry shots_fd_bars[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsDropKey, SHOTS_STREAM_MRU, "StreamMRU", 0, 0},
    {ShotsExec, SHOTS_FIX "\\N01", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShotWith, "FD01", "new_window", 0x07, 0},
    {ShotsBars, "CabinetWClass", NULL, 1, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDumpKey, SHOTS_STREAMS, "both", 1, 0},
    /* Never shown, after a window closed with its toolbar: does it take it? */
    {ShotsExec, SHOTS_FIX "\\N02", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShotWith, "FD02", "after_toolbar", 0x07, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDumpKey, SHOTS_STREAMS, "none", 1, 0},
    /* Never shown, after a window closed with neither bar; closed with the toolbar alone. */
    {ShotsExec, SHOTS_FIX "\\N03", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShotWith, "FD03", "after_none", 0x07, 0},
    {ShotsBars, "CabinetWClass", NULL, 1, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDumpKey, SHOTS_STREAMS, "toolbar", 1, 0},
    /* From their streams: N01 with both bars, N02 with neither. */
    {ShotsExec, SHOTS_FIX "\\N01", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShotWith, "FD04", "streamed_both", 0x07, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsExec, SHOTS_FIX "\\N02", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShotWith, "FD05", "streamed_none", 0x07, 0},
    {ShotsDumpKey, SHOTS_STREAM_MRU, "mru", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    /* One more window closed with a fresh one's bars, for whatever opens next. */
    {ShotsExec, SHOTS_FIX "\\N04", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 3, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsDropKey, SHOTS_STREAM_MRU, "StreamMRU", 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * N05's window: F04 focused, then View > Refresh (the first item focused again?); resized to
 * 600 wide in details and turned back to large icons (do its icons keep the places they flowed
 * into, as they do when the window is resized in large icons?); sorted by Size, then the other
 * way, and closed: how ViewView keeps the direction.
 */
static const ShotsEntry shots_fd_flow[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsKeySave, SHOTS_EXPLORER_KEY, NULL, 1, 0},
    {ShotsExec, SHOTS_FIX "\\N05", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsItems, "CabinetWClass", "start", 5, 0},
    {ShotsFoldNamed, "CabinetWClass", "F04", 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsListSel, "CabinetWClass", "before", 0, 0},
    {ShotsCommand, "CabinetWClass", NULL, SHOTS_CMD_REFRESH, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsListSel, "CabinetWClass", "refresh", 0, 0},
    {ShotsCommand, "CabinetWClass", NULL, SHOTS_VIEW_DETAILS, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsSizeOf, "CabinetWClass", NULL, 600, 260},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCommand, "CabinetWClass", NULL, SHOTS_VIEW_LARGE, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "flow", 5, 0},
    {ShotsShot, "FD06", "large_after_details", 0, 0},
    {ShotsCommand, "CabinetWClass", NULL, SHOTS_VIEW_DETAILS, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHeadAt, "CabinetWClass", "click", 1, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHeadAt, "CabinetWClass", "click", 1, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHeader, "CabinetWClass", "FD07", 0, 0},
    {ShotsItems, "CabinetWClass", "reversed", 5, 1},
    {ShotsShot, "FD07", "size_reversed", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsDumpKey, SHOTS_STREAMS, "sort", 1, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsKeyRestore, SHOTS_EXPLORER_KEY, NULL, 1, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* N07's window closed minimized, then closed maximized: what CabView keeps and how it opens. */
static const ShotsEntry shots_fd_min_max[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsExec, SHOTS_FIX "\\N07", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsWins, "CabinetWClass", "fresh", 0, 0},
    {ShotsSysCmd, "CabinetWClass", NULL, SC_MINIMIZE, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsWins, "CabinetWClass", "min", 0, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDumpKey, SHOTS_STREAMS, "min", 1, 0},
    {ShotsExec, SHOTS_FIX "\\N07", NULL, 0, 0},
    {ShotsWaitCount, "CabinetWClass", NULL, 1, 6},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsWins, "CabinetWClass", "again", 0, 0},
    {ShotsShot, "FD08", "after_minimized", 0, 0},
    {ShotsSysCmd, "CabinetWClass", NULL, SC_RESTORE, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsSysCmd, "CabinetWClass", NULL, SC_MAXIMIZE, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsWins, "CabinetWClass", "max", 0, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDumpKey, SHOTS_STREAMS, "max", 1, 0},
    {ShotsExec, SHOTS_FIX "\\N07", NULL, 0, 0},
    {ShotsWaitCount, "CabinetWClass", NULL, 1, 6},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsWins, "CabinetWClass", "again2", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsSysCmd, "CabinetWClass", NULL, SC_RESTORE, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * The commands' ids where run 11 read none: Open With... for a file of no registered type, in
 * its own menu and in File; File > New's rows (New > Shortcut); and the toolbar's buttons in My
 * Computer, with nothing and with its drive selected, where this project's shell grays Up and
 * Delete.
 */
static const ShotsEntry shots_fd_ids[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsMkdir, SHOTS_FIX "\\FDI", NULL, 0, 0},
    {ShotsMkfile, SHOTS_FIX "\\FDI\\Doc.txt", NULL, 10, 1},
    {ShotsMkfile, SHOTS_FIX "\\FDI\\Odd.q1z", NULL, 10, 2},
    {ShotsExec, SHOTS_FIX "\\FDI", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsFoldNamed, "CabinetWClass", "Odd.q1z", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "oddctx", 0, 0},
    {ShotsCloseMenus, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenus, NULL, "oddfile", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenuNamed, "New", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "new", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 3},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsListAt, "Progman", NULL, 0, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 1, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsToolbar, "CabinetWClass", "computer", 0, 0},
    {ShotsListAt, "CabinetWClass", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsToolbar, "CabinetWClass", "drive", 0, 0},
    {ShotsShot, "FD09", "computer_toolbar", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsRmtree, SHOTS_FIX "\\FDI", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsRmtree, SHOTS_FIX "\\FDI", NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * Three files of a scratch folder in the bin: the bin's toolbar with nothing and with one
 * selected, its File menu and the item's own menu (Restore's id); the focus after that item is
 * restored, and after View > Refresh with the last one focused; the other two restored last.
 */
static const ShotsEntry shots_fd_bin[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsMkdir, SHOTS_FIX "\\FDG", NULL, 0, 0},
    {ShotsMkfile, SHOTS_FIX "\\FDG\\Rb1.txt", NULL, 10, 1},
    {ShotsMkfile, SHOTS_FIX "\\FDG\\Rb2.txt", NULL, 20, 2},
    {ShotsMkfile, SHOTS_FIX "\\FDG\\Rb3.txt", NULL, 30, 3},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsRecycle, SHOTS_FIX "\\FDG\\Rb1.txt", NULL, 0, 0},
    {ShotsRecycle, SHOTS_FIX "\\FDG\\Rb2.txt", NULL, 0, 0},
    {ShotsRecycle, SHOTS_FIX "\\FDG\\Rb3.txt", NULL, 0, 0},
    {ShotsListAt, "Progman", NULL, 1, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 1, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsToolbar, "CabinetWClass", "bin", 0, 0},
    {ShotsItems, "CabinetWClass", "bin", 8, 0},
    {ShotsFoldNamed, "CabinetWClass", "Rb2", 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsToolbar, "CabinetWClass", "binitem", 0, 0},
    {ShotsShot, "FD10", "bin_item_toolbar", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsMenus, NULL, "binfile", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsFoldNamed, "CabinetWClass", "Rb2", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenus, NULL, "binctx", 0, 0},
    {ShotsMenuNamed, "Restore", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsListSel, "CabinetWClass", "restored", 0, 0},
    {ShotsItems, "CabinetWClass", "after", 8, 0},
    {ShotsFoldNamed, "CabinetWClass", "Rb3", 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCommand, "CabinetWClass", NULL, SHOTS_CMD_REFRESH, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsListSel, "CabinetWClass", "refresh", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFoldNamed, "CabinetWClass", "Rb1", 0, SHOTS_CLICK},
    {ShotsDown, NULL, NULL, VK_CONTROL, 0},
    {ShotsFoldNamed, "CabinetWClass", "Rb3", 0, SHOTS_CLICK},
    {ShotsUp, NULL, NULL, VK_CONTROL, 0},
    {ShotsFoldNamed, "CabinetWClass", "Rb3", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Restore", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDir, SHOTS_FIX "\\FDG", "back", 0, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsRmtree, SHOTS_FIX "\\FDG", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsRmtree, SHOTS_FIX "\\FDG", NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * The bin fixture's four files deleted together (Ctrl+A, Del, Yes): before each special file's
 * box is answered Yes, every one of its five headlines read whole (the hidden ones' words, places
 * filled or not) and the window's items read (does a file already sent leave the window during
 * the operation?); then the items after it, three times. The tail restores the four from the
 * bin's window and puts ReadOnly.txt's read-only bit back.
 */
static const ShotsEntry shots_fd_heads[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsDir, SHOTS_FIX "\\BIN", "before", 0, 0},
    {ShotsExec, SHOTS_FIX "\\BIN", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsItems, "CabinetWClass", "start", 8, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'A'},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKey, NULL, NULL, VK_DELETE, 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBoxText, NULL, "multi", 0, 0},
    {ShotsAnswer, NULL, NULL, 'Y', 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShotWith, "FD11", "first_special", 0x3F, 0},
    {ShotsKidText, "#32770", "h12291", 12291, 200},
    {ShotsKidText, "#32770", "h12292", 12292, 200},
    {ShotsKidText, "#32770", "h12293", 12293, 200},
    {ShotsKidText, "#32770", "h12294", 12294, 200},
    {ShotsKidText, "#32770", "h12295", 12295, 200},
    {ShotsItems, "CabinetWClass", "mid1", 8, 0},
    {ShotsAnswer, NULL, NULL, 'Y', 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShotWith, "FD12", "second_special", 0x3F, 0},
    {ShotsKidText, "#32770", "h12291", 12291, 200},
    {ShotsKidText, "#32770", "h12292", 12292, 200},
    {ShotsKidText, "#32770", "h12293", 12293, 200},
    {ShotsKidText, "#32770", "h12294", 12294, 200},
    {ShotsKidText, "#32770", "h12295", 12295, 200},
    {ShotsItems, "CabinetWClass", "mid2", 8, 0},
    {ShotsAnswer, NULL, NULL, 'Y', 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsItems, "CabinetWClass", "after0", 8, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsItems, "CabinetWClass", "after1", 8, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsItems, "CabinetWClass", "after2", 8, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    /* Any box still up is cancelled; then the four come back from the bin's window. */
    {ShotsAnswer, NULL, NULL, VK_ESCAPE, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsListAt, "Progman", NULL, 1, SHOTS_DOUBLE},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsFoldNamed, "CabinetWClass", "ReadOnly", 0, SHOTS_CLICK},
    {ShotsDown, NULL, NULL, VK_CONTROL, 0},
    {ShotsFoldNamed, "CabinetWClass", "Tool", 0, SHOTS_CLICK},
    {ShotsFoldNamed, "CabinetWClass", "Noext", 0, SHOTS_CLICK},
    {ShotsFoldNamed, "CabinetWClass", "Long.ABCD", 0, SHOTS_CLICK},
    {ShotsUp, NULL, NULL, VK_CONTROL, 0},
    {ShotsFoldNamed, "CabinetWClass", "Long.ABCD", 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Restore", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsAttrib, SHOTS_FIX "\\BIN\\ReadOnly.txt", NULL, FILE_ATTRIBUTE_READONLY, 0},
    {ShotsDir, SHOTS_FIX "\\BIN", "back", 0, 0},
    {ShotsBin, NULL, NULL, 0, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * The address box's tooltip, centred under it (run 11's one sample: 111 wide, 3 left of the
 * middle), with the window at x 100 and at x 500, where the screen's edge must pull it in; the
 * box dropped by F4 and with (C:) under the pointer (the selection's width, the rows' icons); then
 * N05 opened from Start > Run and N07 by ShellExecuteA, each by a path in lower case: their
 * captions.
 */
static const ShotsEntry shots_fd_centre[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
    {ShotsExec, SHOTS_FIX "\\N03", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsBars, "CabinetWClass", NULL, 1, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsPlaceOf, "CabinetWClass", NULL, 100, 40},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsTips, NULL, "x100", 0, 0},
    {ShotsHere, "FD13", "tip_at_100", 0, 0},
    {ShotsPark, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsPlaceOf, "CabinetWClass", NULL, 500, 40},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsToolAt, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsTips, NULL, "x500", 0, 0},
    {ShotsPark, NULL, NULL, 0, 0},
    {ShotsPlaceOf, "CabinetWClass", NULL, 100, 40},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKey, NULL, NULL, VK_F4, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCombo, "CabinetWClass", "f4", SHOTS_ADDRESS, 0},
    {ShotsShot, "FD14", "address_f4", 0, 0},
    {ShotsComboPick, NULL, NULL, 2, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsHere, "FD15", "address_hover_drive", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKey, NULL, NULL, 'R', 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsType, "c:\\w95t\\fix11\\n05\r", NULL, 0, 0},
    {ShotsWaitCount, "CabinetWClass", NULL, 2, 6},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsWins, "CabinetWClass", "run", 0, 0},
    {ShotsExec, "c:\\w95t\\fix11\\n07", NULL, 0, 0},
    {ShotsWaitCount, "CabinetWClass", NULL, 3, 6},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsWins, "CabinetWClass", "exec", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    /* The Run box, should it still be up, cancelled: only a box of the shell's takes the key. */
    {ShotsAnswer, NULL, NULL, VK_ESCAPE, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    /* N03 closed with its toolbar: one more window closed with a fresh one's bars. */
    {ShotsExec, SHOTS_FIX "\\N04", NULL, 0, 0},
    {ShotsWaitFor, "CabinetWClass", NULL, 3, 0},
    {ShotsBars, "CabinetWClass", NULL, 0, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsCloseAll, "CabinetWClass", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsDropKey, SHOTS_STREAMS, "Streams", 0, 0},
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

/*
 * Run 11's modes for the desktop, the Start menu, the taskbar and the Registry Editor. Copy B's
 * (Explorer's) start with ShotsShell and say "noshell" under Program Manager; copy A's Registry
 * Editor modes run under Program Manager as /regedit does. Every mode that changes something
 * ends in a tail (ShotsFinally) that puts it back, at the deadline too; in the Registry Editor's
 * the tail comes after ShotsClose, where ShotsTree's skip lands. Desktop items, menu items and
 * dialog controls are found by name or id, never by a fixed point.
 */

/* SHOTSD4's labels with a role of their own (shots_desk_labels has them all). */
#define SHOTS_DESK_WORD "Supercalifragilisticexpialidocious"
#define SHOTS_DESK_THREE "Wonderful Northwind Equipment"
#define SHOTS_DESK_FOUR "Wonderful Northwind Equipment Catalogue"
/* SHOTSS5's documents: twenty short names, then five wider ones, the newest. */
#define SHOTS_DOCS_SHORT "C:\\W95T\\FIX11\\Doc"
#define SHOTS_DOCS_WIDE "C:\\W95T\\FIX11\\A wider document "
#define SHOTS_REGEDIT_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Regedit"
#define SHOTS_REGEDIT_EXE "C:\\WINDOWS\\REGEDIT.EXE"
#define SHOTS_REG_EXPORT "C:\\W95T\\SHOTSR8.REG"
#define SHOTS_REG_EXPORT2 "C:\\W95T\\SHOTSR8B.REG"
#define SHOTS_REG_GOOD "C:\\W95T\\SHOTSR9.REG"
#define SHOTS_REG_BAD "C:\\W95T\\SHOTSR9B.REG"
/* REGEDIT /e always with a key: without one it writes the whole registry. */
#define SHOTS_REG_EXPORT_LINE                                                                   \
    SHOTS_REGEDIT_EXE " /e " SHOTS_REG_EXPORT2 " HKEY_CURRENT_USER\\W95TREG"
#define SHOTS_REG_SILENT_GOOD SHOTS_REGEDIT_EXE " /s " SHOTS_REG_GOOD
#define SHOTS_REG_SILENT_BAD SHOTS_REGEDIT_EXE " /s " SHOTS_REG_BAD
/* A REGEDIT4 script for HKCU\W95TREG alone, holding what /regedit's fixture holds. */
#define SHOTS_REG_SCRIPT                                                                        \
    "REGEDIT4\r\n\r\n[HKEY_CURRENT_USER\\W95TREG]\r\n\"Str\"=\"Hello W95T\"\r\n"                \
    "\"Bin\"=hex:01,02,03,fe\r\n\"Dw\"=dword:0000002a\r\n\"Empty\"=hex:\r\n\r\n"                \
    "[HKEY_CURRENT_USER\\W95TREG\\Sub One]\r\n\"Inner\"=\"x\"\r\n\r\n"                         \
    "[HKEY_CURRENT_USER\\W95TREG\\Sub Two]\r\n\r\n"
#define SHOTS_REG_NOT_SCRIPT "This file is not a registry script.\r\n"
/* LVM_SETITEMPOSITION's lParam: x in the low word, y in the high one. */
#define SHOTS_XY(x, y) ((y) * 65536 + (x))
/* Taskbar Properties' controls (SHOTSA6's T09). */
#define SHOTS_ID_OK 1
#define SHOTS_ID_TOP 1101
#define SHOTS_ID_HIDE 1102
#define SHOTS_ID_CLOCK 1103
#define SHOTS_ID_SMALL 1130
#define SHOTS_ID_APPLY 12321

/* SHOTSP2: the rest of copy B's setup, after /prune (shots_prune2). */
static const ShotsEntry shots_prune2_script[] = {
    {ShotsPrune2, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSD4: desktop labels on both sides of the wrap limit, one long word, names of three and
 * four lines; then focused and selected, selected only, focused only, neither, and the desktop
 * inactive. The tail deletes them and leaves My Computer focused with nothing selected, as at
 * rest (SD:27).
 */
static const ShotsEntry shots_desktop4[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsDeskFiles, NULL, NULL, 1, 0},
    {ShotsPause, NULL, NULL, 6, 0},
    {ShotsAt, NULL, "click", 600, 420},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D12", "labels", 0, 0},
    {ShotsListNamed, "Progman", SHOTS_DESK_THREE, SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D13", "three_focused", 0, 0},
    {ShotsDown, NULL, NULL, VK_CONTROL, 0},
    {ShotsListNamed, "Progman", SHOTS_DESK_FOUR, SHOTS_CLICK, 0},
    {ShotsUp, NULL, NULL, VK_CONTROL, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D14", "four_focused", 0, 0},
    {ShotsDown, NULL, NULL, VK_CONTROL, 0},
    {ShotsListNamed, "Progman", SHOTS_DESK_FOUR, SHOTS_CLICK, 0},
    {ShotsUp, NULL, NULL, VK_CONTROL, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D15", "four_unselected", 0, 0},
    {ShotsListNamed, "Progman", SHOTS_DESK_WORD, SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D16", "long_word", 0, 0},
    {ShotsFrontOf, "Shell_TrayWnd", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D17", "inactive", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsDeskFiles, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsListAt, "Progman", NULL, 0, SHOTS_CLICK},
    {ShotsAt, NULL, "click", 600, 420},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSD5: six desktop icons moved off the grid by LVM_SETITEMPOSITION, each offset from My
 * Computer's place (the grid's first cell) by fractions of the 75-pixel cell below, at and above
 * a half, two of them into one cell; then Line up Icons. The tail puts My Computer and the
 * Recycle Bin back where they were and deletes the four others.
 */
static const ShotsEntry shots_desktop5[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsItemPos, NULL, "found", 1, 0},
    {ShotsDeskFiles, NULL, "lineup", 1, 0},
    {ShotsPause, NULL, NULL, 5, 0},
    {ShotsItemPos, NULL, "added", 0, 0},
    {ShotsItemMove, "My Computer", NULL, 0, SHOTS_XY(120, 95)},
    {ShotsItemMove, "Recycle Bin", NULL, 0, SHOTS_XY(245, 200)},
    {ShotsItemMove, "Lineup A", NULL, 0, SHOTS_XY(412, 38)},
    {ShotsItemMove, "Lineup B", NULL, 0, SHOTS_XY(413, 262)},
    {ShotsItemMove, "Lineup C", NULL, 0, SHOTS_XY(515, 310)},
    {ShotsItemMove, "Lineup D", NULL, 0, SHOTS_XY(530, 305)},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "D18", "moved", 0, 0},
    {ShotsAt, NULL, "right", 600, 60},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Line up Icons", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsItemPos, NULL, "lined", 0, 0},
    {ShotsShot, "D19", "lined_up", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsItemPos, NULL, "back", 2, 0},
    {ShotsDeskFiles, NULL, "lineup", 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsItemPos, NULL, "end", 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSDK, SHOTSDK2: which of two icons rounding to one slot keeps it at Line up Icons, and
 * where the other goes. SHOTSD5's one collision (C and D at (7,4), the right edge) had the later
 * icon also the nearer, the higher, the righter and the last moved, so no rule could be chosen
 * (icon_layout.h:82). Here each mode puts the desktop's six icons in three pairs, at slots (2,1),
 * (5,1) and (2,4), away from the edges and from each other, every neighbouring slot free; each
 * pair's offsets from its slot (22,12 against 4,3) make the later icon (by list index) the nearer
 * or not, the higher or not, the righter or not, and SHOTSDK moves it last, SHOTSDK2 first. Over
 * the six pairs each rule (later index, earlier index, nearer, farther, higher, lower, righter,
 * lefter, moved last, moved first) predicts a winner pattern of its own. Offsets are from My
 * Computer's place at rest (21,2), the grid's first slot, 75 pixels a slot.
 *   Pair      slot   earlier icon (offset)      later icon (offset)        moved last
 *   SHOTSDK:  (2,1)  My Computer (-22,-12)      Recycle Bin (+4,+3)        later
 *             (5,1)  Lineup A (-4,+3)           Lineup B (+22,-12)         later
 *             (2,4)  Lineup C (+4,-3)           Lineup D (-22,+12)         later
 *   SHOTSDK2: (2,1)  My Computer (-22,+12)      Recycle Bin (+4,-3)        earlier
 *             (5,1)  Lineup A (+22,-12)         Lineup B (-4,+3)           earlier
 *             (2,4)  Lineup C (+4,+3)           Lineup D (-22,-12)         earlier
 * The tail puts My Computer and the Recycle Bin back where they were and deletes the four others.
 */
static const ShotsEntry shots_dk_line1[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsItemPos, NULL, "found", 1, 0},
    {ShotsDeskFiles, NULL, "lineup", 1, 0},
    {ShotsPause, NULL, NULL, 5, 0},
    {ShotsItemPos, NULL, "added", 0, 0},
    {ShotsItemMove, "My Computer", NULL, 0, SHOTS_XY(128, 63)},
    {ShotsItemMove, "Recycle Bin", NULL, 0, SHOTS_XY(154, 78)},
    {ShotsItemMove, "Lineup A", NULL, 0, SHOTS_XY(371, 78)},
    {ShotsItemMove, "Lineup B", NULL, 0, SHOTS_XY(397, 63)},
    {ShotsItemMove, "Lineup C", NULL, 0, SHOTS_XY(154, 297)},
    {ShotsItemMove, "Lineup D", NULL, 0, SHOTS_XY(128, 312)},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "DK01", "moved", 0, 0},
    {ShotsAt, NULL, "right", 600, 60},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Line up Icons", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsItemPos, NULL, "lined", 0, 0},
    {ShotsShot, "DK02", "lined_up", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsItemPos, NULL, "back", 2, 0},
    {ShotsDeskFiles, NULL, "lineup", 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsItemPos, NULL, "end", 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

static const ShotsEntry shots_dk_line2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsItemPos, NULL, "found", 1, 0},
    {ShotsDeskFiles, NULL, "lineup", 1, 0},
    {ShotsPause, NULL, NULL, 5, 0},
    {ShotsItemPos, NULL, "added", 0, 0},
    {ShotsItemMove, "Recycle Bin", NULL, 0, SHOTS_XY(154, 72)},
    {ShotsItemMove, "My Computer", NULL, 0, SHOTS_XY(128, 87)},
    {ShotsItemMove, "Lineup B", NULL, 0, SHOTS_XY(371, 78)},
    {ShotsItemMove, "Lineup A", NULL, 0, SHOTS_XY(397, 63)},
    {ShotsItemMove, "Lineup D", NULL, 0, SHOTS_XY(128, 288)},
    {ShotsItemMove, "Lineup C", NULL, 0, SHOTS_XY(154, 303)},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "DK03", "moved", 0, 0},
    {ShotsAt, NULL, "right", 600, 60},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Line up Icons", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsItemPos, NULL, "lined", 0, 0},
    {ShotsShot, "DK04", "lined_up", 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsItemPos, NULL, "back", 2, 0},
    {ShotsDeskFiles, NULL, "lineup", 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsItemPos, NULL, "end", 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSS5: Documents emptied, then twenty short and five wide documents added, the wide ones
 * last: its rows, their order and the cascade's width, by the mouse, then by the keys with Up
 * from the first row onto the last. The tail empties Documents again and deletes the files.
 */
static const ShotsEntry shots_start_docs2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsRecentClear, SHOTS_DOCS_SHORT, NULL, 20, 0},
    {ShotsRecentClear, SHOTS_DOCS_WIDE, NULL, 5, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsRecentMany, SHOTS_DOCS_SHORT, NULL, 20, 0},
    {ShotsRecentMany, SHOTS_DOCS_WIDE, NULL, 5, 0},
    {ShotsPause, NULL, NULL, 6, 0},
    {ShotsRecentList, NULL, "added", 0, 0},
    {ShotsKidAt, "Shell_TrayWnd", "Button", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsMenuAt, NULL, NULL, 0, 1},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsHere, "S27", "documents_25", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 3},
    {ShotsAt, NULL, NULL, 600, 100},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, 'D', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, VK_UP, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsHere, "S28", "documents_last", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 3},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsRecentClear, SHOTS_DOCS_SHORT, NULL, 20, 0},
    {ShotsRecentClear, SHOTS_DOCS_WIDE, NULL, 5, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsRecentList, NULL, "cleared", 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSS6: the cascades' width rule. Programs\W95T holds two chains of folders (shots_wide):
 * P opens Programs, two Downs reach W95T (folders come first, by name), and each Right opens
 * one more level of chain A with every level still open, so one shot holds them all; Lefts
 * close them back to W95T, and Down and Rights open chain B. The tail removes the folders.
 */
static const ShotsEntry shots_start_wide[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsWide, NULL, NULL, 1, 0},
    {ShotsPause, NULL, NULL, 6, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, 'P', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, VK_DOWN, 2},
    {ShotsKey, NULL, NULL, VK_RIGHT, 5},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsHere, "S29", "widths_a", 0, 0},
    {ShotsKey, NULL, NULL, VK_LEFT, 4},
    {ShotsKey, NULL, NULL, VK_DOWN, 1},
    {ShotsKey, NULL, NULL, VK_RIGHT, 4},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsHere, "S30", "widths_b", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsAt, NULL, "click", 400, 100},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWide, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSR12: the Registry Editor's Connect Network Registry box and its Browse... under
 * NoNetHood: what SHBrowseForFolderA shows there, or what comes instead, its tree read.
 */
static const ShotsEntry shots_reg_browse[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsKeySave, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsLaunch, SHOTS_REGEDIT_EXE, "RegEdit_RegEdit", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'C', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKidNamed, "#32770", "Browse", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "R47", "browse_nonethood", 0, 0},
    {ShotsTreeView, "#32770", "R47", 0, 0},
    {ShotsBoxText, NULL, "R47", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "R48", "browse_closed", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsKeyRestore, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSA7: the band's menu after Minimize All once a window (the Calculator) has come back by
 * its button: is Undo still offered? Then the clock's menu (its default item), and the menus
 * 0x0313 brings for Notepad's button, the driven program's, minimized and maximized. The tail
 * takes any Undo left, so that later modes find none.
 */
static const ShotsEntry shots_task_menu2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsLaunch, "C:\\WINDOWS\\NOTEPAD.EXE", "Notepad", 0, 0},
    {ShotsOpen, "C:\\WINDOWS\\CALC.EXE", NULL, 0, 0},
    {ShotsWaitFor, "SciCalc", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsTaskAt, NULL, NULL, -1, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Minimize All Windows", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsTaskAt, NULL, NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsTaskAt, NULL, NULL, -1, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "A28", "undo_after_return", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKidAt, "Shell_TrayWnd", "TrayClockWClass", SHOTS_RIGHT, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "A29", "clock_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsTaskAt, NULL, NULL, 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "A30", "minimized_button_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsTaskAt, NULL, NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, VK_SPACE},
    {ShotsKey, NULL, NULL, 'X', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsTaskAt, NULL, NULL, 0, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "A31", "maximized_button_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsTaskAt, NULL, NULL, -1, SHOTS_RIGHT},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsMenuNamed, "Undo", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsCloseAll, "SciCalc", NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSA8: Taskbar Properties' options each alone, applied and read back through ABM_GETSTATE,
 * the work area and the bar's window (StuckRects is written only at the session's end, so it is
 * printed before and after for that): Always on top off and on, Auto hide on (the bar hidden)
 * and off, the clock off and on, closed with OK. The tail opens the box again if anything
 * applied still differs from what was found.
 */
static const ShotsEntry shots_task_props2[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsStuck, NULL, NULL, 0, 0},
    {ShotsBarState, NULL, "start", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, 'S', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, 'T', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsOption, NULL, NULL, 0, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_TOP, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_APPLY, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsBarState, NULL, "top_off", 0, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_TOP, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_APPLY, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsBarState, NULL, "top_on", 0, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_HIDE, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_APPLY, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsBarState, NULL, "hide_on", 0, 0},
    {ShotsShot, "A32", "autohide_applied", 0, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_HIDE, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_APPLY, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsBarState, NULL, "hide_off", 0, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_CLOCK, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_APPLY, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsBarState, NULL, "clock_off", 0, 0},
    {ShotsShot, "A33", "clock_hidden", 0, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_CLOCK, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_OK, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsBarState, NULL, "clock_on", 0, 0},
    {ShotsStuck, NULL, NULL, 1, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsOptionsBack, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSA10: Show small icons in Start menu applied (OK): the Start menu, its Programs cascade
 * and the Run box with small icons (the Run box's place, A9:4599). The tail opens Taskbar
 * Properties again and puts the option back.
 */
static const ShotsEntry shots_small_icons[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsBarState, NULL, "start", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, 'S', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, 'T', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsOption, NULL, NULL, 0, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_SMALL, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_OK, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "A34", "start_small", 0, 0},
    {ShotsKey, NULL, NULL, 'P', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsHere, "A35", "programs_small", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKey, NULL, NULL, 'R', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "A36", "run_box_small", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsOptionsBack, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSA9: Auto hide applied (OK), then the bar's rectangle watched as the pointer comes to the
 * screen's bottom edge (the bar hides as soon as OK leaves the pointer off it), leaves, comes
 * back, leaves and comes back again, and the work area while the bar is hidden and shown. The
 * tail opens Taskbar Properties again and puts the option back.
 */
static const ShotsEntry shots_auto_hide[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsBarState, NULL, "start", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_ESCAPE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, 'S', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsKey, NULL, NULL, 'T', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsOption, NULL, NULL, 0, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_HIDE, 0},
    {ShotsOption, NULL, NULL, SHOTS_ID_OK, 0},
    {ShotsAt, NULL, NULL, 320, 479},
    {ShotsBarWatch, NULL, "back0", 2000, 0},
    {ShotsAt, NULL, NULL, 320, 200},
    {ShotsBarWatch, NULL, "leave1", 2500, 0},
    {ShotsBarState, NULL, "hidden", 0, 0},
    {ShotsShot, "A37", "hidden", 0, 0},
    {ShotsAt, NULL, NULL, 320, 479},
    {ShotsBarWatch, NULL, "back1", 2000, 0},
    {ShotsHere, "A38", "shown", 0, 0},
    {ShotsBarState, NULL, "shown", 0, 0},
    {ShotsAt, NULL, NULL, 320, 200},
    {ShotsBarWatch, NULL, "leave2", 2500, 0},
    {ShotsAt, NULL, NULL, 320, 479},
    {ShotsBarWatch, NULL, "back2", 2000, 0},
    {ShotsAt, NULL, NULL, 320, 200},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsOptionsBack, NULL, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSR7: Connect Network Registry to NOSUCH and to this machine's own name (the Registry
 * Editor refuses that one itself): its box each time and its tree after
 * (RegConnectRegistryA's own answers are Q85RISK's, 85R:98-120); then the box its Browse...
 * opens, to set beside BF01.
 */
static const ShotsEntry shots_reg_connect[] = {
    {ShotsKeySave, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsLaunch, SHOTS_REGEDIT_EXE, "RegEdit_RegEdit", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'C', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsType, "NOSUCH\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "R32", "connect_nosuch", 0, 0},
    {ShotsBoxText, NULL, "R32", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsTreeView, "RegEdit_RegEdit", "R32", 0, 0},
    {ShotsBoxText, NULL, "after", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'C', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsTypeName, NULL, NULL, 1, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "R33", "connect_self", 0, 0},
    {ShotsBoxText, NULL, "R33", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsTreeView, "RegEdit_RegEdit", "R33", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'C', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKidNamed, "#32770", "Browse", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShot, "R34", "browse", 0, 0},
    {ShotsTreeView, "#32770", "R34", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsKeyRestore, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSR8: Export Registry File for HKCU\W95TREG as the selected branch (the box photographed
 * with it chosen), the file's bytes traced; REGEDIT /e of the same key and its file. Both files
 * are deleted, and the Recent shortcut the box made with them.
 */
static const ShotsEntry shots_reg_export[] = {
    {ShotsKeySave, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsRecentKeep, NULL, NULL, 0, 0},
    {ShotsDeleteFile, SHOTS_REG_EXPORT, NULL, 0, 0},
    {ShotsDeleteFile, SHOTS_REG_EXPORT2, NULL, 0, 0},
    {ShotsFixture, NULL, NULL, 0, 0},
    {ShotsLaunch, SHOTS_REGEDIT_EXE, "RegEdit_RegEdit", 0, 0},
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
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'E', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "R35", "export_branch", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'N'},
    {ShotsType, SHOTS_REG_EXPORT "\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsFileDump, SHOTS_REG_EXPORT, NULL, 0, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsRunWait, SHOTS_REG_EXPORT_LINE, "export", 4000, 0},
    {ShotsFileDump, SHOTS_REG_EXPORT2, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsDeleteFile, SHOTS_REG_EXPORT, NULL, 0, 0},
    {ShotsDeleteFile, SHOTS_REG_EXPORT2, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsRecentKeep, NULL, NULL, 1, 0},
    {ShotsKeyRestore, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSR9: Import Registry File with HKCU\W95TREG absent: a REGEDIT4 script (the box after it,
 * the key read back), then a file that is no script (its box); then, the key deleted again,
 * REGEDIT /s of each: exit codes, the key read back, and any box /s still shows.
 */
static const ShotsEntry shots_reg_import[] = {
    {ShotsKeySave, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsRecentKeep, NULL, NULL, 0, 0},
    {ShotsWriteFile, SHOTS_REG_GOOD, SHOTS_REG_SCRIPT, 0, 0},
    {ShotsWriteFile, SHOTS_REG_BAD, SHOTS_REG_NOT_SCRIPT, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsLaunch, SHOTS_REGEDIT_EXE, "RegEdit_RegEdit", 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'I', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsType, SHOTS_REG_GOOD "\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "R36", "import_done", 0, 0},
    {ShotsBoxText, NULL, "R36", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKeyShow, "W95TREG", "imported", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'R'},
    {ShotsKey, NULL, NULL, 'I', 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsType, SHOTS_REG_BAD "\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "R37", "import_not_script", 0, 0},
    {ShotsBoxText, NULL, "R37", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsRunWait, SHOTS_REG_SILENT_GOOD, "silent", 3000, 0},
    {ShotsKeyShow, "W95TREG", "silent", 0, 0},
    {ShotsRunWait, SHOTS_REG_SILENT_BAD, "silent_bad", 2500, 0},
    {ShotsShot, "R38", "silent_not_script", 0, 0},
    {ShotsBoxText, NULL, "R38", 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsDeleteFile, SHOTS_REG_GOOD, NULL, 0, 0},
    {ShotsDeleteFile, SHOTS_REG_BAD, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsRecentKeep, NULL, NULL, 1, 0},
    {ShotsKeyRestore, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSR10: the String editor's data replaced and OKed (the list and the value after, with
 * "(invalid DWORD value)", beside a three-byte REG_DWORD); that value's editor; a decimal
 * DWORD past 4294967295 OKed (the box, or what is kept).
 */
static const ShotsEntry shots_reg_values[] = {
    {ShotsKeySave, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsFixture, NULL, NULL, 0, 0},
    {ShotsOddValue, NULL, NULL, 0, 0},
    {ShotsLaunch, SHOTS_REGEDIT_EXE, "RegEdit_RegEdit", 0, 0},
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
    {ShotsType, "Changed text\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "R39", "string_okayed", 0, 0},
    {ShotsKeyShow, "W95TREG", "string", 0, 0},
    {ShotsType, "O", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "R40", "odd_dword", 0, 0},
    {ShotsBoxText, NULL, "R40", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsType, "D", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'D'},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsType, "99999999999\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "R41", "dword_too_big", 0, 0},
    {ShotsBoxText, NULL, "R41", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKeyShow, "W95TREG", "dword", 0, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsKeyRestore, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* SHOTSR13: the Binary editor typed into and OKed, then the value delete box (Yes). */
static const ShotsEntry shots_reg_binary[] = {
    {ShotsKeySave, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsFixture, NULL, NULL, 0, 0},
    {ShotsLaunch, SHOTS_REGEDIT_EXE, "RegEdit_RegEdit", 0, 0},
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
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsType, "0A0B", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "R42", "binary_typed", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsKeyShow, "W95TREG", "binary", 0, 0},
    /* Still up if its hex control kept Enter: read, then cancelled. */
    {ShotsBoxText, NULL, "binary", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsType, "E", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_DELETE, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "R43", "value_delete_box", 0, 0},
    {ShotsBoxText, NULL, "R43", 0, 0},
    {ShotsKey, NULL, NULL, 'Y', 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKeyShow, "W95TREG", "deleted", 0, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsKeyRestore, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* SHOTSR14: a value renamed onto an existing name (the box), then Edit, New, String Value. */
static const ShotsEntry shots_reg_names[] = {
    {ShotsKeySave, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsFixture, NULL, NULL, 0, 0},
    {ShotsLaunch, SHOTS_REGEDIT_EXE, "RegEdit_RegEdit", 0, 0},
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
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsType, "Str\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "R44", "rename_taken", 0, 0},
    {ShotsBoxText, NULL, "R44", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsKeyShow, "W95TREG", "renamed", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsMenuNamed, "New", NULL, 0, SHOTS_MOVE},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsMenuNamed, "String Value", NULL, 1, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShot, "R45", "new_string_value", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKeyShow, "W95TREG", "new", 0, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsKeyRestore, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSR11: Copy Key Name on W95TREG\Sub One (the clipboard's text read, the clipboard put
 * back after); then HKEY_DYN_DATA, the last root, selected by End and Find run from it to the
 * registry's end: the box that ends it.
 */
static const ShotsEntry shots_reg_find[] = {
    {ShotsKeySave, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsFixture, NULL, NULL, 0, 0},
    {ShotsLaunch, SHOTS_REGEDIT_EXE, "RegEdit_RegEdit", 0, 0},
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
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_DOWN, 1},
    {ShotsTree, "Sub One", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsMenuNamed, "Copy Key Name", NULL, 0, SHOTS_CLICK},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsClip, NULL, NULL, 1, 0},
    {ShotsKey, NULL, NULL, VK_HOME, 1},
    {ShotsKey, NULL, NULL, VK_END, 1},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsTree, "HKEY_DYN_DATA", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'F'},
    {ShotsWait, NULL, NULL, 0, 0},
    {ShotsType, "W95TNOSUCHTEXT\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 4, 0},
    {ShotsShot, "R46", "find_end", 0, 0},
    {ShotsBoxText, NULL, "R46", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsKeyRestore, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSR15: the DWORD editor in decimal with a number past 4294967295 typed, its edit read
 * (WM_GETTEXT) and photographed before Enter, then what Enter left: eleven nines first (run
 * 11's R41 was taken after Enter only), then 4294967296, one past the largest DWORD. The
 * values read back say what was kept. Its settings tree is kept whole and put back once it
 * has exited.
 */
static const ShotsEntry shots_reg_decimal[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_REGEDIT_KEY, NULL, 1, 0},
    {ShotsFixture, NULL, NULL, 0, 0},
    {ShotsLaunch, SHOTS_REGEDIT_EXE, "RegEdit_RegEdit", 0, 0},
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
    {ShotsType, "D", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'D'},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsType, "99999999999", NULL, 0, 0},
    {ShotsKidText, "#32770", "Edit", 1001, 0},
    {ShotsShotWith, "RG01", "nines_typed", 0x3F, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsBoxText, NULL, "RG01", 0, 0},
    {ShotsKeyShow, "W95TREG", "nines", 0, 0},
    {ShotsType, "D", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWaitFor, "#32770", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'D'},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsType, "4294967296", NULL, 0, 0},
    {ShotsShotWith, "RG02", "edge_typed", 0x3F, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsBoxText, NULL, "RG02", 0, 0},
    {ShotsKeyShow, "W95TREG", "edge", 0, 0},
    {ShotsFront, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsFixtureDrop, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_REGEDIT_KEY, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * Run 12's Paint modes. Paint starts from its own folder, and only on copy B: it rewrites HKCR
 * at every start. Each mode begins at Paint's first start, its Applets key kept in slot 0 and
 * put back once Paint has written it at its exit. The frame goes to 20,20 560x410, clear of
 * this program's window at 600,440 and of the parking spot; its client then starts at 24,61,
 * where MFC lays out the tool box, the colour box and the view as hand.mspaint shows them: tool
 * (c, r) at 16 + 25c, 13 + 25r; swatch (c, r) at 38 + 16c, 307 + 16r (58 and 42 above the
 * client's bottom); the picture's pixel (x, y) at 62 + x, 6 + y, which is 86 + x, 67 + y on the
 * screen. The modes that save use a folder of their own, made after Paint starts and removed
 * after it ends.
 */
/*
 * A quoted command line: Paint takes whatever follows the first space of an
 * unquoted one for a document to open.
 */
#define SHOTS_PAINT_LINE "\"C:\\Program Files\\Accessories\\MSPAINT.EXE\""
#define SHOTS_PAINT_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\Paint"
#define SHOTS_PAINT_DIR "C:\\W95T\\PA12"
#define SHOTS_PA_TOOL(c, r) (16 + 25 * (c)), (13 + 25 * (r))
#define SHOTS_PA_SWATCH(c, r) (38 + 16 * (c)), (307 + 16 * (r))
#define SHOTS_PA_AT(x, y) (62 + (x)), (6 + (y))
#define SHOTS_PA_SCREEN(x, y) (86 + (x)), (67 + (y))
#define SHOTS_PA_SELECT SHOTS_PA_TOOL(1, 0)
#define SHOTS_PA_ERASER SHOTS_PA_TOOL(0, 1)
#define SHOTS_PA_FILL SHOTS_PA_TOOL(1, 1)
#define SHOTS_PA_PENCIL SHOTS_PA_TOOL(0, 3)
#define SHOTS_PA_AIRBRUSH SHOTS_PA_TOOL(0, 4)
#define SHOTS_PA_TEXT SHOTS_PA_TOOL(1, 4)
#define SHOTS_PA_LINE SHOTS_PA_TOOL(0, 5)
#define SHOTS_PA_CURVE SHOTS_PA_TOOL(1, 5)
#define SHOTS_PA_RECTANGLE SHOTS_PA_TOOL(0, 6)
#define SHOTS_PA_POLYGON SHOTS_PA_TOOL(1, 6)
#define SHOTS_PA_ELLIPSE SHOTS_PA_TOOL(0, 7)
#define SHOTS_PA_ROUNDED SHOTS_PA_TOOL(1, 7)
#define SHOTS_PA_RED SHOTS_PA_SWATCH(2, 1)
/* 255,128,64: no colour of the 16-colour table, so its save says how Paint maps it. */
#define SHOTS_PA_ORANGE SHOTS_PA_SWATCH(13, 1)
/* A box photographed with its controls and the texts they hold now (WM_GETTEXT). */
#define SHOTS_PA_BOX ((int) (PROBE_SHOT_EVERY | PROBE_SHOT_KIDTEXT))
/* Save As's type list (cmb1): Monochrome, 16 Color, 256 Color and 24-bit Bitmap, in order. */
#define SHOTS_PA_TYPES 1136

/*
 * SHOTSPA: Paint at its first start, its launch between two laps: the fresh window, its six
 * menus one after another (Right goes from each to the next), View's Zoom at 100%. Then a
 * pencil line, the File menu again and Set As Wallpaper (Tiled): with the picture untitled and
 * changed, Paint asks for a save first; its box is answered Cancel, so that no wallpaper is
 * set. The save prompt at the close is answered No, and what Paint wrote at its exit is listed
 * before its key is put back.
 */
static const ShotsEntry shots_paint_menus[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, "MSPaintApp", NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_PAINT_KEY, NULL, 1, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsTypeLap, "", "start", 0, 0},
    {ShotsLaunchLine, SHOTS_PAINT_LINE, "MSPaintApp", 0, 0},
    {ShotsTypeLap, "", "launch", 0, 0},
    {ShotsPlace, NULL, NULL, 20, 20},
    {ShotsSize, NULL, NULL, 560, 410},
    {ShotsShotWith, "PA01", "fresh", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsShotWith, "PA02", "file_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsShotWith, "PA03", "edit_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsShotWith, "PA04", "view_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsShotWith, "PA05", "image_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsShotWith, "PA06", "options_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsShotWith, "PA07", "help_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsKey, NULL, NULL, 'Z', 1},
    {ShotsShotWith, "PA08", "zoom_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 3},
    {ShotsClick, NULL, NULL, SHOTS_PA_PENCIL},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(40, 40)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(200, 120)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsShotWith, "PA09", "file_menu_drawn", 0, 0},
    {ShotsKey, NULL, NULL, 'W', 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsShotWith, "PA10", "wallpaper_box", SHOTS_PA_BOX, 0},
    {ShotsBoxText, NULL, "PA10", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitFor, "#32770", NULL, 2, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_PAINT_KEY, NULL, 1, 1},
    {ShotsTreeRestore, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSPA2: the Image menu's boxes. Attributes as it opens (the new picture's size and units),
 * then 160x120, small enough to stay in view through what follows; a black rectangle on red;
 * Flip and Rotate as it opens, applied as it is: Flip horizontal, the choice the box opens
 * with; Stretch and Skew at 50% across and 20 degrees, its edits found by the texts they open
 * with; then Black and white, whose question
 * is photographed and answered Yes.
 */
static const ShotsEntry shots_paint_image[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, "MSPaintApp", NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsLaunchLine, SHOTS_PAINT_LINE, "MSPaintApp", 0, 0},
    {ShotsPlace, NULL, NULL, 20, 20},
    {ShotsSize, NULL, NULL, 560, 410},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'E'},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsShotWith, "PA11", "attributes", SHOTS_PA_BOX, 0},
    {ShotsKidAt, "#32770", "Edit", SHOTS_DOUBLE, 0},
    {ShotsType, "160\t120\r", NULL, 0, 0},
    {ShotsClick, NULL, NULL, SHOTS_PA_RECTANGLE},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(10, 10)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(70, 50)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsClick, NULL, NULL, SHOTS_PA_RED},
    {ShotsClick, NULL, NULL, SHOTS_PA_FILL},
    {ShotsClick, NULL, NULL, SHOTS_PA_AT(120, 80)},
    {ShotsShot, "PA12", "small_picture", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'R'},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsShotWith, "PA13", "flip_rotate", SHOTS_PA_BOX, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsShot, "PA14", "flipped", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'W'},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsKidNamed, "#32770", "100", SHOTS_DOUBLE, 0},
    {ShotsType, "50", NULL, 0, 0},
    {ShotsKidNamed, "#32770", "0", SHOTS_DOUBLE, 0},
    {ShotsType, "20", NULL, 0, 0},
    {ShotsShotWith, "PA15", "stretch_skew", SHOTS_PA_BOX, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsShot, "PA16", "stretched_skewed", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'E'},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'B'},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsShotWith, "PA17", "bw_question", SHOTS_PA_BOX, 0},
    {ShotsKey, NULL, NULL, 'Y', 1},
    {ShotsShot, "PA18", "black_white", 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitFor, "#32770", NULL, 2, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSPA3: a black rectangle on red at 400%: the thumbnail half a second after its first show,
 * Zoom's menu there and its Custom Zoom box, the grid. Then back at 100%, Invert Colors and the
 * Edit menu, F4 (Repeat is Paint's redo, so it does nothing yet), Undo and the Edit menu again,
 * and F4 once more.
 */
static const ShotsEntry shots_paint_zoom[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, "MSPaintApp", NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsLaunchLine, SHOTS_PAINT_LINE, "MSPaintApp", 0, 0},
    {ShotsPlace, NULL, NULL, 20, 20},
    {ShotsSize, NULL, NULL, 560, 410},
    {ShotsClick, NULL, NULL, SHOTS_PA_RECTANGLE},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(10, 10)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(60, 40)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsClick, NULL, NULL, SHOTS_PA_RED},
    {ShotsClick, NULL, NULL, SHOTS_PA_FILL},
    {ShotsClick, NULL, NULL, SHOTS_PA_AT(200, 150)},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_NEXT},
    {ShotsShotWith, "PA19", "thumbnail", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsKey, NULL, NULL, 'Z', 1},
    {ShotsShotWith, "PA20", "zoom_menu_large", 0, 0},
    {ShotsKey, NULL, NULL, 'U', 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsShotWith, "PA21", "custom_zoom", SHOTS_PA_BOX, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'G'},
    {ShotsShot, "PA22", "grid", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_PRIOR},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'I'},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsShotWith, "PA23", "edit_inverted", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsKey, NULL, NULL, VK_F4, 1},
    {ShotsShot, "PA24", "f4_inverted", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'Z'},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsShotWith, "PA25", "edit_undone", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsKey, NULL, NULL, VK_F4, 1},
    {ShotsShot, "PA26", "f4_undone", 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitFor, "#32770", NULL, 2, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSPA4: the shape tools from scripted drags: a rounded rectangle, a curve with its two
 * bends, a polygon closed by a double click, an ellipse and a line; then the rounded
 * rectangle filled black, the eraser dragged across it and the airbrush held half a second.
 * The spray's dots stay a picture for the pixel twin.
 */
static const ShotsEntry shots_paint_tools[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, "MSPaintApp", NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsLaunchLine, SHOTS_PAINT_LINE, "MSPaintApp", 0, 0},
    {ShotsPlace, NULL, NULL, 20, 20},
    {ShotsSize, NULL, NULL, 560, 410},
    {ShotsClick, NULL, NULL, SHOTS_PA_ROUNDED},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(20, 20)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(140, 90)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsClick, NULL, NULL, SHOTS_PA_CURVE},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(170, 80)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(300, 80)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsClick, NULL, NULL, SHOTS_PA_AT(200, 20)},
    {ShotsClick, NULL, NULL, SHOTS_PA_AT(270, 140)},
    {ShotsClick, NULL, NULL, SHOTS_PA_POLYGON},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(330, 30)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(450, 40)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsClick, NULL, NULL, SHOTS_PA_AT(430, 120)},
    /* Two clicks a tick apart are no double click: this one is made where the screen has it. */
    {ShotsAt, NULL, "dbl", SHOTS_PA_SCREEN(340, 110)},
    {ShotsClick, NULL, NULL, SHOTS_PA_ELLIPSE},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(20, 120)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(140, 190)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsClick, NULL, NULL, SHOTS_PA_LINE},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(170, 170)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(300, 230)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsShot, "PA27", "shapes", 0, 0},
    {ShotsClick, NULL, NULL, SHOTS_PA_FILL},
    {ShotsClick, NULL, NULL, SHOTS_PA_AT(80, 55)},
    {ShotsClick, NULL, NULL, SHOTS_PA_ERASER},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(10, 55)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(150, 60)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsClick, NULL, NULL, SHOTS_PA_AIRBRUSH},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(400, 190)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsShot, "PA28", "eraser_airbrush", 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitFor, "#32770", NULL, 2, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSPA5: text over a black rectangle and beside it. A text box with the Fonts toolbar Paint
 * shows with it, and View's Text Toolbar while the box is open; a second box after Draw
 * Opaque (unchecked at the start) is turned on, so the two show both backgrounds; the Options
 * menu with it checked, and Edit Colors from there, folded and with its custom colours.
 */
static const ShotsEntry shots_paint_text[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, "MSPaintApp", NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsLaunchLine, SHOTS_PAINT_LINE, "MSPaintApp", 0, 0},
    {ShotsPlace, NULL, NULL, 20, 20},
    {ShotsSize, NULL, NULL, 560, 410},
    {ShotsClick, NULL, NULL, SHOTS_PA_RECTANGLE},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(20, 20)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(160, 150)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsClick, NULL, NULL, SHOTS_PA_FILL},
    {ShotsClick, NULL, NULL, SHOTS_PA_AT(90, 85)},
    {ShotsClick, NULL, NULL, SHOTS_PA_TEXT},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(100, 40)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(260, 70)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsType, "Paint text one", NULL, 0, 0},
    {ShotsShotWith, "PA29", "text_box", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsShotWith, "PA30", "view_menu_text", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    /* Another tool ends the box (a click beside it could open the next one); the line's
     * button is far below where the Fonts toolbar may float. */
    {ShotsClick, NULL, NULL, SHOTS_PA_LINE},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsKey, NULL, NULL, 'D', 1},
    {ShotsClick, NULL, NULL, SHOTS_PA_TEXT},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(100, 90)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(260, 120)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsType, "Paint text two", NULL, 0, 0},
    {ShotsClick, NULL, NULL, SHOTS_PA_LINE},
    {ShotsShot, "PA31", "texts", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsShotWith, "PA32", "options_opaque", 0, 0},
    {ShotsKey, NULL, NULL, 'E', 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsShotWith, "PA33", "edit_colors", SHOTS_PA_BOX, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'D'},
    {ShotsShotWith, "PA34", "edit_colors_full", SHOTS_PA_BOX, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitFor, "#32770", NULL, 2, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSPA6: the new picture filled orange and saved under four names in Save As's four types,
 * the first in the type the box offers, each other picked from the dropped list (the box acts
 * on its type list when the list closes); each file's size, CRC and first bytes, read once
 * every save is done, and the picture as Paint shows it after the monochrome save.
 */
static const ShotsEntry shots_paint_formats[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, "MSPaintApp", NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsRecentKeep, NULL, NULL, 0, 0},
    /* Kept and put back, not emptied: no step here reads it or shows the Edit menu. */
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsLaunchLine, SHOTS_PAINT_LINE, "MSPaintApp", 0, 0},
    {ShotsMkdir, SHOTS_PAINT_DIR, NULL, 0, 0},
    {ShotsPlace, NULL, NULL, 20, 20},
    {ShotsSize, NULL, NULL, 560, 410},
    {ShotsClick, NULL, NULL, SHOTS_PA_ORANGE},
    {ShotsClick, NULL, NULL, SHOTS_PA_FILL},
    {ShotsClick, NULL, NULL, SHOTS_PA_AT(100, 100)},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'S'},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsType, SHOTS_PAINT_DIR "\\F24.BMP\r", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'A', 1},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsType, SHOTS_PAINT_DIR "\\F256.BMP", NULL, 0, 0},
    {ShotsCombo, "#32770", "types256", SHOTS_PA_TYPES, 1},
    {ShotsComboPick, NULL, "click", 2, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'A', 1},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsType, SHOTS_PAINT_DIR "\\F16.BMP", NULL, 0, 0},
    {ShotsCombo, "#32770", "types16", SHOTS_PA_TYPES, 1},
    {ShotsComboPick, NULL, "click", 1, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'A', 1},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsType, SHOTS_PAINT_DIR "\\F1.BMP", NULL, 0, 0},
    {ShotsCombo, "#32770", "types1", SHOTS_PA_TYPES, 1},
    {ShotsComboPick, NULL, "click", 0, 0},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsFileCrc, SHOTS_PAINT_DIR "\\F24.BMP", NULL, 0, 0},
    {ShotsFileCrc, SHOTS_PAINT_DIR "\\F256.BMP", NULL, 0, 0},
    {ShotsFileCrc, SHOTS_PAINT_DIR "\\F16.BMP", NULL, 0, 0},
    {ShotsFileCrc, SHOTS_PAINT_DIR "\\F1.BMP", NULL, 0, 0},
    {ShotsShot, "PA35", "after_mono_save", 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitFor, "#32770", NULL, 2, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsRecentKeep, NULL, NULL, 1, 0},
    {ShotsRmtree, SHOTS_PAINT_DIR, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSPA7: a pencil line saved, then the Edit menu and Undo: whether a save ends what can be
 * undone; F4 after the Undo. A piece of the line selected away from the picture's corner,
 * written by Copy To, the selection dropped, and the file pasted back by Paste From: where
 * Paste From puts it. Both files' bytes are read.
 */
static const ShotsEntry shots_paint_undo[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, "MSPaintApp", NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsRecentKeep, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsLaunchLine, SHOTS_PAINT_LINE, "MSPaintApp", 0, 0},
    {ShotsMkdir, SHOTS_PAINT_DIR, NULL, 0, 0},
    {ShotsPlace, NULL, NULL, 20, 20},
    {ShotsSize, NULL, NULL, 560, 410},
    {ShotsClick, NULL, NULL, SHOTS_PA_PENCIL},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(40, 40)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(200, 120)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'S'},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsType, SHOTS_PAINT_DIR "\\UNDO.BMP\r", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsShotWith, "PA36", "edit_saved", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'Z'},
    {ShotsShot, "PA37", "undo_saved", 0, 0},
    {ShotsKey, NULL, NULL, VK_F4, 1},
    {ShotsClick, NULL, NULL, SHOTS_PA_SELECT},
    {ShotsPress, NULL, NULL, SHOTS_PA_AT(100, 60)},
    {ShotsMove, NULL, NULL, SHOTS_PA_AT(170, 110)},
    {ShotsRelease, NULL, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsType, SHOTS_PAINT_DIR "\\PIECE.BMP\r", NULL, 0, 0},
    {ShotsClick, NULL, NULL, SHOTS_PA_AT(300, 200)},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsKey, NULL, NULL, 'F', 1},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsType, SHOTS_PAINT_DIR "\\PIECE.BMP\r", NULL, 0, 0},
    {ShotsFileCrc, SHOTS_PAINT_DIR "\\PIECE.BMP", NULL, 0, 0},
    {ShotsShot, "PA38", "paste_from", 0, 0},
    {ShotsFileCrc, SHOTS_PAINT_DIR "\\UNDO.BMP", NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitFor, "#32770", NULL, 2, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsRecentKeep, NULL, NULL, 1, 0},
    {ShotsRmtree, SHOTS_PAINT_DIR, NULL, 0, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSPA8, on copy B's Explorer boot: View Bitmap with the taskbar up, for the new picture
 * (as big as the screen) filled red and, after Attributes makes it 200x150, for a small one;
 * a key ends each, as Paint's full-screen window ends at any key or click. Without a taskbar
 * it says "noshell" and passes.
 */
static const ShotsEntry shots_paint_bitmap[] = {
    {ShotsShell, NULL, NULL, 0, 0},
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, "MSPaintApp", NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsTreeSave, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsLaunchLine, SHOTS_PAINT_LINE, "MSPaintApp", 0, 0},
    {ShotsPlace, NULL, NULL, 20, 20},
    {ShotsSize, NULL, NULL, 560, 410},
    {ShotsClick, NULL, NULL, SHOTS_PA_RED},
    {ShotsClick, NULL, NULL, SHOTS_PA_FILL},
    {ShotsClick, NULL, NULL, SHOTS_PA_AT(100, 100)},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'F'},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "PA39", "view_bitmap", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsShot, "PA40", "view_bitmap_ended", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'E'},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsKidAt, "#32770", "Edit", SHOTS_DOUBLE, 0},
    {ShotsType, "200\t150\r", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'F'},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShot, "PA41", "view_bitmap_small", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsWaitFor, "#32770", NULL, 2, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_PAINT_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/* ---- run 12: WordPad (SHOTSWP..SHOTSWP6) -------------------------------------------------- */

/*
 * Windows 95's WordPad over its own RICHED32, MFC 3.0 and OLEDLG, on copy B's boot M under
 * Program Manager with no printer, after Paint's modes: WordPad writes Applets\WordPad when it
 * ends, and HKCR's WordPad classes at every start, so never on copy A. Its path goes quoted,
 * as the shell gives it: CreateProcessA with no command line hands a program its path
 * unquoted, and WordPad's argv would split that at the space and open
 * "Files\Accessories\WORDPAD.EXE" as a document.
 */
#define SHOTS_WORDPAD_LINE "\"C:\\Program Files\\Accessories\\WORDPAD.EXE\""
#define SHOTS_WORDPAD "WordPadClass"
#define SHOTS_WORDPAD_KEY "Software\\Microsoft\\Windows\\CurrentVersion\\Applets\\WordPad"
/* The saving modes' own folder, made and removed by each. */
#define SHOTS_WP_DIR "C:\\W95T\\WPD"
#define SHOTS_WP_RTF SHOTS_WP_DIR "\\WP.RTF"
#define SHOTS_WP_TXT SHOTS_WP_DIR "\\WP.TXT"
/*
 * A box photographed with every list probe_shot2 keeps, its controls' texts asked with
 * WM_GETTEXT (another process's control answers GetWindowTextA with the text it was made
 * with): the fields' values, and the Save As and Open boxes' folder views.
 */
#define SHOTS_WP_BOX ((int) (PROBE_SHOT_EVERY | PROBE_SHOT_KIDTEXT))
/* The format bar's font name and size boxes, inside the bar MFC docks at the frame's top. */
#define SHOTS_WP_FACES 0xA5
#define SHOTS_WP_SIZES 0xA6
/* COMDLG32's cmb1: the Save As and Open boxes' types, the Font box's faces. */
#define SHOTS_WP_CMB1 1136
/* WordPad's own: New's and Date and Time's list, the Tabs box's position. */
#define SHOTS_WP_CHOICES 1018
#define SHOTS_WP_TAB_STOP 1019
/* OLEDLG's: Paste Special's "As:" list and Insert Object's "Object Type:" list. */
#define SHOTS_WP_PASTE_AS 505
#define SHOTS_WP_OBJECTS 2103

/*
 * SHOTSWP: WordPad as it starts, then its six menus: File's opened by its key and each next
 * one by the arrow key, so that every one shows its first item highlighted, as a menu opened
 * from the keyboard does (Recent File grayed with an empty list, Paste grayed with an empty
 * clipboard, the four bars checked); the Edit menu again with typed text selected; Exit's
 * "Save changes" box, answered No. What WordPad then wrote to its key is listed before the
 * key is put back.
 */
static const ShotsEntry shots_wp_menus[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, SHOTS_WORDPAD, NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_WORDPAD_KEY, NULL, 1, 0},
    {ShotsRecentKeep, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 3, 0},
    {ShotsLaunchLine, SHOTS_WORDPAD_LINE, SHOTS_WORDPAD, 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShotWith, "WP01", "fresh", 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsShotWith, "WP02", "file_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsShotWith, "WP03", "edit_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsShotWith, "WP04", "view_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsShotWith, "WP05", "insert_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsShotWith, "WP06", "format_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_RIGHT, 1},
    {ShotsShotWith, "WP07", "help_menu", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsType, "Alpha Beta", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'A'},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsShotWith, "WP08", "edit_selected", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'X', 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsShotWith, "WP09", "exit_prompt", SHOTS_WP_BOX, 0},
    {ShotsBoxText, NULL, "exit", 0, 0},
    {ShotsKey, NULL, NULL, 'N', 1},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKidNamed, "#32770", "No", SHOTS_CLICK, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_WORDPAD_KEY, NULL, 1, 1},
    {ShotsTreeRestore, SHOTS_WORDPAD_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsRecentKeep, NULL, NULL, 1, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSWP2: the format bar's font list dropped, with its TrueType marks, and its size list,
 * each read and folded again; Format's Font box with its faces read, its Paragraph box, and
 * its Tabs box empty and then with a position typed, which makes Set the default button;
 * Insert's Date and Time list, read on the boot's fixed date. Every box is cancelled.
 */
static const ShotsEntry shots_wp_boxes[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, SHOTS_WORDPAD, NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_WORDPAD_KEY, NULL, 0, 0},
    {ShotsRecentKeep, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 3, 0},
    {ShotsLaunchLine, SHOTS_WORDPAD_LINE, SHOTS_WORDPAD, 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsCombo, SHOTS_WORDPAD, "faces", SHOTS_WP_FACES, 1},
    {ShotsShotWith, "WP10", "font_list", 0, 0},
    {ShotsCombo, SHOTS_WORDPAD, "faces", SHOTS_WP_FACES, 2},
    {ShotsCombo, SHOTS_WORDPAD, "sizes", SHOTS_WP_SIZES, 1},
    {ShotsShotWith, "WP11", "size_list", 0, 0},
    {ShotsCombo, SHOTS_WORDPAD, "sizes", SHOTS_WP_SIZES, 2},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsKey, NULL, NULL, 'F', 1},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShotWith, "WP12", "font_box", SHOTS_WP_BOX, 0},
    {ShotsCombo, "#32770", "boxfaces", SHOTS_WP_CMB1, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsKey, NULL, NULL, 'P', 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsShotWith, "WP13", "paragraph", SHOTS_WP_BOX, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsKey, NULL, NULL, 'T', 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsShotWith, "WP14", "tabs", SHOTS_WP_BOX, 0},
    {ShotsType, "2\"", NULL, 0, 0},
    {ShotsShotWith, "WP15", "tabs_typed", SHOTS_WP_BOX, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'I'},
    {ShotsKey, NULL, NULL, 'D', 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsShotWith, "WP16", "date_time", SHOTS_WP_BOX, 0},
    {ShotsListText, "#32770", "datetime", SHOTS_WP_CHOICES, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKidNamed, "#32770", "No", SHOTS_CLICK, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_WORDPAD_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsRecentKeep, NULL, NULL, 1, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSWP3: File's Print Preview with no printer: the box it shows over the preview's frame,
 * read, and the window after that box's OK (a second box is answered OK too, and a preview
 * still open is closed by its own Close button); then View's Options, MFC's own sheet, on
 * the tab it opens with and on each of the five that Ctrl+Tab reaches from there, cancelled.
 */
static const ShotsEntry shots_wp_preview[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, SHOTS_WORDPAD, NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_WORDPAD_KEY, NULL, 0, 0},
    {ShotsRecentKeep, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 3, 0},
    {ShotsLaunchLine, SHOTS_WORDPAD_LINE, SHOTS_WORDPAD, 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'V', 1},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShotWith, "WP17", "preview_box", SHOTS_WP_BOX, 0},
    {ShotsBoxText, NULL, "preview", 0, 0},
    {ShotsKidNamed, "#32770", "OK", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 2, 0},
    {ShotsShotWith, "WP18", "preview_after", 0, 0},
    {ShotsKidNamed, "#32770", "OK", SHOTS_CLICK, 0},
    {ShotsKidNamed, SHOTS_WORDPAD, "Close", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'V'},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsPause, NULL, NULL, 3, 0},
    {ShotsShotWith, "WP19", "options", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_TAB},
    {ShotsShotWith, "WP20", "options_tab2", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_TAB},
    {ShotsShotWith, "WP21", "options_tab3", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_TAB},
    {ShotsShotWith, "WP22", "options_tab4", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_TAB},
    {ShotsShotWith, "WP23", "options_tab5", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, VK_TAB},
    {ShotsShotWith, "WP24", "options_tab6", 0, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKidNamed, "#32770", "No", SHOTS_CLICK, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_WORDPAD_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsRecentKeep, NULL, NULL, 1, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSWP4: "Alpha Beta" typed, selected and copied, the clipboard's formats read; the Edit
 * menu then, and its Paste Special with WordPad's own data on the clipboard; Insert Object
 * with Paint registered by the modes before; File's New box; the Open box's types, which offer
 * Word 6 and Write only where their converters are. Each list is read and each box cancelled;
 * the "Save changes" box at the end is answered No.
 */
static const ShotsEntry shots_wp_objects[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, SHOTS_WORDPAD, NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_WORDPAD_KEY, NULL, 0, 0},
    {ShotsRecentKeep, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 3, 0},
    {ShotsLaunchLine, SHOTS_WORDPAD_LINE, SHOTS_WORDPAD, 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsType, "Alpha Beta", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'A'},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'C'},
    {ShotsClip, NULL, NULL, 1, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'E'},
    {ShotsShotWith, "WP25", "edit_copied", 0, 0},
    {ShotsKey, NULL, NULL, 'S', 1},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShotWith, "WP26", "paste_special", SHOTS_WP_BOX, 0},
    {ShotsListText, "#32770", "pasteas", SHOTS_WP_PASTE_AS, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'I'},
    {ShotsKey, NULL, NULL, 'O', 1},
    {ShotsWaitFor, "#32770", NULL, 10, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShotWith, "WP27", "insert_object", SHOTS_WP_BOX, 0},
    {ShotsListText, "#32770", "objects", SHOTS_WP_OBJECTS, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'N'},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsShotWith, "WP28", "new_box", SHOTS_WP_BOX, 0},
    {ShotsListText, "#32770", "new", SHOTS_WP_CHOICES, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'O'},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShotWith, "WP29", "open_box", SHOTS_WP_BOX, 0},
    {ShotsCombo, "#32770", "opentypes", SHOTS_WP_CMB1, 0},
    {ShotsKey, NULL, NULL, VK_ESCAPE, 1},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsKidNamed, "#32770", "No", SHOTS_CLICK, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_WORDPAD_KEY, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsRecentKeep, NULL, NULL, 1, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSWP5: "Alpha " typed and "Beta" in bold (Ctrl+B); a left indent of 1" from the Paragraph
 * box; a tab stop at 2" from the Tabs box, where Enter presses Set while the position field
 * has text and Set keeps that text selected, so Del empties it before the Enter that is OK; a
 * bullet. The document and its text, then Save, which an untitled document turns into Save
 * As, and the RTF file's bytes.
 */
static const ShotsEntry shots_wp_rtf[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, SHOTS_WORDPAD, NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_WORDPAD_KEY, NULL, 0, 0},
    {ShotsRecentKeep, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 3, 0},
    {ShotsMkdir, SHOTS_WP_DIR, NULL, 0, 0},
    {ShotsLaunchLine, SHOTS_WORDPAD_LINE, SHOTS_WORDPAD, 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsType, "Alpha ", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'B'},
    {ShotsType, "Beta", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsKey, NULL, NULL, 'P', 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'L'},
    {ShotsType, "1\"\r", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsKey, NULL, NULL, 'T', 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsType, "2\"\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShotWith, "WP30", "tabs_set", SHOTS_WP_BOX, 0},
    {ShotsCombo, "#32770", "stops", SHOTS_WP_TAB_STOP, 0},
    {ShotsKey, NULL, NULL, VK_DELETE, 1},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsKey, NULL, NULL, 'B', 1},
    {ShotsShotWith, "WP31", "formatted", 0, 0},
    {ShotsKidText, SHOTS_WORDPAD, "RICHEDIT", 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'S'},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsShotWith, "WP32", "save_rtf", SHOTS_WP_BOX, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'N'},
    {ShotsType, SHOTS_WP_RTF "\r", NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsFileText, SHOTS_WP_RTF, NULL, 0, 0},
    {ShotsFileCrc, SHOTS_WP_RTF, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKidNamed, "#32770", "No", SHOTS_CLICK, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_WORDPAD_KEY, NULL, 0, 0},
    {ShotsRmtree, SHOTS_WP_DIR, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsRecentKeep, NULL, NULL, 1, 0},
    {ShotsEnd, NULL, NULL, 0, 0},
};

/*
 * SHOTSWP6: SHOTSWP5's document saved with Save As as a Text Document, picked in the dropped
 * type list (read: Word 6 and Write are offered only with their converters), and its bytes;
 * then Save again: a text document that still holds formatting gets WordPad's own box, Word
 * 6.0 Document its default button, photographed, read and answered Text Document, and the
 * file read again. Should the box come already at Save As, the same step answers it.
 */
static const ShotsEntry shots_wp_text[] = {
    {ShotsCopyB, NULL, NULL, 0, 0},
    {ShotsCloseAll, SHOTS_WORDPAD, NULL, 0, 0},
    {ShotsPrinters, NULL, NULL, 0, 0},
    {ShotsTreeSave, SHOTS_WORDPAD_KEY, NULL, 0, 0},
    {ShotsRecentKeep, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 3, 0},
    {ShotsMkdir, SHOTS_WP_DIR, NULL, 0, 0},
    {ShotsLaunchLine, SHOTS_WORDPAD_LINE, SHOTS_WORDPAD, 0, 0},
    {ShotsPlace, NULL, NULL, 40, 40},
    {ShotsSize, NULL, NULL, 560, 380},
    {ShotsType, "Alpha ", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'B'},
    {ShotsType, "Beta", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsKey, NULL, NULL, 'P', 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsType, "1\"\r", NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsKey, NULL, NULL, 'T', 1},
    {ShotsWaitFor, "#32770", NULL, 4, 0},
    {ShotsType, "2\"\r", NULL, 0, 0},
    {ShotsKey, NULL, NULL, VK_DELETE, 1},
    {ShotsKey, NULL, NULL, VK_RETURN, 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'O'},
    {ShotsKey, NULL, NULL, 'B', 1},
    {ShotsChord, NULL, NULL, VK_MENU, 'F'},
    {ShotsKey, NULL, NULL, 'A', 1},
    {ShotsWaitFor, "#32770", NULL, 6, 0},
    {ShotsCombo, "#32770", "savetypes", SHOTS_WP_CMB1, 1},
    {ShotsShotWith, "WP33", "save_types", SHOTS_WP_BOX, 0},
    {ShotsComboPick, NULL, "click", 1, 0},
    {ShotsChord, NULL, NULL, VK_MENU, 'N'},
    {ShotsType, SHOTS_WP_TXT "\r", NULL, 0, 0},
    {ShotsBoxText, NULL, "astext", 0, 0},
    {ShotsFileText, SHOTS_WP_TXT, NULL, 0, 0},
    {ShotsFileCrc, SHOTS_WP_TXT, NULL, 0, 0},
    {ShotsChord, NULL, NULL, VK_CONTROL, 'S'},
    {ShotsWaitFor, "#32770", NULL, 3, 0},
    {ShotsShotWith, "WP34", "text_only", SHOTS_WP_BOX, 0},
    {ShotsBoxText, NULL, "textonly", 0, 0},
    {ShotsKidNamed, "#32770", "Text Document", SHOTS_CLICK, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsFileCrc, SHOTS_WP_TXT, NULL, 0, 0},
    {ShotsFinally, NULL, NULL, 0, 0},
    {ShotsClose, NULL, NULL, 0, 0},
    {ShotsPause, NULL, NULL, 1, 0},
    {ShotsKidNamed, "#32770", "No", SHOTS_CLICK, 0},
    {ShotsWaitExit, NULL, NULL, 0, 0},
    {ShotsTreeRestore, SHOTS_WORDPAD_KEY, NULL, 0, 0},
    {ShotsRmtree, SHOTS_WP_DIR, NULL, 0, 0},
    {ShotsClip, NULL, NULL, 2, 0},
    {ShotsRecentKeep, NULL, NULL, 1, 0},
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
/* Set while a run 11 step waits in ShellExecuteA or SHFileOperationA, which may pump
 * messages: a tick that comes meanwhile runs nothing. */
static int shots_in_call;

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

/*
 * The printers a run 12 mode's program will find, traced before it starts: EnumPrintersA's
 * count and WIN.INI's [windows] device=, the default printer. WordPad's Print Preview and Font
 * box, and Paint's printing, take another path with a printer than without one, and copy B
 * loses its printers only at the boot after /prune. Nothing is changed.
 */
static void shots_printer_state(void)
{
    HMODULE spool = LoadLibraryA("WINSPOOL.DRV");
    ShotsEnumPrinters enum_printers =
        spool != NULL ? (ShotsEnumPrinters) GetProcAddress(spool, "EnumPrintersA") : NULL;
    char device[128];
    DWORD needed = 0;
    DWORD returned = 0;
    BOOL listed = FALSE;
    DWORD length;

    if (enum_printers != NULL) {
        listed = enum_printers(SHOTS_PRINTER_ENUM_LOCAL, NULL, 1, shots_printers,
                               sizeof(shots_printers), &needed, &returned);
    }
    device[0] = '\0';
    length = (DWORD) GetProfileStringA("windows", "device", "", device, sizeof(device));
    probe_start("prn");
    probe_u32("lib", (DWORD) (spool != NULL));
    probe_u32("ep", (DWORD) (enum_printers != NULL));
    probe_u32("ok", (DWORD) (listed != 0));
    probe_u32("n", returned);
    probe_u32("need", needed);
    probe_u32("dlen", length);
    probe_short_text("dev", device);
    probe_end();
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

/* The first ShotsFinally from the current entry on, or 0 when the script has none: a deadline
 * that falls on the ShotsFinally itself still runs the tail. */
static DWORD shots_finally_entry(void)
{
    DWORD index;

    for (index = shots_entry; shots_script[index].act != ShotsEnd; index++) {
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

/* ---- run 11: the desktop, the Start menu, the taskbar and the Registry Editor ------------- */

typedef void(WINAPI *ShotsChangeNotify)(LONG event, UINT flags, LPCVOID first, LPCVOID second);
typedef UINT(WINAPI *ShotsAppBarMessage)(DWORD message, LPVOID data);
typedef DWORD(WINAPI *ShotsTimeGetTime)(void);

/* SHELL32's, COMCTL32's and USER32's numbers that VC2's headers predate. */
#define SHOTS_SHCNE_CREATE 0x00000002L
#define SHOTS_SHCNE_DELETE 0x00000004L
#define SHOTS_SHCNE_MKDIR 0x00000008L
#define SHOTS_SHCNE_RMDIR 0x00000010L
#define SHOTS_SHCNF_PATH 0x0001
#define SHOTS_ABM_GETSTATE 4
#define SHOTS_ABM_GETTASKBARPOS 5
#define SHOTS_LVM_GETITEMCOUNT 0x1004
#define SHOTS_LVM_GETITEMRECT 0x100E
#define SHOTS_LVM_SETITEMPOSITION 0x100F
#define SHOTS_LVM_GETITEMPOSITION 0x1010
#define SHOTS_LVM_GETITEMTEXTA 0x102D
#define SHOTS_LVIR_ICON 1
#define SHOTS_SPI_GETNONCLIENTMETRICS 0x0029
#define SHOTS_SEND_MS 1000
/* Where this section's structures live in probe_shared()'s page, clear of PROBESH's. */
#define SHOTS_AT_ITEM 2048
#define SHOTS_AT_POINT 2112
#define SHOTS_AT_RECT 2128
#define SHOTS_AT_TEXT 2176
#define SHOTS_TEXT_MAX 128
#define SHOTS_ITEMS_KEPT 8
#define SHOTS_WATCH_MAX 24
#define SHOTS_RECENT_MAX 64
#define SHOTS_DOCS_MAX 32
#define SHOTS_DOCS_DATA 512
#define SHOTS_DUMP_MAX 600
/* FIX11's small files are as long as FOLD's ReadOnly.txt. */
#define SHOTS_FIX_SMALL 15
#define SHOTS_FIX11 "C:\\W95T\\FIX11"
#define SHOTS_WIDE_ROOT "C:\\WINDOWS\\Start Menu\\Programs\\W95T"
#define SHOTS_APM_ROOT "Enum\\Root\\*PNP0C05\\0000"
#define SHOTS_APM_BIOS "Enum\\BIOS\\*PNP0C05"

/* NONCLIENTMETRICSA, for the menus' font. */
typedef struct ShotsMetrics
{
    UINT cbSize;
    int iBorderWidth;
    int iScrollWidth;
    int iScrollHeight;
    int iCaptionWidth;
    int iCaptionHeight;
    LOGFONTA lfCaptionFont;
    int iSmCaptionWidth;
    int iSmCaptionHeight;
    LOGFONTA lfSmCaptionFont;
    int iMenuWidth;
    int iMenuHeight;
    LOGFONTA lfMenuFont;
    LOGFONTA lfStatusFont;
    LOGFONTA lfMessageFont;
} ShotsMetrics;

/* APPBARDATA, the 36 bytes SHAppBarMessage carries to the tray (85T:58-59). */
typedef struct ShotsAppBar
{
    DWORD cbSize;
    HWND hWnd;
    UINT uCallbackMessage;
    UINT uEdge;
    RECT rc;
    LPARAM lParam;
} ShotsAppBar;

/* A RecentDocs value as it was found. */
typedef struct ShotsDoc
{
    char name[16];
    DWORD type;
    DWORD size;
    BYTE data[SHOTS_DOCS_DATA];
} ShotsDoc;

/*
 * SHOTSD4's desktop documents, shown without ".txt": one word 150 pixels wide in MS Sans Serif
 * 8, and names of three and four words of 48 to 50 pixels, which break after every word
 * wherever between 62 and 74 pixels the limit is; then thirteen two-word names as wide as the
 * number after their W, 62 to 74. Run 9 put the limit there: "My Computer", 62, kept one line
 * and "A long file name", 75, broke (SD:28, SV:45; icon_layout.h:34 guesses 69).
 */
static const char *const shots_desk_labels[] = {
    SHOTS_DESK_WORD, SHOTS_DESK_THREE, SHOTS_DESK_FOUR, "W62 oooooo",   "W63 oooooxi",
    "W64 ooooooi",   "W65 oooooor",    "W66 oooooxx",   "W67 oooooox",  "W68 ooooooo",
    "W69 ooooooxi",  "W70 oooooooi",   "W71 ooooooor",  "W72 ooooooxx", "W73 ooooooox",
    "W74 oooooooo",  NULL};

/* SHOTSD5's four more icons to move off the grid. */
static const char *const shots_desk_lineup[] = {"Lineup A", "Lineup B", "Lineup C", "Lineup D",
                                                NULL};

/*
 * SHOTSS6's folders under Programs\W95T: two chains, each folder holding the next and the last
 * empty, each name as wide in MS Sans Serif 8 as the number after its letter, so that each
 * cascade of a chain holds one item of a known width, and "(Empty)", 35, at its end. W95T's own
 * cascade holds the two first, A150 the wider.
 */
static const char *const shots_wide_chains[2][4] = {
    {"A150 ooooooooooooooooooooi", "A100 oooooooooooo", "A070 ooooooo", "A052 oooo"},
    {"B030 i", "B048 oooi", "B046 ooo", "B044 oxx"}};

/* FIX11's file sizes, on both sides of Explorer's KB and MB steps, and the folders' counts. */
static const DWORD shots_fix_sizes[] = {1023, 1024, 1025, 10239, 10240, 1048576UL};
static const char *const shots_fix_names[] = {"S1023.TXT",  "S1024.TXT",  "S1025.TXT",
                                              "S10239.TXT", "S10240.TXT", "S1M.TXT"};
static const DWORD shots_fix_counts[] = {0, 1, 2, 3, 4, 5, 7, 10, 13, 17, 26, 40};

/* Taskbar Properties' options in the order of their boxes: Always on top, Auto hide, Show small
 * icons in Start menu, Show Clock. */
static const int shots_option_ids[4] = {SHOTS_ID_TOP, SHOTS_ID_HIDE, SHOTS_ID_SMALL,
                                        SHOTS_ID_CLOCK};

static char shots_item_names[SHOTS_ITEMS_KEPT][64];
static POINT shots_item_points[SHOTS_ITEMS_KEPT];
static DWORD shots_item_count;
static int shots_option_found[4];
static int shots_option_applied[4];
static int shots_option_known;
static const char *shots_kid_name;
static DWORD shots_box_count;
static char shots_recent_names[SHOTS_RECENT_MAX][64];
static DWORD shots_recent_count;
static int shots_recent_over;
static int shots_recent_kept;
static ShotsDoc shots_docs[SHOTS_DOCS_MAX];
static DWORD shots_docs_count;
static int shots_docs_had;
static int shots_docs_over;
static char shots_clip_text[1024];
static int shots_clip_had;
static int shots_clip_kept;
static DWORD shots_clip_formats;
static BYTE shots_fill[4096];
static BYTE shots_dump[SHOTS_DUMP_MAX];

/* A message to another process's window, given up after a second; *answered says it came. */
static DWORD shots_ask(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *answered)
{
    DWORD result = 0;

    *answered = SendMessageTimeoutA(window, message, wparam, lparam, SMTO_ABORTIFHUNG,
                                    SHOTS_SEND_MS, &result) != 0;
    return result;
}

static ShotsChangeNotify shots_change_notify(void)
{
    HMODULE shell = LoadLibraryA("SHELL32.DLL");

    return shell != NULL ? (ShotsChangeNotify) GetProcAddress(shell, "SHChangeNotify") : NULL;
}

/* Two decimal digits of @p number after @p text. */
static void shots_add_digits(char *text, DWORD number)
{
    char digits[3];

    digits[0] = (char) ('0' + number / 10 % 10);
    digits[1] = (char) ('0' + number % 10);
    digits[2] = '\0';
    lstrcatA(text, digits);
}

/* ---- list views in another process: the desktop's ---------------------------------------- */

static DWORD shots_lv_count(HWND view)
{
    int answered = 0;
    DWORD count = 0;

    if (view != NULL) {
        count = shots_ask(view, SHOTS_LVM_GETITEMCOUNT, 0, 0, &answered);
    }
    return answered ? count : 0;
}

/* Item @p item's text, through the shared page. */
static void shots_lv_text(HWND view, DWORD item, char *text, DWORD size)
{
    BYTE *page = probe_shared();
    int answered = 0;
    DWORD index;

    text[0] = '\0';
    if (page == NULL || view == NULL) {
        return;
    }
    /* LV_ITEM: mask, iItem, iSubItem, state, stateMask, pszText, cchTextMax. */
    probe_zero(page + SHOTS_AT_ITEM, 40);
    shots_put(page + SHOTS_AT_ITEM + 4, item);
    shots_put(page + SHOTS_AT_ITEM + 20, (DWORD) (page + SHOTS_AT_TEXT));
    shots_put(page + SHOTS_AT_ITEM + 24, SHOTS_TEXT_MAX);
    page[SHOTS_AT_TEXT] = '\0';
    shots_ask(view, SHOTS_LVM_GETITEMTEXTA, item, (LPARAM) (page + SHOTS_AT_ITEM), &answered);
    page[SHOTS_AT_TEXT + SHOTS_TEXT_MAX - 1] = '\0';
    for (index = 0; index + 1 < size && page[SHOTS_AT_TEXT + index] != '\0'; index++) {
        text[index] = (char) page[SHOTS_AT_TEXT + index];
    }
    text[index] = '\0';
}

/* The item called @p name, case ignored, or -1. */
static long shots_lv_find(HWND view, const char *name)
{
    char text[64];
    DWORD count = shots_lv_count(view);
    DWORD item;

    for (item = 0; item < count && item < 64; item++) {
        shots_lv_text(view, item, text, sizeof(text));
        if (lstrcmpiA(text, name) == 0) {
            return (long) item;
        }
    }
    return -1;
}

/* An item's place in the view, as LVM_GETITEMPOSITION answers it; 0 when there is none. */
static int shots_lv_position(HWND view, long item, POINT *point)
{
    BYTE *page = probe_shared();
    int answered = 0;
    DWORD ok;

    point->x = 0;
    point->y = 0;
    if (page == NULL || view == NULL || item < 0) {
        return 0;
    }
    probe_zero(page + SHOTS_AT_POINT, 8);
    ok = shots_ask(view, SHOTS_LVM_GETITEMPOSITION, (WPARAM) item,
                   (LPARAM) (page + SHOTS_AT_POINT), &answered);
    if (!answered || ok == 0) {
        return 0;
    }
    point->x = *(const LONG *) (page + SHOTS_AT_POINT);
    point->y = *(const LONG *) (page + SHOTS_AT_POINT + 4);
    return 1;
}

/* An item found by its text in the frontmost window of class entry->text: a pointer step
 * (entry->a) at its icon's middle. */
static void shots_list_named(const ShotsEntry *entry)
{
    HWND view = probe_kid_of(entry->text, "SysListView32");
    long item = shots_lv_find(view, entry->extra);
    BYTE *page = probe_shared();
    RECT rect;
    POINT corner;
    int answered = 0;
    int found = 0;

    probe_zero(&rect, sizeof(rect));
    if (item >= 0 && page != NULL) {
        probe_zero(page + SHOTS_AT_RECT, 16);
        shots_put(page + SHOTS_AT_RECT, SHOTS_LVIR_ICON);
        found = shots_ask(view, SHOTS_LVM_GETITEMRECT, (WPARAM) item,
                          (LPARAM) (page + SHOTS_AT_RECT), &answered) != 0 &&
                answered;
    }
    if (found) {
        rect = *(const RECT *) (page + SHOTS_AT_RECT);
        corner.x = rect.left;
        corner.y = rect.top;
        ClientToScreen(view, &corner);
        rect.right += corner.x - rect.left;
        rect.bottom += corner.y - rect.top;
        rect.left = corner.x;
        rect.top = corner.y;
    }
    shots_point_rect(found, &rect, (DWORD) entry->a, entry->extra);
}

/*
 * The desktop's icons' places by name, read (entry->a 0), kept (1), or put back as kept (2),
 * which SHOTSD5's tail does. The first kept is My Computer's at rest, the grid's first cell,
 * which ShotsItemMove's offsets start from.
 */
static void shots_item_pos(const ShotsEntry *entry)
{
    HWND view = probe_kid_of("Progman", "SysListView32");
    DWORD count = shots_lv_count(view);
    const char *when = entry->extra != NULL ? entry->extra : "-";
    DWORD moved = 0;
    DWORD item;
    char text[64];
    POINT point;
    int got;

    if (entry->a == 2) {
        for (item = 0; item < shots_item_count; item++) {
            long now = shots_lv_find(view, shots_item_names[item]);
            int answered = 0;

            if (now >= 0 &&
                shots_ask(view, SHOTS_LVM_SETITEMPOSITION, (WPARAM) now,
                          MAKELPARAM(shots_item_points[item].x, shots_item_points[item].y),
                          &answered) != 0 &&
                answered) {
                moved++;
            }
        }
        probe_start("ipos");
        probe_str("when", when);
        probe_u32("kept", shots_item_count);
        probe_u32("moved", moved);
        probe_u32("restored", (DWORD) (moved == shots_item_count));
        probe_end();
        return;
    }
    if (entry->a == 1) {
        shots_item_count = 0;
    }
    for (item = 0; item < count && item < SHOTS_ITEMS_KEPT; item++) {
        got = shots_lv_position(view, (long) item, &point);
        shots_lv_text(view, item, text, sizeof(text));
        if (entry->a == 1 && got) {
            lstrcpyA(shots_item_names[shots_item_count], text);
            shots_item_points[shots_item_count] = point;
            shots_item_count++;
        }
        probe_start("ipos");
        probe_str("when", when);
        probe_u32("i", item);
        probe_u32("ok", (DWORD) got);
        probe_point("pt", point.x, point.y);
        probe_short_text("tx", text);
        probe_end();
    }
}

/* A desktop icon, by its text, moved to My Computer's kept place plus entry->b (SHOTS_XY). */
static void shots_item_move(const ShotsEntry *entry)
{
    HWND view = probe_kid_of("Progman", "SysListView32");
    long item = shots_lv_find(view, entry->text);
    long x = (long) ((DWORD) entry->b & 0xFFFFUL);
    long y = (long) ((DWORD) entry->b >> 16);
    int answered = 0;
    DWORD ok = 0;
    POINT point;

    if (shots_item_count > 0) {
        x += shots_item_points[0].x;
        y += shots_item_points[0].y;
    }
    if (item >= 0) {
        ok = shots_ask(view, SHOTS_LVM_SETITEMPOSITION, (WPARAM) item, MAKELPARAM(x, y),
                       &answered);
    }
    shots_lv_position(view, item, &point);
    probe_start("imove");
    probe_short_text("tx", entry->text);
    probe_s32("i", item);
    probe_point("want", x, y);
    probe_u32("ok", (DWORD) (answered && ok != 0));
    probe_point("pt", point.x, point.y);
    probe_end();
}

/* ---- documents on the desktop and folders in the Start menu ------------------------------ */

/* The desktop's folder, as Shell Folders names it, else Windows 95's own. */
static void shots_desk_dir(char *path)
{
    HKEY key;
    DWORD size = MAX_PATH;
    DWORD type = 0;
    int read = 0;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY "\\Shell Folders", 0, KEY_READ,
                      &key) == ERROR_SUCCESS) {
        read = RegQueryValueExA(key, (LPSTR) "Desktop", NULL, &type, (BYTE *) path, &size) ==
                   ERROR_SUCCESS &&
               type == REG_SZ;
        RegCloseKey(key);
    }
    if (!read) {
        lstrcpyA(path, "C:\\WINDOWS\\Desktop");
    }
}

/* A text's width in the icon title font (@p menu 0) or the menus' (1), as Explorer draws it. */
static DWORD shots_text_width(int menu, const char *text)
{
    ShotsMetrics metrics;
    LOGFONTA font;
    HFONT made;
    HDC dc;
    HGDIOBJ old;
    SIZE size;
    BOOL got;

    size.cx = 0;
    size.cy = 0;
    probe_zero(&metrics, sizeof(metrics));
    probe_zero(&font, sizeof(font));
    metrics.cbSize = sizeof(metrics);
    if (menu) {
        got = SystemParametersInfoA(SHOTS_SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0);
    } else {
        got = SystemParametersInfoA(SPI_GETICONTITLELOGFONT, sizeof(font), &font, 0);
    }
    made = got ? CreateFontIndirectA(menu ? &metrics.lfMenuFont : &font) : NULL;
    if (made == NULL) {
        return 0;
    }
    dc = GetDC(NULL);
    old = SelectObject(dc, made);
    GetTextExtentPoint32A(dc, text, lstrlenA(text), &size);
    SelectObject(dc, old);
    ReleaseDC(NULL, dc);
    DeleteObject(made);
    return (DWORD) size.cx;
}

/*
 * SHOTSD4's labels (entry->extra NULL) or SHOTSD5's icons ("lineup"), made as empty .txt files
 * on the desktop (entry->a 1), each with its width in the icon title font, or deleted (0).
 * Explorer is told of each through SHChangeNotify, as a program that writes there does.
 */
static void shots_desk_files(const ShotsEntry *entry)
{
    const char *const *names = entry->extra != NULL ? shots_desk_lineup : shots_desk_labels;
    ShotsChangeNotify notify = shots_change_notify();
    char directory[MAX_PATH];
    char path[MAX_PATH];
    DWORD index;
    DWORD done = 0;
    DWORD left = 0;

    shots_desk_dir(directory);
    for (index = 0; names[index] != NULL; index++) {
        lstrcpyA(path, directory);
        lstrcatA(path, "\\");
        lstrcatA(path, names[index]);
        lstrcatA(path, ".txt");
        if (entry->a != 0) {
            HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                                      FILE_ATTRIBUTE_NORMAL, NULL);
            int made = file != INVALID_HANDLE_VALUE;
            DWORD width = shots_text_width(0, names[index]);

            if (made) {
                CloseHandle(file);
                shots_fold_times(path);
                done++;
            }
            if (notify != NULL) {
                notify(SHOTS_SHCNE_CREATE, SHOTS_SHCNF_PATH, path, NULL);
            }
            probe_start("deskf");
            probe_u32("i", index);
            probe_u32("ok", (DWORD) made);
            probe_u32("w", width);
            probe_short_text("tx", names[index]);
            probe_end();
        } else {
            SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
            if (DeleteFileA(path)) {
                done++;
                if (notify != NULL) {
                    notify(SHOTS_SHCNE_DELETE, SHOTS_SHCNF_PATH, path, NULL);
                }
            }
            if (GetFileAttributesA(path) != 0xFFFFFFFFUL) {
                left++;
            }
        }
    }
    probe_start(entry->a != 0 ? "desk" : "deskx");
    probe_u32("n", index);
    probe_u32("done", done);
    probe_u32("notify", (DWORD) (notify != NULL));
    if (entry->a == 0) {
        probe_u32("left", left);
        probe_u32("restored", (DWORD) (left == 0));
    }
    probe_end();
}

/* The Recent folder's files, twenty at most by name, their count and RecentDocs' MRUList. */
static void shots_recent_list(const ShotsEntry *entry)
{
    WIN32_FIND_DATAA found;
    HANDLE search;
    HKEY key;
    char pattern[MAX_PATH];
    char order[32];
    DWORD size = sizeof(order);
    DWORD type = 0;
    DWORD count = 0;

    pattern[0] = '\0';
    GetWindowsDirectoryA(pattern, MAX_PATH - 16);
    lstrcatA(pattern, "\\Recent\\*.*");
    search = FindFirstFileA(pattern, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                continue;
            }
            if (count < 20) {
                probe_start("recentf");
                probe_u32("i", count);
                probe_short_text("n", found.cFileName);
                probe_end();
            }
            count++;
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    order[0] = '\0';
    if (RegOpenKeyExA(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY "\\RecentDocs", 0, KEY_READ, &key) ==
        ERROR_SUCCESS) {
        if (RegQueryValueExA(key, (LPSTR) "MRUList", NULL, &type, (BYTE *) order, &size) !=
            ERROR_SUCCESS) {
            order[0] = '\0';
        }
        RegCloseKey(key);
    }
    order[sizeof(order) - 1] = '\0';
    probe_start("recentl");
    probe_str("when", entry->extra != NULL ? entry->extra : "-");
    probe_u32("n", count);
    probe_short_text("mru", order);
    probe_end();
}

static void shots_wide_path(DWORD chain, DWORD depth, char *path)
{
    DWORD level;

    lstrcpyA(path, SHOTS_WIDE_ROOT);
    for (level = 0; level <= depth; level++) {
        lstrcatA(path, "\\");
        lstrcatA(path, shots_wide_chains[chain][level]);
    }
}

/*
 * Programs\W95T's two chains made (entry->a 1), parents first, with each name's width in the
 * menus' font, or removed (0), children first. Explorer is told of each folder, so that its
 * Start menu reads Programs again.
 */
static void shots_wide(const ShotsEntry *entry)
{
    ShotsChangeNotify notify = shots_change_notify();
    char path[MAX_PATH];
    DWORD chain;
    DWORD depth;
    DWORD width;
    DWORD done = 0;
    int left;

    if (entry->a != 0) {
        if (CreateDirectoryA(SHOTS_WIDE_ROOT, NULL)) {
            done++;
        }
        if (notify != NULL) {
            notify(SHOTS_SHCNE_MKDIR, SHOTS_SHCNF_PATH, SHOTS_WIDE_ROOT, NULL);
        }
        for (chain = 0; chain < 2; chain++) {
            for (depth = 0; depth < 4; depth++) {
                width = shots_text_width(1, shots_wide_chains[chain][depth]);
                shots_wide_path(chain, depth, path);
                if (CreateDirectoryA(path, NULL)) {
                    done++;
                }
                if (notify != NULL) {
                    notify(SHOTS_SHCNE_MKDIR, SHOTS_SHCNF_PATH, path, NULL);
                }
                probe_start("widef");
                probe_u32("c", chain);
                probe_u32("d", depth);
                probe_u32("w", width);
                probe_short_text("tx", shots_wide_chains[chain][depth]);
                probe_end();
            }
        }
        width = shots_text_width(1, "(Empty)");
        probe_start("wide");
        probe_u32("done", done);
        probe_u32("notify", (DWORD) (notify != NULL));
        probe_u32("empty_w", width);
        probe_end();
        return;
    }
    for (chain = 0; chain < 2; chain++) {
        for (depth = 4; depth > 0; depth--) {
            shots_wide_path(chain, depth - 1, path);
            if (RemoveDirectoryA(path)) {
                done++;
                if (notify != NULL) {
                    notify(SHOTS_SHCNE_RMDIR, SHOTS_SHCNF_PATH, path, NULL);
                }
            }
        }
    }
    if (RemoveDirectoryA(SHOTS_WIDE_ROOT)) {
        done++;
        if (notify != NULL) {
            notify(SHOTS_SHCNE_RMDIR, SHOTS_SHCNF_PATH, SHOTS_WIDE_ROOT, NULL);
        }
    }
    left = GetFileAttributesA(SHOTS_WIDE_ROOT) != 0xFFFFFFFFUL;
    probe_start("widex");
    probe_u32("done", done);
    probe_u32("restored", (DWORD) !left);
    probe_end();
}

/* ---- the taskbar's options ---------------------------------------------------------------- */

/*
 * The taskbar as its options leave it, StuckRects being written only at the session's end:
 * ABM_GETSTATE's answer, the work area, whether the bar is topmost and the clock shown; then
 * the bar's window and ABM_GETTASKBARPOS's answer.
 */
static void shots_bar_line(const char *when)
{
    HMODULE shell = LoadLibraryA("SHELL32.DLL");
    ShotsAppBarMessage message =
        shell != NULL ? (ShotsAppBarMessage) GetProcAddress(shell, "SHAppBarMessage") : NULL;
    HWND tray = FindWindowA("Shell_TrayWnd", NULL);
    HWND clock_window = probe_kid_of("Shell_TrayWnd", "TrayClockWClass");
    ShotsAppBar data;
    RECT work;
    RECT bar;
    DWORD state = 0;
    DWORD placed = 0;
    DWORD topmost = 0;
    DWORD shown = (DWORD) (clock_window != NULL && IsWindowVisible(clock_window));

    probe_zero(&work, sizeof(work));
    probe_zero(&bar, sizeof(bar));
    probe_zero(&data, sizeof(data));
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0);
    if (tray != NULL) {
        GetWindowRect(tray, &bar);
        topmost = (DWORD) ((GetWindowLongA(tray, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0);
    }
    if (message != NULL) {
        data.cbSize = sizeof(data);
        state = message(SHOTS_ABM_GETSTATE, &data);
        probe_zero(&data, sizeof(data));
        data.cbSize = sizeof(data);
        placed = message(SHOTS_ABM_GETTASKBARPOS, &data);
    }
    probe_start("bar");
    probe_str("when", when);
    probe_u32("st", state);
    probe_u32("top", topmost);
    probe_u32("ck", shown);
    probe_rect("work", &work);
    probe_end();
    probe_start("barr");
    probe_str("when", when);
    probe_rect("r", &bar);
    probe_u32("tp", placed);
    probe_rect("tb", &data.rc);
    probe_end();
}

/*
 * The taskbar's rectangle each time it changes during entry->a ms after the pointer moved, with
 * the time since: timeGetTime's where WINMM has it, since GetTickCount steps 55 ms.
 */
static void shots_bar_watch(const ShotsEntry *entry)
{
    static RECT seen[SHOTS_WATCH_MAX];
    static DWORD at[SHOTS_WATCH_MAX];
    HMODULE winmm = LoadLibraryA("WINMM.DLL");
    ShotsTimeGetTime fine =
        winmm != NULL ? (ShotsTimeGetTime) GetProcAddress(winmm, "timeGetTime") : NULL;
    HWND tray = FindWindowA("Shell_TrayWnd", NULL);
    DWORD start = fine != NULL ? fine() : GetTickCount();
    DWORD now = start;
    DWORD count = 0;
    DWORD polls = 0;
    DWORD index;
    RECT rect;

    while (tray != NULL && now - start < (DWORD) entry->a) {
        GetWindowRect(tray, &rect);
        if (count == 0 ||
            (count < SHOTS_WATCH_MAX &&
             (rect.left != seen[count - 1].left || rect.top != seen[count - 1].top ||
              rect.right != seen[count - 1].right || rect.bottom != seen[count - 1].bottom))) {
            seen[count] = rect;
            at[count] = now - start;
            count++;
        }
        polls++;
        Sleep(10);
        now = fine != NULL ? fine() : GetTickCount();
    }
    probe_start("barw");
    probe_str("when", entry->extra != NULL ? entry->extra : "-");
    probe_u32("n", count);
    probe_u32("polls", polls);
    probe_u32("ms", (DWORD) (fine != NULL));
    probe_end();
    for (index = 0; index < count; index++) {
        probe_start("barwi");
        probe_u32("i", index);
        probe_u32("t", at[index]);
        probe_rect("r", &seen[index]);
        probe_end();
    }
}

static BOOL CALLBACK shots_find_id(HWND window, LPARAM lparam)
{
    if (GetDlgCtrlID(window) == (int) lparam) {
        shots_found = window;
        return FALSE;
    }
    return TRUE;
}

/* The control with id @p id in the frontmost box (#32770), at any depth, or NULL. */
static HWND shots_box_kid(int id)
{
    HWND box = shots_frontmost("#32770");

    shots_found = NULL;
    if (box != NULL) {
        EnumChildWindows(box, shots_find_id, (LPARAM) id);
    }
    return shots_found;
}

/* Taskbar Properties' four boxes as they are now; 0 when the box or a check is not there. */
static int shots_options_read(int *checks)
{
    DWORD index;

    for (index = 0; index < 4; index++) {
        HWND box = shots_box_kid(shots_option_ids[index]);
        int answered = 0;

        if (box == NULL) {
            return 0;
        }
        checks[index] = (int) shots_ask(box, BM_GETCHECK, 0, 0, &answered);
        if (!answered) {
            return 0;
        }
    }
    return 1;
}

static void shots_options_line(const char *tag, const int *checks, int read)
{
    probe_start("opt");
    probe_str("f", tag);
    probe_u32("read", (DWORD) read);
    probe_u32("top", (DWORD) checks[0]);
    probe_u32("hide", (DWORD) checks[1]);
    probe_u32("small", (DWORD) checks[2]);
    probe_u32("clock", (DWORD) checks[3]);
    probe_end();
}

/* A click on control @p id of the frontmost box; 0 when it is not there. */
static int shots_click_id(int id)
{
    HWND control = shots_box_kid(id);
    RECT rect;

    probe_zero(&rect, sizeof(rect));
    if (control != NULL) {
        GetWindowRect(control, &rect);
    }
    shots_point_rect(control != NULL, &rect, SHOTS_CLICK, "option");
    return control != NULL;
}

/*
 * A click on Taskbar Properties' control entry->a, or for 0 the options read and kept as found.
 * Apply and OK keep as applied what the boxes hold just before them, so that the tail knows
 * what is left to put back; Cancel and the deadline's WM_CLOSE apply nothing.
 */
static void shots_option(const ShotsEntry *entry)
{
    int checks[4];
    int applies = entry->a == SHOTS_ID_APPLY || entry->a == SHOTS_ID_OK;
    int read = 0;
    int clicked;
    DWORD index;

    for (index = 0; index < 4; index++) {
        checks[index] = 0;
    }
    if (entry->a == 0 || applies) {
        read = shots_options_read(checks);
    }
    if (entry->a == 0) {
        if (read) {
            for (index = 0; index < 4; index++) {
                shots_option_found[index] = checks[index];
                shots_option_applied[index] = checks[index];
            }
            shots_option_known = 1;
        }
        shots_options_line("found", checks, read);
        return;
    }
    clicked = shots_click_id(entry->a);
    if (applies && read && clicked) {
        for (index = 0; index < 4; index++) {
            shots_option_applied[index] = checks[index];
        }
    }
    probe_start("optc");
    probe_u32("id", (DWORD) entry->a);
    probe_u32("found", (DWORD) clicked);
    probe_end();
    if (applies) {
        shots_options_line(entry->a == SHOTS_ID_OK ? "ok" : "apply", checks, read);
    }
}

static int shots_options_differ(void)
{
    DWORD index;

    for (index = 0; index < 4; index++) {
        if (shots_option_applied[index] != shots_option_found[index]) {
            return 1;
        }
    }
    return 0;
}

/*
 * The tail of the modes that change the taskbar's options: when what is applied differs from
 * what was found, Taskbar Properties is opened again from the Start menu (Ctrl+Esc, Settings,
 * Taskbar) unless it is still up, each box that differs is clicked, and OK; then the taskbar's
 * state as it is left. It sleeps between the steps, as it runs in one tick.
 */
static void shots_options_back(void)
{
    int checks[4];
    int opened;
    DWORD fixed = 0;
    DWORD waited;
    DWORD index;

    if (!shots_option_known || !shots_options_differ()) {
        probe_start("optback");
        probe_u32("known", (DWORD) shots_option_known);
        probe_u32("need", 0);
        probe_u32("restored", 1);
        probe_end();
        shots_bar_line("back");
        return;
    }
    opened = shots_options_read(checks);
    if (!opened) {
        shots_vk(VK_CONTROL, 0);
        shots_tap(VK_ESCAPE);
        shots_vk(VK_CONTROL, 1);
        Sleep(1500);
        shots_tap('S');
        Sleep(1500);
        shots_tap('T');
        for (waited = 0; waited < 5000 && !opened; waited += 250) {
            Sleep(250);
            opened = shots_options_read(checks);
        }
        Sleep(500);
    }
    if (opened) {
        for (index = 0; index < 4; index++) {
            if (checks[index] != shots_option_found[index] &&
                shots_click_id(shots_option_ids[index])) {
                fixed++;
                Sleep(300);
            }
        }
        opened = shots_options_read(checks);
        if (shots_click_id(SHOTS_ID_OK) && opened) {
            for (index = 0; index < 4; index++) {
                shots_option_applied[index] = checks[index];
            }
        }
        Sleep(1500);
    }
    probe_start("optback");
    probe_u32("known", 1);
    probe_u32("need", 1);
    probe_u32("opened", (DWORD) opened);
    probe_u32("fixed", fixed);
    probe_u32("restored", (DWORD) !shots_options_differ());
    probe_end();
    shots_bar_line("back");
}

/* ---- boxes, files and keys for the Registry Editor's modes --------------------------------- */

/* A control's text is asked with WM_GETTEXT, which is carried between processes. */
static BOOL CALLBACK shots_find_named(HWND window, LPARAM lparam)
{
    char text[64];
    DWORD length = 0;

    (void) lparam;
    text[0] = '\0';
    SendMessageTimeoutA(window, WM_GETTEXT, sizeof(text), (LPARAM) text, SMTO_ABORTIFHUNG,
                        SHOTS_SEND_MS, &length);
    text[sizeof(text) - 1] = '\0';
    if (IsWindowVisible(window) && shots_menu_text_is(text, shots_kid_name)) {
        shots_found = window;
        return FALSE;
    }
    return TRUE;
}

/* A child of the frontmost window of class entry->text whose text starts with entry->extra,
 * '&' left out and case ignored: a pointer step (entry->a) at its middle. */
static void shots_kid_named(const ShotsEntry *entry)
{
    HWND top = shots_frontmost(entry->text);
    RECT rect;

    probe_zero(&rect, sizeof(rect));
    shots_found = NULL;
    shots_kid_name = entry->extra;
    if (top != NULL) {
        EnumChildWindows(top, shots_find_named, 0);
    }
    if (shots_found != NULL) {
        GetWindowRect(shots_found, &rect);
    }
    shots_point_rect(shots_found != NULL, &rect, (DWORD) entry->a, entry->extra);
}

static BOOL CALLBACK shots_box_line(HWND window, LPARAM lparam)
{
    static char text[512];
    char name[16];
    DWORD length = 0;
    DWORD id = (DWORD) GetDlgCtrlID(window) & 0xFFFFUL;
    DWORD at;

    (void) lparam;
    if (shots_box_count >= 12) {
        return FALSE;
    }
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    text[0] = '\0';
    SendMessageTimeoutA(window, WM_GETTEXT, sizeof(text), (LPARAM) text, SMTO_ABORTIFHUNG,
                        SHOTS_SEND_MS, &length);
    text[sizeof(text) - 1] = '\0';
    length = (DWORD) lstrlenA(text);
    if (length == 0) {
        return TRUE;
    }
    for (at = 0; at < length && at < 8 * 24; at += 24) {
        probe_start("boxt");
        probe_u32("k", shots_box_count);
        probe_u32("at", at);
        if (at == 0) {
            probe_short_text("c", name);
            probe_u32("id", id);
            probe_u32("len", length);
        }
        probe_short_text("tx", text + at);
        probe_end();
    }
    shots_box_count++;
    return TRUE;
}

/*
 * The frontmost box's caption and the text of each control that has some, 24 characters to a
 * line: what a message box says, read with WM_GETTEXT, which is carried between processes.
 */
static void shots_box_text(const ShotsEntry *entry)
{
    HWND box = shots_frontmost("#32770");
    char caption[128];
    DWORD length = 0;
    DWORD pid = 0;

    caption[0] = '\0';
    if (box != NULL) {
        SendMessageTimeoutA(box, WM_GETTEXT, sizeof(caption), (LPARAM) caption,
                            SMTO_ABORTIFHUNG, SHOTS_SEND_MS, &length);
        caption[sizeof(caption) - 1] = '\0';
        GetWindowThreadProcessId(box, &pid);
    }
    probe_start("box");
    probe_str("f", entry->extra != NULL ? entry->extra : "-");
    probe_u32("found", (DWORD) (box != NULL));
    probe_u32("own", (DWORD) (pid != 0 && pid == shots_pid));
    probe_u32("len", (DWORD) lstrlenA(caption));
    probe_short_text("tx", caption);
    probe_end();
    shots_box_count = 0;
    if (box != NULL) {
        EnumChildWindows(box, shots_box_line, 0);
    }
}

/* This machine's own name typed, and Enter after it when entry->a says so; only its length is
 * traced. */
static void shots_type_name(const ShotsEntry *entry)
{
    char name[MAX_COMPUTERNAME_LENGTH + 2];
    DWORD size = sizeof(name);

    name[0] = '\0';
    if (!GetComputerNameA(name, &size)) {
        name[0] = '\0';
    }
    shots_type(name);
    if (entry->a != 0 && shots_subject_in_front()) {
        shots_tap(VK_RETURN);
    }
    probe_start("typename");
    probe_u32("len", (DWORD) lstrlenA(name));
    probe_end();
}

/*
 * A command line run from C:\WINDOWS and waited for, up to entry->a ms: its exit code when it
 * ends. One still running (a box it shows) becomes the driven program, for the shot, the box's
 * text and ShotsClose after. REGEDIT /e and /s run so: WaitForInputIdle would wait out its 5 s
 * for a program that shows no window.
 */
static void shots_run_wait(const ShotsEntry *entry)
{
    STARTUPINFOA startup;
    BOOL started;
    DWORD code = 0;
    int ended = 0;

    lstrcpyA(shots_line, entry->text);
    probe_zero(&startup, sizeof(startup));
    startup.cb = sizeof(startup);
    probe_zero(&shots_process, sizeof(shots_process));
    shots_pid = 0;
    shots_subject = NULL;
    started = CreateProcessA(NULL, shots_line, NULL, NULL, FALSE, 0, NULL, "C:\\WINDOWS",
                             &startup, &shots_process);
    if (started) {
        ended = WaitForSingleObject(shots_process.hProcess, (DWORD) entry->a) == WAIT_OBJECT_0;
    }
    if (ended) {
        GetExitCodeProcess(shots_process.hProcess, &code);
        CloseHandle(shots_process.hProcess);
        CloseHandle(shots_process.hThread);
        probe_zero(&shots_process, sizeof(shots_process));
    } else if (started) {
        shots_pid = shots_process.dwProcessId;
        shots_subject = shots_top_of_subject(NULL);
    }
    probe_start("run");
    probe_str("f", entry->extra != NULL ? entry->extra : "-");
    probe_u32("ok", (DWORD) started);
    probe_u32("ended", (DWORD) ended);
    probe_hex("code", code);
    probe_set("w", shots_subject);
    probe_end();
}

static void shots_write_file(const ShotsEntry *entry)
{
    HANDLE file;
    DWORD written = 0;
    DWORD length = (DWORD) lstrlenA(entry->extra);

    SetFileAttributesA(entry->text, FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(entry->text, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    if (file != INVALID_HANDLE_VALUE) {
        WriteFile(file, entry->extra, length, &written, NULL);
        CloseHandle(file);
    }
    probe_start("wrote");
    probe_short_text("f", shots_file_part(entry->text));
    probe_u32("sz", written);
    probe_u32("of", length);
    probe_end();
}

static void shots_delete_file(const ShotsEntry *entry)
{
    BOOL gone;

    SetFileAttributesA(entry->text, FILE_ATTRIBUTE_NORMAL);
    gone = DeleteFileA(entry->text);
    probe_start("deleted");
    probe_short_text("f", shots_file_part(entry->text));
    probe_u32("ok", (DWORD) (gone != 0));
    probe_u32("left", (DWORD) (GetFileAttributesA(entry->text) != 0xFFFFFFFFUL));
    probe_end();
}

/* A file's size, the CRC of what was read and its first 600 bytes, twelve to a line. */
static void shots_file_dump(const ShotsEntry *entry)
{
    static const char digits[] = "0123456789ABCDEF";
    HANDLE file = CreateFileA(entry->text, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                              NULL, OPEN_EXISTING, 0, NULL);
    DWORD size = 0;
    DWORD got = 0;
    DWORD offset;
    DWORD index;
    char hex[28];

    if (file != INVALID_HANDLE_VALUE) {
        size = GetFileSize(file, NULL);
        ReadFile(file, shots_dump, sizeof(shots_dump), &got, NULL);
        CloseHandle(file);
    }
    probe_start("file");
    probe_short_text("f", shots_file_part(entry->text));
    probe_u32("open", (DWORD) (file != INVALID_HANDLE_VALUE));
    probe_u32("sz", size);
    probe_u32("read", got);
    probe_hex("crc", probe_crc32(0, shots_dump, got));
    probe_end();
    for (offset = 0; offset < got; offset += 12) {
        for (index = 0; index < 12 && offset + index < got; index++) {
            hex[2 * index] = digits[shots_dump[offset + index] >> 4];
            hex[2 * index + 1] = digits[shots_dump[offset + index] & 15];
        }
        hex[2 * index] = '\0';
        probe_start("fileb");
        probe_u32("at", offset);
        probe_str("b", hex);
        probe_end();
    }
}

/* HKCU's key entry->text as it is now (when=entry->extra): each value, a string's text, a
 * DWORD's number or other data's first twelve bytes, then the subkeys' names. */
static void shots_key_show(const ShotsEntry *entry)
{
    static const char digits[] = "0123456789ABCDEF";
    HKEY key;
    BYTE data[64];
    char name[64];
    char hex[28];
    DWORD count;
    DWORD index;
    DWORD at;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, entry->text, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        probe_start("keyshow");
        probe_str("when", entry->extra);
        probe_u32("open", 0);
        probe_end();
        return;
    }
    count = shots_value_names(key);
    probe_start("keyshow");
    probe_str("when", entry->extra);
    probe_u32("open", 1);
    probe_u32("n", count);
    probe_end();
    for (index = 0; index < count; index++) {
        DWORD size = sizeof(data) - 1;
        DWORD type = 0;
        LONG read = RegQueryValueExA(key, shots_names[index], NULL, &type, data, &size);

        probe_start("kv");
        probe_short_text("n", shots_names[index]);
        probe_u32("t", type);
        probe_u32("len", size);
        if (read != ERROR_SUCCESS) {
            probe_str("r", "big");
        } else if (type == REG_SZ) {
            data[size] = '\0';
            probe_short_text("tx", (const char *) data);
        } else if (type == REG_DWORD && size == 4) {
            probe_hex("v", *(const DWORD *) data);
        } else {
            for (at = 0; at < 12 && at < size; at++) {
                hex[2 * at] = digits[data[at] >> 4];
                hex[2 * at + 1] = digits[data[at] & 15];
            }
            hex[2 * at] = '\0';
            probe_str("b", hex);
        }
        probe_end();
    }
    for (index = 0; index < 8 && RegEnumKeyA(key, index, name, sizeof(name)) == ERROR_SUCCESS;
         index++) {
        probe_start("keysub");
        probe_str("when", entry->extra);
        probe_u32("i", index);
        probe_short_text("k", name);
        probe_end();
    }
    RegCloseKey(key);
}

/*
 * HKCU\W95TREG\Odd, a REG_DWORD of three bytes: the Registry Editor lists such
 * a value as "(invalid DWORD value)".
 */
static void shots_odd_value(void)
{
    static const BYTE bytes[3] = {0x01, 0x02, 0x03};
    HKEY key;
    LONG set = ERROR_FILE_NOT_FOUND;

    if (RegOpenKeyExA(HKEY_CURRENT_USER, "W95TREG", 0, KEY_ALL_ACCESS, &key) == ERROR_SUCCESS) {
        set = RegSetValueExA(key, "Odd", 0, REG_DWORD, bytes, sizeof(bytes));
        RegCloseKey(key);
    }
    probe_start("odd");
    probe_u32("set", (DWORD) (set == ERROR_SUCCESS));
    probe_end();
}

/* ---- Recent and the clipboard, kept and put back ------------------------------------------ */

static void shots_recent_dir(char *directory)
{
    directory[0] = '\0';
    GetWindowsDirectoryA(directory, MAX_PATH - 16);
    lstrcatA(directory, "\\Recent");
}

static int shots_recent_known(const char *name)
{
    DWORD index;

    for (index = 0; index < shots_recent_count; index++) {
        if (lstrcmpiA(shots_recent_names[index], name) == 0) {
            return 1;
        }
    }
    return 0;
}

/* Recent's file names and RecentDocs' values as found, before a COMDLG32 box that answers TRUE
 * adds its document to them (86:347-348), as Q86CDLG keeps them. */
static void shots_recent_save(void)
{
    char pattern[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;
    HKEY key;
    DWORD index;

    shots_recent_count = 0;
    shots_recent_over = 0;
    shots_recent_dir(pattern);
    lstrcatA(pattern, "\\*.*");
    search = FindFirstFileA(pattern, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                continue;
            }
            if (shots_recent_count < SHOTS_RECENT_MAX && lstrlenA(found.cFileName) < 64) {
                lstrcpyA(shots_recent_names[shots_recent_count], found.cFileName);
                shots_recent_count++;
            } else {
                shots_recent_over = 1;
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    shots_docs_count = 0;
    shots_docs_over = 0;
    shots_docs_had = RegOpenKeyExA(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY "\\RecentDocs", 0,
                                   KEY_READ, &key) == ERROR_SUCCESS;
    if (shots_docs_had) {
        for (index = 0;; index++) {
            ShotsDoc *doc;
            DWORD name_size = sizeof(shots_docs[0].name);
            LONG status;

            if (shots_docs_count >= SHOTS_DOCS_MAX) {
                shots_docs_over = 1;
                break;
            }
            doc = &shots_docs[shots_docs_count];
            doc->size = sizeof(doc->data);
            status = RegEnumValueA(key, index, doc->name, &name_size, NULL, &doc->type,
                                   doc->data, &doc->size);
            if (status == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (status != ERROR_SUCCESS) {
                shots_docs_over = 1;
                break;
            }
            shots_docs_count++;
        }
        RegCloseKey(key);
    }
    shots_recent_kept = 1;
    probe_start("reckeep");
    probe_u32("files", shots_recent_count);
    probe_u32("over", (DWORD) shots_recent_over);
    probe_u32("had", (DWORD) shots_docs_had);
    probe_u32("docs", shots_docs_count);
    probe_u32("dover", (DWORD) shots_docs_over);
    probe_end();
}

static const ShotsDoc *shots_doc_kept(const char *name)
{
    DWORD index;

    for (index = 0; index < shots_docs_count; index++) {
        if (lstrcmpiA(shots_docs[index].name, name) == 0) {
            return &shots_docs[index];
        }
    }
    return NULL;
}

/* RecentDocs as kept: values added go, values changed are written back. */
static void shots_docs_back(DWORD *added, DWORD *changed)
{
    static char fresh[16][16];
    static BYTE data[SHOTS_DOCS_DATA];
    HKEY key;
    DWORD count = 0;
    DWORD index;

    if (shots_docs_over ||
        RegOpenKeyExA(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY "\\RecentDocs", 0, KEY_ALL_ACCESS,
                      &key) != ERROR_SUCCESS) {
        return;
    }
    if (!shots_docs_had) {
        RegCloseKey(key);
        if (RegDeleteKeyA(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY "\\RecentDocs") == ERROR_SUCCESS) {
            (*added)++;
        }
        return;
    }
    for (index = 0; count < 16; index++) {
        DWORD name_size = sizeof(fresh[0]);
        DWORD type = 0;
        DWORD size = sizeof(data);

        if (RegEnumValueA(key, index, fresh[count], &name_size, NULL, &type, data, &size) !=
            ERROR_SUCCESS) {
            break;
        }
        if (shots_doc_kept(fresh[count]) == NULL) {
            count++;
        }
    }
    for (index = 0; index < count; index++) {
        if (RegDeleteValueA(key, fresh[index]) == ERROR_SUCCESS) {
            (*added)++;
        }
    }
    for (index = 0; index < shots_docs_count; index++) {
        const ShotsDoc *doc = &shots_docs[index];
        DWORD type = 0;
        DWORD size = sizeof(data);
        DWORD at;
        int same = RegQueryValueExA(key, (LPSTR) doc->name, NULL, &type, data, &size) ==
                       ERROR_SUCCESS &&
                   type == doc->type && size == doc->size;

        for (at = 0; same && at < size; at++) {
            same = data[at] == doc->data[at];
        }
        if (!same && RegSetValueExA(key, doc->name, 0, doc->type, doc->data, doc->size) ==
                         ERROR_SUCCESS) {
            (*changed)++;
        }
    }
    RegCloseKey(key);
}

/* What a box added put back: shortcuts new in Recent deleted, RecentDocs as kept. */
static void shots_recent_back(void)
{
    static char fresh[16][64];
    char directory[MAX_PATH];
    char path[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;
    DWORD count = 0;
    DWORD deleted = 0;
    DWORD added = 0;
    DWORD changed = 0;
    DWORD index;

    if (!shots_recent_kept) {
        probe_start("recback");
        probe_u32("kept", 0);
        probe_end();
        return;
    }
    shots_recent_dir(directory);
    lstrcpyA(path, directory);
    lstrcatA(path, "\\*.*");
    search = FindFirstFileA(path, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ||
                shots_recent_known(found.cFileName)) {
                continue;
            }
            if (count < 16 && lstrlenA(found.cFileName) < 64) {
                lstrcpyA(fresh[count], found.cFileName);
                count++;
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    for (index = 0; index < count && !shots_recent_over; index++) {
        lstrcpyA(path, directory);
        lstrcatA(path, "\\");
        lstrcatA(path, fresh[index]);
        SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
        if (DeleteFileA(path)) {
            deleted++;
        }
        probe_start("recnew");
        probe_short_text("f", fresh[index]);
        probe_end();
    }
    shots_docs_back(&added, &changed);
    probe_start("recback");
    probe_u32("kept", 1);
    probe_u32("new", count);
    probe_u32("del", deleted);
    probe_u32("added", added);
    probe_u32("chg", changed);
    probe_u32("restored", (DWORD) (deleted == count && !shots_recent_over && !shots_docs_over));
    probe_end();
}

/* entry->a 0 keeps Recent as found, 1 puts it back. */
static void shots_recent_keep(const ShotsEntry *entry)
{
    if (entry->a == 0) {
        shots_recent_save();
    } else {
        shots_recent_back();
    }
}

/*
 * The clipboard's text kept (entry->a 0), read and traced (1: its length, CRC and first 48
 * characters), put back as kept (2), emptied if it held no text, or emptied whatever it held (3),
 * so that a run 12 mode's Paste Special always starts from the same nothing.
 */
static void shots_clip(const ShotsEntry *entry)
{
    char text[49];
    HANDLE data;
    const char *got;
    DWORD formats = 0;
    DWORD length = 0;
    DWORD crc = 0;
    int had = 0;
    int done = 0;

    text[0] = '\0';
    if (entry->a == 3) {
        if (OpenClipboard(shots_timer_window)) {
            done = EmptyClipboard() != 0;
            formats = (DWORD) CountClipboardFormats();
            CloseClipboard();
        }
        probe_start("clipempty");
        probe_u32("ok", (DWORD) done);
        probe_u32("n", formats);
        probe_end();
        return;
    }
    if (entry->a == 2) {
        if (shots_clip_kept && OpenClipboard(shots_timer_window)) {
            EmptyClipboard();
            done = 1;
            if (shots_clip_had) {
                HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE | GMEM_DDESHARE,
                                             (DWORD) lstrlenA(shots_clip_text) + 1);
                char *to = memory != NULL ? (char *) GlobalLock(memory) : NULL;

                done = 0;
                if (to != NULL) {
                    lstrcpyA(to, shots_clip_text);
                    GlobalUnlock(memory);
                    done = SetClipboardData(CF_TEXT, memory) != NULL;
                }
            }
            CloseClipboard();
        }
        probe_start("clipback");
        probe_u32("kept", (DWORD) shots_clip_kept);
        probe_u32("text", (DWORD) shots_clip_had);
        probe_u32("restored", (DWORD) done);
        probe_end();
        return;
    }
    if (OpenClipboard(shots_timer_window)) {
        formats = (DWORD) CountClipboardFormats();
        if (entry->a == 0) {
            shots_clip_formats = formats;
        }
        data = IsClipboardFormatAvailable(CF_TEXT) ? GetClipboardData(CF_TEXT) : NULL;
        got = data != NULL ? (const char *) GlobalLock(data) : NULL;
        if (got != NULL) {
            had = 1;
            length = (DWORD) lstrlenA(got);
            crc = probe_crc32(0, got, length);
            lstrcpynA(text, got, sizeof(text));
            if (entry->a == 0) {
                lstrcpynA(shots_clip_text, got, sizeof(shots_clip_text));
            }
            GlobalUnlock(data);
        }
        CloseClipboard();
        if (entry->a == 0) {
            shots_clip_had = had;
            shots_clip_kept = 1;
        }
    }
    probe_start(entry->a == 0 ? "clipkeep" : "clip");
    probe_u32("n", formats);
    probe_u32("text", (DWORD) had);
    probe_u32("len", length);
    probe_hex("crc", crc);
    if (entry->a != 0) {
        probe_short_text("a", text);
        probe_short_text("b", length > 24 ? text + 24 : "");
    }
    probe_end();
}

/* ---- copy B's rest of the setup (/prune2, SHOTSP2) ----------------------------------------- */

/* A text file of @p size bytes, FOLD's fixed stamp and @p attributes; 1 when all is written. */
static int shots_fix_file(const char *path, DWORD size, DWORD attributes)
{
    HANDLE file;
    DWORD left = size;
    DWORD written;
    int whole = 1;

    SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    while (left > 0 && whole) {
        DWORD chunk = left < sizeof(shots_fill) ? left : sizeof(shots_fill);

        written = 0;
        whole = WriteFile(file, shots_fill, chunk, &written, NULL) && written == chunk;
        left -= chunk;
    }
    CloseHandle(file);
    shots_fold_times(path);
    if (attributes != 0) {
        SetFileAttributesA(path, attributes);
    }
    return whole;
}

static void shots_fix_line(const char *name, DWORD size, int made)
{
    probe_start("fix");
    probe_short_text("f", name);
    probe_u32("sz", size);
    probe_u32("ok", (DWORD) made);
    probe_end();
}

/* The file sizes, the item-count folders and the bin's odd files, all outside FOLD. */
static void shots_fix_make(void)
{
    char path[MAX_PATH];
    DWORD index;
    DWORD file;
    DWORD made;
    int ok;

    for (index = 0; index < sizeof(shots_fill); index++) {
        shots_fill[index] = (BYTE) (index % 64 == 62 ? '\r' : index % 64 == 63 ? '\n' : 'x');
    }
    probe_start("fix");
    probe_u32("dir", (DWORD) CreateDirectoryA(SHOTS_FIX11, NULL));
    probe_u32("sizes", (DWORD) CreateDirectoryA(SHOTS_FIX11 "\\SIZES", NULL));
    probe_u32("bin", (DWORD) CreateDirectoryA(SHOTS_FIX11 "\\BIN", NULL));
    probe_end();
    for (index = 0; index < sizeof(shots_fix_sizes) / sizeof(shots_fix_sizes[0]); index++) {
        lstrcpyA(path, SHOTS_FIX11 "\\SIZES\\");
        lstrcatA(path, shots_fix_names[index]);
        ok = shots_fix_file(path, shots_fix_sizes[index], 0);
        shots_fix_line(shots_fix_names[index], shots_fix_sizes[index], ok);
    }
    ok = shots_fix_file(SHOTS_FIX11 "\\SIZES\\BIG.TXT", 200000UL, FILE_ATTRIBUTE_HIDDEN);
    shots_fix_line("BIG.TXT", 200000UL, ok);
    for (index = 0; index < sizeof(shots_fix_counts) / sizeof(shots_fix_counts[0]); index++) {
        made = 0;
        lstrcpyA(path, SHOTS_FIX11 "\\N");
        shots_add_digits(path, shots_fix_counts[index]);
        CreateDirectoryA(path, NULL);
        for (file = 1; file <= shots_fix_counts[index]; file++) {
            lstrcpyA(path, SHOTS_FIX11 "\\N");
            shots_add_digits(path, shots_fix_counts[index]);
            lstrcatA(path, "\\F");
            shots_add_digits(path, file);
            lstrcatA(path, ".TXT");
            if (shots_fix_file(path, 0, 0)) {
                made++;
            }
        }
        probe_start("fixn");
        probe_u32("n", shots_fix_counts[index]);
        probe_u32("made", made);
        probe_end();
    }
    ok = shots_fix_file(SHOTS_FIX11 "\\BIN\\ReadOnly.txt", SHOTS_FIX_SMALL,
                        FILE_ATTRIBUTE_READONLY);
    shots_fix_line("ReadOnly.txt", SHOTS_FIX_SMALL, ok);
    ok = CopyFileA("C:\\W95T\\OUT\\BIN\\Q01CREAT.EXE", SHOTS_FIX11 "\\BIN\\Tool.exe", FALSE);
    shots_fold_times(SHOTS_FIX11 "\\BIN\\Tool.exe");
    shots_fix_line("Tool.exe", 0, ok);
    ok = shots_fix_file(SHOTS_FIX11 "\\BIN\\Noext", SHOTS_FIX_SMALL, 0);
    shots_fix_line("Noext", SHOTS_FIX_SMALL, ok);
    ok = shots_fix_file(SHOTS_FIX11 "\\BIN\\Long.ABCD", SHOTS_FIX_SMALL, 0);
    shots_fix_line("Long.ABCD", SHOTS_FIX_SMALL, ok);
}

static DWORD shots_recent_files(void)
{
    char pattern[MAX_PATH];
    WIN32_FIND_DATAA found;
    HANDLE search;
    DWORD count = 0;

    shots_recent_dir(pattern);
    lstrcatA(pattern, "\\*.*");
    search = FindFirstFileA(pattern, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
                count++;
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    return count;
}

/*
 * Explorer shows Start's Suspend unless the byte APMMenuSuspend is 0 in the APM device's key
 * (PROVISIONAL): HKLM\Enum\Root\*PNP0C05\0000 when it exists, else the first subkey of
 * HKLM\Enum\BIOS\*PNP0C05. It is made 0 there, its type and size kept, so that copy B's
 * pictures have no Suspend row; what was there is printed.
 */
static void shots_no_suspend(void)
{
    HKEY key = NULL;
    HKEY bios;
    char path[MAX_PATH];
    char sub[64];
    BYTE data[64];
    BYTE now[64];
    DWORD size = sizeof(data);
    DWORD now_size = sizeof(now);
    DWORD type = 0;
    DWORD now_type = 0;
    const char *where = "none";
    LONG had;
    LONG set;

    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, SHOTS_APM_ROOT, 0, KEY_ALL_ACCESS, &key) ==
        ERROR_SUCCESS) {
        where = "root";
    } else {
        key = NULL;
        if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, SHOTS_APM_BIOS, 0, KEY_READ, &bios) ==
            ERROR_SUCCESS) {
            if (RegEnumKeyA(bios, 0, sub, sizeof(sub)) == ERROR_SUCCESS) {
                lstrcpyA(path, SHOTS_APM_BIOS "\\");
                lstrcatA(path, sub);
                if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path, 0, KEY_ALL_ACCESS, &key) ==
                    ERROR_SUCCESS) {
                    where = "bios";
                } else {
                    key = NULL;
                }
            }
            RegCloseKey(bios);
        }
    }
    if (key == NULL) {
        probe_start("apm");
        probe_str("key", where);
        probe_end();
        return;
    }
    probe_zero(data, sizeof(data));
    had = RegQueryValueExA(key, (LPSTR) "APMMenuSuspend", NULL, &type, data, &size);
    probe_start("apm");
    probe_str("key", where);
    probe_u32("had", (DWORD) (had == ERROR_SUCCESS));
    probe_u32("t", had == ERROR_SUCCESS ? type : 0);
    probe_u32("len", had == ERROR_SUCCESS ? size : 0);
    probe_hex("was", had == ERROR_SUCCESS && size > 0 ? data[0] : 0);
    probe_end();
    if (had != ERROR_SUCCESS || size == 0) {
        type = REG_BINARY;
        size = 1;
    }
    data[0] = 0;
    set = RegSetValueExA(key, "APMMenuSuspend", 0, type, data, size);
    probe_zero(now, sizeof(now));
    RegQueryValueExA(key, (LPSTR) "APMMenuSuspend", NULL, &now_type, now, &now_size);
    RegCloseKey(key);
    probe_start("apm");
    probe_str("key", where);
    probe_u32("set", (DWORD) (set == ERROR_SUCCESS));
    probe_u32("t", now_type);
    probe_u32("len", now_size);
    probe_hex("now", now[0]);
    probe_end();
}

/*
 * SHOTSP2, after /prune and with its COPYB guard: the fixtures run 11's folder modes share,
 * outside FOLD (C:\W95T\FIX11: SIZES, N00 to N40, BIN), Recent emptied, StuckRects printed and
 * deleted so that boot 2's Explorer starts without it, and Suspend hidden.
 */
static void shots_prune2(void)
{
    static const ShotsEntry stuck = {ShotsStuck, NULL, NULL, 0, 0};
    HMODULE shell;
    ShotsAddRecent add;
    DWORD before;

    if (GetFileAttributesA("C:\\W95T\\COPYB.TXT") == 0xFFFFFFFFUL) {
        /* Not copy B: the reference itself stays as it is. */
        probe_start("skip|nocopyb");
        probe_end();
        return;
    }
    shots_fix_make();
    shell = LoadLibraryA("SHELL32.DLL");
    add = shell != NULL ? (ShotsAddRecent) GetProcAddress(shell, "SHAddToRecentDocs") : NULL;
    before = shots_recent_files();
    if (add != NULL) {
        add(SHOTS_SHARD_PATH, NULL);
    }
    probe_start("recclear");
    probe_u32("ok", (DWORD) (add != NULL));
    probe_u32("before", before);
    probe_u32("after", shots_recent_files());
    probe_end();
    shots_stuck(&stuck);
    shots_drop_key(HKEY_CURRENT_USER, SHOTS_EXPLORER_KEY "\\StuckRects", "StuckRects");
    shots_no_suspend();
    probe_start("prune2");
    probe_str("done", "1");
    probe_end();
}

/* ---- run 11: the folder, Open box and bin modes' steps ---------------------------------- */

/* COMCTL32's and USER's messages for list views, headers, toolbars and menus; VC2's headers
 * predate them. */
#define SHOTS_LVM_GETITEMCOUNT 0x1004
#define SHOTS_LVM_GETNEXTITEM 0x100C
#define SHOTS_LVM_GETITEMRECT 0x100E
#define SHOTS_LVM_SETITEMPOSITION 0x100F
#define SHOTS_LVM_GETITEMPOSITION 0x1010
#define SHOTS_LVM_GETITEMSTATE 0x102C
#define SHOTS_LVM_GETITEMTEXTA 0x102D
#define SHOTS_LVNI_FOCUSED 0x0001
#define SHOTS_LVNI_SELECTED 0x0002
#define SHOTS_LVIR_ICON 1
#define SHOTS_HDM_GETITEMA 0x1203
#define SHOTS_HDI_WIDTH 0x0001
#define SHOTS_TB_BUTTONCOUNT 0x0418
#define SHOTS_TB_COMMANDTOINDEX 0x0419
#define SHOTS_TB_GETITEMRECT 0x041D
#define SHOTS_MN_GETHMENU 0x01E1
/* Toolhelp's TH32CS_SNAPPROCESS. */
#define SHOTS_SNAP_PROCESSES 2
/* SHFileOperationA's FO_DELETE with FOF_SILENT, FOF_NOCONFIRMATION and FOF_ALLOWUNDO. */
#define SHOTS_FO_DELETE 3
#define SHOTS_FOF_TO_BIN 0x54
/* The folder window's toolbar and status bar (FCIDM_TOOLBAR, FCIDM_STATUS). */
#define SHOTS_ID_TOOLBAR 40960
#define SHOTS_ID_STATUS 40961
#define SHOTS_SEND_MS 1000
/* Where structures go in probe_shared()'s page, as PROBESH places them. */
#define SHOTS_FAT_RECT 0
#define SHOTS_FAT_ITEM 64
#define SHOTS_FAT_TEXT 256
#define SHOTS_TEXT_MAX 128
#define SHOTS_WINS_MAX 24
#define SHOTS_MENUS_MAX 8

typedef BOOL(WINAPI *ShotsFreeSpaceEx)(LPCSTR root, DWORD *available, DWORD *total,
                                       DWORD *free);
typedef HANDLE(WINAPI *ShotsSnapshot)(DWORD flags, DWORD process);
typedef BOOL(WINAPI *ShotsProcessWalk)(HANDLE snapshot, LPVOID entry);
typedef int(WINAPI *ShotsFileOperation)(LPVOID operation);

/* PROCESSENTRY32 as Windows 95 has it: nine DWORDs, then the program's path. */
typedef struct ShotsProcessEntry
{
    DWORD size;
    DWORD usage;
    DWORD process;
    DWORD heap;
    DWORD module;
    DWORD threads;
    DWORD parent;
    LONG priority;
    DWORD flags;
    char path[MAX_PATH];
} ShotsProcessEntry;

static HWND shots_wins[SHOTS_WINS_MAX];
static DWORD shots_wins_count;
static DWORD shots_threads[SHOTS_WINS_MAX];
static HWND shots_menu_windows[SHOTS_MENUS_MAX];
static DWORD shots_menu_count;
static int shots_fold_find_id;
static DWORD shots_counted;
static DWORD shots_lap;
static ShotsProcessEntry shots_process_entry;
static BYTE shots_value[1024];
static BYTE shots_letters[256];
static char shots_from[MAX_PATH + 2];

static DWORD shots_get(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16) | ((DWORD) at[3] << 24);
}

/* A message to another process's window, given up after a second. */
static DWORD shots_send(HWND window, UINT message, WPARAM wparam, LPARAM lparam, int *answered)
{
    DWORD result = 0;

    *answered = SendMessageTimeoutA(window, message, wparam, lparam, SMTO_ABORTIFHUNG,
                                    SHOTS_SEND_MS, &result) != 0;
    return result;
}

/* The last @p most characters of a text: a path's end tells it from its neighbours. */
static const char *shots_tail(const char *text, int most)
{
    int length = lstrlenA(text);

    return length > most ? text + length - most : text;
}

static void shots_to_screen(HWND window, RECT *rect)
{
    POINT corner;

    corner.x = rect->left;
    corner.y = rect->top;
    ClientToScreen(window, &corner);
    rect->right += corner.x - rect->left;
    rect->bottom += corner.y - rect->top;
    rect->left = corner.x;
    rect->top = corner.y;
}

static void shots_page_rect(const BYTE *page, RECT *rect)
{
    rect->left = (long) shots_get(page + SHOTS_FAT_RECT);
    rect->top = (long) shots_get(page + SHOTS_FAT_RECT + 4);
    rect->right = (long) shots_get(page + SHOTS_FAT_RECT + 8);
    rect->bottom = (long) shots_get(page + SHOTS_FAT_RECT + 12);
}

static BOOL CALLBACK shots_find_kid_id(HWND window, LPARAM lparam)
{
    (void) lparam;
    if (GetDlgCtrlID(window) == shots_fold_find_id) {
        shots_found = window;
        return FALSE;
    }
    return TRUE;
}

/* A control by its id at any depth: the address box is the folder toolbar's child. */
static HWND shots_kid_id(HWND top, int id)
{
    shots_found = NULL;
    shots_fold_find_id = id;
    if (top != NULL) {
        EnumChildWindows(top, shots_find_kid_id, 0);
    }
    return shots_found;
}

static HWND shots_kid_class(HWND top, const char *class_name)
{
    shots_found = NULL;
    shots_find_text = NULL;
    shots_find_class = class_name;
    if (top != NULL) {
        EnumChildWindows(top, shots_find_child, 0);
    }
    return shots_found;
}

static BOOL CALLBACK shots_count_one(HWND window, LPARAM lparam)
{
    char name[32];

    (void) lparam;
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (IsWindowVisible(window) && lstrcmpA(name, shots_find_class) == 0) {
        shots_counted++;
    }
    return TRUE;
}

/* The visible top-level windows of a class, any process's. */
static DWORD shots_count_of(const char *class_name)
{
    shots_counted = 0;
    shots_find_class = class_name;
    EnumWindows(shots_count_one, 0);
    return shots_counted;
}

static BOOL CALLBACK shots_find_titled(HWND window, LPARAM lparam)
{
    char name[32];
    char title[64];

    (void) lparam;
    name[0] = '\0';
    title[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (!IsWindowVisible(window) || lstrcmpA(name, shots_find_class) != 0) {
        return TRUE;
    }
    GetWindowTextA(window, title, sizeof(title));
    if (lstrcmpiA(title, shots_find_text) == 0) {
        shots_found = window;
        return FALSE;
    }
    return TRUE;
}

/* Item @p item's subitem @p sub of another process's list view, into the shared page. */
static DWORD shots_item_text(HWND view, BYTE *page, DWORD item, DWORD sub)
{
    int answered = 0;
    DWORD length;

    /* LV_ITEM: mask, iItem, iSubItem, state, stateMask, pszText, cchTextMax. */
    probe_zero(page + SHOTS_FAT_ITEM, 40);
    shots_put(page + SHOTS_FAT_ITEM + 4, item);
    shots_put(page + SHOTS_FAT_ITEM + 8, sub);
    shots_put(page + SHOTS_FAT_ITEM + 20, (DWORD) (page + SHOTS_FAT_TEXT));
    shots_put(page + SHOTS_FAT_ITEM + 24, SHOTS_TEXT_MAX);
    page[SHOTS_FAT_TEXT] = '\0';
    length = shots_send(view, SHOTS_LVM_GETITEMTEXTA, item, (LPARAM) (page + SHOTS_FAT_ITEM),
                        &answered);
    page[SHOTS_FAT_TEXT + SHOTS_TEXT_MAX - 1] = '\0';
    return answered ? length : 0;
}

/* The modes that change what Explorer keeps run only on the copy made for them. */
static int shots_copy_b(void)
{
    if (GetFileAttributesA("C:\\W95T\\COPYB.TXT") != 0xFFFFFFFFUL) {
        return 1;
    }
    probe_start("skip|nocopyb");
    probe_end();
    while (shots_script[shots_entry].act != ShotsEnd) {
        shots_entry++;
    }
    return 0;
}

/*
 * A folder window's toolbar and status bar made as entry->a and entry->b ask (a fresh window
 * has the toolbar hidden and the status bar shown), each through its View command. What was
 * found comes first: whether a new window took the last one's bars.
 */
static void shots_bars(const ShotsEntry *entry)
{
    HWND window = shots_frontmost(entry->text);
    HWND toolbar = shots_kid_id(window, SHOTS_ID_TOOLBAR);
    HWND status = shots_kid_id(window, SHOTS_ID_STATUS);
    int has_toolbar = toolbar != NULL && IsWindowVisible(toolbar);
    int has_status = status != NULL && IsWindowVisible(status);
    DWORD posted = 0;

    if (window != NULL && has_toolbar != (entry->a != 0)) {
        PostMessageA(window, WM_COMMAND, SHOTS_CMD_TOOLBAR, 0);
        posted |= 1;
    }
    if (window != NULL && has_status != (entry->b != 0)) {
        PostMessageA(window, WM_COMMAND, SHOTS_CMD_STATUS, 0);
        posted |= 2;
    }
    probe_start("bars");
    probe_u32("found", (DWORD) (window != NULL));
    probe_u32("tb", (DWORD) has_toolbar);
    probe_u32("sb", (DWORD) has_status);
    probe_u32("post", posted);
    probe_end();
}

/* Answers 1 once entry->a windows of the class are up, or after entry->b ticks (10 if 0). */
static int shots_wait_count(const ShotsEntry *entry)
{
    DWORD limit = entry->b > 0 ? (DWORD) entry->b : 10;
    DWORD count = shots_count_of(entry->text);

    if (count >= (DWORD) entry->a) {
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
    probe_u32("n", count);
    probe_end();
    return 1;
}

/*
 * ShellExecuteA's open, timed: its answer, how long it took, how many folder windows are up
 * when it returns and which window is in front. It may wait for the shell in a message loop,
 * so the ticks that come meanwhile are let go (shots_in_call).
 */
static void shots_exec(const ShotsEntry *entry)
{
    HMODULE shell = LoadLibraryA("SHELL32.DLL");
    ShotsShellExecute execute =
        shell != NULL ? (ShotsShellExecute) GetProcAddress(shell, "ShellExecuteA") : NULL;
    DWORD answer = 0;
    DWORD error = 0;
    DWORD took;
    HWND front;
    char name[17];
    char title[17];

    took = GetTickCount();
    if (execute != NULL) {
        shots_in_call = 1;
        answer = (DWORD) execute(NULL, "open", entry->text, entry->extra, NULL, SW_SHOWNORMAL);
        error = answer <= 32 ? GetLastError() : 0;
        shots_in_call = 0;
    }
    took = GetTickCount() - took;
    front = GetForegroundWindow();
    name[0] = '\0';
    title[0] = '\0';
    if (front != NULL) {
        GetClassNameA(front, name, sizeof(name));
        GetWindowTextA(front, title, sizeof(title));
    }
    probe_start("exec");
    probe_short_text("f", shots_tail(entry->text, 24));
    probe_u32("r", answer);
    if (answer <= 32) {
        probe_u32("err", error);
    }
    probe_u32("ms", took);
    probe_u32("n", shots_count_of("CabinetWClass"));
    probe_short_text("fg", name);
    probe_short_text("ft", title);
    probe_end();
}

static BOOL CALLBACK shots_wins_one(HWND window, LPARAM lparam)
{
    char name[32];

    (void) lparam;
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (IsWindowVisible(window) && lstrcmpA(name, shots_find_class) == 0 &&
        shots_wins_count < SHOTS_WINS_MAX) {
        shots_wins[shots_wins_count] = window;
        shots_wins_count++;
    }
    return TRUE;
}

/*
 * Every visible window of a class, front to back: where it is, whether it is iconic, the
 * thread it runs on (numbered as first seen), its list view's client size and its caption.
 */
static void shots_wins_lines(const ShotsEntry *entry)
{
    HWND front = GetForegroundWindow();
    long front_index = -1;
    DWORD threads = 0;
    DWORD index;

    shots_wins_count = 0;
    shots_find_class = entry->text;
    EnumWindows(shots_wins_one, 0);
    for (index = 0; index < shots_wins_count; index++) {
        if (shots_wins[index] == front) {
            front_index = (long) index;
        }
    }
    probe_start("wins");
    probe_short_text("f", entry->extra);
    probe_short_text("c", entry->text);
    probe_u32("n", shots_wins_count);
    probe_s32("fg", front_index);
    probe_end();
    for (index = 0; index < shots_wins_count; index++) {
        HWND window = shots_wins[index];
        HWND view = shots_kid_class(window, "SysListView32");
        DWORD thread = GetWindowThreadProcessId(window, NULL);
        DWORD seen = 0;
        RECT rect;
        RECT client;
        char title[32];

        while (seen < threads && shots_threads[seen] != thread) {
            seen++;
        }
        if (seen == threads && threads < SHOTS_WINS_MAX) {
            shots_threads[threads] = thread;
            threads++;
        }
        GetWindowRect(window, &rect);
        probe_zero(&client, sizeof(client));
        if (view != NULL) {
            GetClientRect(view, &client);
        }
        title[0] = '\0';
        GetWindowTextA(window, title, sizeof(title));
        probe_start("winsi");
        probe_short_text("f", entry->extra);
        probe_u32("i", index);
        probe_rect("r", &rect);
        probe_u32("ic", (DWORD) (IsIconic(window) != 0));
        probe_u32("th", seen);
        probe_point("lc", client.right, client.bottom);
        probe_short_text("tx", title);
        probe_end();
    }
}

/* Toolhelp's processes: how many, how many are Explorer, and the shell's thread count (each
 * folder window may run on a thread of its own). */
static void shots_procs(const ShotsEntry *entry)
{
    HMODULE kernel = GetModuleHandleA("KERNEL32.DLL");
    ShotsSnapshot snapshot =
        kernel != NULL ? (ShotsSnapshot) GetProcAddress(kernel, "CreateToolhelp32Snapshot") : NULL;
    ShotsProcessWalk first =
        kernel != NULL ? (ShotsProcessWalk) GetProcAddress(kernel, "Process32First") : NULL;
    ShotsProcessWalk next =
        kernel != NULL ? (ShotsProcessWalk) GetProcAddress(kernel, "Process32Next") : NULL;
    HANDLE list = INVALID_HANDLE_VALUE;
    DWORD processes = 0;
    DWORD explorers = 0;
    DWORD threads = 0;
    BOOL more;

    if (snapshot != NULL && first != NULL && next != NULL) {
        list = snapshot(SHOTS_SNAP_PROCESSES, 0);
    }
    if (list != INVALID_HANDLE_VALUE) {
        probe_zero(&shots_process_entry, sizeof(shots_process_entry));
        shots_process_entry.size = sizeof(shots_process_entry);
        for (more = first(list, &shots_process_entry); more && processes < 64;
             more = next(list, &shots_process_entry)) {
            processes++;
            if (lstrcmpiA(shots_file_part(shots_process_entry.path), "EXPLORER.EXE") == 0) {
                explorers++;
            }
            if (shots_process_entry.process == shots_shell_pid) {
                threads = shots_process_entry.threads;
            }
            shots_process_entry.size = sizeof(shots_process_entry);
        }
        CloseHandle(list);
    }
    probe_start("procs");
    probe_short_text("f", entry->extra);
    probe_u32("ok", (DWORD) (list != INVALID_HANDLE_VALUE));
    probe_u32("n", processes);
    probe_u32("expl", explorers);
    probe_u32("th", threads);
    probe_end();
}

/* A WM_SYSCOMMAND posted to a window of a class, by its caption or the frontmost. */
static void shots_sys_cmd(const ShotsEntry *entry)
{
    HWND window;

    if (entry->extra != NULL) {
        shots_found = NULL;
        shots_find_class = entry->text;
        shots_find_text = entry->extra;
        EnumWindows(shots_find_titled, 0);
        window = shots_found;
    } else {
        window = shots_frontmost(entry->text);
    }
    if (window != NULL) {
        PostMessageA(window, WM_SYSCOMMAND, (WPARAM) entry->a, 0);
    }
    probe_start("syscmd");
    probe_short_text("c", entry->text);
    probe_hex("sc", (DWORD) entry->a);
    probe_u32("found", (DWORD) (window != NULL));
    probe_end();
}

/* The frontmost window of a class moved, its size kept. */
static void shots_place_of(const ShotsEntry *entry)
{
    HWND window = shots_frontmost(entry->text);
    RECT rect;

    probe_zero(&rect, sizeof(rect));
    if (window != NULL) {
        SetWindowPos(window, NULL, entry->a, entry->b, 0, 0, SWP_NOZORDER | SWP_NOSIZE);
        GetWindowRect(window, &rect);
    }
    probe_start("placeof");
    probe_u32("found", (DWORD) (window != NULL));
    probe_rect("r", &rect);
    probe_end();
}

/* The pointer moved by entry->a, entry->b from where it is, a button held or not. */
static void shots_by(const ShotsEntry *entry)
{
    POINT point;

    GetCursorPos(&point);
    shots_pointer_to(point.x + entry->a, point.y + entry->b);
}

/* A point of the list view's client area, in thousandths of its width and height; the client
 * area leaves the scroll bars out, where SHOTSE5's corner click fell. */
static void shots_list_spot(const ShotsEntry *entry)
{
    HWND view = probe_kid_of(entry->text, "SysListView32");
    RECT rect;
    long x;
    long y;

    probe_zero(&rect, sizeof(rect));
    if (view != NULL) {
        GetClientRect(view, &rect);
        x = rect.right * entry->a / 1000;
        y = rect.bottom * entry->b / 1000;
        rect.left = x;
        rect.top = y;
        rect.right = x + 1;
        rect.bottom = y + 1;
        shots_to_screen(view, &rect);
    }
    shots_point_rect(view != NULL, &rect, shots_action(entry->extra), "spot");
}

/* A list view item found by its text (entry->extra) rather than its place, which a sort or
 * the bin's own order would move. */
static void shots_fold_list_named(const ShotsEntry *entry)
{
    HWND view = probe_kid_of(entry->text, "SysListView32");
    BYTE *page = probe_shared();
    RECT rect;
    DWORD count = 0;
    DWORD item;
    int answered = 0;
    int found = 0;

    probe_zero(&rect, sizeof(rect));
    if (view != NULL && page != NULL) {
        count = shots_send(view, SHOTS_LVM_GETITEMCOUNT, 0, 0, &answered);
    }
    for (item = 0; answered && !found && item < count; item++) {
        shots_item_text(view, page, item, 0);
        if (lstrcmpiA((const char *) (page + SHOTS_FAT_TEXT), entry->extra) != 0) {
            continue;
        }
        probe_zero(page + SHOTS_FAT_RECT, 16);
        shots_put(page + SHOTS_FAT_RECT, SHOTS_LVIR_ICON);
        if (shots_send(view, SHOTS_LVM_GETITEMRECT, item, (LPARAM) (page + SHOTS_FAT_RECT),
                       &answered) != 0 &&
            answered) {
            shots_page_rect(page, &rect);
            shots_to_screen(view, &rect);
            found = 1;
        }
    }
    shots_point_rect(found, &rect, (DWORD) entry->b, entry->extra);
}

/* A header item's width, through the shared page; 0 when the header does not answer. */
static int shots_head_width(HWND header, BYTE *page, long item, long *width)
{
    int answered = 0;
    DWORD ok;

    /* HD_ITEM: mask, cxy. */
    shots_put(page + SHOTS_FAT_ITEM, SHOTS_HDI_WIDTH);
    shots_put(page + SHOTS_FAT_ITEM + 4, 0);
    ok = shots_send(header, SHOTS_HDM_GETITEMA, (WPARAM) item, (LPARAM) (page + SHOTS_FAT_ITEM),
                    &answered);
    *width = (long) shots_get(page + SHOTS_FAT_ITEM + 4);
    return answered && ok != 0;
}

/*
 * A header item's middle, or with entry->b 1 a pixel left of its right edge, where the header
 * finds its divider. The widths add up from the header's own left, which the list view moves
 * as it scrolls.
 */
static void shots_head_at(const ShotsEntry *entry)
{
    HWND header = probe_kid_of(entry->text, "SysHeader32");
    BYTE *page = probe_shared();
    RECT rect;
    long left = 0;
    long width = 0;
    long item;
    int found = header != NULL && page != NULL && IsWindowVisible(header);

    probe_zero(&rect, sizeof(rect));
    for (item = 0; found && item <= entry->a; item++) {
        left += width;
        found = shots_head_width(header, page, item, &width);
    }
    if (found) {
        GetClientRect(header, &rect);
        rect.left = left;
        rect.right = left + width;
        if (entry->b == 1) {
            rect.left = rect.right - 2;
        }
        shots_to_screen(header, &rect);
    }
    shots_point_rect(found, &rect, shots_action(entry->extra), "header");
}

/* A toolbar button by its place (negative: from the end), or with entry->b 1 by its command. */
static void shots_tool_at(const ShotsEntry *entry)
{
    HWND toolbar = probe_kid_of(entry->text, "ToolbarWindow32");
    BYTE *page = probe_shared();
    RECT rect;
    long index = entry->a;
    int answered = 0;
    int found = 0;

    probe_zero(&rect, sizeof(rect));
    if (toolbar != NULL && page != NULL) {
        if (entry->b == 1) {
            index = (long) shots_send(toolbar, SHOTS_TB_COMMANDTOINDEX, (WPARAM) entry->a, 0,
                                      &answered);
        } else if (entry->a < 0) {
            index = (long) shots_send(toolbar, SHOTS_TB_BUTTONCOUNT, 0, 0, &answered) + entry->a;
        } else {
            answered = 1;
        }
        probe_zero(page + SHOTS_FAT_RECT, 16);
        if (answered && index >= 0 &&
            shots_send(toolbar, SHOTS_TB_GETITEMRECT, (WPARAM) index,
                       (LPARAM) (page + SHOTS_FAT_RECT), &answered) != 0 &&
            answered) {
            shots_page_rect(page, &rect);
            shots_to_screen(toolbar, &rect);
            found = 1;
        }
    }
    probe_start("toolat");
    probe_s32("want", entry->a);
    probe_s32("i", found ? index : -1L);
    probe_end();
    shots_point_rect(found, &rect, shots_action(entry->extra), "tool");
}

/*
 * A list view without a picture: its count, view and focus, then up to entry->a items, each
 * one's place, state and text, and with entry->b its first subitems' texts (the columns of
 * details, whatever view shows).
 */
static void shots_items(const ShotsEntry *entry)
{
    HWND view = probe_kid_of(entry->text, "SysListView32");
    BYTE *page = probe_shared();
    DWORD limit = entry->a > 0 ? (DWORD) entry->a : 24;
    DWORD count = 0;
    DWORD style = 0;
    long focus = -2;
    int answered = 0;
    int focus_answered = 0;
    DWORD item;

    if (view != NULL && page != NULL) {
        count = shots_send(view, SHOTS_LVM_GETITEMCOUNT, 0, 0, &answered);
        focus = (long) shots_send(view, SHOTS_LVM_GETNEXTITEM, (WPARAM) (-1), SHOTS_LVNI_FOCUSED,
                                  &focus_answered);
        style = (DWORD) GetWindowLongA(view, GWL_STYLE) & 3UL;
    }
    probe_start("items");
    probe_short_text("f", entry->extra);
    probe_u32("found", (DWORD) (view != NULL));
    probe_u32("n", answered ? count : 0);
    probe_u32("v", style);
    probe_s32("fo", focus_answered ? focus : -2L);
    probe_end();
    for (item = 0; answered && item < count && item < limit; item++) {
        DWORD state;
        DWORD sub;
        long x;
        long y;

        probe_zero(page + SHOTS_FAT_RECT, 8);
        shots_send(view, SHOTS_LVM_GETITEMPOSITION, item, (LPARAM) (page + SHOTS_FAT_RECT),
                   &answered);
        x = (long) shots_get(page + SHOTS_FAT_RECT);
        y = (long) shots_get(page + SHOTS_FAT_RECT + 4);
        state = shots_send(view, SHOTS_LVM_GETITEMSTATE, item, 0x000F, &answered);
        shots_item_text(view, page, item, 0);
        probe_start("item");
        probe_short_text("f", entry->extra);
        probe_u32("i", item);
        probe_point("p", x, y);
        probe_hex("s", state);
        probe_short_text("tx", (const char *) (page + SHOTS_FAT_TEXT));
        probe_end();
        for (sub = 1; sub <= (DWORD) entry->b; sub++) {
            DWORD length = shots_item_text(view, page, item, sub);

            probe_start("sub");
            probe_short_text("f", entry->extra);
            probe_u32("i", item);
            probe_u32("s", sub);
            probe_u32("len", length);
            probe_short_text("tx", (const char *) (page + SHOTS_FAT_TEXT));
            probe_end();
        }
    }
}

/* ",<n>" (or "<n>" first) added to @p text while it fits in @p room. */
static DWORD shots_append_number(char *text, DWORD length, DWORD number, DWORD room)
{
    char digits[12];
    DWORD count = 0;

    do {
        digits[count] = (char) ('0' + number % 10);
        count++;
        number /= 10;
    } while (number != 0);
    if (length + count + 2 > room) {
        return length;
    }
    if (length > 0) {
        text[length] = ',';
        length++;
    }
    while (count > 0) {
        count--;
        text[length] = digits[count];
        length++;
    }
    text[length] = '\0';
    return length;
}

/* A list view's selection: how many items, which ones, and the focused one's text. */
static void shots_list_sel(const ShotsEntry *entry)
{
    HWND view = probe_kid_of(entry->text, "SysListView32");
    BYTE *page = probe_shared();
    char picked[25];
    DWORD length = 0;
    DWORD selected = 0;
    long item = -1;
    long focus = -2;
    int answered = 0;

    picked[0] = '\0';
    if (page != NULL) {
        page[SHOTS_FAT_TEXT] = '\0';
    }
    if (view != NULL && page != NULL) {
        focus = (long) shots_send(view, SHOTS_LVM_GETNEXTITEM, (WPARAM) (-1), SHOTS_LVNI_FOCUSED,
                                  &answered);
        while (selected < 64) {
            item = (long) shots_send(view, SHOTS_LVM_GETNEXTITEM, (WPARAM) item,
                                     SHOTS_LVNI_SELECTED, &answered);
            if (!answered || item < 0) {
                break;
            }
            selected++;
            length = shots_append_number(picked, length, (DWORD) item, sizeof(picked));
        }
        if (focus >= 0) {
            shots_item_text(view, page, (DWORD) focus, 0);
        }
    }
    probe_start("sel");
    probe_short_text("f", entry->extra);
    probe_u32("n", selected);
    probe_s32("fo", focus);
    probe_str("s", picked[0] != '\0' ? picked : "-");
    probe_short_text("tx", page != NULL ? (const char *) (page + SHOTS_FAT_TEXT) : "");
    probe_end();
}

static BOOL CALLBACK shots_menu_one(HWND window, LPARAM lparam)
{
    char name[16];

    (void) lparam;
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (IsWindowVisible(window) && lstrcmpA(name, "#32768") == 0 &&
        shots_menu_count < SHOTS_MENUS_MAX) {
        shots_menu_windows[shots_menu_count] = window;
        shots_menu_count++;
    }
    return TRUE;
}

/*
 * Every open menu's items without a picture, the first opened (the backmost) first: where the
 * menu is, and each item's id, state and text.
 */
static void shots_menus(const ShotsEntry *entry)
{
    DWORD level;
    DWORD low;
    DWORD high;

    shots_menu_count = 0;
    EnumWindows(shots_menu_one, 0);
    for (low = 0, high = shots_menu_count; high > low + 1; low++, high--) {
        HWND swap = shots_menu_windows[low];

        shots_menu_windows[low] = shots_menu_windows[high - 1];
        shots_menu_windows[high - 1] = swap;
    }
    probe_start("menus");
    probe_short_text("f", entry->extra);
    probe_u32("n", shots_menu_count);
    probe_end();
    for (level = 0; level < shots_menu_count; level++) {
        int answered = 0;
        HMENU menu =
            (HMENU) shots_send(shots_menu_windows[level], SHOTS_MN_GETHMENU, 0, 0, &answered);
        int count = menu != NULL ? GetMenuItemCount(menu) : -1;
        int item;
        RECT rect;

        GetWindowRect(shots_menu_windows[level], &rect);
        probe_start("menu");
        probe_short_text("f", entry->extra);
        probe_u32("m", level);
        probe_rect("r", &rect);
        probe_s32("n", (long) count);
        probe_end();
        for (item = 0; item < count && item < 24; item++) {
            char text[64];
            UINT id = GetMenuItemID(menu, item);
            UINT state = GetMenuState(menu, (UINT) item, MF_BYPOSITION);

            text[0] = '\0';
            GetMenuStringA(menu, (UINT) item, text, sizeof(text), MF_BYPOSITION);
            probe_start("menui");
            probe_short_text("f", entry->extra);
            probe_u32("m", level);
            probe_u32("i", (DWORD) item);
            probe_s32("id", (long) (int) id);
            probe_hex("st", state);
            probe_short_text("tx", text);
            probe_end();
        }
    }
}

/* Esc while a menu is open, four at most: a context menu needs one per level, and an Esc with
 * none open would cancel the Open box underneath. entry->a 1 adds one for a menu bar. */
static void shots_close_menus(const ShotsEntry *entry)
{
    DWORD taps = 0;

    while (taps < 4 && shots_count_of("#32768") > 0) {
        shots_tap(VK_ESCAPE);
        Sleep(150);
        taps++;
    }
    if (entry->a == 1 && taps > 0) {
        shots_tap(VK_ESCAPE);
    }
    probe_start("menuesc");
    probe_u32("n", taps);
    probe_end();
}

/* The first child of a class inside the frontmost window of a class: where it is and what
 * WM_GETTEXT, which is carried between processes, answers. */
static void shots_kid_rect(const ShotsEntry *entry)
{
    HWND kid = probe_kid_of(entry->text, entry->extra);
    RECT rect;
    char text[64];
    DWORD length = 0;

    probe_zero(&rect, sizeof(rect));
    text[0] = '\0';
    if (kid != NULL) {
        GetWindowRect(kid, &rect);
        SendMessageTimeoutA(kid, WM_GETTEXT, sizeof(text), (LPARAM) text, SMTO_ABORTIFHUNG,
                            SHOTS_SEND_MS, &length);
        text[sizeof(text) - 1] = '\0';
    }
    probe_start("kid");
    probe_short_text("c", entry->extra);
    probe_u32("found", (DWORD) (kid != NULL));
    probe_rect("r", &rect);
    probe_u32("v", (DWORD) (kid != NULL && IsWindowVisible(kid)));
    probe_u32("len", length);
    probe_short_text("tx", text);
    probe_end();
}

/* Whether a text is plain ASCII to print; an owner-drawn combo box gives its item data. */
static int shots_printable(const char *text)
{
    DWORD index;

    for (index = 0; text[index] != '\0'; index++) {
        if ((BYTE) text[index] < 0x20 || (BYTE) text[index] > 0x7E) {
            return 0;
        }
    }
    return 1;
}

/*
 * A combo box of the frontmost window of a class, found by its id at any depth: entry->b 1
 * drops it and 2 folds it first; then its count, selection and dropped state and, unless
 * folded, its entries' texts where it keeps them.
 */
static void shots_combo(const ShotsEntry *entry)
{
    HWND combo = shots_kid_id(shots_frontmost(entry->text), entry->a);
    BYTE *page = probe_shared();
    int answered = 0;
    DWORD count = 0;
    long current = -2;
    DWORD dropped = 0;
    DWORD item;

    if (combo != NULL && entry->b != 0) {
        shots_send(combo, CB_SHOWDROPDOWN, (WPARAM) (entry->b == 1), 0, &answered);
    }
    if (combo != NULL) {
        current = (long) shots_send(combo, CB_GETCURSEL, 0, 0, &answered);
        dropped = shots_send(combo, CB_GETDROPPEDSTATE, 0, 0, &answered);
        count = shots_send(combo, CB_GETCOUNT, 0, 0, &answered);
    }
    probe_start("combo");
    probe_short_text("f", entry->extra);
    probe_s32("id", entry->a);
    probe_u32("found", (DWORD) (combo != NULL));
    probe_u32("n", answered ? count : 0);
    probe_s32("cur", current);
    probe_u32("dr", dropped);
    probe_end();
    for (item = 0; answered && entry->b != 2 && page != NULL && item < count && item < 16;
         item++) {
        DWORD length = shots_send(combo, CB_GETLBTEXTLEN, item, 0, &answered);
        DWORD data = shots_send(combo, CB_GETITEMDATA, item, 0, &answered);
        const char *text = (const char *) (page + SHOTS_FAT_TEXT);

        page[SHOTS_FAT_TEXT] = '\0';
        if (length < SHOTS_TEXT_MAX - 1) {
            shots_send(combo, CB_GETLBTEXT, item, (LPARAM) (page + SHOTS_FAT_TEXT), &answered);
            page[SHOTS_FAT_TEXT + length] = '\0';
        }
        probe_start("comboi");
        probe_short_text("f", entry->extra);
        probe_u32("i", item);
        probe_u32("len", length);
        probe_set("d", (const void *) data);
        probe_short_text("tx", shots_printable(text) ? text : "-");
        probe_end();
    }
}

/* An entry of the dropped list of a combo box, the frontmost ComboLBox, any process's. */
static void shots_combo_pick(const ShotsEntry *entry)
{
    HWND list = shots_frontmost("ComboLBox");
    BYTE *page = probe_shared();
    RECT rect;
    int answered = 0;
    int found = 0;

    probe_zero(&rect, sizeof(rect));
    if (list != NULL && page != NULL) {
        probe_zero(page + SHOTS_FAT_RECT, 16);
        if (shots_send(list, LB_GETITEMRECT, (WPARAM) entry->a, (LPARAM) (page + SHOTS_FAT_RECT),
                       &answered) != (DWORD) LB_ERR &&
            answered) {
            shots_page_rect(page, &rect);
            shots_to_screen(list, &rect);
            found = 1;
        }
    }
    shots_point_rect(found, &rect, shots_action(entry->extra), "combolist");
}

static BOOL CALLBACK shots_find_shell_box(HWND window, LPARAM lparam)
{
    DWORD pid = 0;
    char name[16];

    (void) lparam;
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    GetWindowThreadProcessId(window, &pid);
    if (IsWindowVisible(window) && pid == shots_shell_pid && lstrcmpA(name, "#32770") == 0) {
        shots_found = window;
        return FALSE;
    }
    return TRUE;
}

/* A key for the shell's box in front, and only when there is one: with none it would go to
 * the folder window instead (Enter opens the selection there). */
static void shots_answer(const ShotsEntry *entry)
{
    HWND front = GetForegroundWindow();
    int box_in_front;

    shots_found = NULL;
    EnumWindows(shots_find_shell_box, 0);
    box_in_front = shots_found != NULL && shots_found == front;
    if (box_in_front) {
        shots_tap((BYTE) entry->a);
    }
    probe_start("answer");
    probe_u32("box", (DWORD) (shots_found != NULL));
    probe_u32("front", (DWORD) box_in_front);
    probe_hex("vk", (DWORD) entry->a);
    probe_end();
}

/* An item put at x, y (entry->b as x * 1000 + y) by LVM_SETITEMPOSITION, which takes no
 * pointer and so may go to another process. */
static void shots_fold_item_pos(const ShotsEntry *entry)
{
    HWND view = probe_kid_of(entry->text, "SysListView32");
    int answered = 0;
    DWORD answer = 0;
    long x = entry->b / 1000;
    long y = entry->b % 1000;

    if (view != NULL) {
        answer = shots_send(view, SHOTS_LVM_SETITEMPOSITION, (WPARAM) entry->a, MAKELPARAM(x, y),
                            &answered);
    }
    probe_start("itempos");
    probe_u32("i", (DWORD) entry->a);
    probe_point("p", x, y);
    probe_u32("found", (DWORD) (view != NULL));
    probe_u32("r", answer);
    probe_end();
}

/* Keys typed, then the time since the last lap: the gaps a type-ahead search sees. */
static void shots_type_lap(const ShotsEntry *entry)
{
    DWORD now;

    shots_type(entry->text);
    now = GetTickCount();
    probe_start("lap");
    probe_short_text("f", entry->extra);
    probe_short_text("k", entry->text);
    probe_u32("ms", shots_lap != 0 ? now - shots_lap : 0);
    probe_end();
    shots_lap = now;
}

/* What GetDiskFreeSpaceA and GetDiskFreeSpaceExA say of a drive, beside the status bar's
 * "Free Space"; kilobytes keep the arithmetic in 32 bits. */
static void shots_free(const ShotsEntry *entry)
{
    HMODULE kernel = GetModuleHandleA("KERNEL32.DLL");
    ShotsFreeSpaceEx free_ex =
        kernel != NULL ? (ShotsFreeSpaceEx) GetProcAddress(kernel, "GetDiskFreeSpaceExA") : NULL;
    DWORD per_cluster = 0;
    DWORD per_sector = 0;
    DWORD free_clusters = 0;
    DWORD clusters = 0;
    DWORD available[2];
    DWORD total[2];
    DWORD left[2];
    BOOL ok;
    BOOL ex_ok = FALSE;
    DWORD halves;

    ok = GetDiskFreeSpaceA(entry->text, &per_cluster, &per_sector, &free_clusters, &clusters);
    halves = per_cluster * per_sector / 512;
    probe_start("free");
    probe_short_text("f", entry->text);
    probe_u32("ok", (DWORD) ok);
    probe_u32("spc", per_cluster);
    probe_u32("bps", per_sector);
    probe_u32("fc", free_clusters);
    probe_u32("tc", clusters);
    probe_u32("fkb", halves * free_clusters / 2);
    probe_u32("tkb", halves * clusters / 2);
    probe_end();
    probe_zero(available, sizeof(available));
    probe_zero(total, sizeof(total));
    probe_zero(left, sizeof(left));
    if (free_ex != NULL) {
        ex_ok = free_ex(entry->text, available, total, left);
    }
    /* ULARGE_INTEGER: the low DWORD first. */
    probe_start("freeex");
    probe_u32("found", (DWORD) (free_ex != NULL));
    probe_u32("ok", (DWORD) ex_ok);
    probe_u32("akb", (available[1] << 22) | (available[0] >> 10));
    probe_u32("tkb", (total[1] << 22) | (total[0] >> 10));
    probe_u32("fkb", (left[1] << 22) | (left[0] >> 10));
    probe_end();
}

static void shots_mkdir(const ShotsEntry *entry)
{
    BOOL made = CreateDirectoryA(entry->text, NULL);
    DWORD error = made ? 0 : GetLastError();

    probe_start("mkdir");
    probe_short_text("f", shots_tail(entry->text, 24));
    probe_u32("ok", (DWORD) made);
    probe_u32("err", error);
    probe_end();
}

/* A scratch file's stamp: day @p day of August 1996, 10:30 local time, as FOLD's files. */
static void shots_stamp_day(const char *path, WORD day)
{
    SYSTEMTIME when;
    FILETIME local;
    FILETIME stamp;
    HANDLE file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);

    if (file == INVALID_HANDLE_VALUE) {
        return;
    }
    probe_zero(&when, sizeof(when));
    when.wYear = 1996;
    when.wMonth = 8;
    when.wDay = day;
    when.wHour = 10;
    when.wMinute = 30;
    SystemTimeToFileTime(&when, &local);
    LocalFileTimeToFileTime(&local, &stamp);
    SetFileTime(file, &stamp, &stamp, &stamp);
    CloseHandle(file);
}

/* A file of entry->a bytes of letters, stamped on day entry->b of August 1996 (0: now). */
static void shots_mkfile(const ShotsEntry *entry)
{
    HANDLE file;
    DWORD left = (DWORD) entry->a;
    DWORD written = 0;
    DWORD index;

    for (index = 0; index < sizeof(shots_letters); index++) {
        shots_letters[index] = (BYTE) ('a' + index % 26);
    }
    SetFileAttributesA(entry->text, FILE_ATTRIBUTE_NORMAL);
    file = CreateFileA(entry->text, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                       NULL);
    if (file != INVALID_HANDLE_VALUE) {
        while (left > 0) {
            DWORD chunk = left < sizeof(shots_letters) ? left : sizeof(shots_letters);
            DWORD done = 0;

            if (!WriteFile(file, shots_letters, chunk, &done, NULL) || done == 0) {
                break;
            }
            written += done;
            left -= done;
        }
        CloseHandle(file);
        if (entry->b > 0) {
            shots_stamp_day(entry->text, (WORD) entry->b);
        }
    }
    probe_start("mkfile");
    probe_short_text("f", shots_tail(entry->text, 24));
    probe_u32("ok", (DWORD) (file != INVALID_HANDLE_VALUE));
    probe_u32("sz", written);
    probe_end();
}

static int shots_dot(const char *name)
{
    return name[0] == '.' && (name[1] == '\0' || (name[1] == '.' && name[2] == '\0'));
}

/* A folder's files gone, read-only ones too, its folders two levels down, then the folder. */
static void shots_remove(const char *folder, DWORD depth, DWORD *files, DWORD *folders)
{
    WIN32_FIND_DATAA found;
    char path[MAX_PATH];
    HANDLE search;

    if (lstrlenA(folder) + 5 > MAX_PATH) {
        return;
    }
    lstrcpyA(path, folder);
    lstrcatA(path, "\\*.*");
    search = FindFirstFileA(path, &found);
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (shots_dot(found.cFileName) ||
                lstrlenA(folder) + lstrlenA(found.cFileName) + 2 > MAX_PATH) {
                continue;
            }
            lstrcpyA(path, folder);
            lstrcatA(path, "\\");
            lstrcatA(path, found.cFileName);
            if ((found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                if (depth < 2) {
                    shots_remove(path, depth + 1, files, folders);
                }
            } else {
                SetFileAttributesA(path, FILE_ATTRIBUTE_NORMAL);
                if (DeleteFileA(path)) {
                    (*files)++;
                }
            }
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    if (RemoveDirectoryA(folder)) {
        (*folders)++;
    }
}

/* A scratch folder removed whole; a folder window still on it can hold it a moment, so tails
 * ask twice. */
static void shots_rmtree(const ShotsEntry *entry)
{
    DWORD files = 0;
    DWORD folders = 0;

    shots_remove(entry->text, 0, &files, &folders);
    probe_start("rmtree");
    probe_short_text("f", shots_tail(entry->text, 24));
    probe_u32("files", files);
    probe_u32("dirs", folders);
    probe_u32("gone", (DWORD) (GetFileAttributesA(entry->text) == 0xFFFFFFFFUL));
    probe_end();
}

/* A folder's entries as the file system has them: the names' ends (the extensions), lengths,
 * attributes and sizes, sixteen at most, then their count. */
static void shots_dir(const ShotsEntry *entry)
{
    WIN32_FIND_DATAA found;
    char pattern[MAX_PATH];
    HANDLE search = INVALID_HANDLE_VALUE;
    DWORD count = 0;

    if (lstrlenA(entry->text) + 5 <= MAX_PATH) {
        lstrcpyA(pattern, entry->text);
        lstrcatA(pattern, "\\*.*");
        search = FindFirstFileA(pattern, &found);
    }
    if (search != INVALID_HANDLE_VALUE) {
        do {
            if (shots_dot(found.cFileName)) {
                continue;
            }
            if (count < 16) {
                probe_start("diri");
                probe_short_text("f", entry->extra);
                probe_short_text("tx", shots_tail(found.cFileName, 24));
                probe_u32("len", (DWORD) lstrlenA(found.cFileName));
                probe_hex("a", found.dwFileAttributes);
                probe_u32("sz", found.nFileSizeLow);
                probe_end();
            }
            count++;
        } while (FindNextFileA(search, &found));
        FindClose(search);
    }
    probe_start("dir");
    probe_short_text("f", entry->extra);
    probe_u32("found", (DWORD) (search != INVALID_HANDLE_VALUE));
    probe_u32("n", count);
    probe_end();
}

/*
 * A file sent to the Recycle Bin without a box, as Q85SHL2 sends them: SHFileOperationA's
 * structure is byte-packed in Windows 95 (fAnyOperationsAborted at 18), so it is built as
 * bytes.
 */
static void shots_send_to_bin(const ShotsEntry *entry)
{
    HMODULE shell = LoadLibraryA("SHELL32.DLL");
    ShotsFileOperation operate =
        shell != NULL ? (ShotsFileOperation) GetProcAddress(shell, "SHFileOperationA") : NULL;
    BYTE operation[32];
    DWORD length = (DWORD) lstrlenA(entry->text);
    int answer = -1;

    probe_zero(operation, sizeof(operation));
    if (operate != NULL && length + 2 <= sizeof(shots_from)) {
        lstrcpyA(shots_from, entry->text);
        shots_from[length + 1] = '\0';
        shots_put(operation + 4, SHOTS_FO_DELETE);
        shots_put(operation + 8, (DWORD) shots_from);
        operation[16] = SHOTS_FOF_TO_BIN;
        shots_in_call = 1;
        answer = operate(operation);
        shots_in_call = 0;
    }
    probe_start("recycle");
    probe_short_text("f", shots_tail(entry->text, 24));
    probe_s32("r", (long) answer);
    probe_u32("gone", (DWORD) (GetFileAttributesA(entry->text) == 0xFFFFFFFFUL));
    probe_end();
}

/* Up to 12 bytes as 24 hexadecimal digits. */
static void shots_hex_bytes(const BYTE *bytes, DWORD count, char *text)
{
    static const char digits[] = "0123456789ABCDEF";
    DWORD index;

    for (index = 0; index < count && index < 12; index++) {
        text[2 * index] = digits[bytes[index] >> 4];
        text[2 * index + 1] = digits[bytes[index] & 15];
    }
    text[2 * index] = '\0';
}

/* The 12-byte rows of a buffer that are not all zeros, each with its offset: the padding of
 * INFO's 260-byte paths says nothing. */
static void shots_hex_rows(const char *tag, const char *name, const BYTE *bytes, DWORD size)
{
    char hex[28];
    DWORD offset;
    DWORD index;

    for (offset = 0; offset < size; offset += 12) {
        DWORD count = size - offset < 12 ? size - offset : 12;
        int zero = 1;

        for (index = 0; index < count; index++) {
            if (bytes[offset + index] != 0) {
                zero = 0;
            }
        }
        if (zero) {
            continue;
        }
        shots_hex_bytes(bytes + offset, count, hex);
        probe_start(tag);
        probe_short_text("f", name);
        probe_u32("at", offset);
        probe_str("b", hex);
        probe_end();
    }
}

/* A file's bytes, as rows: the Recycle Bin's INFO and desktop.ini. */
static void shots_file_bytes(const ShotsEntry *entry)
{
    HANDLE file = CreateFileA(entry->text, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              OPEN_EXISTING, 0, NULL);
    DWORD read = 0;

    if (file != INVALID_HANDLE_VALUE) {
        ReadFile(file, shots_info, sizeof(shots_info), &read, NULL);
        CloseHandle(file);
    }
    probe_start("bytes");
    probe_short_text("f", entry->extra);
    probe_u32("open", (DWORD) (file != INVALID_HANDLE_VALUE));
    probe_u32("sz", read);
    probe_hex("crc", probe_crc32(0, shots_info, read));
    probe_end();
    shots_hex_rows("bytesb", entry->extra, shots_info, read);
}

/* A key's values: strings by their ends (a path's index after its comma), other data as
 * rows of bytes. */
static void shots_dump_values(HKEY key, const char *tag, const char *sub)
{
    char name[64];
    DWORD index;

    for (index = 0; index < 48; index++) {
        DWORD name_size = sizeof(name);
        DWORD type = 0;
        DWORD size = sizeof(shots_value) - 1;
        LONG got = RegEnumValueA(key, index, name, &name_size, NULL, &type, shots_value, &size);
        int text = type == REG_SZ || type == REG_EXPAND_SZ;

        if (got != ERROR_SUCCESS && got != ERROR_MORE_DATA) {
            break;
        }
        probe_start("kv");
        probe_short_text("f", tag);
        probe_short_text("k", sub);
        probe_short_text("n", name[0] != '\0' ? name : "(d)");
        probe_u32("t", type);
        probe_u32("len", size);
        if (got == ERROR_SUCCESS && text) {
            shots_value[size] = '\0';
            probe_short_text("tx", shots_tail((const char *) shots_value, 24));
        } else {
            probe_hex("crc", got == ERROR_SUCCESS ? probe_crc32(0, shots_value, size) : 0);
        }
        probe_end();
        if (got == ERROR_SUCCESS && !text) {
            shots_hex_rows("kvb", tag, shots_value, size);
        }
    }
}

/* A key's values, and with entry->a 1 each subkey's (Streams keeps a folder's view in a
 * numbered subkey); under HKCU, or HKCR with entry->b 1. */
static void shots_dump_key(const ShotsEntry *entry)
{
    HKEY root = entry->b == 1 ? HKEY_CLASSES_ROOT : HKEY_CURRENT_USER;
    HKEY key;
    HKEY sub;
    char name[64];
    DWORD index = 0;

    if (RegOpenKeyExA(root, entry->text, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        probe_start("kd");
        probe_short_text("f", entry->extra);
        probe_str("open", "fail");
        probe_end();
        return;
    }
    shots_dump_values(key, entry->extra, "-");
    while (entry->a == 1 && index < 16 &&
           RegEnumKeyA(key, index, name, sizeof(name)) == ERROR_SUCCESS) {
        if (RegOpenKeyExA(key, name, 0, KEY_READ, &sub) == ERROR_SUCCESS) {
            shots_dump_values(sub, entry->extra, name);
            RegCloseKey(sub);
        }
        index++;
    }
    RegCloseKey(key);
    probe_start("kd");
    probe_short_text("f", entry->extra);
    probe_u32("subkeys", index);
    probe_end();
}

/* ---- run 12: Paint's and WordPad's settings, files and texts ------------------------ */

#define SHOTS_TREES 2
#define SHOTS_TREE_BYTES 32768
#define SHOTS_TREE_DEPTH 6
#define SHOTS_TREE_PATH 400
#define SHOTS_TREE_NAME 256
#define SHOTS_TREE_DATA 4096
/* Where run 12's texts live in probe_shared()'s page, past the other sections' offsets. */
#define SHOTS_RUN12_TEXT 2400
#define SHOTS_RUN12_TEXT_MAX 1600
#define SHOTS_FILE_TEXT_MAX 8192

/*
 * A key kept whole, subkeys and values of any size: an MFC program writes its bars' states
 * and its window's place into subkeys of its Applets key when it ends, past what KeySave
 * keeps. Records follow each other in the order RegEnumKeyA and RegEnumValueA give them: a
 * kind byte ('K' a key, 'V' a value), the key's path below the root as a length and its
 * bytes, and for a value its name the same way, its type, its size and its data.
 */
typedef struct ShotsKeyTree
{
    BYTE *records;
    DWORD used;
    DWORD keys;
    DWORD values;
    int existed;
    int full;
} ShotsKeyTree;

static ShotsKeyTree shots_trees[SHOTS_TREES];
static ShotsKeyTree shots_tree_again;
static char shots_tree_path[SHOTS_TREE_PATH];
static char shots_tree_names[SHOTS_TREE_DEPTH + 1][SHOTS_TREE_NAME];
static BYTE shots_tree_data[SHOTS_TREE_DATA];
static BYTE shots_chunk[4096];
static BYTE shots_text_file[SHOTS_FILE_TEXT_MAX];

static void shots_tree_put(ShotsKeyTree *tree, const BYTE *bytes, DWORD size)
{
    DWORD index;

    if (tree->full || tree->records == NULL || tree->used + size > SHOTS_TREE_BYTES) {
        tree->full = 1;
        return;
    }
    for (index = 0; index < size; index++) {
        tree->records[tree->used + index] = bytes[index];
    }
    tree->used += size;
}

static void shots_tree_put_u32(ShotsKeyTree *tree, DWORD value)
{
    BYTE bytes[4];

    bytes[0] = (BYTE) value;
    bytes[1] = (BYTE) (value >> 8);
    bytes[2] = (BYTE) (value >> 16);
    bytes[3] = (BYTE) (value >> 24);
    shots_tree_put(tree, bytes, 4);
}

static void shots_tree_put_text(ShotsKeyTree *tree, const char *text)
{
    DWORD length = (DWORD) lstrlenA(text);

    shots_tree_put_u32(tree, length);
    shots_tree_put(tree, (const BYTE *) text, length);
}

static void shots_tree_walk(ShotsKeyTree *tree, HKEY key, DWORD depth)
{
    DWORD length = (DWORD) lstrlenA(shots_tree_path);
    char *name = shots_tree_names[depth];
    BYTE kind;
    DWORD index;
    HKEY sub;

    kind = 'K';
    shots_tree_put(tree, &kind, 1);
    shots_tree_put_text(tree, shots_tree_path);
    tree->keys++;
    for (index = 0;; index++) {
        DWORD name_size = SHOTS_TREE_NAME;
        DWORD data_size = SHOTS_TREE_DATA;
        DWORD type = 0;
        LONG result =
            RegEnumValueA(key, index, name, &name_size, NULL, &type, shots_tree_data, &data_size);

        if (result == ERROR_MORE_DATA) {
            tree->full = 1;
            continue;
        }
        if (result != ERROR_SUCCESS) {
            break;
        }
        kind = 'V';
        shots_tree_put(tree, &kind, 1);
        shots_tree_put_text(tree, shots_tree_path);
        shots_tree_put_text(tree, name);
        shots_tree_put_u32(tree, type);
        shots_tree_put_u32(tree, data_size);
        shots_tree_put(tree, shots_tree_data, data_size);
        tree->values++;
    }
    for (index = 0; RegEnumKeyA(key, index, name, SHOTS_TREE_NAME) == ERROR_SUCCESS; index++) {
        if (depth + 1 >= SHOTS_TREE_DEPTH ||
            length + 1 + (DWORD) lstrlenA(name) >= SHOTS_TREE_PATH) {
            tree->full = 1;
            continue;
        }
        if (length != 0) {
            lstrcatA(shots_tree_path, "\\");
        }
        lstrcatA(shots_tree_path, name);
        if (RegOpenKeyExA(key, name, 0, KEY_READ, &sub) == ERROR_SUCCESS) {
            shots_tree_walk(tree, sub, depth + 1);
            RegCloseKey(sub);
        }
        shots_tree_path[length] = '\0';
    }
}

/* The tree of HKCU's key @p path as it is now into @p tree; answers whether the key exists. */
static int shots_tree_read(ShotsKeyTree *tree, const char *path)
{
    HKEY key;

    if (tree->records == NULL) {
        tree->records = (BYTE *) HeapAlloc(GetProcessHeap(), 0, SHOTS_TREE_BYTES);
    }
    tree->used = 0;
    tree->keys = 0;
    tree->values = 0;
    tree->full = tree->records == NULL;
    shots_tree_path[0] = '\0';
    if (RegOpenKeyExA(HKEY_CURRENT_USER, path, 0, KEY_READ, &key) != ERROR_SUCCESS) {
        return 0;
    }
    shots_tree_walk(tree, key, 0);
    RegCloseKey(key);
    return 1;
}

/*
 * A key's subkeys deleted deepest first, and its values: Windows 95's RegDeleteKeyA takes a
 * key's subkeys along, but these steps also run where that call refuses a key with any.
 */
static void shots_tree_clear(HKEY key, DWORD depth)
{
    char *name = shots_tree_names[depth];
    DWORD name_size;
    HKEY sub;

    while (depth < SHOTS_TREE_DEPTH &&
           RegEnumKeyA(key, 0, name, SHOTS_TREE_NAME) == ERROR_SUCCESS) {
        if (RegOpenKeyExA(key, name, 0, KEY_ALL_ACCESS, &sub) == ERROR_SUCCESS) {
            shots_tree_clear(sub, depth + 1);
            RegCloseKey(sub);
        }
        if (RegDeleteKeyA(key, name) != ERROR_SUCCESS) {
            break;
        }
    }
    for (;;) {
        name_size = SHOTS_TREE_NAME;
        if (RegEnumValueA(key, 0, name, &name_size, NULL, NULL, NULL, NULL) != ERROR_SUCCESS ||
            RegDeleteValueA(key, name) != ERROR_SUCCESS) {
            break;
        }
    }
}

static DWORD shots_tree_get_u32(const BYTE *at)
{
    return (DWORD) at[0] | ((DWORD) at[1] << 8) | ((DWORD) at[2] << 16) | ((DWORD) at[3] << 24);
}

/* A record's text into @p text (at most @p size bytes with its end); answers its length. */
static DWORD shots_tree_get_text(const BYTE *at, char *text, DWORD size)
{
    DWORD length = shots_tree_get_u32(at);
    DWORD index;

    for (index = 0; index < length && index + 1 < size; index++) {
        text[index] = (char) at[4 + index];
    }
    text[index] = '\0';
    return length;
}

/* The saved records written back below @p root; answers how many records failed. */
static DWORD shots_tree_replay(const ShotsKeyTree *tree, HKEY root)
{
    DWORD at = 0;
    DWORD failed = 0;

    while (at < tree->used) {
        BYTE kind = tree->records[at];
        HKEY key = root;
        DWORD length;

        at++;
        length = shots_tree_get_text(tree->records + at, shots_tree_path, SHOTS_TREE_PATH);
        at += 4 + length;
        if (shots_tree_path[0] != '\0' &&
            RegCreateKeyA(root, shots_tree_path, &key) != ERROR_SUCCESS) {
            key = NULL;
            failed++;
        }
        if (kind == 'V') {
            char *name = shots_tree_names[0];
            DWORD type;
            DWORD size;

            length = shots_tree_get_text(tree->records + at, name, SHOTS_TREE_NAME);
            at += 4 + length;
            type = shots_tree_get_u32(tree->records + at);
            size = shots_tree_get_u32(tree->records + at + 4);
            at += 8;
            if (key != NULL &&
                RegSetValueExA(key, name, 0, type, tree->records + at, size) != ERROR_SUCCESS) {
                failed++;
            }
            at += size;
        }
        if (key != NULL && key != root) {
            RegCloseKey(key);
        }
    }
    return failed;
}

/* entry->text: HKCU's key; entry->b: the slot (two); entry->a 1 also lists each value. */
static void shots_tree_save(const ShotsEntry *entry)
{
    ShotsKeyTree *tree = &shots_trees[(DWORD) entry->b % SHOTS_TREES];

    tree->existed = shots_tree_read(tree, entry->text);
    probe_start("treesave");
    probe_u32("n", (DWORD) entry->b % SHOTS_TREES);
    probe_short_text("k", shots_tail(entry->text, 24));
    probe_u32("existed", (DWORD) tree->existed);
    probe_u32("keys", tree->keys);
    probe_u32("vals", tree->values);
    probe_u32("sz", tree->used);
    probe_hex("crc", probe_crc32(0, tree->records, tree->used));
    probe_u32("full", (DWORD) tree->full);
    probe_end();
    if (entry->a != 0 && !tree->full) {
        DWORD at = 0;

        while (at < tree->used) {
            BYTE kind = tree->records[at];
            DWORD length;

            at++;
            length = shots_tree_get_u32(tree->records + at);
            at += 4 + length;
            if (kind == 'V') {
                DWORD type;
                DWORD size;

                length =
                    shots_tree_get_text(tree->records + at, shots_tree_names[0], SHOTS_TREE_NAME);
                at += 4 + length;
                type = shots_tree_get_u32(tree->records + at);
                size = shots_tree_get_u32(tree->records + at + 4);
                at += 8;
                shots_value_line("tree", shots_tree_names[0], type, tree->records + at, size);
                at += size;
            }
        }
    }
}

/*
 * The slot's key as shots_tree_save found it: cleared and written again, or deleted when it
 * did not exist; nothing when the save could not hold it all. Then read again: same=1 when
 * the records are the saved ones byte for byte.
 */
static void shots_tree_restore(const ShotsEntry *entry)
{
    ShotsKeyTree *tree = &shots_trees[(DWORD) entry->b % SHOTS_TREES];
    HKEY key;
    int done = 0;
    DWORD failed = 0;
    int now;

    if (!tree->full) {
        if (RegOpenKeyExA(HKEY_CURRENT_USER, entry->text, 0, KEY_ALL_ACCESS, &key) ==
            ERROR_SUCCESS) {
            shots_tree_clear(key, 0);
            RegCloseKey(key);
            if (!tree->existed) {
                RegDeleteKeyA(HKEY_CURRENT_USER, entry->text);
            }
        }
        if (tree->existed) {
            if (RegCreateKeyA(HKEY_CURRENT_USER, entry->text, &key) == ERROR_SUCCESS) {
                failed = shots_tree_replay(tree, key);
                RegCloseKey(key);
            } else {
                failed = 1;
            }
        }
        done = 1;
    }
    now = shots_tree_read(&shots_tree_again, entry->text);
    probe_start("treerest");
    probe_u32("n", (DWORD) entry->b % SHOTS_TREES);
    probe_u32("existed", (DWORD) tree->existed);
    probe_u32("done", (DWORD) done);
    probe_u32("failed", failed);
    probe_u32("now", (DWORD) now);
    probe_u32("keys", shots_tree_again.keys);
    probe_u32("vals", shots_tree_again.values);
    probe_hex("crc", probe_crc32(0, shots_tree_again.records, shots_tree_again.used));
    probe_u32("same", (DWORD) (now == tree->existed && shots_tree_again.used == tree->used &&
                               probe_crc32(0, shots_tree_again.records, shots_tree_again.used) ==
                                   probe_crc32(0, tree->records, tree->used)));
    probe_end();
}

/* A whole file's size and CRC, read a piece at a time, then its first 64 bytes as rows. */
static void shots_file_crc(const ShotsEntry *entry)
{
    HANDLE file = CreateFileA(entry->text, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              OPEN_EXISTING, 0, NULL);
    BYTE head[64];
    DWORD head_size = 0;
    DWORD size = 0;
    DWORD total = 0;
    DWORD crc = 0;
    DWORD got = 0;
    DWORD index;

    if (file != INVALID_HANDLE_VALUE) {
        size = GetFileSize(file, NULL);
        while (ReadFile(file, shots_chunk, sizeof(shots_chunk), &got, NULL) && got != 0) {
            for (index = 0; index < got && head_size < sizeof(head); index++) {
                head[head_size++] = shots_chunk[index];
            }
            crc = probe_crc32(crc, shots_chunk, got);
            total += got;
        }
        CloseHandle(file);
    }
    probe_start("filecrc");
    probe_short_text("f", shots_file_part(entry->text));
    probe_u32("open", (DWORD) (file != INVALID_HANDLE_VALUE));
    probe_u32("sz", size);
    probe_u32("read", total);
    probe_hex("crc", crc);
    probe_end();
    shots_hex_rows("filehd", shots_file_part(entry->text), head, head_size);
}

/*
 * Bytes as pieces of at most 24 characters, each with its offset: '%' and what a trace line
 * cannot carry ('|', ';', control bytes, bytes past 0x7E) as %XX, the rest as they are, so
 * that an RTF's text and its CR LF come back byte for byte.
 */
static void shots_pieces(const char *tag, const BYTE *bytes, DWORD size)
{
    static const char digits[] = "0123456789ABCDEF";
    char piece[28];
    DWORD offset = 0;

    while (offset < size) {
        DWORD start = offset;
        DWORD used = 0;

        while (offset < size) {
            BYTE value = bytes[offset];
            int plain =
                value >= 0x20 && value <= 0x7E && value != '|' && value != ';' && value != '%';

            if (used + (plain ? 1 : 3) > 24) {
                break;
            }
            if (plain) {
                piece[used++] = (char) value;
            } else {
                piece[used++] = '%';
                piece[used++] = digits[value >> 4];
                piece[used++] = digits[value & 15];
            }
            offset++;
        }
        piece[used] = '\0';
        probe_start(tag);
        probe_u32("at", start);
        probe_str("s", piece);
        probe_end();
    }
}

/* A text file's first entry->a bytes (8 KB when 0): its size and CRC, then its pieces. */
static void shots_file_text(const ShotsEntry *entry)
{
    HANDLE file = CreateFileA(entry->text, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                              OPEN_EXISTING, 0, NULL);
    DWORD most = entry->a > 0 && (DWORD) entry->a < SHOTS_FILE_TEXT_MAX ? (DWORD) entry->a
                                                                        : SHOTS_FILE_TEXT_MAX;
    DWORD size = 0;
    DWORD total = 0;
    DWORD got = 0;

    if (file != INVALID_HANDLE_VALUE) {
        size = GetFileSize(file, NULL);
        while (total < most && ReadFile(file, shots_text_file + total, most - total, &got, NULL) &&
               got != 0) {
            total += got;
        }
        CloseHandle(file);
    }
    probe_start("ftext");
    probe_short_text("f", shots_file_part(entry->text));
    probe_u32("open", (DWORD) (file != INVALID_HANDLE_VALUE));
    probe_u32("sz", size);
    probe_u32("read", total);
    probe_hex("crc", probe_crc32(0, shots_text_file, total));
    probe_end();
    shots_pieces("ft", shots_text_file, total);
}

/*
 * A list box by its id in the frontmost window of class entry->text (a box when NULL): its
 * count and selection, then up to entry->b entries (32 when 0), each text in two fields,
 * through the shared page, which another process's list can write.
 */
static void shots_list_text(const ShotsEntry *entry)
{
    HWND list =
        shots_kid_id(shots_frontmost(entry->text != NULL ? entry->text : "#32770"), entry->a);
    BYTE *page = probe_shared();
    char *text = page != NULL ? (char *) (page + SHOTS_RUN12_TEXT) : NULL;
    DWORD most = entry->b > 0 ? (DWORD) entry->b : 32;
    int answered = 0;
    DWORD count = 0;
    long current = -2;
    DWORD item;

    if (list != NULL) {
        count = shots_send(list, LB_GETCOUNT, 0, 0, &answered);
        current = (long) shots_send(list, LB_GETCURSEL, 0, 0, &answered);
    }
    probe_start("list");
    probe_short_text("f", entry->extra != NULL ? entry->extra : "");
    probe_s32("id", entry->a);
    probe_u32("found", (DWORD) (list != NULL));
    probe_u32("n", answered ? count : 0);
    probe_s32("cur", current);
    probe_end();
    for (item = 0; answered && text != NULL && item < count && item < most; item++) {
        DWORD length = shots_send(list, LB_GETTEXTLEN, item, 0, &answered);

        text[0] = '\0';
        if (answered && length < SHOTS_RUN12_TEXT_MAX) {
            shots_send(list, LB_GETTEXT, item, (LPARAM) text, &answered);
            text[length] = '\0';
        }
        probe_start("listi");
        probe_short_text("f", entry->extra != NULL ? entry->extra : "");
        probe_u32("i", item);
        probe_u32("len", length);
        probe_short_text("tx", text);
        probe_short_text("tx2", lstrlenA(text) > 24 ? text + 24 : "");
        probe_end();
    }
}

/*
 * A child's whole text: in the frontmost window of class entry->text, the control with id
 * entry->a at any depth, or when that is 0 the child of class entry->extra; its length, the
 * length WM_GETTEXT gave, its CRC and its pieces (up to entry->b characters, 1,600 at most):
 * WordPad's RichEdit holds more than KidRect's 64, and the Open box's File name edit is one of
 * several edits.
 */
static void shots_kid_text(const ShotsEntry *entry)
{
    HWND kid = entry->a != 0 ? shots_kid_id(shots_frontmost(entry->text), entry->a)
                             : probe_kid_of(entry->text, entry->extra);
    BYTE *page = probe_shared();
    DWORD most = entry->b > 0 && (DWORD) entry->b < SHOTS_RUN12_TEXT_MAX ? (DWORD) entry->b
                                                                         : SHOTS_RUN12_TEXT_MAX - 1;
    int answered = 0;
    DWORD length = 0;
    DWORD got = 0;

    if (kid != NULL && page != NULL) {
        length = shots_send(kid, WM_GETTEXTLENGTH, 0, 0, &answered);
        page[SHOTS_RUN12_TEXT] = '\0';
        got = shots_send(kid, WM_GETTEXT, most + 1, (LPARAM) (page + SHOTS_RUN12_TEXT), &answered);
        if (got > most) {
            got = most;
        }
    }
    probe_start("kidtext");
    probe_short_text("c", entry->extra);
    probe_u32("found", (DWORD) (kid != NULL));
    probe_u32("len", length);
    probe_u32("got", got);
    probe_hex("crc", page != NULL ? probe_crc32(0, page + SHOTS_RUN12_TEXT, got) : 0);
    probe_end();
    if (page != NULL) {
        shots_pieces("kt", page + SHOTS_RUN12_TEXT, got);
    }
}

/*
 * A shot with probe_shot2's lists for a mode outside the Explorer chain: entry->a names them
 * (PROBE_SHOT_TOPS and PROBE_SHOT_MENUS when 0), so a menu's items come with their states.
 */
static void shots_shot_with(const ShotsEntry *entry)
{
    DWORD flags = entry->a != 0 ? (DWORD) entry->a : (PROBE_SHOT_TOPS | PROBE_SHOT_MENUS);

    shots_park();
    probe_start("state");
    probe_str("f", entry->text);
    probe_str("what", entry->extra);
    probe_end();
    probe_shot2(entry->text, shots_shell_pid, shots_pid, flags);
}

/* A file's attributes set to entry->a: a read-only file restored from the bin comes back
 * without its bit. */
static void shots_attrib(const ShotsEntry *entry)
{
    BOOL set = SetFileAttributesA(entry->text, (DWORD) entry->a);

    probe_start("attrib");
    probe_short_text("f", shots_tail(entry->text, 24));
    probe_u32("ok", (DWORD) set);
    probe_hex("a", GetFileAttributesA(entry->text));
    probe_end();
}

/*
 * V1's controls of one class inside the frontmost window of a class (a box when NULL), at any
 * depth, in the order EnumChildWindows gives them: a property sheet keeps a page it has shown,
 * hidden, so each line says whether its control is visible.
 */
#define SHOTS_V1_KIDS 24

static HWND shots_v1_kids[SHOTS_V1_KIDS];
static DWORD shots_v1_kid_count;
static const char *shots_v1_kid_class;

static BOOL CALLBACK shots_v1_collect(HWND window, LPARAM lparam)
{
    char name[32];

    (void) lparam;
    name[0] = '\0';
    GetClassNameA(window, name, sizeof(name));
    if (lstrcmpiA(name, shots_v1_kid_class) == 0 && shots_v1_kid_count < SHOTS_V1_KIDS) {
        shots_v1_kids[shots_v1_kid_count++] = window;
    }
    return TRUE;
}

static void shots_v1_collect_in(const char *top_class, const char *kid_class)
{
    HWND top = shots_frontmost(top_class != NULL ? top_class : "#32770");

    shots_v1_kid_count = 0;
    shots_v1_kid_class = kid_class;
    if (top != NULL) {
        EnumChildWindows(top, shots_v1_collect, 0);
    }
}

/* A control's place: its index, id, visibility and screen rectangle. */
static void shots_v1_kid_line(const char *tag, const ShotsEntry *entry, DWORD index, HWND kid)
{
    RECT rect;

    probe_zero(&rect, sizeof(rect));
    GetWindowRect(kid, &rect);
    probe_start(tag);
    probe_short_text("f", entry->extra != NULL ? entry->extra : "");
    probe_u32("k", index);
    probe_u32("id", (DWORD) GetDlgCtrlID(kid) & 0xFFFFUL);
    probe_u32("vis", (DWORD) IsWindowVisible(kid));
    probe_u32("en", (DWORD) IsWindowEnabled(kid));
    probe_rect("r", &rect);
    probe_end();
}

/* An item's text through the shared page, which another process's control can write. */
static void shots_v1_item_line(const char *tag, DWORD index, DWORD item, HWND kid, UINT len_message,
                               UINT text_message)
{
    BYTE *page = probe_shared();
    char *text = page != NULL ? (char *) (page + SHOTS_RUN12_TEXT) : NULL;
    int answered = 0;
    DWORD length = shots_send(kid, len_message, item, 0, &answered);

    if (text == NULL) {
        return;
    }
    text[0] = '\0';
    if (answered && length < SHOTS_RUN12_TEXT_MAX) {
        shots_send(kid, text_message, item, (LPARAM) text, &answered);
        text[length] = '\0';
    }
    probe_start(tag);
    probe_u32("k", index);
    probe_u32("i", item);
    probe_u32("len", length);
    probe_short_text("tx", text);
    probe_short_text("tx2", lstrlenA(text) > 24 ? text + 24 : "");
    probe_end();
}

/* Every list box: its place, count, selection and top, then up to entry->b items (32 if 0). */
static void shots_lists(const ShotsEntry *entry)
{
    DWORD most = entry->b > 0 ? (DWORD) entry->b : 32;
    DWORD index;

    shots_v1_collect_in(entry->text, "ListBox");
    for (index = 0; index < shots_v1_kid_count; index++) {
        HWND list = shots_v1_kids[index];
        int answered = 0;
        DWORD count = shots_send(list, LB_GETCOUNT, 0, 0, &answered);
        DWORD item;

        shots_v1_kid_line("lbx", entry, index, list);
        probe_start("lbxn");
        probe_u32("k", index);
        probe_u32("n", answered ? count : 0);
        probe_s32("cur", (long) shots_send(list, LB_GETCURSEL, 0, 0, &answered));
        probe_s32("top", (long) shots_send(list, LB_GETTOPINDEX, 0, 0, &answered));
        probe_hex("st", (DWORD) GetWindowLongA(list, GWL_STYLE));
        probe_end();
        for (item = 0; item < count && item < most; item++) {
            shots_v1_item_line("lbxi", index, item, list, LB_GETTEXTLEN, LB_GETTEXT);
        }
    }
    probe_start("lbxs");
    probe_short_text("f", entry->extra != NULL ? entry->extra : "");
    probe_u32("n", shots_v1_kid_count);
    probe_end();
}

/* Every combo box: its place, count, selection, dropped state and style, then its items. */
static void shots_combos(const ShotsEntry *entry)
{
    DWORD most = entry->b > 0 ? (DWORD) entry->b : 32;
    DWORD index;

    shots_v1_collect_in(entry->text, "ComboBox");
    for (index = 0; index < shots_v1_kid_count; index++) {
        HWND combo = shots_v1_kids[index];
        int answered = 0;
        DWORD count = shots_send(combo, CB_GETCOUNT, 0, 0, &answered);
        DWORD item;

        shots_v1_kid_line("cbx", entry, index, combo);
        probe_start("cbxn");
        probe_u32("k", index);
        probe_u32("n", answered ? count : 0);
        probe_s32("cur", (long) shots_send(combo, CB_GETCURSEL, 0, 0, &answered));
        probe_u32("drop", shots_send(combo, CB_GETDROPPEDSTATE, 0, 0, &answered));
        probe_hex("st", (DWORD) GetWindowLongA(combo, GWL_STYLE));
        probe_end();
        for (item = 0; item < count && item < most; item++) {
            shots_v1_item_line("cbxi", index, item, combo, CB_GETLBTEXTLEN, CB_GETLBTEXT);
        }
    }
    probe_start("cbxs");
    probe_short_text("f", entry->extra != NULL ? entry->extra : "");
    probe_u32("n", shots_v1_kid_count);
    probe_end();
}

/* COMCTL32's trackbar and up-down messages, which the 1994 headers lack. */
#define SHOTS_TBM_GETPOS (WM_USER)
#define SHOTS_TBM_GETRANGEMIN (WM_USER + 1)
#define SHOTS_TBM_GETRANGEMAX (WM_USER + 2)
#define SHOTS_TBM_GETNUMTICS (WM_USER + 16)
#define SHOTS_TBM_GETPAGESIZE (WM_USER + 22)
#define SHOTS_TBM_GETLINESIZE (WM_USER + 24)
#define SHOTS_TBM_GETTHUMBRECT (WM_USER + 25)
#define SHOTS_TBM_GETCHANNELRECT (WM_USER + 26)
#define SHOTS_UDM_GETRANGE (WM_USER + 102)
#define SHOTS_UDM_GETPOS (WM_USER + 104)

/* Every trackbar (range, place, ticks, steps, thumb and channel) and every up-down. */
static void shots_tracks(const ShotsEntry *entry)
{
    BYTE *page = probe_shared();
    DWORD index;

    shots_v1_collect_in(entry->text, "msctls_trackbar32");
    for (index = 0; index < shots_v1_kid_count; index++) {
        HWND track = shots_v1_kids[index];
        int answered = 0;
        RECT thumb;
        RECT channel;

        probe_zero(&thumb, sizeof(thumb));
        probe_zero(&channel, sizeof(channel));
        shots_v1_kid_line("trk", entry, index, track);
        probe_start("trkn");
        probe_u32("k", index);
        probe_s32("min", (long) shots_send(track, SHOTS_TBM_GETRANGEMIN, 0, 0, &answered));
        probe_s32("max", (long) shots_send(track, SHOTS_TBM_GETRANGEMAX, 0, 0, &answered));
        probe_s32("pos", (long) shots_send(track, SHOTS_TBM_GETPOS, 0, 0, &answered));
        probe_s32("tics", (long) shots_send(track, SHOTS_TBM_GETNUMTICS, 0, 0, &answered));
        probe_s32("pg", (long) shots_send(track, SHOTS_TBM_GETPAGESIZE, 0, 0, &answered));
        probe_s32("ln", (long) shots_send(track, SHOTS_TBM_GETLINESIZE, 0, 0, &answered));
        probe_hex("st", (DWORD) GetWindowLongA(track, GWL_STYLE));
        probe_end();
        if (page != NULL) {
            probe_zero(page + SHOTS_FAT_RECT, 16);
            shots_send(track, SHOTS_TBM_GETTHUMBRECT, 0, (LPARAM) (page + SHOTS_FAT_RECT), &answered);
            shots_page_rect(page, &thumb);
            probe_zero(page + SHOTS_FAT_RECT, 16);
            shots_send(track, SHOTS_TBM_GETCHANNELRECT, 0, (LPARAM) (page + SHOTS_FAT_RECT),
                       &answered);
            shots_page_rect(page, &channel);
        }
        probe_start("trkr");
        probe_u32("k", index);
        probe_rect("th", &thumb);
        probe_rect("ch", &channel);
        probe_end();
    }
    probe_start("trks");
    probe_short_text("f", entry->extra != NULL ? entry->extra : "");
    probe_u32("n", shots_v1_kid_count);
    probe_end();
    shots_v1_collect_in(entry->text, "msctls_updown32");
    for (index = 0; index < shots_v1_kid_count; index++) {
        HWND updown = shots_v1_kids[index];
        int answered = 0;
        DWORD range;

        shots_v1_kid_line("udn", entry, index, updown);
        range = shots_send(updown, SHOTS_UDM_GETRANGE, 0, 0, &answered);
        probe_start("udnn");
        probe_u32("k", index);
        probe_s32("lo", (long) (short) HIWORD(range));
        probe_s32("hi", (long) (short) LOWORD(range));
        probe_hex("pos", shots_send(updown, SHOTS_UDM_GETPOS, 0, 0, &answered));
        probe_hex("st", (DWORD) GetWindowLongA(updown, GWL_STYLE));
        probe_end();
    }
    probe_start("udns");
    probe_u32("n", shots_v1_kid_count);
    probe_end();
}

/*
 * A property sheet's page entry->a picked with PSM_SETCURSEL, as its tab's click picks it: V1's
 * first boot found that the keys keybd_event sends never reached Display Properties (its pages
 * are DESKCP16.DLL's), where they reached Taskbar Properties in run 10.
 */
#define SHOTS_PSM_SETCURSEL (WM_USER + 101)

static void shots_sheet_page(const ShotsEntry *entry)
{
    HWND sheet = shots_frontmost(entry->text != NULL ? entry->text : "#32770");
    int answered = 0;
    DWORD result = 0;

    if (sheet != NULL) {
        result = shots_send(sheet, SHOTS_PSM_SETCURSEL, (WPARAM) entry->a, 0, &answered);
    }
    probe_start("page");
    probe_u32("i", (DWORD) entry->a);
    probe_u32("found", (DWORD) (sheet != NULL));
    probe_u32("ans", (DWORD) answered);
    probe_u32("r", result);
    probe_end();
}

/*
 * Item entry->b of the entry->a-th visible list box of the frontmost window of a class picked
 * as a click would pick it: selected, and its owner told with LBN_SELCHANGE, posted.
 */
static void shots_list_pick(const ShotsEntry *entry)
{
    HWND list = NULL;
    DWORD seen = 0;
    DWORD index;
    int answered = 0;
    long picked = -2;

    shots_v1_collect_in(entry->text, "ListBox");
    for (index = 0; index < shots_v1_kid_count && list == NULL; index++) {
        if (IsWindowVisible(shots_v1_kids[index])) {
            if (seen == (DWORD) entry->a) {
                list = shots_v1_kids[index];
            }
            seen++;
        }
    }
    if (list != NULL) {
        int id = GetDlgCtrlID(list);

        picked = (long) shots_send(list, LB_SETCURSEL, (WPARAM) entry->b, 0, &answered);
        PostMessageA(GetParent(list), WM_COMMAND, MAKEWPARAM(id, LBN_SELCHANGE), (LPARAM) list);
    }
    probe_start("pick");
    probe_u32("n", (DWORD) entry->a);
    probe_u32("item", (DWORD) entry->b);
    probe_u32("found", (DWORD) (list != NULL));
    probe_s32("r", picked);
    probe_end();
}

/* The entry->a-th visible combo box of the frontmost window of a class, dropped (entry->b 1)
 * or folded (0), as Alt+Down would. */
static void shots_drop_nth(const ShotsEntry *entry)
{
    HWND combo = NULL;
    DWORD seen = 0;
    DWORD index;
    int answered = 0;

    shots_v1_collect_in(entry->text, "ComboBox");
    for (index = 0; index < shots_v1_kid_count && combo == NULL; index++) {
        if (IsWindowVisible(shots_v1_kids[index])) {
            if (seen == (DWORD) entry->a) {
                combo = shots_v1_kids[index];
            }
            seen++;
        }
    }
    if (combo != NULL) {
        shots_send(combo, CB_SHOWDROPDOWN, (WPARAM) (entry->b != 0), 0, &answered);
    }
    probe_start("dropn");
    probe_u32("n", (DWORD) entry->a);
    probe_u32("found", (DWORD) (combo != NULL));
    probe_u32("ans", (DWORD) answered);
    probe_u32("drop", combo != NULL ? shots_send(combo, CB_GETDROPPEDSTATE, 0, 0, &answered) : 0);
    probe_end();
}

/* One of run 11's folder, Open box and bin steps; answers 1 when the script may go on. */
static int shots_folder_step(const ShotsEntry *entry)
{
    switch (entry->act) {
        case ShotsCopyB:
            return shots_copy_b();
        case ShotsWaitCount:
            return shots_wait_count(entry);
        case ShotsBars:
            shots_bars(entry);
            break;
        case ShotsExec:
            shots_exec(entry);
            break;
        case ShotsWins:
            shots_wins_lines(entry);
            break;
        case ShotsProcs:
            shots_procs(entry);
            break;
        case ShotsSysCmd:
            shots_sys_cmd(entry);
            break;
        case ShotsPlaceOf:
            shots_place_of(entry);
            break;
        case ShotsBy:
            shots_by(entry);
            break;
        case ShotsListSpot:
            shots_list_spot(entry);
            break;
        case ShotsFoldNamed:
            shots_fold_list_named(entry);
            break;
        case ShotsHeadAt:
            shots_head_at(entry);
            break;
        case ShotsToolAt:
            shots_tool_at(entry);
            break;
        case ShotsItems:
            shots_items(entry);
            break;
        case ShotsListSel:
            shots_list_sel(entry);
            break;
        case ShotsMenus:
            shots_menus(entry);
            break;
        case ShotsCloseMenus:
            shots_close_menus(entry);
            break;
        case ShotsKidRect:
            shots_kid_rect(entry);
            break;
        case ShotsCombo:
            shots_combo(entry);
            break;
        case ShotsComboPick:
            shots_combo_pick(entry);
            break;
        case ShotsAnswer:
            shots_answer(entry);
            break;
        case ShotsFoldPos:
            shots_fold_item_pos(entry);
            break;
        case ShotsTypeLap:
            shots_type_lap(entry);
            break;
        case ShotsFree:
            shots_free(entry);
            break;
        case ShotsMkdir:
            shots_mkdir(entry);
            break;
        case ShotsMkfile:
            shots_mkfile(entry);
            break;
        case ShotsRmtree:
            shots_rmtree(entry);
            break;
        case ShotsDir:
            shots_dir(entry);
            break;
        case ShotsRecycle:
            shots_send_to_bin(entry);
            break;
        case ShotsFileBytes:
            shots_file_bytes(entry);
            break;
        default:
            shots_dump_key(entry);
            break;
    }
    return 1;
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
        case ShotsPrune2:
            shots_prune2();
            return 1;
        case ShotsDeskFiles:
            shots_desk_files(entry);
            return 1;
        case ShotsListNamed:
            shots_list_named(entry);
            return 1;
        case ShotsItemPos:
            shots_item_pos(entry);
            return 1;
        case ShotsItemMove:
            shots_item_move(entry);
            return 1;
        case ShotsRecentList:
            shots_recent_list(entry);
            return 1;
        case ShotsWide:
            shots_wide(entry);
            return 1;
        case ShotsBarState:
            shots_bar_line(entry->extra != NULL ? entry->extra : "-");
            return 1;
        case ShotsBarWatch:
            shots_bar_watch(entry);
            return 1;
        case ShotsOption:
            shots_option(entry);
            return 1;
        case ShotsOptionsBack:
            shots_options_back();
            return 1;
        case ShotsKidNamed:
            shots_kid_named(entry);
            return 1;
        case ShotsBoxText:
            shots_box_text(entry);
            return 1;
        case ShotsTypeName:
            shots_type_name(entry);
            return 1;
        case ShotsRunWait:
            shots_run_wait(entry);
            return 1;
        case ShotsWriteFile:
            shots_write_file(entry);
            return 1;
        case ShotsDeleteFile:
            shots_delete_file(entry);
            return 1;
        case ShotsFileDump:
            shots_file_dump(entry);
            return 1;
        case ShotsKeyShow:
            shots_key_show(entry);
            return 1;
        case ShotsOddValue:
            shots_odd_value();
            return 1;
        case ShotsRecentKeep:
            shots_recent_keep(entry);
            return 1;
        case ShotsClip:
            shots_clip(entry);
            return 1;
        case ShotsCopyB:
        case ShotsBars:
        case ShotsWaitCount:
        case ShotsExec:
        case ShotsWins:
        case ShotsProcs:
        case ShotsSysCmd:
        case ShotsPlaceOf:
        case ShotsBy:
        case ShotsListSpot:
        case ShotsFoldNamed:
        case ShotsHeadAt:
        case ShotsToolAt:
        case ShotsItems:
        case ShotsListSel:
        case ShotsMenus:
        case ShotsCloseMenus:
        case ShotsKidRect:
        case ShotsCombo:
        case ShotsComboPick:
        case ShotsAnswer:
        case ShotsFoldPos:
        case ShotsTypeLap:
        case ShotsFree:
        case ShotsMkdir:
        case ShotsMkfile:
        case ShotsRmtree:
        case ShotsDir:
        case ShotsRecycle:
        case ShotsFileBytes:
        case ShotsDumpKey:
            return shots_folder_step(entry);
        case ShotsTreeSave:
            shots_tree_save(entry);
            return 1;
        case ShotsTreeRestore:
            shots_tree_restore(entry);
            return 1;
        case ShotsFileCrc:
            shots_file_crc(entry);
            return 1;
        case ShotsFileText:
            shots_file_text(entry);
            return 1;
        case ShotsListText:
            shots_list_text(entry);
            return 1;
        case ShotsKidText:
            shots_kid_text(entry);
            return 1;
        case ShotsShotWith:
            shots_shot_with(entry);
            return 1;
        case ShotsPrinters:
            shots_printer_state();
            return 1;
        case ShotsAttrib:
            shots_attrib(entry);
            return 1;
        case ShotsLists:
            shots_lists(entry);
            return 1;
        case ShotsCombos:
            shots_combos(entry);
            return 1;
        case ShotsTracks:
            shots_tracks(entry);
            return 1;
        case ShotsDropNth:
            shots_drop_nth(entry);
            return 1;
        case ShotsListPick:
            shots_list_pick(entry);
            return 1;
        case ShotsSheetPage:
            shots_sheet_page(entry);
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

    if (shots_in_call) {
        return;
    }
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
    /* probe_has_argument matches a prefix, so /notepad2 is asked before /notepad, and run 11's
     * modes before all the older ones (/prune2, /desktop4, /startdocs2, /taskmenu2 and
     * /taskprops2 hold an older mode's word). Run 12's WordPad words hold no other mode's word,
     * and no other mode's word holds one of theirs. V1's /display2 holds /display, so it is asked
     * first; no older word holds /display or /cpanel. */
    if (probe_has_argument("/display2")) {
        id = "SHOTSDP2";
        shots_script = shots_display2;
    } else if (probe_has_argument("/display")) {
        id = "SHOTSDP";
        shots_script = shots_display;
    } else if (probe_has_argument("/cpanel")) {
        id = "SHOTSCP";
        shots_script = shots_cpanel;
    } else if (probe_has_argument("/wpmenus")) {
        id = "SHOTSWP";
        shots_script = shots_wp_menus;
    } else if (probe_has_argument("/wpboxes")) {
        id = "SHOTSWP2";
        shots_script = shots_wp_boxes;
    } else if (probe_has_argument("/wppreview")) {
        id = "SHOTSWP3";
        shots_script = shots_wp_preview;
    } else if (probe_has_argument("/wpobjects")) {
        id = "SHOTSWP4";
        shots_script = shots_wp_objects;
    } else if (probe_has_argument("/wprtf")) {
        id = "SHOTSWP5";
        shots_script = shots_wp_rtf;
    } else if (probe_has_argument("/wptext")) {
        id = "SHOTSWP6";
        shots_script = shots_wp_text;
    } else if (probe_has_argument("/prune2")) {
        id = "SHOTSP2";
        shots_script = shots_prune2_script;
    } else if (probe_has_argument("/regconnect")) {
        id = "SHOTSR7";
        shots_script = shots_reg_connect;
    } else if (probe_has_argument("/regexport")) {
        id = "SHOTSR8";
        shots_script = shots_reg_export;
    } else if (probe_has_argument("/regimport")) {
        id = "SHOTSR9";
        shots_script = shots_reg_import;
    } else if (probe_has_argument("/regvalues")) {
        id = "SHOTSR10";
        shots_script = shots_reg_values;
    } else if (probe_has_argument("/regbinary")) {
        id = "SHOTSR13";
        shots_script = shots_reg_binary;
    } else if (probe_has_argument("/regnames")) {
        id = "SHOTSR14";
        shots_script = shots_reg_names;
    } else if (probe_has_argument("/regfind")) {
        id = "SHOTSR11";
        shots_script = shots_reg_find;
    } else if (probe_has_argument("/regdword")) {
        id = "SHOTSR15";
        shots_script = shots_reg_decimal;
    } else if (probe_has_argument("/paintmenus")) {
        id = "SHOTSPA";
        shots_script = shots_paint_menus;
    } else if (probe_has_argument("/paintimage")) {
        id = "SHOTSPA2";
        shots_script = shots_paint_image;
    } else if (probe_has_argument("/paintzoom")) {
        id = "SHOTSPA3";
        shots_script = shots_paint_zoom;
    } else if (probe_has_argument("/painttools")) {
        id = "SHOTSPA4";
        shots_script = shots_paint_tools;
    } else if (probe_has_argument("/painttext")) {
        id = "SHOTSPA5";
        shots_script = shots_paint_text;
    } else if (probe_has_argument("/paintformats")) {
        id = "SHOTSPA6";
        shots_script = shots_paint_formats;
    } else if (probe_has_argument("/paintundo")) {
        id = "SHOTSPA7";
        shots_script = shots_paint_undo;
    } else if (probe_has_argument("/dkline1")) {
        id = "SHOTSDK";
        shots_explorer = 1;
        shots_script = shots_dk_line1;
    } else if (probe_has_argument("/dkline2")) {
        id = "SHOTSDK2";
        shots_explorer = 1;
        shots_script = shots_dk_line2;
    } else if (probe_has_argument("/desktop4")) {
        id = "SHOTSD4";
        shots_explorer = 1;
        shots_script = shots_desktop4;
    } else if (probe_has_argument("/desktop5")) {
        id = "SHOTSD5";
        shots_explorer = 1;
        shots_script = shots_desktop5;
    } else if (probe_has_argument("/startdocs2")) {
        id = "SHOTSS5";
        shots_explorer = 1;
        shots_script = shots_start_docs2;
    } else if (probe_has_argument("/startwide")) {
        id = "SHOTSS6";
        shots_explorer = 1;
        shots_script = shots_start_wide;
    } else if (probe_has_argument("/regbrowse")) {
        id = "SHOTSR12";
        shots_explorer = 1;
        shots_script = shots_reg_browse;
    } else if (probe_has_argument("/taskmenu2")) {
        id = "SHOTSA7";
        shots_explorer = 1;
        shots_script = shots_task_menu2;
    } else if (probe_has_argument("/taskprops2")) {
        id = "SHOTSA8";
        shots_explorer = 1;
        shots_script = shots_task_props2;
    } else if (probe_has_argument("/smallicons")) {
        id = "SHOTSA10";
        shots_explorer = 1;
        shots_script = shots_small_icons;
    } else if (probe_has_argument("/autohide")) {
        id = "SHOTSA9";
        shots_explorer = 1;
        shots_script = shots_auto_hide;
    } else if (probe_has_argument("/notepad2")) {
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
        /* Run 11's folder, Open box and bin modes: each name holding another is asked first. */
        if (probe_has_argument("/firstopen")) {
            id = "SHOTSV4";
            shots_script = shots_first_open;
        } else if (probe_has_argument("/views4")) {
            id = "SHOTSW13";
            shots_script = shots_views4;
        } else if (probe_has_argument("/views3")) {
            id = "SHOTSW4";
            shots_script = shots_views3;
        } else if (probe_has_argument("/toolbar")) {
            id = "SHOTSW5";
            shots_script = shots_toolbar;
        } else if (probe_has_argument("/tbtips")) {
            id = "SHOTSW14";
            shots_script = shots_toolbar_tips;
        } else if (probe_has_argument("/sizes")) {
            id = "SHOTSW6";
            shots_script = shots_sizes;
        } else if (probe_has_argument("/rename3")) {
            id = "SHOTSW16";
            shots_script = shots_rename3;
        } else if (probe_has_argument("/rename2")) {
            id = "SHOTSW15";
            shots_script = shots_rename2;
        } else if (probe_has_argument("/rename")) {
            id = "SHOTSW7";
            shots_script = shots_rename;
        } else if (probe_has_argument("/typeahead")) {
            id = "SHOTSW8";
            shots_script = shots_typeahead;
        } else if (probe_has_argument("/arrange2")) {
            id = "SHOTSW17";
            shots_script = shots_arrange2;
        } else if (probe_has_argument("/arrange")) {
            id = "SHOTSW9";
            shots_script = shots_arrange;
        } else if (probe_has_argument("/rubber")) {
            id = "SHOTSW10";
            shots_script = shots_rubber;
        } else if (probe_has_argument("/selmenus2")) {
            id = "SHOTSW18";
            shots_script = shots_sel_menus2;
        } else if (probe_has_argument("/selmenus")) {
            id = "SHOTSW11";
            shots_script = shots_sel_menus;
        } else if (probe_has_argument("/binmenus")) {
            id = "SHOTSW12";
            shots_script = shots_bin_menus;
        } else if (probe_has_argument("/windows3")) {
            id = "SHOTSW20";
            shots_script = shots_windows3;
        } else if (probe_has_argument("/windows2")) {
            id = "SHOTSW19";
            shots_script = shots_windows2;
        } else if (probe_has_argument("/windows")) {
            id = "SHOTSV5";
            shots_script = shots_windows;
        } else if (probe_has_argument("/open4")) {
            id = "SHOTSE6";
            shots_script = shots_open_box4;
        } else if (probe_has_argument("/open5")) {
            id = "SHOTSE7";
            shots_script = shots_open_box5;
        } else if (probe_has_argument("/open6")) {
            id = "SHOTSW21";
            shots_script = shots_open_box6;
        } else if (probe_has_argument("/streams")) {
            id = "SHOTSV6";
            shots_script = shots_streams;
        } else if (probe_has_argument("/restore")) {
            id = "SHOTSB4";
            shots_script = shots_restore;
        } else if (probe_has_argument("/bin2")) {
            id = "SHOTSB5";
            shots_script = shots_bin2;
        } else if (probe_has_argument("/bin3")) {
            id = "SHOTSW22";
            shots_script = shots_bin3;
        } else if (probe_has_argument("/fdbars")) {
            id = "SHOTSFD";
            shots_script = shots_fd_bars;
        } else if (probe_has_argument("/fdflow")) {
            id = "SHOTSFD2";
            shots_script = shots_fd_flow;
        } else if (probe_has_argument("/fdminmax")) {
            id = "SHOTSFD3";
            shots_script = shots_fd_min_max;
        } else if (probe_has_argument("/fdids")) {
            id = "SHOTSFD4";
            shots_script = shots_fd_ids;
        } else if (probe_has_argument("/fdbin")) {
            id = "SHOTSFD5";
            shots_script = shots_fd_bin;
        } else if (probe_has_argument("/fdheads")) {
            id = "SHOTSFD6";
            shots_script = shots_fd_heads;
        } else if (probe_has_argument("/fdcentre")) {
            id = "SHOTSFD7";
            shots_script = shots_fd_centre;
        } else if (probe_has_argument("/paintbitmap")) {
            id = "SHOTSPA8";
            shots_script = shots_paint_bitmap;
        } else if (probe_has_argument("/startctx")) {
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
