#!/usr/bin/env python3
"""The item menu's Gear tab: GearTab_00.

usage: make_gear_tab_layout.py [OUT.json]   (default: runtime/assets/gear_tab/GearTab_00.json)

A fourth tab (GEAR) right of the game's BOTTLES tab, and its page over the Items page: the clothes (five
places: the outfits Link has, room for more), the swords and shields (the game's Collection icons), and the
mod items (a grid of twelve), with the selected thing's name and description at the bottom. The description
holds no art of the game: the tab base, the cursor, the selection disc and the sword and shield icons name
the game's own textures (the item screen's archives BtnMenu_00, Cursor_00, BtnItemIcon_00 and
BtnCollectIcon_00, attached at run time: story_lyt_screen Client::game_archives); the outfits' and items'
pictures are slots of our own ("fill" textures, transparent) the port writes at run time. Pane names are the
contract with runtime/src/mods/gear_tab.cpp (and its places with gear_tab.h's grid).
"""
import json
import os
import sys

NAME = "GearTab_00"
CLOTHES, SWORDS, SHIELDS = 5, 4, 2
ITEM_COLS, ITEM_ROWS = 4, 3
ICON = 128                 # the picture slots' texture size (RGBA8)
STEP = 104                 # between places
ICON_SIZE, DISC_SIZE, CURSOR_SIZE = 88, 104, 104
LEFT_X = -520              # the first place of the left rows
CLOTHES_Y, SWORDS_Y, SHIELDS_Y = 150, -5, -160
ITEMS_X, ITEMS_Y = 128, 150  # the items' first place (top left)
HEADER_DY = 62             # a row's title above its places
TAB = (372, 318)           # the GEAR tab, right of BOTTLES (clear of the Back / OK hints)
PANEL = (20, -42, 1196, 568)  # the page: centre x, y, width, height (the Items page's paper)
INFO_Y = -250              # the name and description

T_CURSOR = "Crsor_00^t.bflim"          # Cursor_00: the menus' corner brackets
T_DISC = "ItemNow_00^t.bflim"          # BtnItemIcon_00: the round selection disc
T_TAB = "MenuBtnBase_00^t.bflim"       # BtnMenu_00: the tabs' base
SWORD_ICONS = ["CollectIcon118_0%d^l.bflim" % i for i in range(4)]   # BtnCollectIcon_00: Hero's Sword, Master Sword x3
SHIELD_ICONS = ["CollectIcon118_04^l.bflim", "CollectIcon118_05^l.bflim"]  # Hero's Shield, Mirror Shield
GAME_ARCHIVES = ["Cursor_00", "BtnItemIcon_00", "BtnMenu_00", "BtnCollectIcon_00"]

WHITE, OUTLINE = [255, 255, 255, 255], [36, 40, 60, 255]
INK = [88, 66, 36, 255]               # the titles' brown
WORN = [255, 225, 0, 255]             # the mark under what Link wears: the menu's yellow
PAPER, PAPER_EDGE = [234, 230, 210, 255], [205, 198, 168, 255]
PAPER_LIGHT = [250, 246, 232, 255]    # the titles' outline: barely there on the paper
EMPTY = [200, 194, 170, 255]          # an empty place
TAB_COLOUR = [176, 74, 200]           # the GEAR tab: purple (ITEMS blue, MAP yellow, BOTTLES green)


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
    kids = [pic("P_%sDisc%d" % (prefix, i), [0, 0], [DISC_SIZE, DISC_SIZE], "M_Disc", visible=False),
            pic("P_%sEmpty%d" % (prefix, i), [0, 0], [ICON_SIZE * 0.7, ICON_SIZE * 0.7], "M_Empty"),
            pic("P_%sIcon%d" % (prefix, i), [0, 0], [ICON_SIZE, ICON_SIZE], icon_material, visible=False)]
    if worn:
        kids.append(pic("P_%sWorn%d" % (prefix, i), [0, -DISC_SIZE / 2 + 6], [18, 18], "M_Worn", visible=False))
    kids.append(text("T_%sCount%d" % (prefix, i), [26, -30], [60, 30], [22, 24], 4, WHITE, visible=False))
    return null("N_%s%d" % (prefix, i), xy, [DISC_SIZE, DISC_SIZE], kids)


