/**
 * mkb_input.h -- mouse + keyboard as a virtual Xbox gamepad.
 *
 * The goal: let a recompiled title be played like a native PC FPS --
 * raw mouse deltas drive the aim stick, WASD drives movement, mouse
 * buttons drive the triggers -- regardless of which path the title
 * takes to read its pad (the emulated USB device or the kernel's
 * XInput ordinals), because the merge happens in xbox_InputGetState,
 * which both go through.
 *
 * All knobs are env vars and an optional mkb.ini, so no rebuild is
 * needed to tune the feel:
 *
 *   RECOMP_MKB=0|1          master switch          (default off, opt-in)
 *   RECOMP_MKB_SENS=f       mouse sensitivity      (default 1.0)
 *   RECOMP_MKB_FULL_CPS=n   mouse counts per second for a full stick
 *                           throw                  (default 2000)
 *   RECOMP_MKB_DZ=f         assumed game deadzone  (default 0.18)
 *   RECOMP_MKB_ACC=f        aim acceleration       (default 1.0 = off)
 *   RECOMP_MKB_INVERT_Y=1   invert vertical aim    (default off)
 *   RECOMP_MKB_INI=path     the layout file (default mkb.ini beside the .exe)
 *
 * mkb.ini: "setting = value" lines, '#' or ';' comments. The settings above
 * by their short names (sens, full_cps, dz, acc, invert_y), plus
 * window_ms, wheel_ms, mouse_stick (right, left, none), aim_control (a
 * control name, or an action as "+aim"), diagonal (round, full), and one
 * line per pad control
 * listing up to four keys:
 *
 *   right_trigger = mouse1
 *   left_stick_up = w, up
 *   dpad_right    = wheeldown          (wheelup/wheeldown: one press a step;
 *   dpad_up       = aim+wheelup         aim+...: while aim_control is held)
 *
 * Control names as input_map.c lists them (a, b, x, y, black, white,
 * left_trigger, dpad_up, start, back, left_thumb, left_stick_up, ...); key
 * names as input_map.c reads them (w, space, lctrl, escape, mouse1-5, f1).
 * A "[name]" line starts a section for the executable called name only
 * ("[*]" for all), so a title's second .exe can have its own layout. A file
 * replaces the built-in layout; without one it is WASD, mouse aim, mouse 1/2
 * on the triggers and Space, R, E, Q, F on A, X, B, White, Black.
 *
 * F9 toggles mouse/keyboard capture at runtime. Capture is only
 * applied while the recompiled game's process has the foreground
 * window, so the mouse keeps working normally in other apps. While it is
 * on, RECOMP_KEYBOARD's key map stands aside (xinput_device.c).
 */

#ifndef XBOXRECOMP_MKB_INPUT_H
#define XBOXRECOMP_MKB_INPUT_H

#include <stdint.h>
#include "xinput_xbox.h"

