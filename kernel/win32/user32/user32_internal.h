/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _USER32_INTERNAL_H_
#define _USER32_INTERNAL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "cursor.h"
#include "draw.h"
#include "gui_class.h"
#include "gui_dc.h"
#include "gui_defer.h"
#include "gui_gateway.h"
#include "gui_gdi.h"
#include "gui_hook.h"
#include "gui_icon.h"
#include "gui_input.h"
#include "gui_keyboard.h"
#include "gui_menu.h"
#include "gui_next_active.h"
#include "gui_paint.h"
#include "gui_prop.h"
#include "gui_queue.h"
#include "gui_resource.h"
#include "gui_rgn.h"
#include "gui_shell_hook.h"
#include "gui_switch.h"
#include "gui_tree.h"
#include "gui_window.h"
#include "icon.h"
#include "phys.h"
#include "process_pool.h"
#include "resource.h"
#include "surface.h"

/*
 * What USER32's bodies share: the one desktop's windows and classes, and how
 * a message is sent to a window.
 */
/* The switching keys' state, between the presses that drive them (ADR-218). */
typedef struct User32Switch
{
    /* Alt+Tab's box is up, listing these windows, one of them chosen. */
    bool open;
    uint32_t count;
    uint32_t chosen;
    uint32_t windows[GUI_SWITCH_CELLS];
    /* Alt switched: its release comes as WM_KEYUP, and Tab's and Esc's not at all. */
    bool alt_used;
    /* Ctrl+Esc's Esc comes up as WM_SYSKEYUP. */
    bool escape_up_system;
    /* A Windows key is down, and nothing has come from another key since. */
    bool windows_key_alone;
    /* Activated by the thread that delivered Alt's release, as it next looks. */
    uint32_t activate;
    uint32_t activate_tid;
} User32Switch;

typedef struct User32Desktop
{
    GuiClassTable classes;
    GuiWindows windows;
    GuiDcs dcs;
    /* The pens and brushes programs created; the stock ones need no slot. */
    GuiGdiObjects gdi;
    /* Accelerator tables loaded from resources, and menus. */
    GuiResources resources;
    GuiMenus menus;
    /* Programs' icons and cursors; their pictures are icon.c's. */
    GuiIcons icons;
    /* What programs hang on windows with SetPropA. */
    GuiProps props;
    /* Placements gathered by DeferWindowPos for EndDeferWindowPos. */
    GuiDefers defers;
    /* The programs' hooks, the message filters. */
    GuiHooks hooks;
    /* The foreground window and the one with the keyboard focus, or 0. */
    uint32_t active;
    uint32_t focus;
    /*
     * What had the focus as a thread behind the foreground window took it
     * with SetFocus: the foreground window's, which has it again when that
     * thread is done with it (ADR-666); or 0.
     */
    uint32_t focus_lent;
    /*
     * The window that was active before the active one, given the
     * foreground back when the active one goes (ADR-215), or 0.
     */
    uint32_t previous_active;
    /* The window every pointer message goes to while it holds it, or 0. */
    uint32_t capture;
    /* The system-modal window (ADR-294): no pointer record lands outside it; or 0. */
    uint32_t system_modal;
    GuiPointer pointer;
    /* SPI_SETWHEELSCROLLLINES's: the lines a notch of the wheel scrolls, 0xFFFFFFFF for a page. */
    uint32_t wheel_lines;
    /* What is short of a notch, for the system's own controls. */
    int32_t wheel_left;
    /* Where ClipCursor keeps the pointer, when it does. */
    RECT cursor_clip;
    bool cursor_clipped;
    /*
     * The window the last pointer message went to. When it goes, the pointer
     * moves again over whatever is under it (Q48CCA, track_vert).
     */
    uint32_t pointer_window;
    /* The last press, which the next may make a double click. */
    GuiDoubleClick double_click;
    /* Input waiting for the thread whose window it turns out to be for. */
    GuiInputQueue input;
    /* The keyboard as the devices report it, which each key's message is decided from. */
    GuiKeyboard keyboard;
    /*
     * The keyboard as the programs have seen it: advanced past each key
     * message as it is retrieved, which is what GetKeyState reads and what
     * TranslateMessage makes a character from (Q13KEYS).
     */
    uint8_t key_state[GUI_KEY_COUNT];
    /* Digits typed on the keypad with Alt held, as TranslateMessage has seen them (0: none). */
    uint32_t alt_digits;
    uint32_t alt_number;
    bool alt_leading_zero;
    /* Drawn once the pointer has first been heard from (ADR-084). */
    GfxCursor cursor;
    /*
     * What a maximized window fills and SPI_GETWORKAREA answers: the screen
     * until a shell keeps its taskbar out of it with SPI_SETWORKAREA
     * (ADR-185).
     */
    RECT work_area;
    /*
     * Where minimized windows go, as SPI_SETMINIMIZEDMETRICS's iArrange says:
     * ARW_BOTTOMLEFT (0) from the start, as Program Manager leaves it
     * (Q31DLGX); a taskbar shell asks for ARW_HIDE (ADR-188).
     */
    uint32_t minimized_arrange;
    /*
     * Where an ending process's windows were, uncovered once they are all
     * gone; kept here, off the kernel stack, as a release calls no program.
     */
    RECT released[GUI_WINDOW_CAPACITY];
    /* The windows RegisterShellHook gave a role (ADR-216). */
    GuiShellHooks shell_hooks;
    User32Switch switching;
    /*
     * LockWindowUpdate's window, or the desktop's handle, and the thread that
     * locked it; 0 for none. What drawing touched of it while it was locked,
     * a region in screen coordinates, is owed to it again at the unlock.
     */
    uint32_t lock_hwnd;
    uint32_t lock_tid;
    uint32_t lock_pid;
    uint32_t lock_spots;
} User32Desktop;

/* A window minimized in the foreground hands it on (ADR-188). */
void user32_minimized_gives_way(const GuiCall *call, uint32_t hwnd);

/* SPI_SETMINIMIZEDMETRICS's iArrange: minimized windows taken off the screen. */
#define USER32_ARW_HIDE 0x0008U

/*
 * WM_NCPAINT's wParam when only part of the frame needs drawing is a region
 * handle, which Windows 95 passes there instead of 1 (Q09EXPOS, rgn=set).
 * user32_frame_region makes a real one for the frame area owed. This value
 * marks "part of the frame" in placement until then, and stands in for the
 * region when none can be made. DefWindowProcA draws the frame through the
 * visible region whatever the handle is (FOREVER95_CHOICE).
 */
#define USER32_NCPAINT_PART_REGION 0x05A2U

/**
 * @brief The desktop, set up the first time it is asked for
 */
User32Desktop *user32_desktop(void);

/**
 * @brief Hand a message to the message filters, as CallMsgFilterA does
 *
 * The system's filters first, then the calling thread's, each chain at its
 * head; with none installed nothing is called.
 *
 * @param message_address The MSG, in the program's memory
 * @return Whether a filter took it: answered other than 0
 */
bool user32_call_msg_filter(const GuiCall *call, uint32_t message_address, uint32_t code);

/*
 * The codes the window system's own loops hand the filters: MSGF_DIALOGBOX,
 * MSGF_MESSAGEBOX, MSGF_MENU, MSGF_MOVE, MSGF_SIZE and MSGF_SCROLLBAR.
 */
#define USER32_MSGF_DIALOGBOX 0U
#define USER32_MSGF_MESSAGEBOX 1U
#define USER32_MSGF_MENU 2U
#define USER32_MSGF_MOVE 3U
#define USER32_MSGF_SIZE 4U
#define USER32_MSGF_SCROLLBAR 5U

/**
 * @brief Hand a message one of the window system's own loops took to the
 *        filters, the MSG placed on the program's stack for each
 *
 * With no filter installed nothing is called (PROVISIONAL: which messages
 * Windows 95's loops hand its filters is not measured).
 *
 * @return Whether a filter took it: the loop then forgets it
 */
bool user32_filter_message(const GuiCall *call, const MSG *message, uint32_t code);

/**
 * @brief user32_filter_message for the message an input record makes, which a
 *        loop took for @p hwnd; the thread's WH_GETMESSAGE hooks hear of it first
 */
bool user32_filter_record(const GuiCall *call, const GuiInputRecord *record, uint32_t hwnd,
                          uint32_t code);

/**
 * @brief Show a message the thread is about to be given to its WH_GETMESSAGE
 *        hooks, which may change it
 *
 * @param removed Whether it was taken off the queue, or only looked at
 */
void user32_hook_message(const GuiCall *call, MSG *message, bool removed);

/* The codes a WH_CBT hook hears (ADR-248). */
#define USER32_HCBT_MOVESIZE 0U
#define USER32_HCBT_MINMAX 1U
#define USER32_HCBT_CREATEWND 3U
#define USER32_HCBT_DESTROYWND 4U
#define USER32_HCBT_ACTIVATE 5U
#define USER32_HCBT_SYSCOMMAND 8U
#define USER32_HCBT_SETFOCUS 9U

/**
 * @brief Ask the calling thread's WH_CBT chain about what the window system
 *        is about to do, a structure placed on the program's stack for the
 *        call as lParam when there is one
 *
 * With no hook on the thread's chain nothing is called and the answer is 0.
 *
 * @param payload What lParam points at, or NULL to hand @p lparam as it is
 * @return The hook's answer: other than 0 refuses what was about to be done
 */
uint32_t user32_cbt(const GuiCall *call, uint32_t code, uint32_t wparam, uint32_t lparam,
                    const void *payload, uint32_t payload_size);

/**
 * @brief Tell the windows a window owns, itself or through another of them,
 *        that it closes or opens, as minimizing and restoring it do and
 *        ShowOwnedPopups does: WM_SHOWWINDOW with SW_PARENTCLOSING to the
 *        visible ones, or SW_PARENTOPENING to the ones hidden so, from the top
 *        down, another thread's at its next look at its messages
 */
void user32_tell_owned_popups(const GuiCall *call, uint32_t hwnd, bool opening);

/** @brief The MSG an input record makes for a loop's window, the pointer's in screen terms */
void user32_message_of_record(const GuiInputRecord *record, uint32_t hwnd, MSG *message_out);

/**
 * @brief The surface windows are drawn on, or NULL when there is none
 */
GfxSurface *user32_surface(void);

/**
 * @brief Draw a window's frame and caption, asking it for its title first
 *
 * The window system does this itself, as DefWindowProcA's WM_NCPAINT and
 * WM_NCACTIVATE do; a program that answers those itself draws its own.
 */
void user32_paint_nonclient(const GuiCall *call, uint32_t hwnd, bool caption_only);

/**
 * @brief The title a window answers WM_GETTEXT with, empty when it answers none
 *
 * @param count The size it is told, at most 256
 * @param title Room for @p size bytes, the NUL included
 */
void user32_ask_title(const GuiCall *call, uint32_t hwnd, uint32_t count, char *title,
                      uint32_t size);

/**
 * @brief Send WM_ERASEBKGND with a DC clipped to what needs erasing
 *
 * The window owes no erase from before the message on, but for one that it
 * comes to owe meanwhile, or when it says that it did not erase.
 *
 * @return Whether the window said it erased: WM_ERASEBKGND's answer
 */
bool user32_erase(const GuiCall *call, uint32_t hwnd);

/**
 * @brief Send WM_ERASEBKGND for @p area of the client, whatever the window
 * owes, which stays as it is
 */
void user32_erase_area(const GuiCall *call, uint32_t hwnd, RECT area);

/**
 * @brief What BeginPaint does: validate the update region, erase it if asked,
 * take a DC clipped to it, and describe it
 *
 * Another thread than the window's own may paint it, and is given the DC
 * alone: nothing is sent, so its background is the caller's to erase.
 *
 * @return The DC, or 0 when there is no such window or no DC
 */
uint32_t user32_begin_paint(const GuiCall *call, uint32_t hwnd, PAINTSTRUCT *paint);

/**
 * @brief What EndPaint does: give the paint DC back
 */
void user32_end_paint(const GuiCall *call, uint32_t hdc);

/*
 * A DC over the whole of a window's client, for drawing outside a paint, as
 * a control redraws itself at once; user32_end_paint gives it back.
 */
uint32_t user32_window_dc(const GuiCall *call, uint32_t hwnd);
/* A rectangle of a window's client in the units of the DC it has for life, if it has one. */
RECT user32_own_dc_units(const GuiWindow *window, RECT rect);

/*
 * The same for a control's own drawing, which goes to the screen past the DC:
 * what a pop-up over it keeps of its client is stale from now on (ADR-107).
 */
uint32_t user32_control_dc(const GuiCall *call, uint32_t hwnd);

/* A new DC of the whole screen, as GetDC(NULL) makes one; 0 when there is no screen. */
uint32_t user32_screen_dc(const GuiCall *call);

/**
 * @brief Repaint what a window leaves showing where it was
 *
 * The window must already be hidden or gone. The desktop is painted where no
 * window is; every window that shows there is invalidated, and told: a
 * window of the calling thread now, any other when it next paints.
 *
 * @param call The operation that uncovered the area, or NULL when no thread
 *             did, as when a process's windows go with it
 * @param area The window's rectangle, in screen coordinates
 * @param except A window that is not told, having just been repainted
 *               whole because it moved; 0 for none
 */
/*
 * An area of the screen a window no longer covers, because it was hidden,
 * destroyed or moved: every window below it that shows there repaints it.
 * @p gone is the window that went, or 0 when it is gone already.
 */
void user32_uncover(const GuiCall *call, RECT area, uint32_t gone);

/*
 * The windows of the caller's own whose frame and background are drawn now,
 * once what changed has all been made: a placement of several windows
 * repairs each of them once (Q31DLGX, defer_three).
 */
#define USER32_REPAIRS 32U

typedef struct User32Repairs
{
    uint32_t hwnds[USER32_REPAIRS];
    uint32_t count;
    /*
     * The area uncovered as a region, when it was no rectangle: what the
     * windows' frames are told of, freed once they are, or with the call; 0
     * otherwise.
     */
    uint32_t exact;
} User32Repairs;

