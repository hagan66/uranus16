#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""site/cheatsheet.html: two A4 pages (landscape), read out of the firmware's own source, so that they agree with it."""
import base64, html, re
from pathlib import Path
R = Path(__file__).resolve().parent.parent
C = (R / "modules/uranus88/uranus88.c").read_text(); S = (R / "modules/uranus88/jp_presets.h").read_text(); H = (R / "modules/uranus88/jp_params.h").read_text()
e = html.escape
b64 = lambda p: base64.b64encode((R / "web/fonts" / p).read_bytes()).decode()
names = {m[1]: re.findall(r'"([^"]*)"', m[2]) for m in re.finditer(r"static const char \*const (N_\w+)\[[^\]]*\] = \{(.*?)\};", C, re.S)}
params = re.findall(r"\bP_\w+", re.sub(r"/\*.*?\*/", "", H[H.index("enum {"):H.index("NP\n")], flags=re.S))
cc = [int(x) for x in re.findall(r"\b\d+(?=,)", re.sub(r"/\*.*?\*/", "", C[C.index("P_CC[NP] = {") + 12:C.index("};", C.index("P_CC[NP] = {"))]))]
assert len(params) == len(cc), (len(params), len(cc))
CC = dict(zip(params, cc))
blk = C[C.index("PAGES[NPAGES] = {"):C.index("enum { PG_VCO1")]
pages = []
for m in re.finditer(r'\{"([^"]+)", (CO_\w+), \{(.*?)\}\}\}', blk, re.S):
    ks = re.findall(r'\{(\d), ([^,]+), ([^,]+), (K_\w+), "([^"]*)", (\w+)', m[3] + "}")
    pages.append((m[1], m[2][3:].lower(), ks))
assert len(pages) == 25 and all(len(k) == 4 for _, _, k in pages), [(n, len(k)) for n, _, k in pages]
P = {n: (c, k) for n, c, k in pages}
WAY = [("EDIT", ["VCO-1", "VCO-2", "PULSE WIDTH", "VCO MODULATOR", "SOURCE MIX"]), ("SEL", ["VCF", "VCF MODULATION", "VCA / KEYBOARD"]), ("ENV", ["ENV-1", "ENV-2  (VCA)", "ENV-3"]),
       ("LFO", ["LFO"]), ("FX", ["CHORUS", "FLANGER", "DELAY", "REVERB", "LOW COMP"]), ("GLO", ["KEY ASSIGN", "GLOBAL", "KEY MODE", "LIGHTS"]),
       ("ARP", ["ARPEGGIO"]), ("SEQ", ["SEQUENCER", "DRUM MACHINE", "DRUM KIT"])]
assert sorted(p for _, l in WAY for p in l) == sorted(P)
RANGE = {"FINE": "±1 semitone", "SPLIT": "note", "LOWER": "sound 1–256", "BEND": "0–12 semitones", "TEMPO": "40–240 BPM", "LENGTH": "1–16 steps", "PATTERN": "1–8", "SCREEN": "1–8", "LOW OCT": "−2 to +1"}


def cell(k):
    _, idx, mx, kind, label, nm = k
    if kind == "K_NONE":
        return "<td></td>"
    v = " ".join(f"<span>{e(x)}</span>" for x in names[nm]) if kind == "K_ENUM" else "1–4 octaves" if (label, kind) == ("RANGE", "K_INT1") else e(RANGE.get(label, ""))
    c = f"<i>{CC[idx]}</i>" if idx in CC else ""
    return f"<td><b>{e(label)}</b>{c}" + (f"<small>{v}</small>" if v else "") + "</td>"


rows = ""
for btn, l in WAY:
    for i, p in enumerate(l):
        c, ks = P[p]
        rows += f'<tr class="{c}{" first" if not i else ""}">' + (f'<th class="btn" rowspan="{len(l)}"><kbd>{btn}</kbd></th>' if not i else "") + f"<th>{e(p.replace('  ', ' '))}</th>" + "".join(cell(k) for k in ks) + "</tr>"
fac = [m[1] for m in re.finditer(r'\}, "([^"]+)"\},', S)]
snd = [fac[int(i)] for i in re.findall(r"\d+", re.search(r"LIST\[JP_LIST\] = \{(.*?)\};", S, re.S)[1])]; NF = len(snd)     # the list of an FM-1 without saved sounds
sounds = '<ol>' + "".join(f'<li value="{j}">{e(n)}</li>' for j, n in enumerate(snd, 1)) + "</ol>"
DR = names["N_DRI"]; FULL = dict(BD="bass drum", SD="snare", LT="low tom", CP="clap", RS="rim shot", CB="cowbell", CH="closed hat", OH="open hat", AC="accent")
W = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26}; BK = [int(x) for x in re.search(r"BLACK_KEY\[DR_ROWS\] = \{([^}]*)\}", C)[1].split(",")]
kb, w = "", 0
for k in range(27):
    if k in W:
        kb += f'<div class="w c{w // 4}" style="left:{w * 6.25}%">{w + 1}</div>'; w += 1
    else:
        kb += f'<div class="b" style="left:{(w - .33) * 6.25}%">{DR[BK.index(k)] if k in BK else ""}</div>'
