/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_OPS_H_
#define _GUI_OPS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The operations the GUI service performs, each with the synchronization
 * classes it may use (documents/13 §3, ADR-072). They are Forever95's own
 * vocabulary, not the Win32 API: several exports may share an operation, and
 * an export may be served partly in USER32's own code. Their numbers are
 * private to one build and are never an ABI; a future transport keeps the
 * classes, not the numbers.
 *
 * The gateway holds every operation to its classes: only a blocking wait may
 * block, and only a client callback may run program code.
 */
typedef enum
{
    GuiClassSyncQuery = 1U << 0,
    GuiClassSyncMutation = 1U << 1,
    GuiClassAsyncPost = 1U << 2,
    GuiClassBlockingWait = 1U << 3,
    GuiClassClientCallback = 1U << 4
} gui_op_class_t;

#define GUI_OPS(X)                                                                                 \
    X(GuiOpRegisterClass, GuiClassSyncMutation)                                                    \
    X(GuiOpCreateWindow, GuiClassSyncMutation | GuiClassClientCallback)                            \
    X(GuiOpDestroyWindow, GuiClassSyncMutation | GuiClassClientCallback)                           \
    X(GuiOpShowWindow, GuiClassSyncMutation | GuiClassClientCallback)                              \
    X(GuiOpUpdateWindow, GuiClassClientCallback)                                                   \
    X(GuiOpGetMessage, GuiClassBlockingWait | GuiClassClientCallback)                              \
    X(GuiOpTranslateMessage, GuiClassAsyncPost)                                                    \
    X(GuiOpDispatchTarget, GuiClassSyncQuery)                                                      \
    X(GuiOpPostQuit, GuiClassSyncMutation)                                                         \
    X(GuiOpDefWindowProc, GuiClassSyncMutation | GuiClassClientCallback)                           \
    X(GuiOpTrack, GuiClassSyncMutation | GuiClassBlockingWait | GuiClassClientCallback)            \
    X(GuiOpGetClientRect, GuiClassSyncQuery)                                                       \
    X(GuiOpBeginPaint, GuiClassSyncQuery | GuiClassSyncMutation | GuiClassClientCallback)          \
    X(GuiOpEndPaint, GuiClassSyncMutation)                                                         \
    X(GuiOpSetTimer, GuiClassSyncMutation)                                                         \
    X(GuiOpKillTimer, GuiClassSyncMutation)                                                        \
    X(GuiOpLoadCursor, GuiClassSyncQuery)                                                          \
    X(GuiOpPostMessage, GuiClassAsyncPost)                                                         \
    X(GuiOpInvalidate, GuiClassSyncMutation)                                                       \
    X(GuiOpTextOut, GuiClassSyncMutation)                                                          \
    X(GuiOpClassProbe, GuiClassSyncQuery)                                                          \
    X(GuiOpIsWindow, GuiClassSyncQuery)                                                            \
    X(GuiOpGetWindowRect, GuiClassSyncQuery)                                                       \
    X(GuiOpGetTopWindow, GuiClassSyncQuery)                                                        \
    X(GuiOpMoveWindow, GuiClassSyncMutation | GuiClassClientCallback)                              \
    X(GuiOpSetWindowText, GuiClassSyncMutation | GuiClassBlockingWait | GuiClassClientCallback)    \
    X(GuiOpClassProcedure, GuiClassSyncMutation | GuiClassClientCallback)                          \
    X(GuiOpMouseEvent, GuiClassAsyncPost)                                                          \
    X(GuiOpGetFocus, GuiClassSyncQuery)                                                            \
    X(GuiOpSetFocus, GuiClassSyncMutation | GuiClassClientCallback)                                \
    X(GuiOpGetKeyState, GuiClassSyncQuery)                                                         \
    X(GuiOpKeybdEvent, GuiClassAsyncPost)                                                          \
    X(GuiOpGdiObject, GuiClassSyncMutation)                                                        \
    X(GuiOpDraw, GuiClassSyncMutation)                                                             \
    X(GuiOpGetPixel, GuiClassSyncQuery)                                                            \
    X(GuiOpGetDC, GuiClassSyncMutation)                                                            \
    X(GuiOpReleaseDC, GuiClassSyncMutation)                                                        \
    X(GuiOpGetWindowText, GuiClassSyncQuery | GuiClassClientCallback)                              \
    X(GuiOpGetCaretPos, GuiClassSyncQuery)                                                         \
    X(GuiOpSendMessage, GuiClassSyncMutation | GuiClassBlockingWait | GuiClassClientCallback)      \
    X(GuiOpDialogMessage, GuiClassSyncMutation | GuiClassAsyncPost | GuiClassClientCallback)       \
    X(GuiOpPeekMessage, GuiClassSyncMutation | GuiClassClientCallback)                             \
    X(GuiOpQuery, GuiClassSyncQuery)                                                               \
    X(GuiOpCapture, GuiClassSyncMutation | GuiClassClientCallback)                                 \
    X(GuiOpLoadResource, GuiClassSyncMutation)                                                     \
    X(GuiOpTranslateAccelerator, GuiClassSyncQuery | GuiClassClientCallback)                       \
    X(GuiOpMenu, GuiClassSyncMutation)                                                             \
    X(GuiOpCreateDialog, GuiClassSyncMutation | GuiClassClientCallback)                            \
    X(GuiOpDialogItem, GuiClassSyncMutation | GuiClassBlockingWait | GuiClassClientCallback)       \
    X(GuiOpCursor, GuiClassSyncMutation)                                                           \
    X(GuiOpEnableWindow, GuiClassSyncMutation | GuiClassClientCallback)                            \
    X(GuiOpMessageBox,                                                                             \
      GuiClassSyncMutation | GuiClassAsyncPost | GuiClassBlockingWait | GuiClassClientCallback)    \
    X(GuiOpWindowLong, GuiClassSyncQuery | GuiClassSyncMutation)                                   \
    X(GuiOpWindowStyle, GuiClassSyncMutation | GuiClassClientCallback)                             \
    X(GuiOpActivate, GuiClassSyncMutation | GuiClassClientCallback)                                \
    X(GuiOpScrollBar, GuiClassSyncMutation | GuiClassClientCallback)                               \
    X(GuiOpClipboard, GuiClassSyncMutation | GuiClassClientCallback)                               \
    X(GuiOpDde,                                                                                    \
      GuiClassSyncMutation | GuiClassAsyncPost | GuiClassBlockingWait | GuiClassClientCallback)    \
    X(GuiOpDialogBox,                                                                              \
      GuiClassSyncMutation | GuiClassAsyncPost | GuiClassBlockingWait | GuiClassClientCallback)    \
    X(GuiOpFindWindows, GuiClassSyncQuery | GuiClassClientCallback)                                \
    X(GuiOpEnumFonts, GuiClassSyncQuery | GuiClassClientCallback)                                  \
    X(GuiOpCaret, GuiClassSyncMutation)                                                            \
    X(GuiOpRedrawWindow, GuiClassSyncMutation | GuiClassClientCallback)                            \
    X(GuiOpScrollWindow, GuiClassSyncMutation | GuiClassClientCallback)                            \
    X(GuiOpDeferWindowPos, GuiClassSyncMutation)                                                   \
    X(GuiOpLineDda, GuiClassSyncQuery | GuiClassClientCallback)                                    \
    X(GuiOpKeyboardState, GuiClassSyncQuery | GuiClassSyncMutation)                                \
    X(GuiOpHook, GuiClassSyncMutation)                                                             \
    X(GuiOpMsgFilter, GuiClassSyncQuery | GuiClassClientCallback)                                  \
    X(GuiOpGrayString, GuiClassSyncMutation | GuiClassClientCallback)                              \
    X(GuiOpSetParent, GuiClassSyncMutation | GuiClassClientCallback)                               \
    X(GuiOpConsoleKey, GuiClassSyncQuery)                                                          \
    X(GuiOpHotKey, GuiClassSyncMutation)                                                           \
    X(GuiOpAttachInput, GuiClassSyncMutation)                                                      \
    X(GuiOpSettings, GuiClassSyncMutation)                                                         \
    X(GuiOpShowWindowWait, GuiClassSyncMutation | GuiClassBlockingWait | GuiClassClientCallback)   \
    X(GuiOpInputIdle, GuiClassSyncQuery | GuiClassBlockingWait)                                    \
    X(GuiOpQueueStatus, GuiClassSyncQuery | GuiClassSyncMutation)                                  \
    X(GuiOpMsgWait, GuiClassSyncQuery | GuiClassSyncMutation | GuiClassBlockingWait)               \
    X(GuiOpMetafile, GuiClassSyncQuery | GuiClassClientCallback)                                   \
    X(GuiOpSystemModal, GuiClassSyncQuery | GuiClassSyncMutation)                                  \
    X(GuiOpDisplayChange, GuiClassSyncMutation | GuiClassClientCallback)                           \
    X(GuiOpDrawCaption, GuiClassSyncMutation | GuiClassClientCallback)                             \
    X(GuiOpSystemColors, GuiClassSyncMutation | GuiClassClientCallback)