/**
 * @brief As user32_uncover, the caller's windows to repair added to @p repairs and not repaired
 */
void user32_uncover_into(const GuiCall *call, RECT area, uint32_t gone, User32Repairs *repairs);

/*
 * As user32_uncover and user32_uncover_into, for the shape of an area: exactly
 * the region's rectangles are owed. The region is theirs from then on.
 */
void user32_uncover_region(const GuiCall *call, uint32_t region, uint32_t gone);
void user32_uncover_region_into(const GuiCall *call, uint32_t region, uint32_t gone,
                                User32Repairs *repairs);

/* The same for what shows of other windows since top-level ones went elsewhere in the order. */
void user32_uncover_ordered_into(const GuiCall *call, uint32_t region, User32Repairs *repairs);

/*
 * What a window that went leaves of the part @p owed of it: all of that, or
 * what its shape held there. Nothing for an empty part.
 */
void user32_uncover_window(const GuiCall *call, const GuiWindow *window, RECT owed);
void user32_uncover_window_into(const GuiCall *call, const GuiWindow *window, RECT owed,
                                User32Repairs *repairs);

/* As user32_uncover_into(), for a window that went under every other as it moved. */
void user32_uncover_lowered_into(const GuiCall *call, RECT area, uint32_t gone,
                                 User32Repairs *repairs);

void user32_repairs_add(User32Repairs *repairs, uint32_t hwnd);

/**
 * @brief Each window's frame and background drawn, in the order they were added
 */
void user32_repairs_run(const GuiCall *call, User32Repairs *repairs);

/* Whether a window owes a paint of all of itself, whatever it has been told since. */
bool user32_owes_whole(const GuiWindow *window);

/**
 * @brief Hand an area of the screen to the windows it holds, from the top
 *        down, and draw the calling thread's now
 */
void user32_share_screen(const GuiCall *call, RECT area);

/**
 * @brief What other windows cover of those a raise takes up with @p window
 *
 * They are the window at the end of its owners and all those owned, but
 * itself. Asked before the raise, and handed out by user32_group_owe()
 * after it.
 *
 * @return A region of the pool, or 0 when nothing lies over them
 */
uint32_t user32_group_covered(const GuiWindow *window);

/**
 * @brief The windows that went up with @p window owe what they show again, frame and background
 *
 * The caller's own are added to @p repairs, another thread's are left to it.
 *
 * @param covered What user32_group_covered() answered, given back here
 */
void user32_group_owe(const GuiCall *call, const GuiWindow *window, uint32_t covered,
                      User32Repairs *repairs);

/**
 * @brief What a placement touched in a window that clips its children, handed to them and to it
 *
 * @param area The touched area, a region of the pool in screen coordinates; the
 *             children's shares are taken out of it
 */
void user32_share_out(const GuiCall *call, GuiWindow *window, uint32_t area);

/* A window owes all of itself, frame and background, and those inside it with it. */
void user32_owe_whole(const GuiCall *call, GuiWindow *window);

/**
 * @brief Draw now the frames and backgrounds that a window owes, and its children's if it clips
 *        them
 */
void user32_paint_now(const GuiCall *call, uint32_t hwnd);

/* The same for the children alone. */
void user32_repair_children(const GuiCall *call, uint32_t hwnd);

/*
 * Add what an area of the screen covers of a window's client to its update
 * region, and with @p children the same for every visible child it reaches,
 * and theirs, whose whole frame is then owed too.
 */
void user32_invalidate(GuiWindow *window, RECT area, bool erase, bool children);

/**
 * @brief InvalidateRect's invalidation, of the client alone
 *
 * Even a window with no frame owes no WM_NCPAINT for it, where RedrawWindow's
 * of the same area does (Q32SBAR, brush_def; Q30DRAW, setredraw_on).
 */
void user32_invalidate_client(GuiWindow *window, RECT area, bool erase, bool children);

/*
 * Take what an area of the screen covers of a window's client out of its
 * update region, and with @p children out of every visible child's it
 * reaches.
 */
void user32_validate(GuiWindow *window, RECT area, bool children);

/* SetWindowPos's work, for a caller already in the gateway: EndDeferWindowPos's too. */
BOOL user32_set_window_pos(const GuiCall *call, DWORD hWnd, DWORD hWndInsertAfter, LONG X, LONG Y,
                           LONG cx, LONG cy, DWORD uFlags);

/** @brief EndDeferWindowPos's entries placed together */
void user32_place_deferred(const GuiCall *call, const GuiDeferEntry *entries, uint32_t count);

/* A window and everything in it moved on the screen by dx, dy, with nothing told or drawn. */
void user32_carry_window(GuiWindow *window, int32_t dx, int32_t dy);

/**
 * @brief Paint the desktop's colour over what of an area no window covers
 */
void user32_paint_desktop(RECT area);

/**
 * @brief The window system after the desktop went to a surface of another size (ADR-405)
 *
 * The screen, the work area and the pointer follow it; every top-level window
 * is placed again by its own thread, the caller's before this returns; the
 * screen is drawn again and every top-level window told WM_DISPLAYCHANGE.
 * Inside a drawing bracket the caller opened over the old screen.
 *
 * @param old_screen The screen before the change
 * @param windows_follow Whether the windows are placed again, as they are but
 *        for a change with CDS_FULLSCREEN
 */
void user32_screen_changed(const GuiCall *call, RECT old_screen, bool windows_follow);

/**
 * @brief Tell every top-level window that the system colours changed, then draw everything again
 */
void user32_colors_changed(const GuiCall *call);

/**
 * @brief Leave a placement for a window's own thread, which is woken to make it
 *
 * It makes it at its next look at its messages, before anything is told or
 * taken from its queue (ADR-728). A later placement takes an earlier one's
 * place.
 */
void user32_hand_placement(GuiWindow *window, const GuiHanded *handed);

/**
 * @brief Leave a command of ShowWindow's for a window's own thread to follow, as above
 *
 * It is followed before a placement that waits as well.
 */
void user32_hand_command(GuiWindow *window, uint32_t command);

/**
 * @brief Do what was handed to the caller's windows, some of them at a time
 *
 * @return false when nothing waited
 */
bool user32_do_handed(const GuiCall *call);

/**
 * @brief SPI_SETDESKPATTERN's work, outside the gateway: it may read or write WIN.INI (ADR-406)
 */
bool user32_set_pattern(const char *string_pointer, uint32_t flags);

/**
 * @brief Take the wallpaper's picture again for a screen of another size (ADR-405)
 *
 * Outside the gateway: it may read the picture's file.
 */
void user32_wallpaper_resize(uint32_t width, uint32_t height);

/**
 * @brief Move the pointer to a point of the screen, as SetCursorPos does
 */
void user32_set_pointer(int32_t x, int32_t y);

/**
 * @brief Every visible window an area of the screen reaches invalidated, frames and all
 *
 * RedrawWindow's on the desktop with RDW_ALLCHILDREN: nothing is painted
 * now, each window from its own WM_PAINT.
 */
void user32_redraw_every_window(RECT area, bool erase);

/**
 * @brief What of a window can be drawn on now, within a limit
 *
 * Its rectangle less every visible window above it, as the stacking order
 * stands at the moment of the call (ADR-076).
 *
 * @param limit In screen coordinates
 */
void user32_visible(const GuiWindow *window, RECT limit, GuiRegion *region_out);

/* The same, with the window's children counted in whatever its WS_CLIPCHILDREN says. */
void user32_visible_whole(const GuiWindow *window, RECT limit, GuiRegion *region_out);

/**
 * @brief The caller's window, or NULL
 *
 * NULL for an HWND that names nothing now, which after a call into the
 * program is always a possibility.
 */
GuiWindow *user32_window(uint32_t hwnd);

/**
 * @brief Whether a style makes a window a child: WS_CHILD without WS_POPUP
 *
 * A window given both is a popup, as Windows 95's CreateWindowExA has it: it
 * needs no parent, and one it is given is its owner.
 */
static inline bool user32_child_style(uint32_t style)
{
    return (style & (WS_CHILD | WS_POPUP)) == WS_CHILD;
}

/** @brief How WM_SIZE says that a window of a style is: minimized, maximized or neither */
static inline uint32_t user32_size_type(uint32_t style)
{
    return (style & WS_MINIMIZE) != 0   ? SIZE_MINIMIZED
           : (style & WS_MAXIMIZE) != 0 ? SIZE_MAXIMIZED
                                        : SIZE_RESTORED;
}

/**
 * @brief Send a message to a window and wait for its procedure's answer
 *
 * Sent only to a window of the calling thread, whose procedure runs on it
 * now. A window of another thread is sent to by user32_send_any.
 *
 * @return false when nothing was called: no such window, or another thread's
 */
bool user32_send(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                 uint32_t lparam, uint32_t *result_out);

/**
 * @brief Send a message to a window of another thread and wait for its answer
 *        (ADR-202)
 *
 * The message waits in the window's thread's queue until that thread next
 * looks for a message, and its procedure answers it there. Meanwhile the
 * caller answers what other threads send it, unless @p flags holds
 * SMTO_BLOCK. A text WM_SETTEXT gives or WM_GETTEXT asks for goes with it to
 * another process.
 *
 * @param timed Whether to give up at @p deadline, a tick; a send given up
 * while still waiting is never delivered
 * @return true with its answer when it was answered; false when the window's
 * thread has ended, gave up, or the time ran out
 */
bool user32_send_between(GuiCall *call, const GuiWindow *window, uint32_t message, uint32_t wparam,
                         uint32_t lparam, uint32_t flags, bool timed, uint32_t deadline,
                         uint32_t *result_out);

/*
 * A message sent as SendMessageA sends one: a window of the caller's own
 * thread answers at once, another thread's through user32_send_between,
 * waited for, its text carried to another process (ADR-202). False, with a
 * 0 result, when it was not answered.
 */
bool user32_send_any(GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                     uint32_t lparam, uint32_t *result_out);

/*
 * Whether a message to @p hwnd goes to every window: HWND_BROADCAST, or a
 * handle of all ones, as the engine of many installers writes it to tell the
 * program that started it when to close its box (PROVISIONAL).
 */
static inline bool user32_is_broadcast(uint32_t hwnd)
{
    return hwnd == HWND_BROADCAST || hwnd == UINT32_MAX;
}

/*
 * The windows a message to HWND_BROADCAST goes to, as Windows 95 sends one
 * (W2: Q102BCST): every top-level window of every thread and process,
 * hidden, disabled and owned popups too, and no child, from the top of the
 * stacking order down (across processes, PROVISIONAL). Without @p owned,
 * owned windows are left out, as a post leaves them.
 */
void user32_broadcast_windows(GuiWindowList *list, bool owned);

/**
 * @brief WM_COPYDATA built in the kernel, @p size bytes of @p kind, sent to a
 *        window of any thread and waited for (ADR-217)
 *
 * @return false when the window is gone, the bytes do not fit a send, or it
 *         was not answered
 */
bool user32_send_copydata(GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t kind,
                          const void *bytes, uint32_t size, uint32_t *result_out);

/** @brief The topmost top-level window of a class, by name, in any process, or 0 */
uint32_t user32_find_class_window(const char *class_name);

/**
 * @brief Whether the caller's thread is answering a message another thread sent
 */
bool user32_in_send(const GuiCall *call);

/**
 * @brief Send a message whose lParam points at a structure
 *
 * The structure is placed on the program's stack for the call, and lParam is
 * its address there. If payload_address_out is not NULL it receives that
 * address, so an answer written into the structure can be read back.
 */
bool user32_send_with(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                      const void *payload, uint32_t payload_size, uint32_t *payload_address_out,
                      uint32_t *result_out);

/**
 * @brief WM_MEASUREITEM to @p owner; what it answered is read back into @p item
 *
 * @return false when nothing could be asked
 */
bool user32_measure_item(const GuiCall *call, uint32_t owner, uint32_t id, MEASUREITEMSTRUCT *item);

/**
 * @brief WM_DRAWITEM to @p owner
 */
void user32_draw_item(const GuiCall *call, uint32_t owner, const DRAWITEMSTRUCT *item);

/**
 * @brief WM_COMPAREITEM to @p owner: below 0 when the first sorts first
 */
int32_t user32_compare_items(const GuiCall *call, uint32_t owner, const COMPAREITEMSTRUCT *item);

/**
 * @brief WM_DELETEITEM to @p owner
 */
void user32_delete_item(const GuiCall *call, uint32_t owner, const DELETEITEMSTRUCT *item);

/**
 * @brief Ask the owner the size of a menu's owner-drawn items, every one or
 *        (without @p again) only those never asked
 */
void user32_menu_measure(const GuiCall *call, uint32_t owner, uint32_t handle, bool again);

/* An owner-drawn menu item to draw: where, in which DC's coordinates, and how. */
typedef struct User32MenuDraw
{
    uint32_t owner;
    uint32_t menu;
    uint32_t position;
    /* The window the DC draws on, its (0, 0) on the screen, and what it may draw. */
    uint32_t hwnd;
    POINT origin;
    RECT clip;
    /* The item's rectangle, on the screen. */
    RECT rect;
    uint32_t action;
    bool selected;
} User32MenuDraw;

/**
 * @brief WM_DRAWITEM to an owner-drawn menu item's owner, with a DC made for
 *        the caller on the window the item shows on; nothing for any other item
 */
void user32_draw_menu_item(const GuiCall *call, const User32MenuDraw *draw);

/**
 * @brief Wake the thread if it waits in GetMessageA, so it looks again
 */
void user32_queue_changed(uint32_t tid);

/**
 * @brief Leave a message for a window of a thread that is not running
 *
 * Its thread's GetMessageA hands it to the window's procedure before
 * anything else, and the thread is woken if it waits there. Nothing waits
 * for the answer. A full queue drops it (ADR-077).
 */
void user32_notify(const GuiWindow *window, uint32_t message, uint32_t wparam, uint32_t lparam);

/**
 * @brief Find the newest message left so for a window that its thread has still to hear
 *
 * @return false when none of that message waits
 */
