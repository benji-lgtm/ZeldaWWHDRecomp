// SPDX-License-Identifier: MPL-2.0
// Link stubs for the guest-mods tests (guest_hooks_test, guest_mods_editor_test, guest_mods_no_hooks_test):
// the built-in mods guest_mods.cpp starts (equipment, Gear tab, Heat tunic, treasure, map pins), not under test.
#include "mods/actor_model_cache.h"
#include "mods/equipment.h"
#include "mods/gear_tab.h"
#include "mods/heat_tunic.h"
#include "mods/map_pins.h"
#include "mods/mod_stages.h"
#include "mods/story_item_models.h"
#include "mods/treasure.h"

extern const unsigned char wwhd_hylian_shield_glb[1] = {};
extern const unsigned char wwhd_hylian_shield_png[1] = {};
extern const unsigned long wwhd_hylian_shield_glb_size = 0;
extern const unsigned long wwhd_hylian_shield_png_size = 0;
namespace actor_model_cache { bool register_external(const std::string&, const std::string&, unsigned) { return false; } }
namespace equipment {
void install(void (*)(Cpu*, uint32_t), void (*)(uint32_t, void (*)(Cpu*))) {}
void set_shield_model(const std::string&) {}
}
namespace gear_tab { bool configure(const std::filesystem::path&) { return false; } void set_after_assign(void (*)(Cpu*)) {} void state_loaded() {} }
namespace heat_tunic {
bool enabled() { return false; }
void declare(const std::string&) {}
void install(void (*)(Cpu*, uint32_t), void (*)(uint32_t, void (*)(Cpu*))) {}
}
namespace map_pins { bool enabled() { return false; } }
namespace mod_stages { std::string resolve(const std::string& reference) { return reference; } }
namespace story_item_models { bool declare_archive(const std::string&) { return false; } }
namespace treasure {
bool enabled() { return false; }
void install(void (*)(Cpu*, uint32_t), void (*)(uint32_t, void (*)(Cpu*))) {}
}
