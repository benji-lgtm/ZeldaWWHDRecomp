// SPDX-License-Identifier: MPL-2.0
// no_gamepad.h: the No GamePad (PC mode) rules.
#include "no_gamepad.h"

#include <cassert>
#include <cstdio>

using namespace no_gamepad;

int main() {
    // default: on for a new desktop install; off on Android and for an existing install (settings saved before)
    assert(default_on(true, false) && !default_on(true, true) && !default_on(false, false) && !default_on(false, true));
    // start: the saved choice wins either way
    assert(start_on(true, true, false, true) && !start_on(true, false, true, false));
    assert(start_on(false, false, true, false) && !start_on(false, false, true, true) && !start_on(false, false, false, false));
    // on: always the Pro Controller and no title question, whatever is asked or set
    assert(pro_controller(true, false) && pro_controller(true, true));
    assert(skip_controller_selection(true, false) && skip_controller_selection(true, true));
    // off: the player's choices as they are
    assert(!pro_controller(false, false) && pro_controller(false, true));
    assert(!skip_controller_selection(false, false) && skip_controller_selection(false, true));
    // the GamePad picture: never shown while on
    assert(!gamepad_picture_shown(true, true) && !gamepad_picture_shown(true, false));
    assert(gamepad_picture_shown(false, true) && !gamepad_picture_shown(false, false));
    // the pause menu's Options > Controller row: hidden in PC mode and in one screen's Off-TV Play
    assert(hide_options_controller(true, false) && hide_options_controller(false, true));
    assert(!hide_options_controller(false, false));
    // the flag
    assert(!on());
    g_on = true;
    assert(on());
    std::puts("no_gamepad: ok");
    return 0;
}