bool user32_notice_waits(const GuiWindow *window, uint32_t message, MSG *newest);

/**
 * @brief Tell a window something whose answer is not looked at: sent now to
 *        the calling thread's own, left for another thread's with user32_notify
 */
void user32_tell(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                 uint32_t lparam);

/** @brief Whether a window is being told by such a message that it was activated */
bool user32_activated_late(const GuiCall *call, uint32_t hwnd);

/**
 * @brief A window's focus is another program's from now on, and the window's
 *        thread is still to tell it, by such a message
 *
 * Until then it is the thread's focus: what loses the activation, and is told
 * so first, asks for it to give it back later.
 */
void user32_focus_leaves(const GuiWindow *window);

/** @brief The caller's window that is still to be told so, or 0 */
uint32_t user32_focus_leaving(const GuiCall *call);

/** @brief The focus as the caller's thread knows it, GetFocus's answer */
uint32_t user32_thread_focus(const GuiCall *call);

/**
 * @brief Stop every timer a window has and drop what was posted to it, which die with it
 */
void user32_forget_window_queue(const GuiWindow *window);

/**
 * @brief Forget the message queues of a process's threads
 */
void user32_release_queues(uint32_t pid);

/**
 * @brief Give back the message queue of thread @p tid, which ended
 *
 * What was sent to it is answered 0 first, and its caret goes from the screen.
 */
void user32_release_thread_queue(uint32_t tid);

/**
 * @brief How many message queues exist
 */
uint32_t user32_live_queues(void);

/**
 * @brief Destroy a window as DestroyWindow does, sending what it sends
 *
 * @return false when the caller may not: no such window, one of another
 * thread, or one already being destroyed
 */
bool user32_destroy_window(const GuiCall *call, uint32_t hwnd);

/* An uncovered window's frame and background, drawn now by its own thread. */
void user32_repair_now(const GuiCall *call, uint32_t hwnd);

/*
 * With a window's activation, when the caller is about to give the focus to
 * the window or a control in it: the window takes none on the way (Q28DLG
 * modeless, Q31DLGX ind_create, Q33COMBO dlg).
 */
#define USER32_ACTIVATE_FOR_FOCUS 0x10000U

/*
 * Make a top-level window the foreground one because it was clicked: the
 * window that had it is told first, then it goes on top, and what was
 * covered of it is drawn again. @p how is what WM_ACTIVATE says did it,
 * with USER32_ACTIVATE_FOR_FOCUS or not.
 */
void user32_activate(const GuiCall *call, uint32_t hwnd, uint32_t how);

/*
 * A flag of the window system's own, never passed to a program: the window
 * keeps its size, so none is calculated, though it is asked with its size
 * (Q29BASE place: SetWindowPlacement's move).
 */
#define USER32_SWP_SIZE_KEPT 0x80000000U

/* Move, size or raise one of the caller's windows as SetWindowPos does, with SWP_* @p flags. */
void user32_place_window(const GuiCall *call, uint32_t hwnd, RECT placed, uint32_t flags);

/* Placed as user32_place_window() places it, and put under every other window. */
void user32_place_window_low(const GuiCall *call, uint32_t hwnd, RECT placed, uint32_t flags);

/* Placed as user32_place_window() places it, then activated before it is told where it went. */
void user32_place_window_active(const GuiCall *call, uint32_t hwnd, RECT placed, uint32_t flags);

/* The same for a window that does not show, shown there; activated unless SWP_NOACTIVATE. */
void user32_place_window_shown(const GuiCall *call, uint32_t hwnd, RECT placed, uint32_t flags);

/**
 * @brief The window's frame changed where it is, as showing or hiding a
 *        scroll bar changes it: SetWindowPos(SWP_FRAMECHANGED) in place,
 *        with its messages (Q23SCROL)
 */
void user32_reframe(const GuiCall *call, uint32_t hwnd);

/**
 * @brief Whether a press is tracking a window's bar, for GetScrollInfo's nTrackPos
 *
 * While it is, the bar's nTrackPos is the last position a thumb drag
 * reached, which is one value for the whole system and outlives the drag
 * (Q23SCROL: an arrow click on the other bar read the earlier drag's).
 */
void user32_scroll_tracking(uint32_t hwnd, uint32_t bar, bool active);

/** @brief The position a dragged thumb stands for now */
void user32_scroll_track_pos(int32_t pos);

/**
 * @brief Where the thumb a press drags on @p hwnd's bar @p bar is, while one does
 *
 * @return false when no press is dragging that bar
 */
bool user32_scroll_tracked(uint32_t hwnd, uint32_t bar, int32_t *pos_out);

/**
 * @brief A program's SCROLLINFO, its own size or the 24 bytes before
 *        nTrackPos; false for any other size or a bad address
 *
 * What is not read stays zero; write it back with info->cbSize bytes.
 */
bool user32_scroll_info_in(SCROLLINFO *info, const void *address);

/**
 * @brief SC_VSCROLL or SC_HSCROLL from the mouse: track the press on the
 *        bar at @p start, on the screen, until it is let go
 *
 * @return Whether the command was one this tracks; a press on a disabled
 *         arrow returns at once
 */
bool user32_scroll_track(const GuiCall *call, uint32_t hwnd, uint32_t command, POINT start);

/* Give the keyboard focus to a window of the calling thread. */
void user32_set_focus(const GuiCall *call, uint32_t hwnd);

/**
 * @brief Give a window of the calling thread the focus as Windows 95's
 *        SetFocus does, its top-level window activated first
 *
 * Nothing changes when a hook refuses the activation, or when the window or
 * one it is in is disabled or minimized.
 */
void user32_activate_and_focus(const GuiCall *call, uint32_t hwnd);

/*
 * Give the focus to the calling thread's window that has just been told it
 * is active, when its procedure left the focus outside it: a program that
 * keeps WM_ACTIVATE from DefWindowProcA gets the focus all the same (Q113ACT
 * kept). A minimized window gets none.
 */
void user32_focus_activated(const GuiCall *call, uint32_t hwnd);

/*
 * Whether an activated window leaves the focus alone when it answers, which a
 * thread does once it runs. Another thread's window may be in front by then. On
 * Windows 95 the late one takes the focus all the same: each thread has one of
 * its own, and the keyboard goes by that of the one in front. Here all share
 * one. Attached threads share one there too, but there the first window has
 * answered before the next is activated. And the thread that activated the
 * window may have put the focus in it since (ADR-666).
 */
bool user32_focus_is_settled(const GuiCall *call, uint32_t hwnd);

/* The window that takes the foreground when the active one @p leaving gives it up, or 0. */
uint32_t user32_next_active(uint32_t leaving, gui_leaves_t leaves);

/**
 * @brief The QS_ kinds of the system's input for a thread's windows, up to
 *        the first record for another thread, which that one takes first
 *
 * What is under no window hides nothing: whoever takes what is behind it
 * drops it or passes it over. Else a thread that waits for its input only
 * with MsgWaitForMultipleObjects would hear of none after a click on the
 * bare desktop.
 */
uint32_t user32_input_waiting_kinds(uint32_t tid);

/* What a look at the system's input comes to. */
typedef enum
{
    /* None for the caller, or none its filter lets through. */
    InputLookNothing,
    /* A message. */
    InputLookFound,
    /* What was found has come to nothing and gone: the queue is to be looked at again. */
    InputLookAgain
} input_look_t;

/**
 * @brief Take the oldest input the filter lets through, if it is for one of
 *        the caller's windows, and make it into what the window is told
 *
 * @param[out] out Receives the message when one is found
 */
input_look_t user32_take_input(const GuiCall *call, const GuiFilter *filter, MSG *out);

/**
 * @brief What user32_take_input would find, left where it is
 *
 * @param[out] out Receives the message when one is found
 */
input_look_t user32_look_at_input(const GuiCall *call, const GuiFilter *filter, MSG *out);

/*
 * Post a message to the thread of the window it names, or to the caller's
 * for none, as PostMessageA does.
 */
bool user32_post(const GuiCall *call, const MSG *message);

/** @brief Post to a window from no caller of its own, the time and pointer the post's */
bool user32_post_window(uint32_t hwnd, uint32_t message, uint32_t wparam, uint32_t lparam);

/** @brief The same for a thread, as a message with no window; its queue is made if it has none */
bool user32_post_thread(uint32_t pid, uint32_t tid, uint32_t message, uint32_t wparam,
                        uint32_t lparam);

/**
 * @brief Post WM_HOTKEY to whoever registered a key, if anybody did, with the
 *        modifiers held now
 *
 * @return Whether the press is a hot key's, and so nobody else's
 */
bool user32_hot_key_pressed(uint32_t vk);

/** @brief Where hot keys are kept: frames of @p allocator, while there are any */
void user32_hot_keys_init(PhysAllocator *allocator);

/** @brief Let a window's hot keys go with it */
void user32_hot_keys_forget_window(uint32_t hwnd);

/** @brief Let a thread's hot keys go with it, its windows' too */
void user32_hot_keys_forget_thread(uint32_t tid);

/** @brief How many hot keys there are */
uint32_t user32_hot_keys_live(void);

/** @brief Where attached threads are kept: frames of @p allocator, while there are any */
void user32_attachments_init(PhysAllocator *allocator);

/** @brief The thread whose input a thread shares: itself, unless it is attached (ADR-666) */
uint32_t user32_input_of(uint32_t tid);

/** @brief Whether two threads share one focus, active window, capture and cursor */
bool user32_same_input(uint32_t tid, uint32_t other);

/** @brief Take a thread that ends out of what it was attached to */
void user32_attachments_forget(uint32_t tid);

/** @brief How many pairs of threads are attached */
uint32_t user32_attachments_live(void);

/** @brief Whether a thread has used the window system, so that it has a queue */
bool user32_thread_has_queue(uint32_t tid);

/* What a shell hook's message says happened (WH_SHELL's codes). */
#define HSHELL_WINDOWCREATED 1U
#define HSHELL_WINDOWDESTROYED 2U
#define HSHELL_WINDOWACTIVATED 4U
#define HSHELL_GETMINRECT 5U
#define HSHELL_REDRAW 6U
#define HSHELL_TASKMAN 7U
/* Set in HSHELL_WINDOWACTIVATED's code for a window over the whole screen (SHOTSPA8). */
#define HSHELL_FULL_SCREEN 0x8000U

/** @brief RegisterShellHook's role @p type for a window, and its answer (ADR-216) */
uint32_t user32_shell_register(uint32_t hwnd, uint32_t type);

/** @brief Post "SHELLHOOK" with @p code about @p hwnd to every listening window */
void user32_shell_tell(uint32_t code, uint32_t hwnd);

/** @brief The same about a window, when it is one the shell hears of */
void user32_shell_tell_listed(uint32_t code, const GuiWindow *window);

/** @brief Post "ACTIVATESHELLWINDOW" to the shell's desktop */
void user32_shell_activate_desktop(void);

/** @brief Whether a window is the shell's desktop, which takes the activation where it is */
bool user32_shell_is_desktop(uint32_t hwnd);

/**
 * @brief HSHELL_GETMINRECT, sent to the listening windows as @p hwnd is
 *        minimized or restored (ADR-216)
 *
 * @param[out] rect_out What they left in the block, the window's button
 * @return true when they left a rectangle that is not empty
 */
bool user32_shell_min_rect(const GuiCall *call, uint32_t hwnd, RECT *rect_out);

/** @brief Forget a window's roles as it goes */
void user32_shell_forget(uint32_t hwnd);

/** @brief Forget the roles of a process's windows as it is released */
void user32_shell_release(uint32_t pid);

/** @brief How many windows have a role, for the count of live objects */
uint32_t user32_shell_live(void);

/*
 * What a DC can reach of the screen within @p limit at this moment: its
 * window's visible part, or for the screen's own DC everything under its
 * clip; false when its window is gone.
 */
bool user32_dc_visible(const GuiDc *dc, RECT limit, GuiRegion *region_out);

/*
 * A drawing through @p dc is about to touch @p bounds, in screen coordinates:
 * while a window is locked, what it touches of the locked window is kept for
 * the unlock (Q98REG). Drawing paths call it; reads do not.
 */
void user32_dc_drawing(const GuiDc *dc, RECT bounds);

/* The window LockWindowUpdate locked is going: the lock goes with it (Q98REG lkd). */
void user32_lock_forget(uint32_t hwnd);

/* A process or a thread ends: a lock it held, or on a window of the process, goes. */
void user32_lock_release(uint32_t pid, uint32_t tid);

/*
 * Around every drawing: the cursor is taken off the screen where the drawing
 * may reach and put back afterwards, so what it covered is never kept stale.
 */
void user32_draw_begin(const GuiRegion *region);

/* A drawing of @p region that reads the screen at @p source, where it draws nothing. */
void user32_draw_begin_from(const GuiRegion *region, RECT source);
void user32_draw_end(void);

/*
 * Bitmaps (ADR-139..141). A bitmap's pixels are a surface whatever depth it
 * declares; user32_bitmap_create makes the object and its pixels at once.
 */
uint32_t user32_bitmap_create(uint32_t pid, const GuiGdiBitmapInfo *info);
bool user32_bitmap_surface(uint32_t bitmap, GfxSurface *surface_out);

/* A DIB section's colour table, GFX_DIB_TABLE_MAX entries of room; NULL for any other bitmap. */
GfxColor *user32_bitmap_table(uint32_t bitmap);

/*
 * Around a use of a bitmap: a DIB section's bytes are read in before, and
 * what was drawn is stored at the bitmap's own depth after (a DIB section's
 * also back into its owner's bytes).
 */
void user32_bitmap_pull(uint32_t bitmap);
void user32_bitmap_settle(uint32_t bitmap, GfxRect rect);

/*
 * Around a call that draws a bitmap in many parts, a fill's runs or a
 * region's rectangles: a DIB section's bytes are read in once for all of
 * them, not before each part. Nothing else runs while the call does, so the
 * program cannot change them meanwhile; a call that runs program code must
 * not hold.
 */
