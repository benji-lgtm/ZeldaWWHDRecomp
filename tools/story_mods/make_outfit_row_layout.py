#!/usr/bin/env python3
"""The Heat tunic mod's outfit row on the item menu's Items page: HeatOutfits_00.

usage: make_outfit_row_layout.py [OUT.json]   (default: runtime/assets/heat_tunic/HeatOutfits_00.json)

Three places at the bottom left of the Items page (below the bottles), one per outfit (the Hero's Clothes,
the Heat Tunic, the Pajamas). The description holds no art: the selection disc and the cursor name the
game's own textures (BtnItemIcon_00 and Cursor_00, the item screen's archives, attached at run time:
story_lyt_screen Client::game_archives); the outfits' pictures are slots of our own ("fill" textures,
transparent) the port writes at run time. Pane names are the contract with
runtime/src/mods/heat_outfit_row.cpp.
"""
import json
import os
import sys

NAME = "HeatOutfits_00"
SLOTS = 3
ICON = 128            # the picture slots' texture size (RGBA8)
ROW = (-390, -232)    # the middle place, from the screen's centre (y up): below the bottles
STEP = 104            # between places
ICON_SIZE, DISC_SIZE, CURSOR_SIZE = 88, 104, 104
NAME_Y = 70           # the selected outfit's name, above the row

T_CURSOR = "Crsor_00^t.bflim"   # Cursor_00: the menus' corner brackets
T_DISC = "ItemNow_00^t.bflim"   # BtnItemIcon_00: the round selection disc
GAME_ARCHIVES = ["Cursor_00", "BtnItemIcon_00"]

WHITE, OUTLINE = [255, 255, 255, 255], [36, 40, 60, 255]
WORN = [255, 225, 0, 255]       # the mark under the outfit Link wears: the menu's yellow


def pic(name, xy, size, material, **kw):
    p = {"type": "picture", "name": name, "size": list(size), "translate": list(xy), "material": material}
    p.update(kw)
    return p


def null(name, xy, size, children, **kw):
    p = {"type": "null", "name": name, "size": list(size), "translate": list(xy), "influence_alpha": True,
         "children": children}
    p.update(kw)
    return p


def description():
    textures = {"OutfitIcon%d_00" % i: {"fill": {"color": [0, 0, 0, 0]}, "width": ICON, "height": ICON, "format": "rgba8"}
                for i in range(SLOTS)}
    materials = {
        "M_Cursor": {"textures": [{"texture": T_CURSOR}], "black": [42, 20, 6, 0], "white": WHITE},
        "M_Disc": {"textures": [{"texture": T_DISC}], "black": [255, 255, 255, 0], "white": WHITE},
        "M_Worn": {"textures": [{"texture": T_DISC}], "black": WORN[:3] + [0], "white": WORN},
    }
    for i in range(SLOTS):
        materials["M_Icon%d" % i] = {"textures": [{"texture": "OutfitIcon%d_00" % i}]}
    places = []
    for i in range(SLOTS):
        places.append(null("N_Slot%d" % i, [(i - 1) * STEP, 0], [DISC_SIZE, DISC_SIZE], [
            pic("P_Disc%d" % i, [0, 0], [DISC_SIZE, DISC_SIZE], "M_Disc", visible=False),
            pic("P_Worn%d" % i, [0, -DISC_SIZE / 2 + 6], [18, 18], "M_Worn", visible=False),
            pic("P_Icon%d" % i, [0, 0], [ICON_SIZE, ICON_SIZE], "M_Icon%d" % i, visible=False),
        ]))
    name = {"type": "text", "name": "T_Name", "size": [420, 40], "translate": [0, NAME_Y],
            "font": "CKingMain.bffnt", "font_size": [24, 26], "text": "", "capacity": 48,
            "text_position": ["center", "center"], "line_alignment": "center",
            "text_material": {"black": OUTLINE, "white": WHITE}, "visible": False}
    cursor = null("N_Cursor", [-STEP, 0], [CURSOR_SIZE, CURSOR_SIZE], [
        {"type": "window", "name": "W_Cursor", "size": [CURSOR_SIZE, CURSOR_SIZE], "frame_size": 36,
         "frames": [{"material": "M_Cursor"}], "content": {}, "draw_content": False},
    ], visible=False)
    row = null("N_Row", list(ROW), [STEP * SLOTS, DISC_SIZE], places + [name, cursor])
    return {
        "name": NAME,
        "size": [1280, 720],
        "textures": textures,
        "materials": materials,
        "panes": [null("N_All", [0, 0], [1280, 720], [row])],
        "groups": {"G_Cursor": ["N_Cursor"]},
        "animations": {
            "Breathe": {"frames": 40, "loop": True, "groups": ["G_Cursor"], "tracks": [
                {"pane": "N_Cursor", "target": "sx", "keys": [[0, 1], [20, 1.07], [40, 1]], "interp": "ease"},
                {"pane": "N_Cursor", "target": "sy", "keys": [[0, 1], [20, 1.07], [40, 1]], "interp": "ease"}]},
        },
    }


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "..", "runtime", "assets", "heat_tunic", NAME + ".json")
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "w") as f:
        json.dump(description(), f, indent=1)
        f.write("\n")
    print(out)


if __name__ == "__main__":
    main()