#define GUI_OP_ENUM(op, classes) op,

typedef enum
{
    GUI_OPS(GUI_OP_ENUM) GuiOpCount
} gui_op_t;

/**
 * @brief The operation's name, for panics and traces
 */
const char *gui_op_name(gui_op_t op);

/**
 * @brief The classes the operation may use, a mask of gui_op_class_t
 */
uint32_t gui_op_classes(gui_op_t op);

/**
 * @brief Whether the operation may block its caller
 */
bool gui_op_may_block(gui_op_t op);

/**
 * @brief Whether the operation may run program code before it returns
 */
bool gui_op_may_call_back(gui_op_t op);

/**
 * @brief The operation a window procedure's entry takes for @p message
 *
 * A press on a frame, a system command and a context menu may each run a
 * modal loop, which blocks, and so may a press on a control that tracks the
 * pointer itself in one, as a scroll bar does; every other message takes
 * @p otherwise.
 *
 * @param tracks_presses Whether the window's class runs a loop for its presses
 */
gui_op_t gui_op_for_procedure(uint32_t message, bool tracks_presses, gui_op_t otherwise);

/* Windows 95's message for a window's system menu from a taskbar's button. */
#define GUI_WM_POPUPSYSTEMMENU 0x0313U

#ifdef __cplusplus
}
#endif

#endif /* _GUI_OPS_H_ */