void user32_bitmap_hold(uint32_t bitmap);
void user32_bitmap_release(void);

/* A DIB section's bytes stand for other colours now: the next read-in reads all of them. */
void user32_bitmap_stale(uint32_t bitmap);

/* LoadBitmapA(NULL, OBM_...): a new bitmap of the caller's, or 0 for an id that names none. */
uint32_t user32_system_bitmap(uint32_t pid, uint32_t id);

/* Read-write memory for a DIB section's bits, in the caller's own address space. */
bool user32_bitmap_section_memory(uint32_t size, uint32_t *address_out);

/* A bitmap object freed (user32_gdi_freed's part for bitmaps). */
void user32_bitmap_freed(void *context, const GuiGdiObject *object, uint32_t slot);

/* Told of every GDI object freed; @p context is the deleting process's pid, or NULL. */
void user32_gdi_freed(void *context, const GuiGdiObject *object, uint32_t slot);

/*
 * The rectangles of the regions the window system keeps (region.c), each
 * named by a number user32_region_new gives, 0 being none. Combining and
 * copying grow a region as they need, and answer false only past
 * PROVISIONAL limits or when memory runs out.
 */
void user32_region_init(PhysAllocator *allocator);

/**
 * @brief Tell consoles how to reach their views' windows (ADR-171)
 */
void user32_console_view_init(void);

/* The rectangles a region object (HRGN) names, or 0 for a handle that names none. */
uint32_t user32_region_object(uint32_t hrgn);
uint32_t user32_region_new(void);
void user32_region_free(uint32_t region);

/*
 * Whether a region goes with the call being served, for one held while the
 * program is sent a message: it can end inside that, and the call never comes
 * back to free it. One freed, or handed on once this is taken back, is as any.
 */
void user32_region_with_call(uint32_t region, bool with);

/*
 * Memory for a call to keep while it sends a program messages, @p size bytes
 * of it not zeroed, or NULL (room.c). What it does not give back goes with it.
 */
void *user32_room_take(uint32_t size);
void user32_room_give(void *given);
/* What user32_regions_left() does for them. */
void user32_rooms_left(uint32_t tid, uint32_t address);
GuiRgn *user32_region(uint32_t region);
uint32_t user32_regions_held(void);
bool user32_region_set_rect(uint32_t region, RECT rect);
bool user32_region_set_round_rect(uint32_t region, RECT box, int32_t corner_width,
                                  int32_t corner_height);

/* CombineRgn's work; @p out may be @p a or @p b, and @p b is not read for GUI_RGN_COPY. */
bool user32_region_combine(uint32_t out, uint32_t a, uint32_t b, uint32_t mode);

/* A region combined with one rectangle in place. */
bool user32_region_combine_rect(uint32_t region, RECT rect, uint32_t mode);

bool user32_region_copy_rgn(uint32_t region, const GuiRgn *source);

/* The union of a visible region's pieces, exact. */
bool user32_region_from_pieces(uint32_t region, const RECT *pieces, uint32_t count);

/* Two regions' common part as a new region of the caller's to free; 0 when it cannot be had. */
uint32_t user32_region_and(const GuiRgn *a, const GuiRgn *b);

/*
 * A window's update region (update.c): its box in GuiWindow.update and,
 * when it is more than that, its rectangles exactly. Every change to what a
 * window owes goes through these, in client coordinates.
 */
void user32_update_clear(GuiWindow *window);
void user32_update_add(GuiWindow *window, RECT rect);
void user32_update_subtract(GuiWindow *window, RECT rect);
void user32_update_clip(GuiWindow *window, RECT inside);
void user32_update_offset(GuiWindow *window, int32_t dx, int32_t dy);

/* The update exactly, as a new region of the caller's (empty when nothing is owed); 0 when none can
 * be had. */
uint32_t user32_update_copy(const GuiWindow *window);

/* The window's exact region, now the caller's (BeginPaint's DC); 0 when the update is just its box.
 */
uint32_t user32_update_take(GuiWindow *window);

/* Every window of a process gives back its update region, before the process's windows go. */
void user32_update_release_owner(uint32_t pid);

/*
 * A window's shape (shape.c, SetWindowRgn): the part of @p place it holds with
 * the window there, in screen coordinates, as a new region of the caller's
 * (all of @p place for a window with none; 0 when none can be had). A window
 * that goes gives back its shape and the program's region object with it.
 */
uint32_t user32_shape_at(const GuiWindow *window, RECT place);
void user32_shape_forget(GuiWindow *window);
void user32_shape_release_owner(uint32_t pid);

/*
 * A window's frame changed in place, as SWP_FRAMECHANGED alone asks: the
 * window asked and its frame calculated, whose answer is not taken, and once
 * it is done, the window told.
 */
void user32_ask_in_place(const GuiCall *call, uint32_t hwnd, uint32_t flags);
void user32_tell_in_place(const GuiCall *call, uint32_t hwnd, uint32_t flags);

/*
 * WM_NCPAINT's region for a frame owed by part (paint.c): a region object of
 * the window's process holding what made the frame owed, in screen
 * coordinates, or the whole window when nothing was recorded (Q36RGN
 * ncpaint; PROVISIONAL for the causes it did not measure). Done gives it
 * back once the message is answered; 1 and the made-up handle are left.
 */
uint32_t user32_frame_region(GuiWindow *window);
void user32_frame_region_done(uint32_t region);

/* gui_dcs_set_dropped's hook: a DC state's own regions are freed with it. */
void user32_dc_dropped(void *context, const GuiDc *state);

/* gui_dcs_set_place's hook: a window's DC goes with its window (paint.c). */
void user32_dc_place(void *context, GuiDc *dc);

/*
 * Drawing through a DC's clip (paint.c): the parts of a visible region the
 * clip allows, one rectangle of the clip and so many pieces of the region at
 * a time; with no clip, the visible region once. Begin before an
 * interruptible section; each part is good until the next.
 */
typedef struct User32Parts
{
    const GuiDc *dc;
    const GuiRegion *visible;
    const GuiRgn *clip;
    /* The two clips' common part, made for this walk and freed at its end. */
    uint32_t owned;
    /* The rectangle of the clip the walk is at, and the piece of the region. */
    uint32_t round;
    uint32_t from;
} User32Parts;

void user32_parts_begin(User32Parts *parts, const GuiDc *dc, const GuiRegion *visible);
const GuiRegion *user32_parts_next(User32Parts *parts);

/*
 * A rectangle of the screen filled through all of a DC's clip, in a drawing
 * already begun: what a control lays before its owner draws goes no further
 * than the owner itself can.
 */
void user32_fill_through(GfxSurface *surface, const GuiDc *dc, const GuiRegion *visible, RECT rect,
                         GfxColor color);

/* How many rectangles a DC's clip has, 0 for none. */
uint32_t user32_dc_clip_count(const GuiDc *dc);

/* Whether a DC's clip lets a point of the screen through. */
bool user32_dc_clip_holds(const GuiDc *dc, int32_t x, int32_t y);

/*
 * What a DC can draw into now, exact, in device coordinates: its visible
 * region cut by its clips. A region of the caller's to free; 0 when none
 * can be had.
 */
uint32_t user32_dc_drawable(const GuiDc *dc);
void user32_region_offset(uint32_t region, int32_t dx, int32_t dy);

/*
 * Where a DC draws: the screen, or a memory DC's bitmap. The pair around a
 * drawing brackets the cursor and carets on the screen, and pulls and
 * settles a memory DC's bitmap: what the drawing reached of it, @p drawn
 * (the area user32_dc_drawing is told, in the same coordinates), is all
 * that is stored back (ADR-253).
 */
GfxSurface *user32_dc_surface(const GuiDc *dc);
void user32_dc_begin(const GuiDc *dc, const GuiRegion *region);
void user32_dc_end(const GuiDc *dc, const GuiRegion *region, RECT drawn);
void user32_dc_read_begin(const GuiDc *dc, const GuiRegion *region);
void user32_dc_read_end(const GuiDc *dc);

/* Pixels for the length of one call, given back before it returns. */
bool user32_scratch(uint32_t width, uint32_t height, PhysRange *range_out, GfxSurface *surface_out);
void user32_scratch_release(PhysRange range);

/*
 * What is under the pointer has changed: a move to where it already is
 * goes in behind the input already waiting, as Windows 95 makes one after
 * a window is raised or the capture let go (Q11CLICK, Q12BUTN).
 */
void user32_pointer_moved_under(void);

/*
 * The next pointer record for a modal loop, taken from the system's queue
 * past any key, or else an Escape pressed (@p escape_out); false when
 * neither waits.
 */
bool user32_take_tracked_input(GuiInputRecord *record_out, bool *escape_out);

/* Wake every thread waiting on any queue, to look again. */
void user32_wake_all_queues(void);

/* Wait, in a blocking operation, until the caller's queue or input changes. */
void user32_wait_for_input(const GuiCall *call);

/**
 * @brief Block, as user32_wait_for_input does, but no later than the tick
 *        @p deadline or the caller's next timer
 *
 * A deadline already past returns at once.
 */
void user32_wait_for_input_until(const GuiCall *call, uint32_t deadline);

/**
 * @brief Block, as user32_wait_for_input does, but no later than the
 *        caller's next timer, if it has one
 *
 * With no timer the wait is untimed, so a thread waiting this way is idle
 * as one in GetMessageA is. A timer already due returns at once.
 *
 * What comes may be no more than a message another thread sent, which is
 * answered here or as the loop looks again, and which may end the box the
 * loop runs. So the loop asks whether it is over before each wait.
 */
void user32_wait_for_input_or_timer(const GuiCall *call);

/**
 * @brief Take one of the caller's timers that is due, as WM_TIMER, for a
 *        modal loop to send to its window
 */
bool user32_take_due_timer(const GuiCall *call, MSG *timer_out);

/**
 * @brief Take the oldest message posted to the caller's thread, for a modal
 *        loop to dispatch; a WM_QUIT stays for the program's own loop
 */
bool user32_take_posted(const GuiCall *call, MSG *message_out);

/**
 * @brief Take the WM_PAINT the caller's thread would be handed next, whichever
 *        window of its owes it, for a modal loop to dispatch
 */
bool user32_take_paint(const GuiCall *call, MSG *message_out);

/* Show a drag outline over @p rect, replacing any shown, or take it away. */
void user32_show_outline(RECT rect);
void user32_hide_outline(void);

/** @brief An outline moved from one rectangle to the other, waiting between frames (ADR-216) */
void user32_zoom(const GuiCall *call, const RECT *from, const RECT *to);

/* Draw a window's caption buttons again, as they are held down or not. */
void user32_paint_caption_buttons(uint32_t hwnd);

/** @brief The window whose system menu's popup is @p popup, as GetSystemMenu gave it, or NULL */
GuiWindow *user32_system_menu_window(uint32_t popup);

/** @brief The popup of a window's own system menu, made if it has none; 0 for one that gets none */
uint32_t user32_system_popup(GuiWindow *window);

/** @brief Gray a window's close box, or ungray it, and draw it again if that changed it */
void user32_gray_close(GuiWindow *window, bool grayed);

/*
 * DefWindowProcA's WM_SYSCOMMAND for what a modal loop does; false when it
 * is not one, or cannot be run from @p call's operation.
 */
bool user32_track_system_command(const GuiCall *call, uint32_t hwnd, uint32_t command,
                                 uint32_t lparam);

/* WM_GETMINMAXINFO's limits for a window, as its program answers them. */
MINMAXINFO user32_min_max_info(const GuiCall *call, uint32_t hwnd);

/**
 * @brief The limits WM_GETMINMAXINFO proposes: a child, maximized, fills its
 *        parent's client, any other window the work area
 */
MINMAXINFO user32_proposed_limits(const GuiWindow *window);

/**
 * @brief A press on a window's caption makes its top-level window the active
 *        one, by WA_CLICKACTIVE
 *
 * @return false when that window is not the active one after it, or the
 *         window pressed is gone
 */
bool user32_caption_activates(const GuiCall *call, uint32_t hwnd);

/* DefWindowProcA's WM_NCLBUTTONDOWN: what pressing that part of the frame asks for. */
void user32_caption_pressed(const GuiCall *call, uint32_t hwnd, uint32_t hit, uint32_t lparam);

/** @brief A double click on the caption: held until let go, then maximize or restore */
void user32_caption_double_clicked(const GuiCall *call, uint32_t hwnd, uint32_t lparam);

/** @brief WM_SETTEXT's text, the program's at @p text or none for 0, kept as the window's */
void user32_take_title(GuiWindow *window, uint32_t text);

/** @brief A window's text has changed: its caption is drawn again and the shell told */
void user32_text_changed(const GuiCall *call, uint32_t hwnd);

/** @brief A maximized or minimized window back where it was, as SC_RESTORE and SW_RESTORE put it */
void user32_restore_window(const GuiCall *call, uint32_t hwnd);

/**
 * @brief What SW_SHOWMAXIMIZED, SW_RESTORE, SW_SHOWNORMAL or SW_SHOWNOACTIVATE
 *        makes of a maximized or minimized window
 *
 * One that does not show is shown where it goes, in the same step and with no
 * WM_SHOWWINDOW (Q121MADE). SW_SHOWNORMAL opens a minimized one at its normal
 * size, whatever it was before; the others as it was.
 */
void user32_show_zoomed(const GuiCall *call, uint32_t hwnd, LONG command);

/** @brief A maximized MDI child back where it was as a new one is made, its caption drawn once */
void user32_restore_for_new(const GuiCall *call, uint32_t hwnd);

/** @brief A maximized MDI child back where it was, drawn and activated by none of it */
void user32_restore_behind(const GuiCall *call, uint32_t hwnd);

/** @brief Minimize a top-level window, as SC_MINIMIZE and SW_MINIMIZE do (ADR-188) */
void user32_minimize_window(const GuiCall *call, uint32_t hwnd);

/** @brief The screen's size changed as ChangeDisplaySettingsA changes it; DISP_CHANGE_ answer */
LONG user32_change_screen(uint32_t width, uint32_t height);

