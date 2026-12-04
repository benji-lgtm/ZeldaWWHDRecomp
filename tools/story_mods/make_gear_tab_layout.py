#!/usr/bin/env python3
"""The item menu's Gear tab: GearTab_00.

usage: make_gear_tab_layout.py [OUT.json]   (default: runtime/assets/gear_tab/GearTab_00.json)

A fourth tab (GEAR) right of the game's BOTTLES tab, and its page over the Items page: the clothes (six
places: the outfits Link has, room for more), the swords and shields (the game's Collection icons), and the
mod items (a grid of twelve), with the selected thing's name and description at the bottom. The description
holds no art of the game: the tab is the game's own tab part (BtnMenu_00, coloured and labelled at run
time), and the cursor, the selection disc, the yellow glow, the rows' grey bands and the sword and shield
icons name the game's own textures (the item screen's archives Cursor_00, BtnItemIcon_00, BtnCollectIcon_00
and MenuItem_00, attached at run time: story_lyt_screen Client::game_archives); the outfits' and items'
pictures are slots of our own ("fill" textures, transparent) the port writes at run time. Pane names are the
contract with runtime/src/mods/gear_tab.cpp (and its places with gear_tab.h's grid).
"""
import json
import os
import sys

NAME = "GearTab_00"
CLOTHES, SWORDS, SHIELDS = 6, 3, 3   # swords: the Hero's Sword, the Master Sword (its power's icon), a mod's sword
ITEM_COLS, ITEM_ROWS = 4, 3
ICON = 128                 # the picture slots' texture size (RGBA8)
STEP = 96                  # between places of the left rows
ICON_SIZE, DISC_SIZE, CURSOR_SIZE = 88, 104, 104
GLOW_SIZE = 96             # the yellow glow behind what Link wears (the game's 138 behind its 128 icons)
LEFT_X = -495              # the first place of the left rows (their bands' points inside the paper)
CLOTHES_Y, SWORDS_Y, SHIELDS_Y = 150, -5, -160
ITEMS_X, ITEMS_Y = 188, 150  # the items' first place (top left)
ITEM_STEP_X, ITEM_STEP_Y = 100, 130
HEADER_DY = 62             # a row's title above its places
TAB = (335, 330)           # the GEAR tab: the fourth of the four tabs (the game's three are moved to match, gear_tab.cpp)
TAB_SCALE = 0.8            # all four tabs' scale
TAB_MIDDLE = -22           # the tab's middle below its pane's origin (BtnMenu_00: N_Btn_00 +70, the shadow -73 ...)
PANEL = (20, -42, 1196, 568)  # the page: centre x, y, width, height (the Items page's paper)
INFO_Y = -250              # the name and description

T_CURSOR = "Crsor_00^t.bflim"          # Cursor_00: the menus' corner brackets
T_DISC = "ItemNow_00^t.bflim"          # BtnItemIcon_00: the round glow (the game's equipped item, P_ItemNow_00)
T_BAND = "ItemBackBase_00^t.bflim"     # MenuItem_00: the Items page's grey bands (W_ItemBase_00's frame)
SWORD_ICONS = ["CollectIcon118_0%d^l.bflim" % i for i in range(4)]   # BtnCollectIcon_00: Hero's Sword, Master Sword's 3 powers
# Hero's Shield, the Hylian Shield (equipment.h: a slot of ours the port writes its picture into), Mirror Shield
SHIELD_ICONS = ["CollectIcon118_04^l.bflim", "GearShield1_00", "CollectIcon118_05^l.bflim"]
GAME_ARCHIVES = ["Cursor_00", "BtnItemIcon_00", "BtnMenu_00", "BtnCollectIcon_00", "MenuItem_00"]

WHITE, OUTLINE = [255, 255, 255, 255], [36, 40, 60, 255]
INK = [88, 66, 36, 255]               # the titles' brown
WORN = [255, 225, 0, 255]             # the glow behind what Link wears: P_ItemNow_00's yellow
PAPER, PAPER_EDGE = [216, 220, 200, 255], [205, 198, 168, 255]  # the Items page's paper
PAPER_LIGHT = [250, 246, 232, 255]    # the titles' outline: barely there on the paper


def pic(name, xy, size, material, **kw):
    p = {"type": "picture", "name": name, "size": list(size), "translate": list(xy), "material": material}
    p.update(kw)
    return p


def null(name, xy, size, children, **kw):
    p = {"type": "null", "name": name, "size": list(size), "translate": list(xy), "influence_alpha": True,
         "children": children}
    p.update(kw)
    return p


