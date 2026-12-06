#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""Prepare a piece of equipment's model (a shield) from a player's own source model, for actor_model.py.

The source is the player's (an FBX, OBJ or GLB with a base colour texture, e.g. from a modelling site); nothing of it
is in this repository, and the output goes to the player's mod data folder. Two steps:

  1. the texture in the game's look: shrunk to --texture-size (actor_model.py takes 512 at most), the painted grain
     and wear smoothed away (median filter), the colours made clearer and cut to --colours flat colours, so the game's toon
     material (the item models' ZAtoon ramp) shades it in bands as it does its own items;
  2. the mesh with Blender (headless): its own transforms applied, all its parts joined into one mesh with one
     material, scaled so its height (its up axis) is --height metres (game units / 100), turned by --rotate (degrees,
     glTF axes, Y up), centred on the origin, moved by --offset (metres), triangulated and exported as one GLB with
     the texture embedded.

The equipment layer's shields (runtime/src/mods/equipment.h) are drawn with the game shield's own matrix: the
model's origin is where the game's shield model has its own; the turn that matches Link's shield is found in game
(docs/equipment.md).

usage: prepare_equipment_model.py --source SRC.fbx --texture BASE.png --out OUT.glb [--height 0.46]
           [--rotate 0,0,0] [--offset 0,0,0] [--colours 10] [--decimate 1] [--texture-size 512] [--blender PATH]
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile

BLENDER_SCRIPT = r'''
import bpy, math, sys, json
a = json.loads(sys.argv[sys.argv.index("--") + 1])
bpy.ops.wm.read_factory_settings(use_empty=True)
src = a["source"]; ext = src.lower().rsplit(".", 1)[-1]
if ext == "fbx": bpy.ops.import_scene.fbx(filepath=src)
elif ext == "obj": bpy.ops.wm.obj_import(filepath=src)
elif ext in ("glb", "gltf"): bpy.ops.import_scene.gltf(filepath=src)
else: raise SystemExit("unsupported source " + ext)
meshes = [o for o in bpy.data.objects if o.type == "MESH"]
if not meshes: raise SystemExit("no mesh in the source")
for o in bpy.data.objects: o.select_set(o in meshes)
bpy.context.view_layer.objects.active = meshes[0]
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
if len(meshes) > 1: bpy.ops.object.join()
ob = bpy.context.view_layer.objects.active
for o in list(bpy.data.objects):
    if o != ob: bpy.data.objects.remove(o)
# the size from the source as it stands (its height is its Z here), so a turn below doesn't change it
xs = [v.co for v in ob.data.vertices]
s = a["height"] / (max(c[2] for c in xs) - min(c[2] for c in xs))
# Blender is Z up; the glTF export turns its Z into Y. Rotate in glTF terms: (x, y, z)_gltf = (x, z, -y)_blender.
rx, ry, rz = [math.radians(v) for v in a["rotate"]]
ob.rotation_euler = (rx, -rz, ry)
bpy.ops.object.transform_apply(rotation=True)
xs = [v.co for v in ob.data.vertices]
lo = [min(c[k] for c in xs) for k in range(3)]; hi = [max(c[k] for c in xs) for k in range(3)]
centre = [(lo[k] + hi[k]) / 2 for k in range(3)]
off = a["offset"]; move = (off[0], -off[2], off[1])
for v in ob.data.vertices:
    v.co = [(v.co[k] - centre[k]) * s + move[k] for k in range(3)]
mat = bpy.data.materials.new("shield"); mat.use_nodes = True; mat.use_backface_culling = True
bsdf = mat.node_tree.nodes["Principled BSDF"]
img = bpy.data.images.load(a["texture"]); tex = mat.node_tree.nodes.new("ShaderNodeTexImage"); tex.image = img
mat.node_tree.links.new(tex.outputs["Color"], bsdf.inputs["Base Color"])
bsdf.inputs["Metallic"].default_value = 0.0; bsdf.inputs["Roughness"].default_value = 1.0
ob.data.materials.clear(); ob.data.materials.append(mat)
for i in range(len(ob.data.uv_layers) - 1, 0, -1): ob.data.uv_layers.remove(ob.data.uv_layers[i])
# fewer split vertices: one smooth normal per position (the toon ramp draws the bands), and less detail if asked
if ob.data.has_custom_normals: bpy.ops.mesh.customdata_custom_splitnormals_clear()
bpy.ops.object.shade_smooth()
if a["decimate"] < 1:
    d = ob.modifiers.new("decimate", "DECIMATE"); d.ratio = a["decimate"]; bpy.ops.object.modifier_apply(modifier=d.name)
bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT")
bpy.ops.mesh.quads_convert_to_tris(); bpy.ops.object.mode_set(mode="OBJECT")
bpy.ops.export_scene.gltf(filepath=a["out"], export_format="GLB", use_selection=False, export_materials="EXPORT",
                          export_image_format="AUTO", export_yup=True, export_apply=True, export_animations=False,
                          export_skins=False, export_morph=False, export_tangents=False)
dims = [(hi[k] - lo[k]) * s for k in range(3)]
print("PREPARED", json.dumps({"vertices": len(ob.data.vertices), "size_m": [dims[0], dims[2], dims[1]]}))
'''


def cel_texture(src, out, size, colours):
    from PIL import Image, ImageEnhance, ImageFilter
    im = Image.open(src).convert("RGB")
    im = im.resize((size, size), Image.LANCZOS).filter(ImageFilter.MedianFilter(5))
    im = ImageEnhance.Color(im).enhance(1.35)  # the game's clear, saturated colours (its gold is gold, not olive)
    im = ImageEnhance.Brightness(im).enhance(1.08)
    im = im.quantize(colors=colours, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).convert("RGB")
    im = im.filter(ImageFilter.ModeFilter(3))  # stray single texels of a band's neighbour gone
    im.save(out)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--source", required=True)
    p.add_argument("--texture", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--height", type=float, default=0.46)
    p.add_argument("--rotate", default="0,0,0")
    p.add_argument("--offset", default="0,0,0")
    p.add_argument("--colours", type=int, default=10)
    p.add_argument("--decimate", type=float, default=1.0, help="keep this share of the triangles (actor_model.py: 4096 vertices)")
    p.add_argument("--texture-size", type=int, default=512)
    p.add_argument("--blender", default=shutil.which("blender") or "/Applications/Blender.app/Contents/MacOS/Blender")
    a = p.parse_args()
    if not (0 < a.texture_size <= 512 and 2 <= a.colours <= 64 and 0.05 <= a.height <= 2):
        p.exit(1, "prepare_equipment_model: texture size 1..512, colours 2..64, height 0.05..2 m\n")
    with tempfile.TemporaryDirectory() as work:
        tex = os.path.join(work, "cel.png")
        cel_texture(a.texture, tex, a.texture_size, a.colours)
        args = {"source": os.path.abspath(a.source), "texture": tex, "out": os.path.abspath(a.out), "height": a.height,
                "rotate": [float(v) for v in a.rotate.split(",")], "offset": [float(v) for v in a.offset.split(",")], "decimate": a.decimate}
        script = os.path.join(work, "prep.py")
        with open(script, "w") as f:
            f.write(BLENDER_SCRIPT)
        r = subprocess.run([a.blender, "-b", "--factory-startup", "--python", script, "--", json.dumps(args)],
                           capture_output=True, text=True)
        line = [l for l in r.stdout.splitlines() if l.startswith("PREPARED ")]
        if r.returncode != 0 or not line or not os.path.isfile(a.out):
            p.exit(1, "prepare_equipment_model: Blender failed: " + (r.stderr or r.stdout)[-600:] + "\n")
        print(line[0][len("PREPARED "):])


if __name__ == "__main__":
    sys.exit(main())