/* What a window owes whose WM_PAINT was taken and answered without BeginPaint, drawn for it. */
void user32_paint_for(const GuiCall *call, uint32_t hwnd);

/* BeginPaint is called for the window whose WM_PAINT the caller took. */
void user32_paint_begun(const GuiCall *call, uint32_t hwnd);

/* What an exclusive DirectDraw program's screen hears of the window system (exclusive.c). */
void user32_exclusive_activated(uint32_t hwnd);
void user32_exclusive_deactivated(uint32_t tid);
void user32_exclusive_window_gone(uint32_t hwnd);
void user32_exclusive_process_gone(uint32_t pid);

/*
 * What the exclusive program's own windows draw, in its 256-colour picture too:
 * told a drawing's region as it opens, NULL for a read of the screen, and at
 * its end, the carets drawn and the pointer still off.
 */
void user32_exclusive_drawing(const GuiRegion *region);
void user32_exclusive_drawn(void);

/*
 * The 256-colour picture under a window of its program's that keeps the pixels
 * under it: its bytes go into the top bytes of @p bits, whose first is
 * @p kept's top left corner and whose rows are @p stride apart.
 * @return which picture it was, or 0 when the window is on none
 */
uint32_t user32_picture_keep(uint32_t hwnd, RECT kept, uint32_t *bits, int32_t stride);

/* The part @p part of what was kept so, put back while @p picture is still the one shown. */
void user32_picture_put(uint32_t picture, RECT kept, RECT part, const uint32_t *bits,
                        int32_t stride);

/** @brief Whether a program shows a screen of its own instead of the desktop */
bool user32_exclusive_held(void);

/**
 * @brief Maximize a window as its caption's button would: a child in its parent's client
 */
void user32_maximize_window(const GuiCall *call, uint32_t hwnd);

/* Let go of the capture, telling the window that held it. */
void user32_release_capture(const GuiCall *call);

/**
 * @brief Give @p hwnd the capture, telling the window that held it, as
 *        SetCapture does; the answer is that window, or 0
 */
uint32_t user32_set_capture(const GuiCall *call, uint32_t hwnd);

/**
 * @brief A scroll bar control's press, at @p start on the screen: the bar's
 *        loop over its client, its parent told; false where nothing may block
 */
bool user32_scroll_track_control(const GuiCall *call, uint32_t hwnd, POINT start);

/**
 * @brief The tab stop after @p position: with no stops one every 8 cells of
 *        @p cell pixels, with one every that many pixels, with more each in
 *        turn (TabbedTextOutA's rule, the list box's too)
 */
LONG user32_next_text_tab(LONG position, const LONG *stops, uint32_t count, LONG cell);

/** @brief InvertRect's inversion of @p area, in screen coordinates, where the DC draws */
void user32_invert_screen_rect(const GuiDc *dc, RECT area);

/** @brief DrawFocusRect's dots round @p area, on the screen, in what the DC's window shows */
void user32_draw_focus_rect(const GuiDc *dc, RECT area);

/**
 * @brief The face a font is drawn in: the System font's for 0 or for a handle
 *        that names no font any more, as a DC's is
 */
GfxFace user32_font_face(uint32_t font);

/**
 * @brief What an EDIT's border keeps clear of its client, each side, as Wine's
 *        edit control has it: a border it draws itself two pixels across and
 *        two down when its client is four taller than a line; a client edge
 *        one across, and one down when two taller
 */
RECT user32_edit_inset(const GuiWindow *window, int32_t line_height);

/**
 * @brief How wide an EDIT's caret is in @p face: two pixels, or one when the
 *        System font's average character is wider than the face's (Q22MEMO:
 *        two in Fixedsys; PROVISIONAL in other faces, where no probe read it)
 */
int32_t user32_edit_caret_width(const GfxFace *face);

/** @brief The character Ctrl+C makes, the only one a read-only EDIT takes */
#define USER32_EDIT_COPY_KEY 0x03U

/**
 * @brief Whether an EDIT of either kind is read-only: a person may only look
 *        at its text and copy it, while its program changes it as it likes
 */
bool user32_edit_read_only(const GuiWindow *window);

/**
 * @brief EM_REPLACESEL's text, copied from the program, for an EDIT of either
 *        kind: as much of it as a box could take
 *
 * @param[out] text_out Receives where it is until the next such call
 * @return Its length, 0 for one that cannot be read
 */
uint32_t user32_edit_program_text(uint32_t lparam, const char **text_out);

/**
 * @brief EM_SETREADONLY, for an EDIT of either kind: the style given or taken
 *        away, and the box owed a paint in the colours that go with it
 *
 * @return TRUE
 */
uint32_t user32_edit_set_read_only(uint32_t hwnd, bool read_only);

/** @brief The border an EDIT made with WS_BORDER draws round @p client, its client where drawn */
void user32_edit_draw_border(GfxSurface *surface, const GuiRegion *visible, const GuiWindow *window,
                             RECT client);

/**
 * @brief The colour an EDIT writes its text in: the DC's, or COLOR_GRAYTEXT
 *        for a disabled box, whatever the DC says (Q100EDIT s3, m3; a
 *        read-only box writes the DC's, s4)
 */
GfxColor user32_edit_text_colour(const GuiWindow *window, const GuiDc *dc);

/**
 * @brief What an EDIT writes behind its text: the DC's back colour when its
 *        mode is OPAQUE, over a hollow brush too, else nothing (Q100EDIT s2,
 *        m2)
 */
const GfxColor *user32_edit_text_back(const GuiDc *dc);

/** @brief The face a window draws its text in: the font WM_SETFONT gave it, or the System font */
GfxFace user32_window_face(const GuiWindow *window);

/**
 * @brief WM_SETFONT as a system class keeps it: the font, and with @p redraw
 *        the client owed a paint with its background erased
 */
void user32_set_window_font(uint32_t hwnd, uint32_t font, bool redraw);

/** @brief WM_GETFONT's answer: what WM_SETFONT gave, NULL for the System font */
uint32_t user32_window_font(uint32_t hwnd);

/**
 * @brief A control's font selected into the DC it paints with, before it asks
 *        its parent for colours, so that the parent measures what is drawn
 */
void user32_dc_select_window_font(uint32_t hdc, const GuiWindow *window);

/** @brief The rectangle DrawTextA's DT_CALCRECT gives @p text in @p face from @p rect */
RECT user32_text_rect_face(const GfxFace *face, RECT rect, const char *text, uint32_t length,
                           uint32_t format);

/**
 * @brief Text laid out as DrawTextA lays it out in @p rect, on the screen, and
 *        drawn in @p face and @p color, clipped to @p visible and, unless
 *        DT_NOCLIP, to @p rect
 *
 * A control's label goes through this, with the DT_ flags Windows' control
 * draws it with, so that it breaks, aligns and underlines as DrawTextA does.
 */
void user32_draw_text_face(GfxSurface *surface, const GuiRegion *visible, const GfxFace *face,
                           RECT rect, const char *text, uint32_t length, uint32_t format,
                           GfxColor color);

/**
 * @brief A scroll bar control drawn again now
 *
 * @param ask Whether its parent is asked for the track's brush, or the one it
 *            last answered is used, as the control's loop draws a press
 */
void user32_scrollbar_redraw(const GuiCall *call, uint32_t hwnd, bool ask);

/** @brief The SCROLLBAR class's procedure */
uint32_t user32_scrollbar_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                    uint32_t wparam, uint32_t lparam);

/** @brief The COMBOBOX class's procedure */
uint32_t user32_combo_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                uint32_t wparam, uint32_t lparam);

/** @brief Show or hide a window as ShowWindow does, when it is not already so */
void user32_show_or_hide(const GuiCall *call, uint32_t hwnd, bool shown);

/**
 * @brief Run a popup menu's loop at @p x, @p y for @p owner, with
 *        TrackPopupMenuEx's alignment and TPM_RIGHTBUTTON flags, keeping
 *        clear of @p exclude, TPMPARAMS's rectangle, or NULL
 *
 * A @p quiet menu is one of the window system's own: its owner hears only
 * of selections, and what it covered is repainted.
 *
 * @param opened_out Receives whether the popup opened at all, or NULL
 * @return The command chosen, or 0
 */
uint32_t user32_track_popup_menu(const GuiCall *call, uint32_t menu, uint32_t flags, int32_t x,
                                 int32_t y, const RECT *exclude, uint32_t owner, bool quiet,
                                 bool *opened_out);

/**
 * @brief The next input record waiting for any window, of any kind, left
 *        where it is
 */
bool user32_peek_input(GuiInputRecord *record_out);

/**
 * @brief How many presses and releases of the mouse's buttons no thread has taken yet
 */
uint32_t user32_buttons_queued(void);

/**
 * @brief Take the record user32_peek_input saw; a key moves the key state
 */
void user32_drop_input(void);

/**
 * @brief DispatchMessageA's work for a loop the kernel runs
 */
uint32_t user32_dispatch(const GuiCall *call, const MSG *message);

/**
 * @brief The focus moved to a dialog's control as Tab moves it: an edit's text
 *        all selected, the default frame following
 */
void user32_dialog_move_focus(const GuiCall *call, uint32_t dialog, uint32_t next);

/** @brief A new dialog's first focus: the control asked its code, then the dialog activated */
void user32_dialog_first_focus(const GuiCall *call, uint32_t dialog, uint32_t next);

/**
 * @brief The shown, enabled tab stop after @p from in a dialog, or before it,
 *        round the dialog; the first (or last) from anything else
 */
uint32_t user32_next_tab_stop(uint32_t dialog, uint32_t from, bool backwards);

/**
 * @brief The dialog's default button, as its focus moves from @p old to @p now
 */
void user32_dialog_check_default(const GuiCall *call, uint32_t dialog, uint32_t old, uint32_t now);

/**
 * @brief Every default push button of the dialog made ordinary, asked from @p focus round
 */
void user32_dialog_remove_default(const GuiCall *call, uint32_t dialog, uint32_t focus);

/**
 * @brief The control after @p from in its group, or before it, round the
 *        group, skipping what is hidden or disabled; @p from itself when
 *        nothing else in the group can take the focus
 *
 * A group runs from a control with WS_GROUP to the next one. With no
 * @p from, the dialog's first control is where the search starts.
 */
uint32_t user32_next_group_item(uint32_t dialog, uint32_t from, bool backwards);

/**
 * @brief DefDlgProcA's work: the window's DLGPROC, then the default
 */
uint32_t user32_dialog_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                 uint32_t wparam, uint32_t lparam);

/**
 * @brief A WM_ERASEBKGND's work with a brush: the DC's clip filled with its colour
 *
 * @return Whether it was filled
 */
bool user32_erase_with(const GuiCall *call, uint32_t hwnd, uint32_t hdc, uint32_t brush);

/**
 * @brief Hide a window as SetWindowPos(SWP_HIDEWINDOW | SWP_NOACTIVATE) does,
 *        with no WM_SHOWWINDOW, handing the activation on
 */
void user32_hide_quietly(const GuiCall *call, uint32_t hwnd);

/** @brief ShowWindow's work, WH_CBT's leave asked too; its answer */
BOOL user32_show_command(const GuiCall *call, uint32_t hwnd, LONG command);

/** @brief A top-level window made minimized or maximized becomes that, before it is shown */
void user32_zoom_new_window(const GuiCall *call, uint32_t hwnd);

/** @brief A child made minimized or maximized becomes that, before it is shown */
void user32_zoom_new_child(const GuiCall *call, uint32_t hwnd);

/** @brief Hide a window as ShowWindow(SW_HIDE) does */
void user32_hide_window(const GuiCall *call, uint32_t hwnd);

/** @brief Show a window as ShowWindow(SW_SHOWNOACTIVATE) does */
void user32_show_window_inactive(const GuiCall *call, uint32_t hwnd);

/**
 * @brief GetMessageA's work without the wait: the next message, or false
 *        when there is none now
 */
bool user32_take_message(GuiCall *call, MSG *message_out);

/**
 * @brief A scroll bar changed by the kernel's own controls, as SetScrollInfo
 *        with redraw changes it: shown, hidden or drawn
 */
void user32_scroll_change(const GuiCall *call, uint32_t hwnd, uint32_t bar,
                          const GuiScrollChange *change);

/**
 * @brief A window's bars shown or hidden by their style bits, its frame made
 *        again once for both
 *
 * @return false when nothing changed
 */
bool user32_show_scroll_bars(const GuiCall *call, uint32_t hwnd, uint32_t bits, bool shown);

/** @brief A whole client scrolled with every child of it, as ScrollWindow does */
void user32_scroll_children(const GuiCall *call, uint32_t hwnd, int32_t dx, int32_t dy);

/**
 * @brief A combo box's list selects nothing any more, and gets no message for it
 */
void user32_listbox_unselect(uint32_t hwnd);

/**
 * @brief The LISTBOX class's procedure
 */
uint32_t user32_listbox_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                  uint32_t wparam, uint32_t lparam);

/**
 * @brief LB_DIR, served on its own: the drive read first, then the items added
 *        under a gateway of its own (dir_list.c)
 *
 * @param arguments hwnd, message, wParam, lParam, as the class procedure got them
 */
uint32_t user32_list_directory(const uint32_t arguments[4]);

/**
 * @brief One item LB_DIR lists, added to a box of strings
 *
 * @param placed Whether a sorted box puts it in LB_DIR's order (files, then
 *        folders); a drive is added at the end
 * @return Its index, or LB_ERR or LB_ERRSPACE
 */
int32_t user32_listbox_add_listed(const GuiCall *call, uint32_t hwnd, const char *text,
                                  bool placed);

/**
 * @brief A list box's items go with its window, or with its process
 */
void user32_listbox_forget(uint32_t hwnd);
void user32_listbox_release_owner(uint32_t pid);
uint32_t user32_listbox_live(void);

/** @brief A list box made a combo box's list: it tells the combo box, which tells its parent */
void user32_listbox_attach(uint32_t hwnd, uint32_t combo);

/**
 * @brief SHELL32's folder tree's procedure (ADR-240, tree.c)
 */
