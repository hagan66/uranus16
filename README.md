# URANUS 16

*English · [Svenska](README.sv.md)*

## [Open the sound editor](https://jollybob66.github.io/uranus16/editor.html)

[![The sound editor: a sound step by step, with a picture of what every knob does](https://jollybob66.github.io/uranus16/editor.png)](https://jollybob66.github.io/uranus16/editor.html)

A sound step by step, with a picture of what every knob does, a library for your own sounds, and your FM-1 connected by USB. It runs in the browser, with nothing to install. [How it works](#the-sound-editor)

**[Play the synth in the browser](https://jollybob66.github.io/uranus16/)** · **[Cheat sheet](https://jollybob66.github.io/uranus16/cheatsheet.html)** (two printable pages) · **[Download the firmware](https://github.com/JollyBob66/uranus16/releases/latest)**

**URANUS 16** is an analog-style polysynth of its own, with sixteen voices, for the **M-VAVE FM-1**. The inspiration is the big polysynths of the early 80s, the Roland Jupiter-8 above all. It is built on [fm1-dock](https://github.com/joakimeriksson/fm1-dock) (Joakim Eriksson) and [Dinghy](https://github.com/zvenson/dinghy) (zvenson). It installs in two ways:

- as a **firmware of its own** (`uranus16.fwsc`): the whole FM-1 becomes a URANUS 16, or
- as a **module** (`uranus88.dock`) in fm1-dock, beside its other synths.

GPL-3.0. An unofficial project, not affiliated with Roland or M-VAVE. You install firmware at your own risk.

## The sound

- **16 voices**: 8 on each CPU core. VOICES (on the GLOBAL page) chooses 8, 12 or 16, or **AUTO**, which drops voices by itself when the processor can't keep up. SPLIT and DUAL get 8 + 8.
- **VOICE DEPTH**, as on a prologue: DUO in POLY (a second, detuned voice per key, and with 12 voices or more a third past 60 %: TRIO), sub oscillators in SOLO (−1 and −2 octaves), detune up to 50 cents in UNISON, and the chord type in CHORD (5th, sus2, m, Maj, sus4, m7, 7, 7sus4, Maj7, aug, dim, m7♭5, mMaj7, Maj7♭5).
- **VCO-1**: triangle, saw, pulse and square, with cross mod from VCO-2.
- **VCO-2**: sine, saw, pulse and noise, with sync to VCO-1 and fine tune.
- **Ranges**: 64'–2' for both VCOs.
- **VCO modulator**: LFO and ENV-3 bend VCO-1, VCO-2 or both.
- **Pulse width**, one for each VCO: set by hand, or moved by the LFO or by ENV-3. VCO-2's is `=VCO-1`, the same as VCO-1's, until you turn it.
- **Filter**: a non-resonant HPF, then a resonant 4-pole low-pass (24 dB, or a 12 dB tap) with soft saturation. It self-oscillates at full resonance.
- **Filter modulation**: ENV-1, ENV-1 upside down, ENV-2 or ENV-3, LFO, key follow and velocity.
- **Velocity**: a firm press is louder and brighter than a soft one, most on keys, basses and brass, little on pads, not at all on organs. Set it with VELO on VCA/KEY and VCF MOD. On the FM-1's own keys the two lower rows feel it; the top row (the seven highest keys) always plays the same.
- **Three ADSRs**, with key follow on the times: ENV-1 for the filter, ENV-2 for the VCA, ENV-3 for pitch and pulse width, and for the filter if you choose it there. With ATTACK all the way down ENV-3 is `=ENV-1`: it follows ENV-1, as on the original. Turn any of its knobs and it goes its own way, from where ENV-1 was.
- **LFO**: triangle, saw, square, random and KEY (a new random value with every key), with a per-voice delay and VCA modulation (tremolo).
- **ANALOG**: pitch and filter drift a little differently in every voice.
- **Key assign**: POLY1 (rotating), POLY2, UNISON, SOLO and CHORD, plus portamento. In UNISON and SOLO keys that overlap play legato; **UNI TR** and **SOLO TR** are the same with an attack on every key.
- **VCO-2 intervals** (a fourth or a fifth from VCO-1) and an **inverted ENV-1** for the filter (−ENV-1), for the classic fifths and reversed sweeps.
- **Stereo chorus**, BBD style, modes I, II and I+II.
- **Flanger and phaser** (not on the original), in stereo, with RATE, DEPTH and feedback either way (F.BACK, 0 in the middle: full to the right, hollow to the left; from 1.2 it is as clear to the left as to the right). They sit before the chorus, so both can be on. Saved with the sound.
- **Delay** in time with the tempo or the MIDI clock (not on the original): 1/32 to 1/4 with triplets and dotted notes, in the centre or ping-pong, darker with every repeat. Its AMOUNT is saved with the sound.
- **Reverb** (not on the original): ROOM, HALL or PLATE, with TIME and TONE. How much each sound gets (AMOUNT) is saved with the sound: none on the basses, more on pads and bells.
- **LOW COMP**, last before the output: lifts the low end and holds it, with one GAIN knob, a needle that shows how hard it works, and a choice to send the drums through it. Off until you turn it up.
- **Arpeggiator**: UP, DOWN, U&D and RANDOM over 1–4 octaves, with HOLD.
- **A phrase with each sound** (from 1.2): PLAY plays what the sound was made for, up to four bars with chords. SWING works on it, and with SEQ KEY on TRANSP the keys move it to another key. LENGTH on the SEQUENCER page then shows `SOUND`. When you record with REC, or send a sequence from the editor, PLAY plays yours with every sound, and no sound ever changes it. Turn LENGTH past 16 to hear the sounds' own again; one click back is yours. The 85 older sounds have no phrase.
- **Step sequencer**: 16 steps recorded from the keys, with rests, ties, gate, swing and transposing from the keys.
- **Split and dual**, as on the original: KEY MODE (GLO three times) gives WHOLE, SPLIT (the LOWER sound below the split point, the panel's sound above) or DUAL (both on every key), with eight voices per sound. LOWER is a stored sound, 1–256, with its own octave.
- **Two sequencer tracks**: track 1 plays like the keys (through the split), track 2 always plays the LOWER sound. REC records track 1, REC again track 2.
- **Lock the sequence's sound** (from 1.2): hold PLAY for a second while it runs, and the sequence keeps its sound while you choose and play another. The screen shows its number, such as `SEQ 53`. Hold PLAY again, or stop, and it follows PRESETS as before. While it is locked each sound has eight voices and keeps its own chorus and flanger and its own amounts of delay and reverb. Not in SPLIT or DUAL.
- **Move the sequence an octave** (from 1.2): hold PLAY and press OCT− or OCT+. All its notes move and stay there, and the keys keep their own octave. A sound's own phrase moves until you choose another sound. If the sequence is stopped, PLAY starts it.
- **Early-80s analog-style drum machine**: BD, SD, LT, CP, RS, CB, CH and OH, each with TUNE, DECAY and LEVEL; eight patterns of 16 steps with an accent row, on the same clock as the arpeggiator and sequencer (swing too). Two kits to choose between, SOFT and the punchier HARD (KIT, from version 1.2). MIDI channel 10 plays the drums.
- **256 sound slots, numbered 1–256**: 105 new sounds, and 151 slots of your own on 106–256 (see *The sounds* below, also for an FM-1 that has saved sounds from before 1.2). Turn PRESETS fast to jump. Sounds saved with an earlier version stay as they were. Should you go back to an earlier version, your sounds are still there, without what that version doesn't know. Back them up first: a SAVE there can take away for good what came later, in other sounds too.
- **Knobs that follow your hand**: one click is one step where a control has steps (waves, ranges, modes). Where it is stepless, slow turns are fine and quick ones cover the whole range in about a turn.
- **Smooth knobs**: cutoff, resonance, PW, mixer, level and more glide over about 30 ms instead of stepping, from the panel and over MIDI.
- **Aftertouch**: a hard press gives a gentle vibrato of its own (5.5 Hz, up to 20 cents). Normal playing leaves the pitch alone.
- **LIGHTS** (GLO four times): screen brightness in 8 steps, button lights OFF / GLOW / FULL, key LEDs OFF / PLAYED / STEPS (and the sequencer's steps) / GLOW (every key dim) / ALL (every key lit), and dimming after 1, 5 or 15 minutes.

## The sounds

From version 1.2 URANUS 16 comes with 105 new sounds: 100 from the 1980s, mixed so that you can start at 1 and go up: synth pop, Italo disco, film music, ballads, arcade games, early house. Last come five fat basses that play one key at a time. Every one was programmed for URANUS 16, without samples. The names hint at a mood or a place.

**Press PLAY**, and the sound plays a phrase of its own. Choose another sound, and its phrase takes over at the next bar. TEMPO is yours, and the drums play along as you have set them (DRUM MACHINE › PLAY). When you have recorded a sequence of your own, PLAY plays that instead, until you turn LENGTH on the SEQUENCER page past 16, to `SOUND`.

| Slots | Sounds |
| --- | --- |
| 1–25 | URANUS RISE, BASILDON SEQ, MONTREAL 83, FINAL FLIGHT, MANCHESTER, POCKET BLIP, MUNICH DISCO, TOKYO GLASS, UPSTAIRS, DUSSELDORF, OSLO RIFF, WIEN STRINGS, ENOUGH PLUCK, JUMP START, LEATHER BASS, MERSEY CHOIR, MIAMI NIGHTS, LYON LASER, HAMBURG NITE, ROBOT CHOIR, BEVERLY LEAD, CAR STRINGS, BERLIN METAL, POWER BALLAD, BLADE CITY |
| 26–50 | RIMINI BASS, SHEFFIELD LD, ALPINE PAD, FOUNDRY HIT, TOY PARADE, STADIUM SOLO, ROLLER DISCO, ACID CELLAR, CANDLE LIGHT, HIGH SCORE, MARINA DRIVE, DINER ORGAN, GRID LINES, FRETLESS 86, CRYSTAL RAIN, DETROIT CHRD, PYRO BRASS, SAUCER, BRONX ROCK, SATIN STRGS, RAVE SIREN, ATTIC LIGHTS, ROOFTOP SAX, COIN DROP, LAST DANCE |
| 51–75 | SPEEDBOAT, SKINNY TIE, OFFWORLD, CHICAGO ORG, WINTER TRAIN, SLAP TALK, MUSIC BOX 82, SOHO STAB, PAN PIPE 85, BOSS LEVEL, PROM NIGHT, MODEM LOVE, CRYPT ORGAN, TURBO LEAD, IBIZA SUNSET, TALKING BOX, GHENT STOMP, ICE SKATER, PASTEL POLY, HARBOR HARP, POPLOCK, DEEP TRENCH, JACK BASS, STOCKHOLM 84, CABIN KNIFE |
| 76–100 | HAIRSPRAY, NIGHT PATROL, SILICON KID, RHEIN PAD, BIG HIT 86, COLOGNE SEQ, CRACKED PNO, BAT WINGS, VIDEO DATE, BOOMBOX SUB, NEWSROOM 6, DESERT MOON, EYELINER, QUIZ SHOW, MILANO NITE, SUNSET STRIP, PAPER DOLLS, ZAP ATTACK, RAIN GUITAR, PARIS METRO, LAUNCH PAD, PICK ME UP, FOG MACHINE, GALAXY HALL, LAST TRAIN |
| 101–105 | SAN JOSE LOW, ESSEX BASS, RIPSAW BASS, SLIDE RULE, FUNK CIRCUIT |
| 106–256 | your own (start as INIT) |

**Already have sounds saved on your FM-1?** Then nothing moves when you update: your sounds and the older factory sounds stay where they are, and the new ones go into empty slots from 86 on. If you want the new list from 1, connect the FM-1 by USB and press **Get the new sounds** in the editor's **Library**. It first makes a file of the FM-1 as it is. Your own sounds are kept, and those that are in the way move to a slot after the new ones.

<details><summary>The older list, from version 1.0 and 1.1</summary>

Every factory sound was programmed for URANUS 16. 1–48 are imitations of the kinds of sound the 1981 original shipped with, tuned by measuring brightness, filter movement and attack against recordings of the instrument; none of the maker's own settings are used, and they have no chorus, as the original had none.

| Slots | Group | Sounds |
| --- | --- | --- |
| 1–48 | Classics | NEG SYNC, NEG PLUCK, WET FUNK, SYNC SWEEP, NEW WAVE SYN, SYNC LEAD, FUSION LEAD, FUNK LEAD, CLAV, HARPSICHORD, ECHO PIANO, MELLOW EP, HONKY TONK, XYLO, SITAR, HARP, LO STRINGS, MID STRINGS, HI STRINGS, MELLOW STRGS, LO BRASS, HI BRASS, S&H BRASS, SYNTH BRASS, CHORUS ORGAN, BELL ORGAN, COMBO ORGAN, PIPE ORGAN, DRAWBAR ORG, SOLO VOICE, CHOIR VOICES, SPACE CHIME, GONG, POLY RHYTHM, TAPE ECHO, SOLAR WIND, FAT FIFTHS, WARM FIFTHS, MELLOW BLIP, HARD BLIP, CLARINET, FLUTE, WHISTLE, CELLO, VIOLIN, CHIME, UPRIGHT BASS, HARMONICA |
| 49–52 | Brass | ARENA BRASS, SLOW BRASS, TWIN SAW, STAB 12DB |
| 53–56 | Pads | POLY SWEEP, SPACE STRING, BOWED GLASS, GLASS PAD |
| 57–60 | Leads | UNISON LEAD, SQUARE LEAD, PWM LEAD, RESO LEAD |
| 61–64 | Bass | BASS EIGHT, SUB BASS, ACID URANUS, PLUCK BASS |
| 65–68 | Keys & bells | GLASS BELLS, MUSIC BOX, BRIGHT KEYS, RESO PLUCK |
| 69–72 | Arpeggio | ARP PLUCK, ARP BLIP, RANDOM BLIPS, SEQ OCTAVE |
| 73–76 | Atmosphere | DEEP SPACE, DARK DRONE, OCEAN, MOVIE TITLES |
| 77–81 | 80s | HERO BRASS, ITALO BASS, NEW ROMANTIC, POP SAW LEAD, EYES BASS |
| 82–85 | Flanger & phaser | JET STRINGS, RIPPER LEAD, PHASE PIANO, METAL BASS |

On an FM-1 with the new list you can still have them: download [older-sounds.uranus16](https://jollybob66.github.io/uranus16/older-sounds.uranus16) and open it in the editor (**More**, **Open file**).

</details>

Updating never overwrites sounds of your own: a new factory sound only goes into a slot that is still empty.

## The sound editor

The [sound editor](https://jollybob66.github.io/uranus16/editor.html) runs in the browser, with nothing to install. It has all 60 controls that a sound is made of, and you hear it there or on your FM-1.

- **The tabs** follow the way a sound is built: Sound source, Filter, Volume & keys, Movement, Effects and Rhythm. Each part of a sound has the same picture as on the FM-1, and it follows the knobs. **Everything** shows the whole panel at once.
- **Rhythm** makes drum patterns and a sequence, and you hear them while you make them: in the browser, or on the FM-1 when it is connected and **Hear the FM-1** is chosen. Click the steps, or press **New beat** and **Make a new one**. For the sequence you choose the kind (Bass, Arpeggio, Melody, Acid, Slow pads), the key and the scale, how many notes, how large leaps and how much surprise. **Vary** changes a little. **Factory beat** gives a pattern the steps it came with. **SOFT** and **HARD** are the two drum kits: what you choose is heard at once, and changes KIT on a connected FM-1 too (version 1.2).
- **Send to the FM-1** in Rhythm sends the pattern that is shown and chooses it there, or the sequence, which takes the place of both tracks and LENGTH. Nothing else on the FM-1 changes. **Put back** brings back what the FM-1 had there. **Get both from the FM-1** fetches its patterns and its sequence. This needs version 1.2 on the FM-1, and URANUS 16 chosen there.
- **More** holds Compare (the sound as it was loaded), Vary, Start from scratch, files and links.
- **Connect the FM-1** by USB (Chrome or Edge). What you turn on the screen turns on the synth, and the other way round. The name follows too, and a sound you choose with PRESETS opens in the editor.
- **To keep a sound on the FM-1**, press SAVE twice. A new sound shows `---` until then, and SAVE suggests the first free slot, or the slot that already has its name. PRESETS chooses another. `NOT SAVED: NO ROOM` means that other synths' sounds fill the FM-1: they all share nine places, and URANUS 16 uses up to four.
- **Your library** is kept in that browser. **Back up library** saves all of it in one file, and **Open file** under More opens it. A single sound can be saved as a file or sent as a link.
- **All sounds saved on the FM-1** can be kept in a file: open **Library** and press **Back up FM-1** (by USB, in Chrome or Edge). **Restore from file** shows which slots will change before anything is written, and first makes a file of the FM-1 as it is. It works with every version since 1.0. From version 1.2 the drum patterns, the sequence and the DRUM KIT knobs are in the file too. The settings are not.
- REVERB, DELAY and LOW COMP have settings that all sounds share. Those are on the FM-1 only.

## MIDI

- **In**: notes, pitch bend, mod wheel (CC 1), aftertouch, sustain (CC 64), program change with bank select (CC 0: 0 for 1–128, 1 for 129–256), and a CC for every sound parameter (see the table). Channel 10 plays the drum machine.
- **Out**: the keys as notes, and every turn of a sound parameter as its CC, so a DAW can record your knob moves.
- **MIDI clock** (USB and Bluetooth): arpeggiator, sequencer and drum machine follow it, swing included. Start, Stop and Continue run PLAY. TEMPO then shows `EXT` and the measured tempo. Half a second without clock and it returns to its own tempo. (fm1-dock does not pass clock through from the DIN socket.)

| Page | Knob 1 | Knob 2 | Knob 3 | Knob 4 |
| --- | --- | --- | --- | --- |
| VCO-1 | 14 wave | 15 range | 16 cross mod | 17 PW |
| VCO-2 | 18 wave | 19 range | 20 fine | 21 sync |
| PULSE WIDTH | 17 width 1 | 25 PWM 1 | 3 width 2 | 9 PWM 2 |
| VCO MOD | 22 LFO | 23 ENV-3 | 24 destination | 25 PWM source |
| MIXER | 26 VCO-1 | 27 VCO-2 | 28 HPF | 29 level |
| VCF | 74 cutoff | 71 resonance | 30 slope | 31 env mod |
| VCF MOD | 85 env (92: 64–127 is ENV-3) | 86 LFO | 87 key follow | 88 velocity |
| ENV-1 | 102 A | 103 D | 104 S | 105 R |
| ENV-2 | 73 A | 75 D | 79 S | 72 R |
| ENV-3 | 80 A | 81 D | 82 S | 83 R |
| LFO | 76 rate | 78 delay | 89 wave | 90 tremolo |
| CHORUS | 106 mode | 107 depth | 108 rate | 93 mix |
| FLANGER | 116 mode | 117 rate | 95 depth | 118 feedback |
| VCA / KEY | 109 velocity | 110 env key follow | 5 portamento | 111 analog |
| KEY ASSIGN | 112 mode | 113 voice depth | 114 bend | 115 wheel |
| DELAY | | | | 94 amount |
| REVERB | | | | 91 amount |

The CC value 0–127 is scaled to the knob's range, so CC 14, for example, chooses among the four waveforms.

## The panel

The screen, from the top:
- **The sound**: its number and name, and a dot when it has been changed. Below the name: how the keys play, and ARP, SEQ or REC when they are on. The battery is at the right.
- **The page**: its name, and the button that leads to it. Each square is one of that button's pages, and the filled one is where you are.
- **A picture** of what the page does: the wave, the filter's curve, the envelope, the drums. It follows the knobs as you turn. While you record, it shows the steps on every page.
- **The four knobs**, KNOB 1–4. The one you turn lights up.

| | |
| --- | --- |
| KNOB 1–4 | the page's four controls |
| SELECT | next page (25 pages) |
| ALGORITHM | the filter cutoff, on every page |
| PRESETS | sounds 1–256 (turn fast to jump) |
| EDIT | VCO-1 › VCO-2 › PULSE WIDTH › VCO MOD › MIXER |
| SEL | VCF › VCF MOD › VCA/KEY |
| ENV | ENV-1 › ENV-2 › ENV-3 |
| LFO | LFO |
| FX | CHORUS › FLANGER › DELAY › REVERB › LOW COMP |
| GLO | KEY ASSIGN › GLOBAL (voices, tuning, the sequencer's key mode, stereo width) › KEY MODE (WHOLE / SPLIT / DUAL, LOWER sound, split point, octave) › LIGHTS (screen, buttons, keys, dimming) |
| ARP | arpeggiator on/off |
| SEQ | SEQUENCER › DRUM MACHINE › DRUM KIT. On the drum pages the 16 white keys are steps and the black keys choose the instrument (BD SD LT CP RS CB CH OH AC). |
| PLAY | starts/stops the drum machine and the sound's own phrase, or the sequence you recorded; held while the sequence runs, it locks the sequence's sound, or frees it; held with OCT− or OCT+, it moves the sequence an octave (DRUM MACHINE › PLAY chooses BOTH, DRUMS or SEQ) |
| REC | step recording of track 1, REC again track 2, REC again stores: the keys write steps, SEL a rest, EDIT a tie |
| SAVE | press SAVE, choose a slot with PRESETS, press SAVE again. Any other button cancels. A new sound from the editor starts at the first free slot. |
| OCT− / OCT+ | octave |
| HOME | back to the first page (VCO-1). Hold for fm1-dock's menu. |

Safety nets from fm1-dock:
- Hold **OCT−** while switching the FM-1 on to start the USB rescue, where any firmware can be installed.
- [The Firmware Hub](https://thefirmwarehub.com/#official) takes you back to the original V15. Your URANUS 16 sounds are saved where V15 keeps its 128 voices, so V15's preset names may then look like nonsense, and its own *Reset Patches* does not help. M-VAVE's [FM1 Workbench](https://open.m-vave.com/fm1-workbench) puts them right (Chrome, *Device update* › *Restore factory voices*, with V15 running). **That overwrites your own URANUS 16 sounds, so save them first, with Back up all sounds in the [sound editor](https://jollybob66.github.io/uranus16/editor.html).** That needs URANUS 16 on the FM-1: do it before you go back to V15. If V15 is already on it, install URANUS 16 again, back up, and then go back.
- URANUS 16 does not read other firmwares' sounds, projects or samples.
- The battery is at the top right: three bars, two, one, and red with LOW BATTERY when it is time to charge. While charging it shows more than the battery holds. Charge the FM-1 before you install anything.
- Drum patterns, the sequence and settings are stored when all has been silent for about three seconds. Stop the drums before you switch the FM-1 off, or the latest changes are lost. Sounds are kept with SAVE.

## Building

The chip's compiler (JieLi's clang) exists only for Linux x86-64. GitHub builds the firmware:

1. The workflow `.github/workflows/build.yml` builds on every push with the Firmware Hub's shared workflow ([zvenson/fm1-build](https://github.com/zvenson/fm1-build)). fm1-dock is fetched at a fixed commit.
2. Download the **packages** artifact from the run under the Actions tab: it holds `uranus16.fwsc`. A tag `v1.0` also publishes it as a release, with a build attestation.

The browser version and the cheat sheet are built from the same source by `.github/workflows/pages.yml` (`web/build.sh` does it on your own computer).

## Installing

1. **Try it first.** [The browser version](https://jollybob66.github.io/uranus16/) is the same source compiled for the web. To run the actual package, open it in [fm1-emu](https://joakimeriksson.github.io/fm1-emu/) with **Open .fwsc…** and set the clock to 240 MHz (it needs a fast computer).
2. **Make a backup and have the way back ready.** M-VAVE's V15 is at [thefirmwarehub.com](https://thefirmwarehub.com/#official) and in [m-vave/fm1_open](https://github.com/m-vave/fm1_open).
3. **Install** with M-Flasher (choose `uranus16.fwsc` with CHOOSE FILE), or run `pip3 install mido python-rtmidi` and then `python3 tools/fm1_install.py uranus16.fwsc` from an fm1-dock checkout. The script asks before it writes anything. You can also install fm1-dock from [its page](https://joakimeriksson.github.io/fm1-dock/#install) and drop `uranus88.dock` on its console.

## Status

Tested on a real FM-1: version 1.2 peaked at about 60 % CPU with the sequence, the drums and as many keys as possible at once (the GLOBAL page shows the load: the highest of the last two seconds). With VOICES AUTO the firmware drops voices if it can't keep up. The sound engine, screen, MIDI clock and CCs are also tested on a computer under AddressSanitizer and UBSan. The package also starts and plays in fm1-emu with both flash chips the FM-1 comes with. The real unit has the older one: if yours is from late 2026 or later, please tell how it goes.

## Thanks

- **fm1-dock** (the host and module interface): Joakim Eriksson.
- **Dinghy**: zvenson.
- **Felucca**: Leo Kuroshita / Hügelton Instruments.
- **SLOOP**: isod89.
- The web page's lettering: **Michroma** and **Barlow Condensed**, SIL Open Font License.