#ifdef __cplusplus
extern "C" {
#endif

/* True when the layer is enabled (RECOMP_MKB not "0"). Cheap; cached. */
int mkb_enabled(void);

/*
 * Merge the mouse+keyboard virtual pad on top of *pState, in place.
 * Buttons OR in, analog buttons take the larger value, and each stick
 * takes whichever source is deflected further -- the mouse's aim stick
 * while it moves. dwPacketNumber moves whenever the virtual pad changes,
 * releases included, so a title watching for edges sees them.
 *
 * Returns 1 when the virtual pad is active and produced a usable
 * state (so a caller treating "no host pad" as an error can still
 * report a connected controller), 0 otherwise.
 */
int mkb_merge(DWORD dwPort, XBOX_INPUT_STATE *pState);

/*
 * Direct mouse look, the way PC shooters turn: the view angle changes by
 * the mouse counts since the last call, sensitivity * m_yaw (m_pitch)
 * degrees per count, with no stick, deadzone or speed curve in between.
 * For a title hook that adds the result to the view angles itself, once
 * a frame. Yaw is positive to the right, pitch positive looking up.
 * mkb.ini: sensitivity (default 2.0), m_yaw and m_pitch (0.022), invert_y.
 *
 * Returns 1 when the mouse is captured and the game in the foreground.
 * Counts that pile up between calls more than 100 ms apart are dropped.
 */
int mkb_mouse_look(double *yaw_deg, double *pitch_deg);

/*
 * Title actions: an mkb.ini line "+name = keys" (up to four, as for a pad
 * control; the PC versions' names read best: +forward, +moveleft, ...)
 * gives a key list a title hook asks about by name, for input the title
 * takes past its pad and control scheme -- moving with WASD whichever
 * stick the player's scheme gives that job. Keys bound to an action are
 * usually left off the pad controls. The wheel names bind here as well, a
 * step reading as held for wheel_ms, the aim+ ones while aim_control is.
 *
 * Returns 1 while one of the action's keys is held or its wheel step
 * plays, the layer captured and the game in the foreground; 0 otherwise,
 * and for an unknown name.
 */
int mkb_action(const char *name);

/*
 * A pointer for a title's menus: while a title hook calls mkb_pointer_show()
 * every frame, the window's own cursor shows over the game, still confined
 * to it, and the title reads where it is with xbox_FramebufferWindowPointer
 * (video_player.h). A quarter second without a call hides it again.
 * RECOMP_MKB_CURSOR names a .cur file to show instead of the window's own.
 * mkb_pointer_click() is the left button, held, under the same conditions
 * as mkb_action.
 */
void mkb_pointer_show(void);
int mkb_pointer_click(void);

/*
 * Aiming as the title sees it: while a title hook calls mkb_title_aiming()
 * every frame, the wheel takes its "aim+" bindings as if aim_control were
 * held -- a zoom on the wheel alone while the title's own aim is on, however
 * it was switched on. A quarter second without a call ends it.
 */
void mkb_title_aiming(void);

/*
 * For a title's prompts. mkb_in_use() is 1 while the keyboard and mouse
 * were what the player used last -- a key, a mouse button, the wheel or
 * the mouse moving -- and 0 once a pad's button, trigger or stick (past a
 * firm push) was; it starts at 1, and is 0 while the layer is off or
 * released (F9). mkb_bound_key() names the n-th key (0 first) mkb.ini
 * binds to an action ("+menu_accept") or a pad control ("a", "dpad_up"),
 * by its canonical name ("enter", "mouse1"); NULL past the last.
 */
int mkb_in_use(void);
const char *mkb_bound_key(const char *name, int n);

/*
 * Waiting for a key to bind, for a title's own controls page:
 * mkb_capture_start(1) listens and forgets what was pressed before,
 * mkb_capture_start(0) stops. While listening, mkb_capture_key() returns the
 * first key or mouse button that went down since (its virtual key; Shift,
 * Ctrl and Alt by their side, VK_LSHIFT...) or wheel step
 * (MKB_CAPTURE_WHEEL_UP/DOWN), once, and 0 while there was none. F9 is the
 * layer's own and never comes; nor does anything pressed while the game is
 * not in the foreground. The key still acts as bound meanwhile: the title
 * keeps its own actions off while it listens.
 */
#define MKB_CAPTURE_WHEEL_UP   0x100
#define MKB_CAPTURE_WHEEL_DOWN 0x101
void mkb_capture_start(int on);
/* mkb.ini read again (a game's settings page changed it), on the polling
 * thread between polls. */
void mkb_reload(void);
int mkb_capture_key(void);

/*
 * For the game window's procedure: its losing the focus frees the pointer
 * and stands the layer aside, the window in front again or not -- its
 * caption and frame then work as any window's -- until a click in its
 * client area, which the title does not see.
 */
void mkb_window_focus_lost(void);
void mkb_window_click(void);

#ifdef __cplusplus
}
#endif

#endif /* XBOXRECOMP_MKB_INPUT_H */