uint32_t user32_tree_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                               uint32_t wparam, uint32_t lparam);

/**
 * @brief A tree's items go with its window, or with its process
 */
void user32_tree_forget(uint32_t hwnd);
void user32_tree_release_owner(uint32_t pid);
uint32_t user32_tree_live(void);

/**
 * @brief TVM_INSERTITEMA from the kernel: an item under @p parent after
 *        @p after, as gui_tree_insert takes them
 *
 * @return Its handle, or 0
 */
uint32_t user32_tree_insert(const GuiCall *call, uint32_t hwnd, uint32_t parent, uint32_t after,
                            const GuiTreeNew *item);

/**
 * @brief TVM_SELECTITEM's caret from the kernel, its parent told as a
 *        program's TVM_SELECTITEM tells it
 */
bool user32_tree_select(const GuiCall *call, uint32_t hwnd, uint32_t item);

/**
 * @brief TVM_EXPAND from the kernel, its parent told as a program's
 *        TVM_EXPAND tells it
 */
bool user32_tree_expand(const GuiCall *call, uint32_t hwnd, uint32_t item, uint32_t action);

/**
 * @brief TVM_GETNEXTITEM from the kernel
 */
uint32_t user32_tree_next(uint32_t hwnd, uint32_t item, uint32_t relation);

/**
 * @brief An item's value (its TVITEM lParam), or 0 for an item that is none
 */
bool user32_tree_param(uint32_t hwnd, uint32_t item, uint32_t *param_out);

/* What a combo box reads of its list without sending it anything. */
int32_t user32_listbox_selection(uint32_t hwnd);
uint32_t user32_listbox_count(uint32_t hwnd);
int32_t user32_listbox_item_height(uint32_t hwnd);

/**
 * @brief Every row of a combo box's list as high as its owner said
 */
void user32_listbox_set_row_height(uint32_t hwnd, int32_t height);

/**
 * @brief How high a list box is that keeps the whole rows of @p height, its frame counted
 *
 * @p height itself for a box that does not keep to whole rows.
 */
int32_t user32_listbox_cut_height(uint32_t hwnd, int32_t height);

/**
 * @brief An item's value, or CB_ERR's for a bad index
 */
uint32_t user32_listbox_item_data(uint32_t hwnd, int32_t index);
bool user32_listbox_item_text(uint32_t hwnd, int32_t index, char *out, uint32_t size);

/* The combo boxes' state, kept beside the windows and freed with them. */
void user32_combo_forget(uint32_t hwnd);
void user32_combo_release_owner(uint32_t pid);
uint32_t user32_combo_live(void);

/** @brief Whether a combo box's list is down */
bool user32_combo_dropped(uint32_t combo);

/**
 * @brief Whether a combo box is CBS_SIMPLE, its list always there
 */
bool user32_combo_simple(uint32_t combo);

/** @brief A combo box's list lost its selected item: the box shows the selection there is now */
void user32_combo_selection_gone(const GuiCall *call, uint32_t combo);

/*
 * What a combo box tells its dropped list, Windows 95's own messages: start
 * following the pointer, which takes the capture, and stop, which lets it go
 * (Q33COMBO, btn_click and find: WM_USER+0x30 and WM_USER+0x31).
 */
#define USER32_LIST_FOLLOW_BEGIN (WM_USER + 0x30U)
#define USER32_LIST_FOLLOW_END (WM_USER + 0x31U)
/* What a combo box's edit tells its box as it loses the focus (Q33COMBO, focus: WM_USER+0x24). */
#define USER32_COMBO_EDIT_LEFT (WM_USER + 0x24U)
/* What a combo box tells its list as the box gains or loses the focus (Q33COMBO, focus). */
#define USER32_LIST_FOCUS_GAINED 0x01A3U
#define USER32_LIST_FOCUS_LOST 0x01A4U

/**
 * @brief A combo box's list is done with: an item chosen in it, or a press
 *        outside it; the list goes up and the combo box tells its parent
 */
void user32_combo_list_done(const GuiCall *call, uint32_t combo, bool chosen);

/**
 * @brief An edit inside a combo box hands its list the keys that work it
 *        (WM_KEYDOWN or WM_SYSKEYDOWN); true when it did
 */
bool user32_combo_edit_key(const GuiCall *call, uint32_t edit, uint32_t message, uint32_t vk);

/**
 * @brief An edit inside a combo box hands its box Enter and Escape typed
 *        while the list is down; true for either key typed in such an edit
 */
bool user32_combo_edit_char(const GuiCall *call, uint32_t edit, uint32_t character);

/**
 * @brief What a combo box's edit adds to its WM_GETDLGCODE: Enter and Escape
 *        while the list is down, asked of the box; 0 for any other edit
 *
 * @param lparam The MSG the code is asked for, or 0
 */
uint32_t user32_combo_edit_dialog_code(const GuiCall *call, uint32_t edit, uint32_t lparam);

/** @brief F4 reached a combo box's list: the list drops, or goes up chosen */
void user32_combo_flip(const GuiCall *call, uint32_t combo);

/**
 * @brief A key moved the selection of a combo box's dropped list: the
 *        CBN_SELCHANGE that follows leaves the list down
 */
void user32_combo_keep_open(uint32_t combo);

/**
 * @brief How far WM_MOUSEWHEEL scrolls one of the system's own controls
 *
 * @param wparam The message's
 * @param page How many steps the control shows
 * @param[out] steps_out The steps, below 0 for up or left; 0 while the turn
 *             is short of a notch
 * @return false while Shift or Ctrl is held: the control does not scroll then,
 *         and passes the message on (PROVISIONAL)
 */
bool user32_wheel_steps(uint32_t wparam, int32_t page, int32_t *steps_out);

/** @brief A combo box's edit, or 0 for CBS_DROPDOWNLIST */
uint32_t user32_combo_edit(uint32_t combo);

/** @brief Whether a combo box has CB_SETEXTENDEDUI */
bool user32_combo_extended_ui(uint32_t combo);

/**
 * @brief Whether a window is one of MessageBoxA's boxes, or a box the system
 *        made from its own template (user32_system_box)
 */
bool user32_is_message_box(uint32_t hwnd);

/** @brief The window a message box was opened over, or 0; 0 too for any other window */
uint32_t user32_message_box_owner(uint32_t hwnd);

/**
 * @brief Four of a window's extra bytes from @p offset, or 0 past the class's cbWndExtra
 */
uint32_t user32_window_extra(const GuiWindow *window, uint32_t offset);

/**
 * @brief Give back the reference a property set by name held on its global atom
 */
void user32_release_property_atom(uint16_t atom);

/**
 * @brief Set four of a window's extra bytes, if the class's cbWndExtra holds them
 */
void user32_set_window_extra(GuiWindow *window, uint32_t offset, uint32_t value);

/**
 * @brief IsDialogMessageA's work: 0 not the dialog's, 1 taken, 2 to dispatch
 *
 * @param message_address The message in the program's memory, for
 *        WM_GETDLGCODE's lParam, or 0 when there is none
 */
uint32_t user32_dialog_key(const GuiCall *call, uint32_t dialog, const MSG *message,
                           uint32_t message_address);

/* The dialog class's name and atom, Windows 95's: the name is the atom's number. */
#define USER32_DIALOG_CLASS "#32770"
#define USER32_DIALOG_ATOM 32770U
/* The list box's, numbered as a dialog template names it (PROVISIONAL). */
#define USER32_LISTBOX_ATOM 0x0083U
/* The scroll bar's and the combo box's likewise, and the combo box's list's next (PROVISIONAL). */
#define USER32_SCROLLBAR_ATOM 0x0084U
#define USER32_COMBOBOX_ATOM 0x0085U
#define USER32_COMBOLBOX_ATOM 0x0086U
/* DDEML's classes, Windows 95's names (Q93DDE own, cwin; Q119DDR ack0); their atoms are not
 * measured. */
#define USER32_DDE_CLASS "DMGClass"
#define USER32_DDE_ATOM 0x0087U
#define USER32_DDE_CLIENT_CLASS "DMGClientClass"
#define USER32_DDE_CLIENT_ATOM 0x0088U
/* The menus' windows' class, Windows 95's name, which is its atom's number. */
#define USER32_MENU_CLASS "#32768"
#define USER32_MENU_ATOM 32768U
/* Alt+Tab's window's class, likewise (Q84SWCH, Q92END). */
#define USER32_SWITCH_CLASS "#32771"
#define USER32_SWITCH_ATOM 32771U
/*
 * SHELL32's folder tree (ADR-240): COMCTL32's class name, which a program
 * never finds, under an atom of its own (PROVISIONAL: COMCTL32's is a
 * global class's, 0xC000 and up).
 */
#define USER32_TREE_CLASS "SysTreeView32"
#define USER32_TREE_ATOM 0x0089U
/* An MDI frame's client window (Q33COMBO cls); its atom is not measured (PROVISIONAL). */
#define USER32_MDI_CLIENT_CLASS "MDIClient"
#define USER32_MDI_CLIENT_ATOM 0x008AU
/* DDEML's third class, a server's conversations. */
#define USER32_DDE_SERVER_CLASS "DMGServerClass"
#define USER32_DDE_SERVER_ATOM 0x008BU
/* What a client window posts itself to see to its scroll bars, Windows 95's own (Q40MDI mk_a). */
#define USER32_WM_MDI_BARS 0x003FU
/* What it posts itself to arrange its icons, once its bars are seen to (Q41MDIB arrange). */
#define USER32_WM_MDI_ARRANGE 0x10ADU

/** @brief Take the memory under Alt+Tab's box, at boot (ADR-218) */
bool user32_switch_boot(PhysAllocator *allocator);

/** @brief Take the memory DDEML's state starts with, at boot (ADR-208, ADR-813) */
bool user32_dde_boot(PhysAllocator *allocator);

/** @brief Take the message queues' tables, at boot (ADR-226) */
bool user32_queues_boot(PhysAllocator *allocator);

/** @brief Take what each queue's caret on the screen needs, at boot (ADR-226) */
bool user32_carets_boot(PhysAllocator *allocator);

/**
 * @brief A DDE message posted to another process's window: its block's bytes
 *        kept and the lParam made a mark of them; an acknowledgement's
 *        carried block swapped back to the one it was made from
 *
 * @return false when its block cannot be carried, and the post fails
 */
bool user32_dde_carry_post(MSG *message, uint32_t to_pid);

/**
 * @brief The post of a message user32_dde_carry_post made @p carried of is
 *        over: what it carries goes again when it @p posted nothing, and a
 *        block its receiver was to free is freed here, where it still is
 */
void user32_dde_carry_posted(const MSG *message, const MSG *carried, bool posted);

/**
 * @brief A DDE message the caller's thread takes: a carried block made again
 *        in its own Global memory, and the lParam named by it
 */
void user32_dde_carry_take(const GuiCall *call, MSG *message);

/**
 * @brief A key the caller's thread takes, acted on if it is a switching key
 *
 * @param message The key's message, changed when it is to come as another
 * @return false when nothing is delivered for it
 */
bool user32_switch_key(const GuiCall *call, MSG *message);

/**
 * @brief A key only looked at: the message user32_switch_key would make of it,
 *        and nothing done
 *
 * @return false when nothing would be delivered for it
 */
bool user32_switch_look(MSG *message);

/** @brief A hot key was pressed, which no thread takes: a Windows key held is not alone */
void user32_switch_hot_key(void);

/** @brief Activate the window Alt+Tab chose, if this thread delivered Alt's release */
void user32_switch_settle(const GuiCall *call);

/** @brief Forget a window as it goes */
void user32_switch_forget(uint32_t hwnd);

/** @brief Whether nothing is under a window among its siblings, or on the desktop */
bool user32_lowest_window(const GuiWindow *window);

/** @brief Alt+Esc's placement: @p next raised and activated, @p old put at the bottom */
void user32_cycle_windows(const GuiCall *call, uint32_t next, uint32_t old);

/** @brief WM_MDINEXT's: the child @p next raised, and activated, @p old put under its siblings */
void user32_cycle_children(const GuiCall *call, uint32_t next, uint32_t old);

/**
 * @brief Make the system's menu window, hidden, as the desktop is set up
 */
void user32_menu_window_boot(void);

/** @brief Whether a window is one a menu opens in (class #32768) */
bool user32_is_menu_window(const GuiWindow *window);

/**
 * @brief A window for a menu level of the caller's thread, owned by @p owner
 *
 * With @p system the system's own window when it is free, else one made
 * for it; it is shown with user32_menu_window_show.
 * @return The window, or 0 when no window could be made
 */
uint32_t user32_menu_window_take(const GuiCall *call, uint32_t owner, bool system);

/** @brief Show a menu window at @p rect, showing @p menu with nothing selected */
void user32_menu_window_show(uint32_t hwnd, RECT rect, uint32_t menu);

/** @brief Keep which item a menu window shows selected, for its WM_PAINT */
void user32_menu_window_select(uint32_t hwnd, uint32_t position);

/**
 * @brief A level's window done with: the system's hidden and no thread's
 *        again, with its rectangle kept; any other destroyed
 *
 * What it covered is the caller's to put back.
 */
void user32_menu_window_give_back(uint32_t hwnd);

/**
 * @brief The system's menu window given back when the process or the thread
 *        whose menu it shows ends, the other then 0; what it covered is
 *        uncovered with their windows
 */
void user32_menu_window_release(uint32_t pid, uint32_t tid);

/** @brief The menu windows' procedure (menu_window.c) */
uint32_t user32_menu_window_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                      uint32_t wparam, uint32_t lparam);

/**
 * @brief The DDEML windows' procedure: a conversation's answers and ends (dde.c)
 */
uint32_t user32_dde_procedure(GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                              uint32_t lparam);

/**
 * @brief A process's DDEML instances and conversations go, and the atoms they held
 */
void user32_dde_release_owner(uint32_t pid);

/**
 * @brief How many DDEML instances and conversations are alive
 */
uint32_t user32_dde_live(void);

/**
 * @brief The dialog class's procedure: a message box's
 */
