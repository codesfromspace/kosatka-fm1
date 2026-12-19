#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The built package in the FM-1 emulator (fm1-live): does every example sound, does the chip keep up (and how far from
its limit), do the keys type what the screen then shows, is a saved grid there after a power cycle.
  device_check.py PACKAGE.fwsc FM1_LIVE"""
import array, json, math, os, re, subprocess, sys, tempfile
pkg, live = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
fails = 0
def check(ok, what):
    global fails
    fails += not ok
    print(("  ok    " if ok else "  FAIL  ") + what, flush=True)

def turn(t, n):                          # PRESET by n clicks, a few at a time: a big jump at once loses some in the emulator
    out = []
    while n:
        d = max(-4, min(4, n))
        out.append(f"{t}:e6:{d:+d}")
        n, t = n - d, t + 60
    return ",".join(out) or f"{t}:e6:+0"
def bench(keys, ms, chip="p25q80", mhz=360, flash=None):
    with tempfile.TemporaryDirectory() as d:
        env = dict(os.environ, FM1_BENCH_KEYS=keys, FM1_BENCH_JSON=d + "/j", FM1_BENCH_WAV=d + "/w")
        r = subprocess.run([live, "--fwsc", pkg, "--flash-chip", chip, "--mhz", str(mhz), *(["--flash", flash] if flash else []),
                            "--bench", str(ms)], env=env, cwd=d, capture_output=True, text=True, timeout=900)
        if r.returncode or not os.path.exists(d + "/j"):
            print((r.stdout + r.stderr)[-1500:])
            return None
        a = array.array("h", open(d + "/w", "rb").read())
        return json.load(open(d + "/j")) | {"pcm": a}

def late(a, half=256):                   # audio halves played a second time: the render had not refilled them
    fr = memoryview(a.tobytes()).cast("i")                # stereo frames
    n, run, i = 0, 0, 2 * half
    while i < len(fr):
        run = run + 1 if fr[i] == fr[i - 2 * half] else 0
        if run == half:
            b = a[2 * (i - half + 1):2 * (i + 1)]
            n += max(b) - min(b) > 8                      # silence repeats itself honestly
            run = 0
        i += 1
    return n

def level(a, t0):                        # peak and rms from t0 s on, of 1.0
    b = a[int(t0 * 88200):]
    return max(map(abs, b), default=0) / 32768, math.sqrt(sum(x * x for x in b) / max(1, len(b))) / 32768

font = [[int(x, 16) for x in re.findall(r"0x([0-9a-f]{2})\b", l)] for l in open("app/core/kos_font.h") if l.startswith("    {0x")]
extra = [chr(int(x, 16)) for x in re.findall(r"0x([0-9A-F]+)", re.search(r"kos_extra\[.*?= \{(.*?)\}", open("app/core/kos_font.h").read(), re.S)[1])]
names = {bytes(r): c for r, c in reversed(list(zip(font, [chr(32 + i) for i in range(95)] + extra)))}
names[bytes([0] * 5 + [0x10] + [0] * 4)] = "."
names[bytes([0] * 4 + [0x30, 0x30] + [0] * 4)] = ","
def screen(keys, ms, chip="p25q80", flash=None):     # the LCD read back through the font, as 23 rows of text
    with tempfile.TemporaryDirectory() as d:
        os.mkdir(d + "/work")
        r = subprocess.run([live, "--fwsc", pkg, "--flash-chip", chip, "--mhz", "360", *(["--flash", flash] if flash else []),
                            "--lcd-only", "--shot", str(ms)], env=dict(os.environ, FM1_BENCH_KEYS=keys), cwd=d,
                           capture_output=True, text=True, timeout=900)
        if not os.path.exists(d + "/work/lcd.ppm"):
            print((r.stdout + r.stderr)[-1500:])
            return [""] * 23
        raw = open(d + "/work/lcd.ppm", "rb").read()
    m = re.match(rb"P6\s+(\d+)\s+(\d+)\s+255\s", raw)
    w, px = int(m[1]), raw[m.end():]
    at = lambda x, y: px[3 * (y * w + x):3 * (y * w + x) + 3]
    out = []
    for row in range(23):
        y0 = 2 if row == 0 else 16 + (row - 1) * 10 if row <= 20 else 217 + (row - 21) * 12
        s = ""
        for col in range(30):
            bg = at(col * 8 + 7, y0)
            s += names.get(bytes(sum((at(col * 8 + x, y0 + y) != bg) << (7 - x) for x in range(8)) for y in range(10)), "\u25a1")
        out.append(s)
    return out

EX = re.findall(r'^    \{"([^"]+)"', open("app/core/kos_examples.h").read(), re.M)
OWN = len(EX) - 1                        # from the song it starts on, so many clicks to the first place of the player's own
print("== every example plays, at the FM-1's 360 MHz")
for i, n in enumerate(EX):
    r = bench(f"300:pot:1023,{turn(700, i - 1)},1500:PLAY,1600:PLAY^", 11000)
    if not r:
        check(False, n)
        continue
    p, q = level(r["pcm"], 2)
    l, sec = late(r["pcm"]), len(r["pcm"]) / 88200
    check(l == 0 and q > 0.004 and p < 1 and sec > 10, f"{n}: peak {p:.2f}, rms {q:.3f}, {l} audio blocks late, {sec:.1f} s of sound")
print("== the busiest one at 240 BPM with the dark timbre up, on a slower and slower chip")
limit = None
for mhz in (360, 240, 120, 72, 48, 36, 24, 16, 12):
    r = bench(f"300:pot:1023,{turn(700, EX.index('Podzemí') - 1)},1200:e0:+90,1300:e1:+8,1500:PLAY,1600:PLAY^", 8000, mhz=mhz)
    l = late(r["pcm"]) if r else -1
    print(f"        {mhz} MHz: {l} audio blocks late, {len(r['pcm']) / 88200 if r else 0:.1f} s of sound")
    if l == 0:
        limit = mhz
    else:
        break
check(limit is not None and 12 < limit <= 240, f"it keeps up down to {limit} MHz; the FM-1 runs at 360 (and a chip too slow is noticed)")
for chip in ("p25q80", "uc25hq80"):
    print(f"== typed on the keys, saved, switched off and on: {chip}")
    with tempfile.TemporaryDirectory() as d:
        f, t, keys = d + "/flash.bin", 700, []
        keys += [turn(t, OWN)]
        t += 400
        for k in ("n8", "n25", "n10", "n25"):            # D, the digits, 4, the letters
            t += 200
            keys += [f"{t}:{k}", f"{t + 80}:{k}^"]
        s = screen(",".join(keys), t + 900, chip)
        print("\n".join("        |" + l + "|" for l in (s[0], *s[4:6], *s[21:])))
        check(s[0].startswith("Prázdná 1") and s[4][1:3] == "D4", "D4 is on the screen")
        r = bench(",".join(keys + [f"{t + 300}:SAVE", f"{t + 400}:SAVE^"]), t + 2000, chip, flash=f)
        s = screen("100:pot:1023", 2500, chip, f)
        check(bool(r) and s[0].startswith("Moje 1") and s[4][1:3] == "D4", f"after the power cycle: {s[0].strip()!r}, {s[4][:6]!r}")
s = screen("300:pot:1023,1500:PLAY,1600:PLAY^", 6000)
print("== the screen while Příliv plays\n" + "\n".join("        |" + l + "|" for l in s))
check(sum(l.count("\u25a1") for l in s) == 0, "every cell of the screen is a whole character")
print("== the manual, a lesson and other colours, opened with the keys T, U and V")
for k, name, where, what in (("n16", "manual", 0, "Nápověda 1/"), ("n18", "lessons", 0, "Lekce 1/"), ("n19", "colours", 14, "Barvy 1/")):
    s = screen(f"900:n25,1000:n25^,1200:{k},1300:{k}^" + (",1500:e2:+1" if name == "colours" else ""), 2600)
    if name == "colours":
        what = "Barvy 2/"
    if not s[where].startswith(what):
        print("\n".join("        |" + l + "|" for l in s))
    check(s[where].startswith(what) and not any("\u25a1" in l for l in s), f"{name}: {s[where].strip()!r}")
print(f"{fails} FAILED" if fails else "ALL PASS")
sys.exit(fails != 0)