def text(name, xy, size, font_size, capacity, colour, align="center", **kw):
    p = {"type": "text", "name": name, "size": list(size), "translate": list(xy), "font": "CKingMain.bffnt",
         "font_size": list(font_size), "text": "", "capacity": capacity,
         "text_position": [align, "center"], "line_alignment": align,
         "text_material": {"black": OUTLINE if colour == WHITE else PAPER_LIGHT, "white": colour}}
    p.update(kw)
    return p


def place(prefix, i, xy, icon_material, worn=False):
    kids = [pic("P_%sDisc%d" % (prefix, i), [0, 0], [DISC_SIZE, DISC_SIZE], "M_Disc", visible=False)]
    if worn:
        kids.append(pic("P_%sWorn%d" % (prefix, i), [0, 0], [GLOW_SIZE, GLOW_SIZE], "M_Worn", visible=False))
    kids.append(pic("P_%sIcon%d" % (prefix, i), [0, 0], [ICON_SIZE, ICON_SIZE], icon_material, visible=False))
    kids.append(text("T_%sCount%d" % (prefix, i), [26, -30], [60, 30], [22, 24], 4, WHITE, visible=False))
    return null("N_%s%d" % (prefix, i), xy, [DISC_SIZE, DISC_SIZE], kids)


def band(name, x0, x1, y, height):
    """the game's grey band (W_ItemBase_00: a horizontal window, its one frame the pointed end, mirrored) from the
    place at x0 to the one at x1"""
    cap = round(142 * height / 414)  # the game's frame width for its height
    return {"type": "window", "name": name, "size": [x1 - x0 + DISC_SIZE + cap, height], "translate": [(x0 + x1) / 2, y],
            "frame_size": [cap, cap, height, height], "window_flags": 0x0B, "frames": [{"material": "M_Band"}], "content": {}}