uint32_t user32_message_box_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                      uint32_t wparam, uint32_t lparam);

/**
 * @brief A message box's whole life: made, run modally and gone
 *
 * @return The button pressed, as MessageBoxA answers it, or 0
 */
uint32_t user32_message_box(GuiCall *call, uint32_t owner, const char *text, const char *caption,
                            uint32_t type);

/* A control of a box the system makes from a template of its own, in dialog units. */
typedef struct User32BoxItem
{
    const char *class_name;
    uint32_t id;
    int16_t x;
    int16_t y;
    int16_t cx;
    int16_t cy;
    /* Its style, WS_CHILD and WS_VISIBLE aside. */
    uint32_t style;
    const char *text;
    /* Its extended style, WS_EX_NOPARENTNOTIFY aside. */
    uint32_t ex_style;
} User32BoxItem;

/*
 * What a system box does beyond OK and Cancel ending it: SHELL32's Run, Shut
 * Down and folder boxes, whose controls answer as Windows 95's do.
 */
typedef struct User32BoxHandler
{
    /* Once its controls are made, before it is shown: the states they start in. */
    void (*made)(const GuiCall *call, uint32_t box, void *context);
    /* A WM_COMMAND; true when the handler took it (user32_box_end ends the box). */
    bool (*command)(const GuiCall *call, uint32_t box, uint32_t id, uint32_t code, void *context);
    /*
     * Any message before the box's own handling: true, with what it answers,
     * when the handler took it (a control's WM_NOTIFY, a program's own
     * messages to the box).
     */
    bool (*message)(const GuiCall *call, uint32_t box, uint32_t message, uint32_t wparam,
                    uint32_t lparam, void *context, uint32_t *result_out);
    /*
     * The same message, before any gateway: what it needs read from a drive
     * is read here, as LB_DIR reads one first (the folder box's folders).
     */
    void (*prepare)(uint32_t box, uint32_t message, uint32_t wparam, uint32_t lparam,
                    void *context);
} User32BoxHandler;

/* Such a box: its frame, its controls, and a picture for one of them. */
typedef struct User32Box
{
    const char *caption;
    /* From the owner's client, as a template's dialog is placed, unless centred on the screen. */
    int16_t x;
    int16_t y;
    int16_t cx;
    int16_t cy;
    bool centred;
    uint32_t style;
    /* WS_EX_DLGMODALFRAME and WS_EX_CONTROLPARENT when 0. */
    uint32_t ex_style;
    const User32BoxItem *items;
    uint32_t count;
    /* A bit for each item made without WS_VISIBLE, by its place among the items. */
    uint32_t hidden;
    /* The item told STM_SETICON, by its place among the items, and the icon; 0 for none. */
    uint32_t icon_item;
    uint32_t icon;
    /* A picture the box paints itself where a message box paints its icon, or NULL. */
    const GfxIconImage *painted;
    /* The button Enter presses and the control first focused; OK when 0. */
    uint32_t default_id;
    uint32_t focus_id;
    /* Its owner is disabled before the box is made, not once it is. */
    bool owner_waits;
    /* Its owner is told WM_ENTERIDLE, as a dialog's is; a message box's is told nothing. */
    bool tells_idle;
    const User32BoxHandler *handler;
    void *context;
} User32Box;

/**
 * @brief End a system box with @p answer, as its OK or Cancel would
 */
void user32_box_end(uint32_t box, uint32_t answer);

/**
 * @brief A message to a system box, before any gateway: its handler's
 *        prepare, if it has one
 *
 * @param arguments hwnd, message, wParam, lParam, as the class procedure got them
 */
void user32_message_box_prepare(const uint32_t arguments[4]);

/**
 * @brief End the session as ExitWindowsEx's flags ask the windows, telling
 *        init it ends as @p how says (an INIT_SESSION_* value; ADR-203)
 *
 * @return false when a window would not let it end; otherwise the caller's
 *         process ends here with the others, and only init's call comes back
 */
bool user32_exit_windows_as(uint32_t flags, uint32_t how);

/**
 * @brief A modal box from a template the system holds, as DialogBoxIndirect
 *        would run it: ended by IDOK or IDCANCEL, whose id it answers, or 0
 *        when it could not be made
 */
uint32_t user32_system_box(GuiCall *call, uint32_t owner, const User32Box *layout);

/**
 * @brief Give back what is kept of the boxes a thread has open: it has
 *        ended, and their loops with it
 */
void user32_message_boxes_forget_thread(uint32_t tid);

/** @brief How many boxes are open */
uint32_t user32_message_boxes_live(void);

/**
 * @brief UpdateWindow: the window's WM_PAINT, then its children's, each only if owed
 */
void user32_update_family(const GuiCall *call, uint32_t hwnd);

/**
 * @brief RegisterWindowMessageA's number for a name the kernel knows, or 0
 */
uint32_t user32_register_message(const char *name);

/**
 * @brief The whole text a message box's text control draws, past its title's
 *        128 bytes.
 *
 * @param hwnd A window.
 * @return The box's laid-out text, or NULL when hwnd is not a box's text.
 */
const char *user32_message_box_text(uint32_t hwnd);

/**
 * @brief ShowWindow's showing, for a window the kernel made
 */
void user32_show(const GuiCall *call, uint32_t hwnd);

/**
 * @brief PostQuitMessage's work, for a loop the kernel runs that met WM_QUIT
 */
void user32_post_quit(const GuiCall *call, uint32_t code);

/**
 * @brief EnableWindow's work, telling the window; answers whether it was disabled
 */
bool user32_enable_window(const GuiCall *call, uint32_t hwnd, bool enable);

/**
 * @brief DefWindowProcA's SC_MOUSEMENU: the menu bar's loop, from a press on
 *        it, or the system menu's, from a press on its icon (HTSYSMENU in
 *        the command's low bits)
 */
void user32_menu_bar_track(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam);

/**
 * @brief DefWindowProcA's SC_KEYMENU on a top-level window: the menu loop
 *        from the keyboard, with Alt's character, or 0 for Alt or F10 alone
 */
void user32_menu_keyboard_track(const GuiCall *call, uint32_t hwnd, uint32_t character);

/**
 * @brief DefWindowProcA's WM_CONTEXTMENU on a caption: the system menu at a
 *        point on the screen; with @p from_task, 0x0313's from a taskbar
 */
void user32_system_menu_at(const GuiCall *call, uint32_t hwnd, int32_t x, int32_t y,
                           bool from_task);

/**
 * @brief Keep what is under a window of a CS_SAVEBITS class as it is shown
 */
void user32_save_bits(GuiWindow *window);

/**
 * @brief Put back what a window kept under it, where @p seen (what showed of
 *        it, taken before it was hidden) says it showed; false when it kept
 *        nothing, or moved since. @p owed is what is still to be painted
 *        again: the whole window when false, else the part windows under it
 *        changed meanwhile, or nothing
 */
bool user32_restore_bits(const GuiWindow *window, const GuiRegion *seen, RECT *owed);

/**
 * @brief Mark @p area of the screen, which @p window changed, stale in what a
 *        pop-up above it keeps; NULL for the desktop
 */
void user32_saved_bits_touched(const GuiWindow *window, RECT area);

/** @brief The same, in what the levels of an open menu keep (menu_track.c) */
void user32_menu_bits_touched(const GuiWindow *window, RECT area);

/**
 * @brief Whether what a window draws may lie under @p keeper: not the keeper's
 *        own, nor a window's above it; always for the desktop, NULL
 */
bool user32_lies_under(const GuiWindow *window, const GuiWindow *keeper);

/**
 * @brief A window placed anew, from @p old: a pop-up keeping bits gives its
 *        slot back, any other window marks where it was and is stale
 */
void user32_saved_bits_placed(GuiWindow *window, RECT old);

/**
 * @brief Take the pixels CS_SAVEBITS windows and menu popups keep from
 *        physical memory, once at boot; false when there was no room, and
 *        then nothing keeps what it covers
 */
bool user32_saved_bits_init(PhysAllocator *allocator);
bool user32_menu_track_init(PhysAllocator *allocator);

/**
 * @brief Take the desktop's tables, the menus' slots and items, the bitmaps'
 *        and icons' stores and the message names from physical memory, once
 *        at boot and before any program uses the window system
 */
bool user32_desktop_boot(PhysAllocator *allocator);

/** @brief @p size bytes of frames, zeroed, or NULL when there was no room */
void *user32_take_zeroed(PhysAllocator *allocator, size_t size);

bool user32_bitmap_stores_boot(PhysAllocator *allocator);

/** @brief Takes the frames the wallpaper's picture is kept in, as big as the screen (ADR-254) */
bool user32_wallpaper_boot(PhysAllocator *allocator);

/** @brief The desktop's wallpaper: its picture NULL while there is none */
const GuiWallpaper *user32_wallpaper(void);

/**
 * @brief SPI_SETDESKWALLPAPER: a bitmap file's picture as the wallpaper, or none
 *
 * @param path_pointer The program's path, "" or "(None)" for none
 * @param flags fWinIni: SPIF_UPDATEINIFILE keeps the path (ADR-254)
 * @return false, the wallpaper unchanged, when the file is not a bitmap
 */
bool user32_set_wallpaper(const char *path_pointer, uint32_t flags);

/** @brief Takes the clipboard's store for the formats other than text (ADR-249) */
bool user32_clipboard_boot(PhysAllocator *allocator);
bool user32_icon_stores_boot(PhysAllocator *allocator);
bool user32_message_names_boot(PhysAllocator *allocator);

/** @brief The slots a process's windows keep bits in, given back as it ends */
void user32_saved_bits_release(uint32_t pid);

/** @brief Whether a dropped list holds bits, for the count of live objects */
uint32_t user32_saved_bits_live(void);

/** @brief A combo box's list placed at @p rect, still hidden, without the activation */
void user32_place_dropped(const GuiCall *call, uint32_t hwnd, RECT rect);

/** @brief A combo box's list shown where it was placed, keeping what is under it */
void user32_reveal_dropped(const GuiCall *call, uint32_t hwnd);

/** @brief A combo box's list put up, what was under it back */
void user32_hide_dropped(const GuiCall *call, uint32_t hwnd);

/** @brief How many rows a window's menu bar takes, 1 for none (gui_menu_bar_rows) */
uint32_t user32_menu_bar_rows(const GuiWindow *window, RECT frame_client);

/**
 * @brief How high a window's menu bar is: 18 pixels a row and one more
 *        (Q82MEX bar_e), and nothing for a menu with nothing in it
 */
int32_t user32_menu_bar_height(const GuiWindow *window, RECT frame_client);

/**
 * @brief The menu bar's rectangle on the screen, empty for a window with none
 */
RECT user32_menu_bar_rect(const GuiWindow *window);

/**
 * @brief Draw again the menu bar items the highlight moved from and to, as
 *        they are highlighted now
 */
void user32_paint_menu_bar(const GuiCall *call, uint32_t hwnd, uint32_t left, uint32_t reached);

/**
 * @brief Draw one of a window's scroll bars again, as it is now, telling the
 *        window nothing
 */
void user32_paint_scroll_bar(uint32_t hwnd, uint32_t bar);

/* Put the cursor where the pointer is now, unless ShowCursor has hidden it. */
void user32_move_cursor(void);

/**
 * @brief Take a picture about to be freed off the screen's cursor, which shows the arrow instead
 */
void user32_cursor_image_going(const GfxIconImage *image);

/* What a text box can do now, which decides its context menu's grayed items. */
typedef struct User32EditState
{
    bool can_undo;
    /* The selection, in either order, and the text's length. */
    uint32_t start;
    uint32_t end;
    uint32_t length;
} User32EditState;

/**
 * @brief A text box's WM_CONTEXTMENU: take the focus, run its menu at the
 *        point, or at the box for -1, and send the box the command chosen
 *
 * It blocks, so it does nothing from a call that may not.
 *
 * @return 0, as Windows 95's EDIT answers
 */
uint32_t user32_edit_context_menu(const GuiCall *call, uint32_t hwnd, uint32_t lparam,
                                  const User32EditState *state);

/**
 * @brief The colour a brush paints in @p dc: a handle (stock, a system colour's
 * or a created one) or a system colour index plus one
 *
 * @param dc Whose palette a brush made with PALETTEINDEX looks in; NULL for the
 *           default one
 *
 * @return False for a brush that paints nothing or is not one
 */
bool user32_brush_color(const GuiDc *dc, uint32_t brush, GfxColor *color_out);

/*
 * What a control fills its client with, as its parent answered WM_CTLCOLOR*:
 * the brush's colour in the DC it was asked with, the system colour that stands
 * for no brush, or nothing at all for a hollow brush.
 */
typedef struct
{
    GfxColor color;
    bool hollow;
} User32Fill;

User32Fill user32_control_fill(uint32_t hdc, uint32_t brush, uint32_t system_index);

/* The arrow's cursor handle, as LoadCursorA(NULL, IDC_ARROW) answers it. */
uint32_t user32_arrow_cursor(void);

/*
 * The cursor each thread set last (its queue's, made if need be), and the
 * one the screen shows (ADR-150): the cursor of the thread whose window took
 * the pointer's last record, or the arrow over the bare desktop. A thread
 * sets its own with user32_set_cursor; it shows only while the pointer is
 * that thread's.
 */
uint32_t *user32_thread_cursor(uint32_t pid, uint32_t tid);
uint32_t user32_set_cursor(const GuiCall *call, uint32_t cursor);
void user32_pointer_taken(const GuiCall *call);
void user32_pointer_on_desktop(void);

/* WM_SETCURSOR as an edit answers it, single-line or multi-line: the I-beam over its client. */
uint32_t user32_edit_cursor(const GuiCall *call, uint32_t hwnd, uint32_t wparam, uint32_t lparam);

/*
 * Icons and cursors (icon.c, ADR-149). user32_icon_image is the picture a
 * handle names, the system's or a program's, or NULL; user32_icon_small_of
 * makes a class's small icon from its icon, the caller's; user32_icon_forget
 * destroys one of those again.
 */