def description():
    textures = {"Paper_00": {"fill": {"color": PAPER, "border": PAPER_EDGE, "border_width": 1}, "width": 256, "height": 128, "format": "rgba8"},
                "Empty_00": {"fill": {"color": EMPTY}, "width": 8, "height": 8, "format": "rgba8"}}
    for i in range(CLOTHES):
        textures["GearCloth%d_00" % i] = {"fill": {"color": [0, 0, 0, 0]}, "width": ICON, "height": ICON, "format": "rgba8"}
    for i in range(ITEM_COLS * ITEM_ROWS):
        textures["GearItem%d_00" % i] = {"fill": {"color": [0, 0, 0, 0]}, "width": ICON, "height": ICON, "format": "rgba8"}
    materials = {
        "M_Cursor": {"textures": [{"texture": T_CURSOR}], "black": [42, 20, 6, 0], "white": WHITE},
        "M_Disc": {"textures": [{"texture": T_DISC}], "black": [255, 255, 255, 0], "white": WHITE},
        "M_Worn": {"textures": [{"texture": T_DISC}], "black": WORN[:3] + [0], "white": WORN},
        "M_Paper": {"textures": [{"texture": "Paper_00"}]},
        "M_Empty": {"textures": [{"texture": "Empty_00"}]},
        "M_Tab": {"textures": [{"texture": T_TAB}], "black": TAB_COLOUR + [0], "white": TAB_COLOUR + [255]},
        "M_TabLit": {"textures": [{"texture": T_TAB}], "black": [min(c + 50, 255) for c in TAB_COLOUR] + [0], "white": [min(c + 50, 255) for c in TAB_COLOUR] + [255]},
    }
    for i in range(CLOTHES):
        materials["M_Cloth%d" % i] = {"textures": [{"texture": "GearCloth%d_00" % i}]}
    for i in range(ITEM_COLS * ITEM_ROWS):
        materials["M_Item%d" % i] = {"textures": [{"texture": "GearItem%d_00" % i}]}
    for i, t in enumerate(SWORD_ICONS):
        materials["M_Sword%d" % i] = {"textures": [{"texture": t}]}
    for i, t in enumerate(SHIELD_ICONS):
        materials["M_Shield%d" % i] = {"textures": [{"texture": t}]}

    def row(prefix, count, y, material, worn=False):
        return [place(prefix, i, [LEFT_X + i * STEP, y], material % i, worn) for i in range(count)]

    page = [pic("P_Paper", [PANEL[0], PANEL[1]], [PANEL[2], PANEL[3]], "M_Paper"),
            text("T_ClothesTitle", [LEFT_X - 40 + 150, CLOTHES_Y + HEADER_DY], [300, 34], [26, 28], 24, INK, "left"),
            text("T_SwordsTitle", [LEFT_X - 40 + 150, SWORDS_Y + HEADER_DY], [300, 34], [26, 28], 24, INK, "left"),
            text("T_ShieldsTitle", [LEFT_X - 40 + 150, SHIELDS_Y + HEADER_DY], [300, 34], [26, 28], 24, INK, "left"),
            text("T_ItemsTitle", [ITEMS_X - 40 + 150, CLOTHES_Y + HEADER_DY], [300, 34], [26, 28], 24, INK, "left")]
    page += row("Cloth", CLOTHES, CLOTHES_Y, "M_Cloth%d", worn=True)
    page += row("Sword", SWORDS, SWORDS_Y, "M_Sword%d", worn=True)
    page += row("Shield", SHIELDS, SHIELDS_Y, "M_Shield%d", worn=True)
    for r in range(ITEM_ROWS):
        for c in range(ITEM_COLS):
            i = r * ITEM_COLS + c
            page.append(place("Item", i, [ITEMS_X + c * STEP * 1.1, CLOTHES_Y - r * STEP * 1.5], "M_Item%d" % i))
    page += [text("T_Name", [PANEL[0], INFO_Y + 20], [1000, 36], [28, 30], 48, INK),
             text("T_Desc", [PANEL[0], INFO_Y - 22], [1100, 34], [20, 22], 160, INK),
             null("N_Cursor", [LEFT_X, CLOTHES_Y], [CURSOR_SIZE, CURSOR_SIZE], [
                 {"type": "window", "name": "W_Cursor", "size": [CURSOR_SIZE, CURSOR_SIZE], "frame_size": 36,
                  "frames": [{"material": "M_Cursor"}], "content": {}, "draw_content": False}], visible=False)]
    tab = null("N_Tab", list(TAB), [190, 70], [
        pic("P_Tab", [0, 0], [190, 70], "M_Tab"),
        pic("P_TabLit", [0, 0], [190, 70], "M_TabLit", visible=False),
        text("T_Tab", [0, 2], [180, 56], [36, 40], 12, WHITE),
        null("N_TabCursor", [0, 0], [206, 86], [
            {"type": "window", "name": "W_TabCursor", "size": [206, 86], "frame_size": 36,
             "frames": [{"material": "M_Cursor"}], "content": {}, "draw_content": False}], visible=False)])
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
