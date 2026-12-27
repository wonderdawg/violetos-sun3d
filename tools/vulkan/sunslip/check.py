#!/usr/bin/env python3
"""Compare the Mac build with the captured browser game.

  check.py OUT state            every frame's rules state, bit for bit
  check.py OUT saves            saving, bad files, lost focus and every menu button
  check.py OUT sound            the sound files, bit for bit
  check.py OUT pictures         every held picture, and its rows under the status icons
  check.py OUT sequence [A-B]   the consecutive frames (part of them)

The browser's pictures begin below the status icons. The 72 rows above them are compared
with the reference's own C drawing code, given a taller picture (original.c).
OUT is the kit's output folder. Results and side-by-side images go to OUT/compare.
VIOLET_SUNSLIP names the reference folder, as for prepare.py."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess as sp
import sys

import numpy as np
from PIL import Image

from prepare import HERE, REF

sys.path.insert(0, str(HERE.parent / "game-kit"))
from paths import VULKAN  # noqa: E402

SESSIONS = {"short": "short-1", "long": "long-1"}
ADDRESS = json.loads((REF / "harness/symbols.json").read_text())
UP = 72  # rows under the status icons, above the browser's picture
KEPT = [("W", 0x70), ("team", 0x3144), ("hitSide", 0x6F80)]
WHOLE = ["mode", "keys", "peak", "smashes", "eventId", "jolt", "place", "headPart", "wingLost", "high", "seed"]
REAL = ["stageTime", "raceTime", "elapsed", "shake", "kick", "jet", "checkT", "hitT", "slip", "white", "deathTime", "hitSide", "velCam",
        "panCam", "bankCam", "trackY", "camSlope", "placePulse", "stick", "pull", "clockT", "bankedTime"]


def events(out, name):
    plan = json.loads((REF / f"inputs/{name}.json").read_text())
    kinds = dict(down=1, move=2, up=3)
    path = out / "compare" / f"{name}.events"
    path.write_text(f"{plan['frames']}\n" + "".join(f"{e['frame']} {kinds[e['type']]} {e['x'] * 2} {e['y'] * 2}\n" for e in plan["events"]))
    return path, plan


def state(out):
    for name, run in SESSIONS.items():
        path, plan = events(out, name)
        log = (REF / f"runs/{run}/state.jsonl").read_text().splitlines()
        game = sp.Popen([out / "run", "state", path], stdout=sp.PIPE)
        wrong, fields = [], 0
        for line in log:
            want, memory = json.loads(line), {}
            for key, size in KEPT:
                memory[ADDRESS[key]] = game.stdout.read(size)

            def at(key, form, n=4):
                a = ADDRESS[key]
                base = next(b for b, d in memory.items() if b <= a < b + len(d))
                raw = memory[base][a - base:a - base + n]
                return struct.unpack(form, raw)[0] if form else hashlib.sha256(raw).hexdigest()[:16]
            got = {k: at(k, "<I" if k == "seed" else "<i") for k in WHOLE} | {k: at(k, "<f") for k in REAL}
            got |= {"debrisSha": at("debris", None, 0x6D20), "teamSha": at("team", None, 0x3110)}
            fields += len(got)
            wrong += [(want["frame"], k, got[k], want[k]) for k in got if got[k] != want[k]]
        if game.wait():
            raise SystemExit("the replay failed")
        print(f"{name}: {len(log)} frames, {fields} values (all ships and all debris hashed), {len(wrong)} different", *wrong[:8], sep="\n  " if wrong else "")
        if wrong:
            raise SystemExit(1)


def sound(out):
    for name in SESSIONS:
        path, _ = events(out, name)
        ours = sp.run([out / "run", "sound", path], stdout=sp.PIPE, check=True).stdout
        same = ours == (REF / f"sound/{name}.wav").read_bytes()[44:]
        print(f"{name}: {len(ours) // 4} stereo samples, {'identical' if same else 'DIFFERENT'}")
        if not same:
            raise SystemExit(1)


def saves(out):
    sp.run([out / "run", "saves", events(out, "short")[0]], check=True)


# Every place where the reference's pixel loops stop at the top of its picture: each now stops UP rows higher.
TALLER = {
    "engine.c": [("static U page[MAXW*MAXH];\nstatic float depth[MAXW*MAXH];", "static U tall[MAXW*MAXH],*const page=tall+UP*720;\nstatic float tallDepth[MAXW*MAXH],*const depth=tallDepth+UP*720;")],
    "raster.h": [("(U)y>=(U)H", "y<-UP||y>=H"), ("max(a.y,b.y)<-w", "max(a.y,b.y)<-UP-w"), ("int x0=max(0,ri(a.x))", "int x0=max(steep?-UP:0,ri(a.x))"), ("c.y<0||", "c.y<-UP||"),
                 ("int top=max(0,", "int top=max(-UP,"), ("p.y<-ry||", "p.y<-UP-ry||"), ("int yl=max(0,", "int yl=max(-UP,")],
    "planet.h": [("int top=max(0,", "int top=max(-UP,"), ("loop(y,H){", "for(int y=-UP;y<H;y++){"), ("p.y+ry<0||", "p.y+ry<-UP||"), ("b.y>=1&&", "b.y>=1-UP&&"), ("q.y<0||", "q.y<-UP||")],
    "hangar.h": [("q.y<-12||", "q.y<-UP-12||")],
    "type.h": [("loop(i,W*H)page[i]=blend(page[i],c,t);", "loop(i,W*(H+UP))tall[i]=blend(tall[i],c,t);")]}
TIMES = {("raster.h", "(U)y>=(U)H"): 2, ("planet.h", "int top=max(0,"): 3}  # once otherwise


def original(out):
    """Build the reference's own renderer for the taller picture, from the kit's objects of the rules and the replay."""
    folder = out / "compare/original"
    folder.mkdir(exist_ok=True)
    for path in (REF / "source").glob("*.h"):
        (folder / path.name).write_text(path.read_text())
    for name, edits in TALLER.items():
        text = (REF / "source" / name).read_text()
        for old, new in edits:
            if text.count(old) != TIMES.get((name, old), 1):
                raise SystemExit(f"{name} no longer has {old}")
            text = text.replace(old, new)
        (folder / name).write_text(text)
    kept = [p for p in (out / "host.o").glob("*.o") if p.name.startswith(("sim-", "sun_", "test-"))]
    sp.run(["clang", "-O3", "-ffast-math", "-ffp-contract=off", "-fno-math-errno", "-fno-strict-aliasing", "-fwrapv", "-w", "-DVG_FULL_SCREEN",
            f"-I{VULKAN}/include", f"-I{folder}", f"-I{out / 'gen'}", Path(__file__).with_name("original.c"), *kept, "-lm", "-o", folder / "run"], check=True)
    return folder / "run"


def draw(out, name, frames, folder):
    path, _ = events(out, name)
    for program, to in ((out / "run", folder), (original(out), folder / "original")):
        to.mkdir(parents=True, exist_ok=True)
        sp.run([program, "draw", path, to, frames], check=True)


def ours(folder, frame):
    path = folder / f"{frame:05d}.bgra"
    a = np.frombuffer(path.read_bytes(), np.uint8).reshape(1600, 720, 4)[..., 2::-1].astype(np.int16)
    path.unlink()
    return a


def measure(a, b):
    """Mean error of 255, share of pixels off by more than 8 and 32, how far blurring by 3
    leaves the rest, and how many solid 6x6 blocks are wrong: a missing or extra shape, not an edge."""
    d = np.abs(a - b).max(axis=2)
    soft = [np.asarray(Image.fromarray(x.astype(np.uint8)).resize((240, -(-len(x) // 3)), Image.BOX), np.int16) for x in (a, b)]
    return np.abs(a - b).mean(), (d > 8).mean() * 100, (d > 32).mean() * 100, np.abs(soft[0] - soft[1]).max(axis=2).max(), (d[:len(d) // 6 * 6] > 40).reshape(-1, 6, 120, 6).all((1, 3)).sum(), d


def compare(out, name, wanted, folder, side):
    """Rows for show(): below the icons against the browser, then above against the taller original,
    then that original against the browser below the icons, which proves it."""
    rows, above, proof = [], [], []
    for label, frame, path in wanted:
        a, tall, b = ours(folder, frame), ours(folder / "original", frame), np.asarray(Image.open(path).convert("RGB")).astype(np.int16)
        for to, x, y in ((rows, a[UP:], b), (above, a[:UP], tall[:UP]), (proof, tall[UP:], b)):
            mean, off, far, blurred, solid, _ = measure(x, y)
            to.append((label, mean, off, far, int(blurred), int(solid)))
        if side:
            b = np.concatenate([tall[:UP], b])
            d = np.abs(a - b).max(axis=2)
            gain = np.repeat(np.clip(d * 4, 0, 255)[..., None], 3, 2)
            Image.fromarray(np.concatenate([b, a, gain], 1).astype(np.uint8)).save(side / f"{name}-{path.stem}.png")
    return rows, above, proof


def show(rows, title=""):
    print(f"{title:34}mean/255   >8 %   >32 %   worst 3x3 block  wrong 6x6 blocks")
    for r in rows:
        print(f"{r[0]:34}{r[1]:8.3f}{r[2]:7.2f}{r[3]:8.3f}{r[4]:8d}{r[5]:8d}")


def pictures(out):
    side = out / "compare/side-by-side"
    side.mkdir(parents=True, exist_ok=True)
    all_rows = [], [], []
    for name, run in SESSIONS.items():
        files = sorted(p for p in (REF / f"runs/{run}/frames").glob("*.png") if ".page" not in p.name)
        frames = [int(p.name[:5]) for p in files]
        folder = out / f"compare/{name}"
        draw(out, name, ",".join(map(str, frames)), folder)
        for to, part in zip(all_rows, compare(out, name, [(f"{name} {p.stem}", f, p) for f, p in zip(frames, files)], folder, side)):
            to += part
    rows, above, proof = all_rows
    show(rows, "below the icons")
    show(above, "under the icons")
    print(f"the taller original against the browser below the icons: at worst mean {max(r[1] for r in proof):.4f}, {max(r[3] for r in proof):.4f}% > 32")
    print(f"under the icons: mean {np.mean([r[1] for r in above]):.3f}, {sum(r[5] > 0 for r in above)} with a wrong 6x6 block")
    print(f"{len(rows)} pictures, mean {np.mean([r[1] for r in rows]):.3f}, {sum(r[5] > 0 for r in rows)} with a wrong 6x6 block, side by side (reference, this build, difference x4) in {side}")


def sequence(out, part=None):
    for name, run in SESSIONS.items():
        files = sorted((REF / f"runs/{run}/sequence").glob("*.png"))
        lo, hi = map(int, part.split("-")) if part else (0, 1 << 30)
        files = [p for p in files if lo <= int(p.stem) <= hi]
        if not files:
            continue
        frames = [int(p.stem) for p in files]
        folder = out / f"compare/{name}-{frames[0]}"
        draw(out, name, f"{frames[0]}-{frames[-1]}", folder)
        for title, rows in zip(("below the icons", "under the icons"), compare(out, name, [(f"{name} {f}", f, p) for f, p in zip(frames, files)], folder, None)):
            print(f"{name} {frames[0]}-{frames[-1]}: {len(rows)} frames, mean {np.mean([r[1] for r in rows]):.3f}/255, >8 {np.mean([r[2] for r in rows]):.2f}%, >32 {np.mean([r[3] for r in rows]):.3f}%, "
                  f"{sum(r[5] > 0 for r in rows)} with a wrong 6x6 block")
            show(sorted(rows, key=lambda r: -r[1])[:3], title)


if __name__ == "__main__":
    folder = Path(sys.argv[1]).resolve()
    (folder / "compare").mkdir(exist_ok=True)
    dict(state=state, saves=saves, sound=sound, pictures=pictures, sequence=sequence)[sys.argv[2]](folder, *sys.argv[3:])
