// SPDX-License-Identifier: MPL-2.0
// No GamePad (PC mode): the game plays like a PC or GameCube game on one screen with no Wii U GamePad at all.
// Settings > Display > "No GamePad (PC mode)", saved as noGamePad in settings.ini (WWHD_NO_GAMEPAD_MODE=0/1
// for one start, not saved). The rules here are pure (no_gamepad_test); the switches they drive:
//
// - The controller is the Pro Controller (input::set_pro_controller): the game is in its TV-UI mode
//   (hdInputManager +0x1D0 = 0), so the item menu, collection, map, Sea Chart, bag and Options are on the TV.
//   A request for the GamePad (Controls, the macOS menus) is taken as the Pro Controller while the mode is on.
// - The title's "GamePad or Pro Controller?" is skipped (controller_selection.cpp) whatever the Controls option.
// - The GamePad picture is never shown: no window, no picture-in-picture, no automatic PiP, no Cmd/Ctrl+G
//   (gfx/display_modes.cpp). The saved GamePad view is kept and is back when the mode is turned off.
// - Wii U leftovers hidden: the pause menu's Options > Controller row (one_screen.cpp's reorder), and the
//   Settings window's GamePad screen, picture-in-picture, one-screen and iPhone GamePad sections.
//
// Kept: the game's Options > Gyroscope row (the port's controller gyro reads that switch in Pro Controller
// mode, motion/game_hooks.cpp). Turning the mode off leaves the Pro Controller chosen (Controls changes it).
#pragma once
#include <atomic>

namespace no_gamepad {

// the mode as it is now (any thread)
inline std::atomic<bool> g_on{false};
inline bool on() { return g_on.load(std::memory_order_relaxed); }

// Default (user decision 2026-12-03): on for a new desktop install (macOS, Windows, Linux: no settings saved
// yet), off on Android. An existing install keeps its Wii U setup. The hosts save the start's choice, so it
// does not change once other settings are saved.
inline bool default_on(bool desktop, bool existing_install) { return desktop && !existing_install; }
// the start choice: the player's saved noGamePad (saved_set: the key holds 0 or 1) wins over the default
inline bool start_on(bool saved_set, bool saved_on, bool desktop, bool existing_install) {
    return saved_set ? saved_on : default_on(desktop, existing_install);
}

// what the host's controller choice becomes, and the title's controller question
inline bool pro_controller(bool mode_on, bool asked_pro) { return mode_on || asked_pro; }
inline bool skip_controller_selection(bool mode_on, bool option) { return mode_on || option; }
// the GamePad picture: a request to show it while the mode is on leaves it hidden
inline bool gamepad_picture_shown(bool mode_on, bool shown) { return !mode_on && shown; }
// the pause menu's Options without its Controller row (one screen's Off-TV Play hides it too)
inline bool hide_options_controller(bool mode_on, bool one_screen_active) { return mode_on || one_screen_active; }

}  // namespace no_gamepad