def description():
    textures = {"Paper_00": {"fill": {"color": PAPER, "border": PAPER_EDGE, "border_width": 1}, "width": 256, "height": 128, "format": "rgba8"},
}
    for i in range(CLOTHES):
        textures["GearCloth%d_00" % i] = {"fill": {"color": [0, 0, 0, 0]}, "width": ICON, "height": ICON, "format": "rgba8"}
    for i in range(ITEM_COLS * ITEM_ROWS):
        textures["GearItem%d_00" % i] = {"fill": {"color": [0, 0, 0, 0]}, "width": ICON, "height": ICON, "format": "rgba8"}
    materials = {
        "M_Cursor": {"textures": [{"texture": T_CURSOR}], "black": [42, 20, 6, 0], "white": WHITE},
        "M_Disc": {"textures": [{"texture": T_DISC}], "black": [255, 255, 255, 0], "white": WHITE},
        "M_Worn": {"textures": [{"texture": T_DISC}], "black": [0, 0, 0, 0], "white": WORN},
        # the band's texture: 0 on its edge, 1 inside; the colours as the game's Items page shows them
        "M_Band": {"textures": [{"texture": T_BAND}], "black": [215, 212, 184, 0], "white": [192, 197, 187, 255]},
        "M_Paper": {"textures": [{"texture": "Paper_00"}]},
    }
    for i in range(CLOTHES):
        materials["M_Cloth%d" % i] = {"textures": [{"texture": "GearCloth%d_00" % i}]}
    for i in range(ITEM_COLS * ITEM_ROWS):
        materials["M_Item%d" % i] = {"textures": [{"texture": "GearItem%d_00" % i}]}
    materials["M_Sword0"] = {"textures": [{"texture": SWORD_ICONS[0]}]}
    for p, t in enumerate(SWORD_ICONS[1:]):
        materials["M_Master%d" % p] = {"textures": [{"texture": t}]}
    # the third sword's picture: a slot of our own the port writes (no sword there yet)
    textures["GearSword2_00"] = {"fill": {"color": [0, 0, 0, 0]}, "width": ICON, "height": ICON, "format": "rgba8"}
    materials["M_Sword2"] = {"textures": [{"texture": "GearSword2_00"}]}
    materials["M_Sword1"] = materials["M_Master0"]
    textures["GearShield1_00"] = {"fill": {"color": [0, 0, 0, 0]}, "width": ICON, "height": ICON, "format": "rgba8"}
    for i, t in enumerate(SHIELD_ICONS):
        materials["M_Shield%d" % i] = {"textures": [{"texture": t}]}

    def row(prefix, count, y, material, worn=False):
        return [place(prefix, i, [LEFT_X + i * STEP, y], material % i, worn) for i in range(count)]

    item_x1 = ITEMS_X + (ITEM_COLS - 1) * ITEM_STEP_X
    page = [pic("P_Paper", [PANEL[0], PANEL[1]], [PANEL[2], PANEL[3]], "M_Paper"),
            band("W_ClothesBand", LEFT_X, LEFT_X + (CLOTHES - 1) * STEP, CLOTHES_Y, 124),
            band("W_SwordsBand", LEFT_X, LEFT_X + (SWORDS - 1) * STEP, SWORDS_Y, 124),
            band("W_ShieldsBand", LEFT_X, LEFT_X + (SHIELDS - 1) * STEP, SHIELDS_Y, 124),
            band("W_ItemsBand", ITEMS_X, item_x1, CLOTHES_Y - (ITEM_ROWS - 1) * ITEM_STEP_Y / 2, round((ITEM_ROWS - 1) * ITEM_STEP_Y + 124)),
            text("T_ClothesTitle", [LEFT_X - 40 + 150, CLOTHES_Y + HEADER_DY], [300, 34], [26, 28], 24, INK, "left"),
            text("T_SwordsTitle", [LEFT_X - 40 + 150, SWORDS_Y + HEADER_DY], [300, 34], [26, 28], 24, INK, "left"),
            text("T_ShieldsTitle", [LEFT_X - 40 + 150, SHIELDS_Y + HEADER_DY], [300, 34], [26, 28], 24, INK, "left"),
            text("T_ItemsTitle", [ITEMS_X - 40 + 150, CLOTHES_Y + HEADER_DY], [300, 34], [26, 28], 24, INK, "left")]
    page += row("Cloth", CLOTHES, CLOTHES_Y, "M_Cloth%d", worn=True)
    page += row("Sword", SWORDS, SWORDS_Y, "M_Sword%d", worn=True)
    master = next(p for p in page if p.get("name") == "N_Sword1")  # its three powers' icons, one shown
    master["children"][-1:-1] = [pic("P_MasterIcon%d" % p, [0, 0], [ICON_SIZE, ICON_SIZE], "M_Master%d" % p, visible=False)
                                 for p in range(3)]
    page += row("Shield", SHIELDS, SHIELDS_Y, "M_Shield%d", worn=True)
    for r in range(ITEM_ROWS):
        for c in range(ITEM_COLS):
            i = r * ITEM_COLS + c
            page.append(place("Item", i, [ITEMS_X + c * ITEM_STEP_X, CLOTHES_Y - r * ITEM_STEP_Y], "M_Item%d" % i))
    page += [text("T_Name", [PANEL[0], INFO_Y + 20], [1000, 36], [28, 30], 48, INK),
             text("T_Desc", [PANEL[0], INFO_Y - 22], [1100, 34], [20, 22], 160, INK),
             null("N_Cursor", [LEFT_X, CLOTHES_Y], [CURSOR_SIZE, CURSOR_SIZE], [
                 {"type": "window", "name": "W_Cursor", "size": [CURSOR_SIZE, CURSOR_SIZE], "frame_size": 36,
                  "frames": [{"material": "M_Cursor"}], "content": {}, "draw_content": False}], visible=False)]
    # the tab: the game's own tab part (BtnMenu_00, as the item menu's L_BtnMenu_00..02 in MenuBtns_00), its
    # colour and label set at run time; our cursor over it
    tab = null("N_Tab", list(TAB), [30, 240], [
        {"type": "parts", "name": "L_BtnMenu_03", "size": [358, 180], "translate": [0, 0], "part": "BtnMenu_00"},
        null("N_TabCursor", [0, TAB_MIDDLE], [314, 110], [
            {"type": "window", "name": "W_TabCursor", "size": [314, 110], "frame_size": 36,
             "frames": [{"material": "M_Cursor"}], "content": {}, "draw_content": False}], visible=False)],
        scale=[TAB_SCALE, TAB_SCALE])
    return {
        "name": NAME,
        "size": [1280, 720],
        "textures": textures,
        "materials": materials,
        "panes": [null("N_All", [0, 0], [1280, 720], [null("N_Page", [0, 0], [1280, 720], page, visible=False), tab])],
        "groups": {"G_Cursor": ["N_Cursor", "N_TabCursor"]},
        "animations": {
            "Breathe": {"frames": 40, "loop": True, "groups": ["G_Cursor"], "tracks": [
                {"pane": p, "target": t, "keys": [[0, 1], [20, 1.07], [40, 1]], "interp": "ease"}
                for p in ("N_Cursor", "N_TabCursor") for t in ("sx", "sy")]},
        },
    }


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "..", "runtime", "assets", "gear_tab", NAME + ".json")
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "w") as f:
        json.dump(description(), f, indent=1)
        f.write("\n")
    print(out)


if __name__ == "__main__":
    main()