const GfxIconImage *user32_icon_image(uint32_t handle);
uint32_t user32_icon_small_of(const GuiCall *call, uint32_t icon);

/*
 * The small icon a window's caption shows: its own (WM_SETICON), its big
 * one's small picture, its class's, its or its class's big one; with none at
 * all the system's logo.
 */
const GfxIconImage *user32_caption_icon(const GuiWindow *window);

/*
 * A window's extended style as its caption goes by it. A dialog's frame has no
 * icon, and its title starts at the left, unless the program gave one to the
 * window or to its class: the caption is then drawn and hit as any other
 * window's (PROVISIONAL), so a program whose main window is a dialog shows its
 * icon. What is answered here lacks WS_EX_DLGMODALFRAME for such a window;
 * user32_caption_shows_icon is whether its caption then has an icon at all.
 */
uint32_t user32_caption_ex_style(const GuiWindow *window);
bool user32_caption_shows_icon(const GuiWindow *window);

/*
 * An icon drawn over @p area, in screen coordinates, in what @p dc can reach,
 * stretched to it as DrawIconEx stretches: its mask, its image or both
 * (GFX_ICON_DRAW_*), over the brush @p ground where there is one.
 */
void user32_dc_draw_icon(GuiDc *dc, RECT area, const GfxIconImage *image, uint32_t parts_drawn,
                         const GfxBrush *ground);
void user32_icon_forget(uint32_t icon);
void user32_icons_release(uint32_t pid);

/*
 * A static control's picture, named by its text ("Q39I", or "#123" for a
 * number), from the module at @p instance: an icon as LoadIconA loads it, a
 * bitmap as LoadBitmapA does; 0 when there is none.
 */
uint32_t user32_static_icon(const GuiCall *call, uint32_t instance, const char *text);
uint32_t user32_static_bitmap(const GuiCall *call, uint32_t instance, const char *text);

/* A key press's character posted, as TranslateMessage does; false for anything but a key. */
bool user32_translate(const GuiCall *call, const MSG *message);

/* The EDIT class's procedure. */
uint32_t user32_edit_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                               uint32_t wparam, uint32_t lparam);

/*
 * The caret: made by the window with the focus, placed in its client
 * coordinates, and taken away; GetCaretPos's answer stays where it was put.
 */
/**
 * @brief A multi-line EDIT's window procedure (memo.c), which edit.c hands ES_MULTILINE boxes to
 */
uint32_t user32_memo_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                               uint32_t wparam, uint32_t lparam);

/**
 * @brief Gives a multi-line box's text back to the kernel; nothing for any other window
 */
void user32_memo_forget(uint32_t hwnd);

/**
 * @brief Gives back the text of every multi-line box a process had
 */
void user32_memo_release_owner(uint32_t pid);

/**
 * @brief How many multi-line boxes hold text, for the leak checks
 */
uint32_t user32_memo_live(void);

/**
 * @brief A multi-line box's text, cut to @p size with its NUL
 *
 * @return false for any other window
 */
bool user32_memo_text(uint32_t hwnd, char *out, uint32_t size);

/**
 * @brief A multi-line box's text into the program's buffer of @p room bytes, NUL included
 *
 * @return false for any other window
 */
bool user32_memo_copy_out(uint32_t hwnd, char *out, uint32_t room, uint32_t *length_out);

/**
 * @brief Whether @p hwnd is another process's window, whose text is only kept, never sent
 * (Q100DLGX)
 */
bool user32_text_kept_only(const GuiCall *call, uint32_t hwnd);

/**
 * @brief @p text as the window's kept text, cut to what that holds: an EDIT's apart, any other's
 * title
 */
void user32_keep_text(uint32_t hwnd, const char *text);

/**
 * @brief The window's kept text, which another process reads, "" for no window
 */
const char *user32_kept_text(uint32_t hwnd);

/**
 * @brief The program's string, or "" for NULL, as the window's kept text
 *
 * @return false when the string cannot be read
 */
bool user32_keep_program_text(uint32_t hwnd, const char *lpString);

/**
 * @brief An edit box's text from its selection's start on
 *
 * @param[out] length_out How much text there is from there
 * @return NULL for a box that is gone
 */
typedef const char *(*user32_selected_text_t)(uint32_t hwnd, uint32_t *length_out);

/**
 * @brief Text an edit box cuts or copies, put on the clipboard as the box's own
 *
 * The box opens the clipboard, empties it, which tells the owner before, and
 * becomes its owner, as a program would. That owner's code may change the
 * box, so its text is asked for only then.
 *
 * @return false while another thread has the clipboard open
 */
bool user32_clipboard_put_text(const GuiCall *call, uint32_t hwnd, user32_selected_text_t selected,
                               uint32_t length);

/**
 * @brief The clipboard's CF_TEXT for a box to paste, without its NUL
 *
 * @return NULL when it holds none, or while another thread has it open
 */
const char *user32_clipboard_text(const GuiCall *call, uint32_t *length_out);

/**
 * @brief WM_RENDERALLFORMATS for a window being destroyed while it owns the clipboard
 */
void user32_clipboard_render_all(const GuiCall *call, uint32_t hwnd);

/**
 * @brief A freed window owns nothing; the clipboard's data stays
 */
void user32_clipboard_forget(uint32_t hwnd);

/**
 * @brief An ended process owns nothing, has nothing open, and is handed nothing
 */
void user32_clipboard_release_owner(uint32_t pid);

/*
 * How many threads can have a message queue, and so a caret, at once: one for
 * every thread there can be, since each gives its queue back as it ends
 * (ADR-226).
 */
#define USER32_QUEUE_CAPACITY 64U

/**
 * @brief The caret of thread @p tid, its queue made first when @p create
 *
 * @param[out] slot_out Which of the USER32_QUEUE_CAPACITY queues holds it, or NULL
 * @return NULL when the thread has no queue and none is made
 */
GuiCaret *user32_thread_caret(uint32_t pid, uint32_t tid, bool create, uint32_t *slot_out);

/**
 * @brief The caret of queue @p slot, or NULL when no thread has it
 */
GuiCaret *user32_caret_slot(uint32_t slot);

/*
 * A text box's caret, made, moved and taken away by the window that has the
 * focus, through its thread's caret as a program's own calls would; the box
 * makes it shown.
 */
void user32_caret_create(uint32_t owner, int32_t width, int32_t height, gui_caret_kind_t kind);
void user32_caret_destroy(uint32_t owner);
void user32_caret_move(uint32_t owner, int32_t x, int32_t y);

/**
 * @brief The caret on the screen again after its thread's caret changed in @p slot
 *
 * Never called inside a drawing: it is one of its own.
 */
void user32_caret_changed(uint32_t slot);

/* A window that goes takes its thread's caret with it, if it had it; where it was is kept. */
void user32_caret_forget(uint32_t hwnd);

/* Every caret of a process's threads taken off the screen and away, before its queues go. */
void user32_carets_release(uint32_t pid);

/* Queue @p slot's caret taken off the screen, as its queue goes. */
void user32_caret_drop(uint32_t slot);

/*
 * BeginPaint hides the caret of the window it paints, and EndPaint shows it
 * again; so does a scroll bar control around a press it holds.
 */
bool user32_caret_hide_for_paint(uint32_t hwnd);
void user32_caret_show_after_paint(uint32_t hwnd);

/* Blink every caret that is due, at a safe point. */
void user32_caret_blink(void);

/*
 * The screen read under a region: the cursor and the drag outline are taken
 * off as for a drawing, the carets left as they are, since they are pixels
 * of the screen to a program that reads it (GetPixel).
 */
void user32_read_begin(const GuiRegion *region);

/* Register BUTTON, STATIC and EDIT, with no owner. */
void user32_register_system_classes(GuiClassTable *classes);

/* A string of a module's string table, cut to @p size with its NUL; false when it has none. */
bool user32_resource_text(uint32_t instance, uint16_t id, char *dest, uint32_t size);

/* The resource directory of the program's image or DLL at @p instance. */
bool user32_resources(uint32_t instance, PeResourceSource *source_out);

/* An icon group of an image read as a file, at @p size, the caller's; 0 when it has none. */
uint32_t user32_icon_from_file(const GuiCall *call, const PeResourceSource *source,
                               const PeResourceName *group, uint32_t size);

/* Whether a file's bytes start as an .ico or a .cur file's do, with a picture in it at least. */
bool user32_is_icon_file(const uint8_t *bytes, uint32_t size);

/* The picture an .ico or a .cur file has for @p side, as an icon of the caller's; 0 for none. */
uint32_t user32_icon_from_icon_file(const GuiCall *call, const uint8_t *bytes, uint32_t size,
                                    uint32_t side);

/**
 * @brief A system picture (a gfx_icon_id_t) as an icon of the caller's, at a size
 */
uint32_t user32_icon_from_system_picture(const GuiCall *call, uint32_t picture, uint32_t size);

/**
 * @brief A copy of icon @p base with system picture @p picture laid over it,
 *        @p base given back; @p base itself when either cannot be had
 */
uint32_t user32_icon_overlaid(const GuiCall *call, uint32_t base, uint32_t picture);

/* A resource name a program passed: a number, or a string copied in. */
bool user32_resource_name(const char *pointer, PeResourceName *name_out);

/* Where a resource of the module at @p instance lies. */
bool user32_resource_find(uint32_t instance, uint16_t type, const char *name,
                          PeResourceData *data_out);

/* The same, for a name already copied in. */
bool user32_resource_find_named(uint32_t instance, uint16_t type, const PeResourceName *name,
                                PeResourceData *data_out);

/* A template in the program's memory, whose end only its own fields tell. */
GuiTemplate user32_template_at(uint32_t address);

/* A menu's or dialog's template in the resources of the module at @p instance; false when none. */
bool user32_resource_template(uint32_t instance, uint16_t type, const char *name,
                              GuiTemplate *source_out);

/* The same, for a name already copied in. */
bool user32_resource_template_named(uint32_t instance, uint16_t type, const PeResourceName *name,
                                    GuiTemplate *source_out);

/* A menu loaded from the module at @p instance for the caller's process, or 0. */
uint32_t user32_load_menu(const GuiCall *call, uint32_t instance, const PeResourceName *name);

/*
 * A window's client rectangle for a window rectangle: inside the frame, below
 * any menu bar, inside the frame its procedure keeps of its own.
 */
RECT user32_client_of(const GuiWindow *window, RECT placed);

/* How much of a frame of its own a window has as it is: its bar's while it is minimized. */
const RECT *user32_own_frame(const GuiWindow *window);

/* What the window's styles, menu bar and scroll bars leave: DefWindowProcA's WM_NCCALCSIZE. */
RECT user32_styled_client_of(const GuiWindow *window, RECT placed);

/*
 * What a window is made from. The names CREATESTRUCTA points at are the
 * program's own strings, or, when @p name is set, copies of @p name and
 * @p class_name that travel with it, as a dialog's do.
 */
typedef struct User32Create
{
    uint32_t ex_style;
    const GuiClass *window_class;
    uint32_t style;
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
    uint32_t parent;
    /* A child's id, or a top-level window's menu. */
    uint32_t menu;
    uint32_t instance;
    uint32_t param;
    uint32_t name_address;
    uint32_t class_address;
    const char *name;
    const char *class_name;
    /* An MDI child's: what its CREATESTRUCTA's lpCreateParams points at; or NULL. */
    const MDICREATESTRUCTA *mdi;
    /* The child that was maximized until this one was asked for; or 0. */
    uint32_t mdi_restored;
} User32Create;

/* CreateWindowExA's work; the window, or 0. */
uint32_t user32_create_window(const GuiCall *call, const User32Create *request);

/** @brief The class a program names, by a name or an atom, from a module of its own; or NULL */
const GuiClass *user32_find_class(const GuiCall *call, const char *class_name, uint32_t instance);

/** @brief The module an instance names to USER32: the program's EXE where it is NULL */
uint32_t user32_module_of(uint32_t instance);

/* The multiple document interface (mdi.c). */
uint32_t user32_mdi_client_procedure(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                     uint32_t wparam, uint32_t lparam);

/**
 * @brief Whether a window about to be made is an MDI client's child, and how it is made then
 *
 * @param[out] request The window as it is made: its styles, its place and its
 *             id, with no class where its class has gone meanwhile
 * @param[out] told What its lpCreateParams points at, which @p request names
 */
bool user32_mdi_child_request(const GuiCall *call, const User32Create *asked, User32Create *request,
                              MDICREATESTRUCTA *told);

/**
 * @brief What an MDI client does with a child once it is made: counts it, and
 *        lists and activates one asked for @p shown
 */
void user32_mdi_child_made(const GuiCall *call, uint32_t hwnd, bool shown);

/** @brief A window that goes: a client window that kept it as its active child forgets it */
void user32_mdi_forget(uint32_t hwnd);

/**
 * @brief A client window's children tiled or cascaded, as TileWindows and CascadeWindows do
 *
 * @return How many took a place
 */
uint32_t user32_arrange_children(const GuiCall *call, uint32_t hwnd, uint32_t how, bool tiled);

/**
 * @brief A window's minimized children put in their places from the bottom left, all at once
 *
 * @return ArrangeIconicWindows' answer: how many there are
 */
uint32_t user32_arrange_icons(const GuiCall *call, uint32_t hwnd);

/* Show a window as ShowWindow does, for the caller's own window. */
void user32_show_window(const GuiCall *call, uint32_t hwnd);

/**
 * @brief A dialog shown and painted as its making ends, its template having asked for WS_VISIBLE
 */
void user32_show_window_made(const GuiCall *call, uint32_t hwnd);

/* A dialog's child with a control id, or 0. */
uint32_t user32_dialog_item(uint32_t dialog, uint32_t id);

/* DefWindowProcA, for USER32's own procedures to fall back on. */
uint32_t user32_def_window_proc(const GuiCall *call, uint32_t hwnd, uint32_t message,
                                uint32_t wparam, uint32_t lparam);

#ifdef __cplusplus
}
#endif

#endif /* _USER32_INTERNAL_H_ */
