// SPDX-License-Identifier: MPL-2.0
// Built-in mod "Map pins" (map_pins.h): the pins of the save in play, as the Sea Chart's rings.
#include "map_pins.h"

#include <atomic>
#include <cstdlib>
#include <string>

#include "../runtime.h"
#include "game_progress_host.h"
#include "story_chart.h"
#include "story_store.h"

namespace map_pins {
namespace {
const char* const kOwner = "map-pins";  // (its world markers in story_chart)
std::atomic<bool> g_on{[] { const char* e = std::getenv("WWHD_MOD_MAP_PINS"); return e && *e == '1'; }()};
std::vector<Pin> g_shown;  // published (game thread)
bool g_any = false;        // something is published

void publish(const std::vector<Pin>& pins) {
    if (pins == g_shown && g_any == !pins.empty()) return;
    std::vector<story_chart::WorldMarker> m;
    for (size_t i = 0; i < pins.size(); i++) {
        story_chart::WorldMarker w;
        w.id = "pin-" + std::to_string(i + 1), w.label = "Pin " + std::to_string(i + 1);
        centre(pins[i].square, w.x, w.z);
        m.push_back(w);
    }
    if (!story_chart::publish_world_markers(kOwner, m)) LOG("[pins] the sea chart has no room for %zu pins", pins.size());
    else if (!pins.empty() || g_any) LOG("[pins] %zu pin(s) on the sea chart", pins.size());
    g_shown = pins, g_any = !pins.empty();
}
}  // namespace

bool enabled() { return g_on.load(std::memory_order_relaxed); }
void set_enabled(bool on) {
    g_on.store(on, std::memory_order_relaxed);
    LOG("[pins] map pins %s", on ? "on" : "off");
}
bool ready() { return enabled() && story_store::ready() && story_chart::installed(); }

std::vector<Pin> current() {
    if (!ready() || !game_progress::save_address()) return {};
    const story_mail::Book b = story_store::book();
    return b.usable() ? read(b) : std::vector<Pin>{};
}

bool keep(const std::vector<Pin>& pins) {
    story_mail::Book b = story_store::book();
    if (!ready() || !game_progress::save_address() || !write(b, pins)) {
        LOG("[pins] the pins could not be kept (no room in the save's story record)");
        return false;
    }
    publish(pins);
    return true;
}

void service(Cpu*) {
    std::vector<Pin> pins = current();
    if (unsigned char state[GP_PLACES]; !pins.empty() && game_progress::place_states(state)) {
        const std::vector<Pin> left = without_found(pins, state);
        if (left.size() != pins.size()) {
            story_mail::Book b = story_store::book();
            if (write(b, left)) LOG("[pins] %zu pin(s) gone: their thing is found", pins.size() - left.size()), pins = left;
        }
    }
    publish(pins);
}

}  // namespace map_pins
