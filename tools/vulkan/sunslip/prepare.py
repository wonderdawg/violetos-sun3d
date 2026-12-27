#!/usr/bin/env python3
"""Make Sunslip's generated sources from the pinned browser reference.

  prepare.py OUT

VIOLET_SUNSLIP names the reference folder. Nothing here changes a rule or a
shape: the simulation is the reference's own module translated to C, and the
scene code is the reference's own source with only its pixel loops cut out and
its top edge moved up."""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
W2C = HERE.parent / "game-kit/wasm/wasm2c.py"
SCRATCH = Path(os.environ.get("VIOLET_SCRATCH", Path.home() / ".gemini/antigravity/scratch"))
REF = Path(os.environ.get("VIOLET_SUNSLIP", SCRATCH / "VioletOS-w4-memory-trial/clock-evidence/arr-sampling/exp-test/claude-launch/ports/sunslip/reference"))
MODULE = "4c25f5028b0efc4b5f8328da45b714b3875ebc6306930ac6bf9d4bfc231de732"
# Functions that touch pixels. scene.c provides each of them as GPU data.
CUT = {"raster.h": ["paint", "dab", "line", "fill", "quad", "ball"], "planet.h": ["satellite", "sky", "nimbus", "land"],
       "vapor.h": ["plume"], "type.h": ["type", "wash"], "pilot.h": ["render"]}

# DETAIL marks faces the reference paints on the face before them, where rounding can
# decide which shows: scene.c repeats that rounding. SHADOW marks faces laid over the ground's ink.
MARKS = {"planet.h": {"DETAIL": ["quad(l,h0,", "quad(tip,edge,point,", "quad(a,between(a,b,.65f),", "quad(b,between(p,q,u+.065f),", "quad(cap,"],
                      "SHADOW": ["quad(q,o,t,t,", "quad(p[0],p[1],p[2],p[3],", "quad(n,between(p[3],p[2],"]},
         "flora.h": {"DETAIL": ["quad(p0,toe,"], "SHADOW": ["quad(root0,last,q,q,"]},
         "hangar.h": {"DETAIL": ["foil(pt,b,c,"]}, "vapor.h": {"SHADOW": ["fill(project(mid),"]}}
# Two lists of small stones skip what lies above the reference's picture. The scene goes on there, under the status icons.
TALLER = {"planet.h": ("q.y<0||q.y>=H", "q.y<-VG_SAFE_TOP||q.y>=H"), "hangar.h": ("q.y<-12||", "q.y<-VG_SAFE_TOP-12||")}


def put(path, text):
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def cut(text, name):
    """Remove one top-level function: it ends at the first lone brace, or on its own line."""
    pattern = rf"^static (?:inline )?void {name}\((?:[^\n]*\}}|.*?\n\}})\n"
    out, n = re.subn(pattern, "", text, count=1, flags=re.S | re.M)
    if n != 1:
        raise SystemExit(f"the reference no longer has {name}()")
    return out


def main():
    out = Path(sys.argv[1])
    pinned = json.loads((REF / "reference.json").read_text())
    scene = out / "scene"
    scene.mkdir(exist_ok=True)
    for f in pinned["files"]:
        name = Path(f["path"]).name
        if not name.endswith((".c", ".h")):
            continue
        text = (REF / "source" / name).read_text()
        if hashlib.sha256(text.encode()).hexdigest() != f["sha256"]:
            raise SystemExit(f"{name} is not the pinned reference source")
        for function in CUT.get(name, []):
            text = cut(text, function)
        for mark, calls in MARKS.get(name, {}).items():
            for call in calls:
                if text.count(call) != 1:
                    raise SystemExit(f"{name} no longer has one {call}")
                text = text.replace(call, f"{mark} {call}")
        if name in TALLER:
            if text.count(TALLER[name][0]) != 1:
                raise SystemExit(f"{name} no longer has one {TALLER[name][0]}")
            text = text.replace(*TALLER[name])
        if name == "raster.h":
            text = text.replace("static void seam(", '#include "draw.h"\nstatic void seam(', 1)
        put(scene / name, text)
    module = REF / "wasm/rebuilt.wasm"
    if hashlib.sha256(module.read_bytes()).hexdigest() != MODULE:
        raise SystemExit("the module is not the one inside the pinned game")
    key = hashlib.sha256(module.read_bytes() + W2C.read_bytes() + Path(__file__).read_bytes()).hexdigest()
    stamp = out / "module.txt"
    if not stamp.exists() or stamp.read_text() != key:
        sp.run([sys.executable, W2C, module, out, "sun", "6"], check=True)
        # advance() ends by calling render(). The game draws itself, so skip it.
        order = re.findall(r"^ +- +[0-9a-f]+ +[0-9a-f]+ {17}(\w+)$", (REF / "wasm/map.txt").read_text(), re.M)
        advance, render = (order.index(n) for n in ("advance", "render"))
        done = 0
        for part in out.glob("sun_[0-9]*.c"):
            text = part.read_text()
            at = text.find(f"\nvoid f{advance}(uint8_t")
            if at < 0:
                continue
            end = text.index("\n}\n", at)
            body = text[at:end]
            done = body.count(f" f{render}(m);")
            part.write_text(text[:at] + body.replace(f" f{render}(m);", " /* render */;") + text[end:])
        if done != 1:
            raise SystemExit("advance() no longer calls render() once")
        stamp.write_text(key)
    names = json.loads((REF / "harness/symbols.json").read_text())
    put(out / "addresses.h", "enum {\n" + "".join(f"  AT_{n} = {a},\n" for n, a in names.items() if "." not in n) + "};\n")
    plan = json.loads((REF / "inputs/long.json").read_text())
    put(out / "demo.h", "".join([
        f"enum {{ DEMO_FRAMES = {plan['frames']}, DEMO_EVENTS = {len(plan['events'])} }};\n",
        "static const struct { short frame, kind; float x, y; } demo_events[] = {\n",
        *(f"  {{{e['frame']}, {dict(down=1, move=2, up=3)[e['type']]}, {e['x'] * 2}, {e['y'] * 2}}},\n" for e in plan["events"]), "};\n"]))


if __name__ == "__main__":
    main()