T = f'''<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><title>URANUS 16: cheat sheet</title>
<!-- SPDX-License-Identifier: GPL-3.0-only. Made by web/cheat.py from the firmware's source. Fonts: SIL Open Font License 1.1. -->
<style>
@font-face {{ font-family: Michroma; src: url(data:font/woff2;base64,{b64("michroma-latin-400-normal.woff2")}) format("woff2"); }}
@font-face {{ font-family: BC; font-weight: 400; src: url(data:font/woff2;base64,{b64("barlow-condensed-latin-400-normal.woff2")}) format("woff2"); }}
@font-face {{ font-family: BC; font-weight: 600; src: url(data:font/woff2;base64,{b64("barlow-condensed-latin-600-normal.woff2")}) format("woff2"); }}
@page {{ size: A4 landscape; margin: 9mm 10mm; }}
:root {{ --red: #d43a2c; --orange: #ee7a21; --yellow: #f0b22c; --white: #b9b4a6; --blue: #3a74d4; --grey: #85888c; --green: #2a9a58; }}
* {{ box-sizing: border-box; }}
body {{ margin: 0; background: #fff; color: #17181a; font: 400 11.5pt/1.25 BC, "Arial Narrow", sans-serif; -webkit-print-color-adjust: exact; print-color-adjust: exact; }}
section {{ max-width: 277mm; margin: 0 auto; }}
header {{ background: #141517; color: #ece7da; padding: 3.2mm 5mm; display: flex; justify-content: space-between; align-items: baseline; gap: 5mm; border-bottom: .8mm solid var(--orange); }}
h1 {{ font: 400 16pt/1 Michroma, sans-serif; letter-spacing: .14em; margin: 0; }} header p {{ margin: 0; }}
h2 {{ font-size: 14pt; margin: 0 0 1.5mm; }} h3 {{ font-size: 12pt; margin: 0 0 .5mm; }} p {{ margin: 0 0 1.4mm; }}
kbd {{ font: 600 10.5pt/1 BC, sans-serif; background: #e4dfd1; border-radius: .6mm; padding: .3mm 1.5mm; box-shadow: 0 .4mm 0 #8d8878; white-space: nowrap; }}
table {{ border-collapse: collapse; width: 100%; margin-top: 2mm; font-size: 11pt; line-height: 1.12; }}
th {{ text-align: left; font-weight: 600; }} thead th {{ padding: .5mm 1.5mm; border-bottom: .4mm solid #17181a; }}
tbody tr {{ border-bottom: .15mm solid #cfcfcf; }} tbody tr.first {{ border-top: .4mm solid #17181a; }}
tbody th, td {{ padding: .65mm 1.2mm; vertical-align: top; }} tbody th:not(.btn) {{ border-left: 2mm solid var(--c); white-space: nowrap; }}
{"".join(f".{c} {{ --c: var(--{c}); }} " for c in ("red", "orange", "yellow", "white", "blue", "grey"))}
td i {{ font-style: normal; color: #fff; background: #55585c; border-radius: .5mm; padding: 0 1mm; margin-left: 1.2mm; font-size: 9.2pt; }}
td small {{ font-size: 9.7pt; margin-left: 1.6mm; color: #3d3f42; }} td small span:not(:last-child)::after {{ content: " ·"; }}
.cols {{ display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 6mm; margin-top: 4mm; }}
.sounds {{ margin-top: 2.5mm; }} .sounds ol {{ columns: 10; column-gap: 2mm; }}
ol {{ margin: 0; padding: 0; list-style: none; font-size: 10.3pt; line-height: 1.2; }} li {{ white-space: nowrap; }} li::before {{ content: attr(value) " "; color: #77797c; }}
.kb {{ position: relative; height: 23mm; margin: 1.5mm 0 1.5mm; }} .kb div {{ position: absolute; text-align: center; font-weight: 600; }}
.w {{ width: 6.25%; top: 0; bottom: 0; border: .25mm solid #17181a; border-radius: 0 0 1mm 1mm; padding-top: 13.9mm; background: linear-gradient(#fff 84%, var(--c) 84%); }}
.c0 {{ --c: var(--red); }} .c1 {{ --c: var(--yellow); }} .c2 {{ --c: var(--green); }} .c3 {{ --c: var(--blue); }}
.b {{ width: 4.2%; height: 13.5mm; background: #17181a; color: #fff; z-index: 2; padding-top: 7.5mm; font-size: 10pt; border-radius: 0 0 .7mm .7mm; }}
.two {{ break-before: page; }} footer {{ margin-top: 2.5mm; font-size: 9.5pt; color: #55585c; }} a {{ color: inherit; }}
@media screen {{ body {{ background: #d9dadb; padding: 14px; }} section {{ background: #fff; padding: 9mm 10mm; margin-bottom: 14px; max-width: 297mm; overflow-x: auto; }} }}
@media screen and (max-width: 900px) {{ section {{ padding: 14px; }} .cols {{ grid-template-columns: 1fr; }} .sounds ol {{ columns: 3; }} table {{ min-width: 760px; }} .kb {{ min-width: 560px; }} header {{ flex-wrap: wrap; }} }}
</style></head><body>
<section><header><h1>URANUS 16</h1><p>Every page and knob. The button on the left opens its first page; press again for the next. Squares on the screen show which.</p></header>
<table><thead><tr><th>Button</th><th>Page</th><th style="width:22%">Knob 1</th><th style="width:25%">Knob 2</th><th style="width:21%">Knob 3</th><th style="width:18%">Knob 4</th></tr></thead><tbody>{rows}</tbody></table>
<footer>The number in the grey box is the control's MIDI CC, in and out. Controls with a CC are saved with the sound; the others are shared by all sounds. SELECT turns through all {len(pages)} pages.</footer></section>
<section class="two"><header><h1>URANUS 16</h1><p>Sounds, drums and everyday moves</p></header>
<div class="sounds">{sounds}</div>
<div class="cols"><div><h2>Sounds</h2>
<p><b>PRESETS</b> picks a sound, 1–256. Slots {NF + 1}–256 are free for your own. An FM-1 where you saved sounds before 1.2 keeps its older list.</p>
<p><b>Save:</b> <kbd>SAVE</kbd>, turn PRESETS to a slot, <kbd>SAVE</kbd> again. Any other button cancels.</p>
<p><b>ALGORITHM</b> is the filter cutoff on every page.</p>
<p><kbd>OCT −</kbd> <kbd>OCT +</kbd> move the keys. <kbd>HOME</kbd> goes to VCO-1; hold it for the FM-1's menu.</p>
<p>Press harder for louder and brighter (the two lower key rows). Top right on the screen: the battery.</p></div>
<div><h2>Playing and recording</h2>
<p><kbd>ARP</kbd>: the arpeggiator. <kbd>PLAY</kbd>: the drums and the sound's own phrase, or the sequence you recorded (<b>LENGTH</b>, <kbd>SEQ</kbd> knob 2, past 16: the sound's again). <b>Hold PLAY</b> while they run to lock the sequence's sound or free it. PLAY + <kbd>OCT −</kbd> <kbd>OCT +</kbd> moves its notes.</p>
<p><kbd>REC</kbd> records track 1: a key is a step, <kbd>SEL</kbd> a rest, <kbd>EDIT</kbd> a tie. <kbd>REC</kbd> again: track 2 (the LOWER sound), then done.</p>
<p><b>VOICE DEPTH</b> (<kbd>GLO</kbd>, knob 2) fattens the sound. POLY: a 2nd, then a 3rd detuned voice. SOLO: sub octaves. UNISON: wider. CHORD: 14 chords. (TR modes: every key attacks.)</p>
<p><b>Two sounds:</b> KEY MODE, SPLIT or DUAL, eight voices each.</p></div>
<div><h2>MIDI</h2>
<p>Program change picks sounds 1–128; after CC 0 = 1 it picks 129–256.</p>
<p>Mod wheel CC 1, sustain CC 64, pitch bend, aftertouch. Channel 10 plays the drums.</p>
<p>MIDI clock over USB or Bluetooth drives the arpeggio, sequencer, drums and delay.</p>
<p><b>Sound editor</b>, in the browser and over USB:<br><b>jollybob66.github.io/uranus16/editor.html</b></p></div></div>
<h2 style="margin-top:3mm">Drum machine: press <kbd>SEQ</kbd> twice, then the keys are the steps</h2>
<div class="kb">{kb}</div>
<p>White keys switch steps 1–16 for the drum you chose. Black keys choose the drum: {", ".join(f"{d} {FULL[d]}" for d in DR)}. DRUM KIT: KIT is SOFT or HARD; TUNE, DECAY and LEVEL for each drum.</p>
<footer>Play it in the browser: jollybob66.github.io/uranus16. Source and manual: github.com/JollyBob66/uranus16. An independent project, not affiliated with M-VAVE or any synth maker.</footer></section>
</body></html>
'''
(R / "site/cheatsheet.html").write_text(T)
print("site/cheatsheet.html", len(T) // 1024, "KB")
