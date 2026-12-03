#!/usr/bin/env python3
"""Great Sea Renderer captures: start the game on a save state, write TV frames, quit.

Each run uses its own scratch user folder and save folder (your saves, settings and states are only
read: the states are copied there), loads a portable state at a fixed frame, dumps the TV picture at
fixed frames, and names the files <scene>_<label>_f<frame>.png. The log of the run is kept beside them
(GPU time of the pass with --time). Nothing here edits the pictures: what is written is what the renderer
drew. A side-by-side of two runs (--compare) only places the two files next to each other.

  python3 tools/great_sea_capture.py --game GAME_DIR --states STATES_DIR --slot 3 --scene outset_day \\
      --label greatsea --mode greatsea --out captures/
  python3 tools/great_sea_capture.py --compare captures/outset_day_vanilla_f900.png captures/outset_day_greatsea_f900.png

docs/great-sea-renderer/testing.md describes the scenes and the full set.
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile


def run(a):
    exe = os.path.abspath(a.exe)
    out = os.path.abspath(a.out)
    os.makedirs(out, exist_ok=True)
    work = tempfile.mkdtemp(prefix="gs_capture_")
    user, save, states = (os.path.join(work, d) for d in ("user", "save", "states"))
    for d in (user, save, states):
        os.makedirs(d)
    if a.save_from:  # your save, copied: loading a state needs a Quest Log in progress
        shutil.rmtree(save)
        shutil.copytree(a.save_from, save)
    for ext in ("wwstate", "bin"):
        src = os.path.join(a.states, "slot%d.%s" % (a.slot, ext))
        if os.path.exists(src):
            shutil.copy2(src, states)
    frames = [int(f) for f in a.frames.split(",")]
    env = dict(os.environ)
    env.update({
        "WWHD_USER_DIR": user,
        "WWHD_STATE_DIR": states,
        "WWHD_STATE_LOAD_AT": "%d:%d" % (a.load_at, a.slot),
        "WWHD_DUMP_FRAMES": a.frames,
        "WWHD_EXIT_AT_FRAME": str(max(frames) + 30),
        "WWHD_HIDDEN_WINDOWS": "0" if a.visible else "1",
        "WWHD_GREAT_SEA": a.mode,
        "WWHD_GREAT_SEA_LOG": "1",
        "WWHD_AUDIO_VOLUME": "0",  # captures are silent; --env WWHD_AUDIO_VOLUME=1 to hear them
    })
    if a.quest_log:  # title (A), file select: Down to Quest Log N, A, Start (A) and its prompts
        downs = ",".join("%d-%d:0100" % (820 + 40 * i, 824 + 40 * i) for i in range(a.quest_log - 1))
        env["WWHD_PRESS"] = ",".join(x for x in ["720-724:8000", downs] if x) + "," + ",".join(
            "%d-%d:8000" % (f, f + 4) for f in range(900, 1200, 60))
    elif a.press_a:  # through the title screen and file select: A every 40 frames
        start, end = (int(x) for x in a.press_a.split("-"))
        env["WWHD_PRESS"] = ",".join("%d-%d:8000" % (f, f + 4) for f in range(start, end, 40))
    if a.preset is not None:
        env["WWHD_GREAT_SEA_PRESET"] = str(a.preset)
    if a.debug:
        env["WWHD_GREAT_SEA_DEBUG"] = str(a.debug)
    if a.profile:
        env["WWHD_GREAT_SEA_PROFILE"] = a.profile
    if a.time:
        env["WWHD_GREAT_SEA_TIME"] = "1"
    if a.res_scale:
        env["WWHD_RES_SCALE"] = str(a.res_scale)
    for kv in a.env or []:
        k, _, v = kv.partition("=")
        env[k] = v
    cmd = [exe, "--game", os.path.abspath(a.game), "--save", save, "--renderer=" + a.renderer]
    log_path = os.path.join(out, "%s_%s.log" % (a.scene, a.label))
    with open(log_path, "w") as log:
        rc = subprocess.call(cmd, cwd=work, env=env, stdout=log, stderr=subprocess.STDOUT, timeout=a.timeout)
    written = []
    for f in frames:
        src = os.path.join(work, "frame_%d.png" % f)
        if os.path.exists(src):
            dst = os.path.join(out, "%s_%s_f%d.png" % (a.scene, a.label, f))
            shutil.move(src, dst)
            written.append(dst)
    if a.keep:
        print("kept", work)
    else:
        shutil.rmtree(work, ignore_errors=True)
    print("exit %d, %d of %d frames, log %s" % (rc, len(written), len(frames), log_path))
    for w in written:
        print(" ", w)
    return 0 if written else 1


def compare(paths, out):
    try:
        from PIL import Image  # optional: only the side-by-side needs it
    except ImportError:
        print("--compare needs Pillow (pip3 install pillow)")
        return 1
    imgs = [Image.open(p).convert("RGB") for p in paths]
    h = max(i.height for i in imgs)
    canvas = Image.new("RGB", (sum(i.width for i in imgs) + 8 * (len(imgs) - 1), h), (255, 255, 255))
    x = 0
    for i in imgs:
        canvas.paste(i, (x, 0))
        x += i.width + 8
    canvas.save(out)
    print(out)
    return 0


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--exe", default="build/cmake/wwhd")
    p.add_argument("--game", help="the extracted game folder (code, content, meta)")
    p.add_argument("--states", help="folder with slotN.wwstate (portable states; copied, never written)")
    p.add_argument("--slot", type=int, default=1)
    p.add_argument("--save-from", help="a save folder to copy (needed to reach a Quest Log; never written)")
    p.add_argument("--quest-log", type=int, help="continue this Quest Log (1-3) of the copied save, then the state loads")
    p.add_argument("--press-a", help="frame range FROM-TO in which A is pressed every 40 frames (title, file select)")
    p.add_argument("--scene", default="scene")
    p.add_argument("--label", default="run")
    p.add_argument("--mode", default="vanilla", help="vanilla | enhanced | greatsea")
    p.add_argument("--preset", type=int, help="0 Performance, 1 Balanced, 2 Cinematic")
    p.add_argument("--debug", type=int, help="a debug view (great_sea.h Debug)")
    p.add_argument("--profile", help="freeze a profile: day sunset night interior dungeon storm")
    p.add_argument("--renderer", default="metal")
    p.add_argument("--res-scale", type=float)
    p.add_argument("--load-at", type=int, default=600)
    p.add_argument("--frames", default="900")
    p.add_argument("--time", action="store_true", help="log the pass's GPU time")
    p.add_argument("--visible", action="store_true", help="show the windows")
    p.add_argument("--env", action="append", help="extra KEY=VALUE")
    p.add_argument("--keep", action="store_true", help="keep the scratch folder (shader dumps, logs)")
    p.add_argument("--timeout", type=int, default=600)
    p.add_argument("--out", default="captures")
    p.add_argument("--compare", nargs="+", help="place these images side by side (no other change)")
    p.add_argument("--compare-out", default="compare.png")
    a = p.parse_args()
    if a.compare:
        return compare(a.compare, a.compare_out)
    if not a.game or not a.states:
        p.error("--game and --states are required")
    return run(a)


if __name__ == "__main__":
    sys.exit(main())
