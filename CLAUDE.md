# URANUS 16: notes for whoever works on it next

A polysynth of its own, sixteen voices, as a firmware for the M-VAVE FM-1, plus the same code in the browser and a sound editor.
Live: https://jollybob66.github.io/uranus16/ (player), `/editor.html` (editor), `/cheatsheet.html`. Released through GitHub
releases, which The Firmware Hub reads. The owner writes Swedish: answer in short, plain Swedish. Everything on the site is in English;
the README exists in both languages and both must say the same.

## Where things are
- `modules/uranus88/`: the firmware module (the old project name lives on in the paths; do not rename it, saved sounds depend on the identity).
  `jp_engine.h` engine, `uranus88.c` screens, buttons, MIDI, storage, `jp_pics.h` the picture on each page, `jp_params.h` the 61 values of a sound,
  `jp_presets.h` factory sounds (**generated**: edit `tools/new_sounds.py` (those of 1.2, and their order), `tools/make_presets.py` and `tools/classic_sounds.py`, run the middle one),
  `jp_phrases.h` what PLAY plays for each of those (**generated** by the same, from `tools/phrases.py`). `python3 tools/show_sounds.py OUT` makes a .wav of each (needs `build/song`, from `tests/song.c`).
- `web/`: `wasm.c` stand-in host, `template.html` player, `editor.html` editor and library, `cheat.py` cheat sheet (must stay at two
  A4 pages), `make.py` puts them together from the firmware's own source.
  The editor's pictures are `jp_pics.h`'s too: `jp_pic` in `wasm.c` writes down what `pic_draw` draws, and `picture()` in `editor.html` makes an SVG of it.
- `web/fm1bank.js`: the FM-1's banks over USB and the `.hbk` file, for the editor's **My FM-1** (`make.py` puts it in the page).
- `web/rhythm.js`: what makes up drum patterns and sequences, for the editor's **Rhythm** tab, and the 201 bytes they are (`make.py` puts it in, with the firmware's own patterns). No page in it.
- `tests/`: `host.c` holds the native tests, one mode each, on the stand-in FM-1 in `host_fm1.h`; `screen.c` those of the screen (its pages as pictures in `out/screens/pages`). `tests/editor/` drives the editor in Chrome.
- `fmhub.json`: the hub's card. `what` is cut at 300 characters and may hold no links; `play`, `editor`, `cheat` are link fields.

## Run it
    sh tests/setup.sh          # once: fm1-dock at the pinned commit, and the splash
    sh tests/run.sh            # native tests under ASan/UBSan, 24 modes, the last line must be "editor ok"
    sh web/build.sh            # site/
    sh tests/editor/run.sh     # editor tests in Chrome (playwright)
A push to `main` builds the firmware (the run's `packages` artifact is a test build) and publishes the site when `web/` or the module changed.
A GitHub release with tag `vX.Y.Z` builds `uranus16-X.Y.Z.fwsc` and attaches it. The hub picks it up within about three hours.
If "pages" fails with "No artifacts named github-pages", GitHub is having a bad moment: run it again a few minutes later.

To boot the finished file: fm1-emu (github.com/joakimeriksson/fm1-emu, `tests/emulator/fm1-emu.patch` adds a battery input), then
`fm1-emu --fwsc FILE --flash-chip uc25hq80 --ms 4500 --steps 9000000000 --quiet --keys '3600-4300:n5' --wav x.wav --snap 4300`
in a directory that has `work/`. It takes about four minutes. The splash shows for the first three seconds.

## Rules that must hold
- **Nobody's own sounds may be lost or changed.** A new factory sound goes only into a slot that is still empty (`slot_free`); a changed
  factory sound replaces the saved one only if that is untouched (the hashes in `jp_oldlib.h` and `lib_load`). Test with old banks before a release.
- Push test builds freely, but **release only when the owner has said yes**, and has tried it on their FM-1.
- To release: the version's branch goes into `main` through a pull request (the owner has to say yes to that too), which publishes the site. The tag and the release are the owner's to make on GitHub: give them
  `releases/new?tag=vX.Y.Z&target=main&title=...&body=...` with the text filled in (1.2's is in `docs/release-1.2.0.md`). Then try the finished file in fm1-emu, also with the memory that the version before it left behind.
- The FM-1's own firmware is never in this repo. Licence GPL-3.0-only, like fm1-dock. No maker's sounds are copied: every sound is programmed here.
- Not affiliated with any synth maker. Its name and logo are never on the device.
- With its new values at their defaults (`NEW0`) a sound is what it was in 1.0.3, **sample for sample**: `tests/same.c`, the first thing `run.sh` does.
- A list value never gets longer: a CC is scaled to the length of its list, so one more choice would change what every CC means. Use a new value, 0 = as before.
- `midi_send` has a queue of 64 messages and drops what does not fit: send a few per `draw()`.
- The FM-1 calls itself "Felucca" on USB. The editor never picks a device it does not recognise: 60 CCs would wreck another synth's sound.
- SAVE cannot be pressed over MIDI.

## The editor and the synth: CC 119
`0`, the letters (32..95), then `1` (a sound; its values came first as CCs) or `5` (the same sound, renamed). `3` from the editor every other
second means that it listens. Only then does the synth send `2`, all values and the name, when another sound is chosen on it.
A sound that no slot has shows `---`; SAVE then starts at the slot with that name, or the first free one.

## Backup of the FM-1's sounds (editor, Library, My FM-1)
fm1-dock itself hands out and takes a module's banks over USB (SysEx `F0 7D 48 42`: LIST 0x02, BANKS 0x24, READ 0x25, WRITE 0x26), so it works
with every version since 1.0 and needs nothing of the firmware. A `.hbk` is fm1-dock's own preset file, the same as its page and `tools/dock.py` make.
- Restore: file checked, FM-1 read and **made into a file**, the slots that change shown, and only after a yes: read again (changed since: a new list),
  written, read back, compared. Only a bank that differs is written, and right before the order to write (`E`) the unit's list is asked once more, so that a
  SAVE pressed meanwhile is never written over. Never use BANK_ERASE (0x27). Keep it like that.
- A page cannot know that a file was really made (Cancel in the save dialog, downloads blocked). So never say that it was, and what a restore writes over
  is kept in the browser too (localStorage `uranus16.before`, the last five).
- The write starts the module again: what the settings had not stored yet is lost, and it then tells the editor which sound it has. `wr` in `editor.html`
  makes the editor deaf and silent until it has sent its own sound again.
- **fm1-dock loses about one message in a hundred that comes to it** (`platform_poll`: one that arrives between its own look and `ota_service`'s is
  thrown away). Whatever talks to it has to ask again, and a list has to be checked against the count in its end, or a backup is half without a word.
- After a name's 0 the real FM-1 sends whatever was in its memory; fm1-dock's simulated device sends zeros.
- Not in the file: sounds that were never saved, and the settings. The drum patterns, the sequence and the kit are, from 1.2.
- Known and left: a SAVE or a restore cut off by the power, and the very next one cut off too, can cost one slot what it had new in 1.1 (never its 50 values or its name).
- Known and left: with two FM-1s connected only the first can be used; when all nine bank places are taken, a new bank takes the place of one whose synth is
  no longer installed (as SAVE does); on 1.0 to 1.0.2 the list shows slot 81 as 1.0.3 would, and on all before 1.2 an empty 82 to 85 as 1.2 would.
- Tests: `tests/editor/backup.py` (and `backup.py lost`) against the simulated device, and against a finished `.fwsc` in fm1-emu:
  `node tests/emulator/backup.mjs FM1-LIVE FILE.fwsc` (under a minute; with `old` last for a file from before 1.2; run it on every released file when `fm1bank.js` changes).
- With 1.1 a file can hold four banks. A restore writes the store first, then the halves (`storeFor` in `editor.html`, `jp_merge` in `web/wasm.c`, which is the
  firmware's own loading), so that a cut anywhere leaves each slot as the old sound or the new one, whole. It writes no store when the halves come right without.

## The rhythm by USB, from 1.2 (`data()` in uranus88.c, `Unit.rhythm` in fm1bank.js)
- 201 bytes in one order everywhere: eight patterns, LENGTH, track 1, track 2, DRUM KIT. fm1-dock's MODULE message carries them, one byte in each answer, so the sum is asked for first: often the editor
  has the same already. Written all or none, and never while the FM-1 records. The message goes to the synth that plays: so the editor first asks which one that is.
- Send writes the shown pattern, or LENGTH and both tracks (track 2 sounds too, so it is emptied when a sequence is made), and nothing else. What was there is kept first (localStorage `uranus16.had`, shared by all tabs) for **Put back**, which asks before it
  writes over something that was not sent from here, and keeps that in its turn.
- In a `.hbk` it is an entry named `URANUS 16 RHYTHM`: older editors and fm1-dock's own tools skip it. A restore writes it last, since a bank that is written starts the module again with what it had stored; one
  that the file does not have is put back as it was, also when the first try stopped halfway (`owed` in `editor.html`).
- With 1.0 or 1.1 on the FM-1 everything works but Send, Get and that entry, and the page says that 1.2 is needed.
- Tests: `tests/host.c rhythm`, `tests/editor/rhythm.py`, `tests/editor/backup.py beats`. and part 4 of `tests/emulator/backup.mjs` against a finished file (written, refused, kept through a start, put back after a bank). How long 201 bytes take on a real FM-1 is not measured.

## The two lists of factory sounds, from 1.2
- `FACTORY` has 190: 81 from 1.1, 4 that came first in the test builds of 1.2, the 100 from the 1980s, and five mono basses. `LIST` says which of them lies where in the new list (1 to 105). The code takes the number from `JP_LIST`, and the editor's button names none: a list that grows needs only the READMEs, the release text and `fmhub.json`.
- An FM-1 where nothing was ever saved has the new list. One with saved sounds keeps the old one, slot by slot, and the new ones go into its empty slots from 86 on. Which one it is, is not stored: `list_is_new` counts whose names
  bank 0 has most of. In the new list the first SAVE, wherever it is, writes bank 0 too.
- **Once 1.2 is out, never change a sound in `FACTORY` in place, its order, or `LIST`**: a saved bank is told from a changed one by comparing with them. A new or better sound is a new one, last in `FACTORY`. No two sounds may have the same name: the phrase is found by it.
- The editor's **Get the new sounds** (`relist` in `editor.html`, `jp_relist` in `web/wasm.c`) gives an FM-1 with the old list the new one: everybody's own sounds are kept, those in the new list's slots move to the first free slots after it. It goes the way of a restore
  (file first, list, yes, written, read back), and 129 to 256 are written first. Needs 1.2 on the FM-1. Tests: `tests/editor/backup.py new`, `tests/host.c list`.
- **A version after 1.2 that adds to `LIST` has to solve this first**: an FM-1 with the new list saved in bank 0 gets nothing that `LIST` was given later (`old_rules` returns at once, and `jp_relist` says that it has the list already).
- The old 85 are also `web/older-sounds.uranus16`, a library file on the site.
- The names may hint at where a sound comes from, but are never the name of an artist, a band, a song or a synth maker. The phrases are our own: none may sound like a known riff, least of all where the name hints at one.

## The storage from 1.1 on ("The store" in uranus88.c)
- Banks 0 and 1 are as they always were: 128 sounds of 62 bytes (`NS` = 50 values, 12 letters), readable by every version. **Never change them.**
- What a sound has more (`NX` values, from `P_PW2` on) is in the store: all 256 in one bank of 7944 bytes, in two copies, banks 2 and 3, written by turns with a
  counter. A record holds a check of the 62 bytes it belongs to: one that does not fit its sound (saved by 1.0.x in between, or a cut) is not used.
- SAVE writes the store first and then the bank, and the store only when the sound has something new, or had. Room is asked for first (`bank_free`), and a refused
  SAVE changes nothing. All the synths on an FM-1 share nine places, and this one takes at most four.
- 29 values fit in a record and 11 are used, so **18 are free**. A new one: last in the enum in `jp_params.h`, its default last in `NEW0`, its CC last in `P_CC`, on a page that is
  last in `PAGES` (the settings store the page's number; `make.py` puts it in its place on the web). In a record saved before it came its place holds 0 and not the
  default, so either 0 means "as before" or `store_load` has to know the difference.
- The factory sounds from 82 on (1.2: JET STRINGS, RIPPER LEAD, PHASE PIANO, METAL BASS) are the first with something new of their own: `FACTORY_X`. An untouched one has no record: `plain_x` gives it its
  flanger wherever a sound without a record is loaded, and SAVE writes a record as soon as the sound differs from that (the flanger turned off, too). On a 1.1 they sound without it.
- CC 119: `4` from the editor asks what the synth knows: `6` is 1.1's yes, and 1.2 says `7` too, and then which drum kit it has (`8` SOFT, `9` HARD; the same two set it, from the editor). An older synth says nothing, and the editor then says once that it does not hear the new controls.
- ENV-3 as the filter's envelope (1.2) is a value of its own, `P_VCFE3` with CC 92, but on the screen and in the editor it is the fourth choice of ENV in VCF MODULATION (`env_knob`, `knob_max`; `VCFE3` in `editor.html`).
  `P_VCFENV` is set to ENV-1 beside it, for older versions, and CC 85 turns it off: so 92 always comes after 85. One SAVE on a 1.1 drops it **from every sound**, since the whole store is written with 1.1's ten values: both READMEs say to back up before going back.

## The phrases, from 1.2 (`jp_phr` in uranus88.c, `ph_step` in jp_engine.h, `jp_phrases.h`)
- PLAY plays the phrase of the sound that is chosen, found by its **name** (`phr_of`), until there is a sequence of one's own: another than the one that is there from the start (`SEQ0`), recorded or sent (`seq_mine`). LENGTH past 16 is
  SOUND, one click back is one's own as it was. The choice by hand is two bits in `G_KIT` (4 SOUND, 8 one's own; 0: by what the sequence is), since the settings' 240 bytes are all used. Nothing else of a phrase is stored, and nothing writes into a sequence.
- Another sound takes over at the next bar of the drums' clock. PLAY held locks the sound and its phrase. PLAY and OCT move a phrase only while its sound is chosen. TEMPO is never changed by a phrase; GATE does not work on it. REC shows and plays the tracks.
- The editor's Rhythm tab always plays its own sequence (`jp_play` in `web/wasm.c`). A new FM-1 that is asked for its sequence (Get, a backup) answers with `SEQ0`, not with the phrase.
- Tests: `tests/phrase.c` (with four phrases of its own, and all the factory's with `-DREAL_PHRASES`), and `tests/emulator/memory.mjs`, which also starts a finished file on the memory that 1.1 left, cuts the power in the first SAVE, and sends the real firmware what the editor's **Get the 100 new sounds** would (about ten minutes; run it on every released file).

## What the owner has decided
- **The whole list is new in 1.2: 100 sounds from the 1980s**, mixed and the strongest first, since a new user listens from 1 and up, and each with a phrase of its own on PLAY, which impresses somebody who does not play well (2 January 2027). Few *effect* sounds.
  And five fat mono basses after them, in the spirit of a small mono synth of the time; none of the 100 was to go for them (2 January 2027).
- Of the three EYES sounds only EYES BASS stays (sound 81). EYES HIT and EYES BLIP do not come back.
- Four sounds that show the flanger and the phaser (82 to 85 in the old list): all four stay there (1 January 2027).
- F.BACK below 0 was mended in 1.2, and they said yes to what it costs: a sound saved with it below 0 is not what it was on 1.1 (there the effect all but went away at about -50). At 0 and above every sample is the same. **Say it in the notes of the 1.2 release.**
- From 1.2 it stands on its own: "a polysynth of its own". The Roland Jupiter-8 is named once as the inspiration, in each README and in the hub card (so that a search for it finds this), not in a headline. It stays the same synth, with the same identity: never a second one. The editor has to be easy to find everywhere.
- 1.2 is released together with the page about the desk stand, once the stand is printed, fits together and has its pictures (1 January 2027).
- 1.1 was released on 31 December 2026, after the owner had tested it on their FM-1: everything went well, and the most CPU they saw was about 50%.
- **Keep the editor simple: not many people will dig into everything** (31 December 2026). One button for one thing, names that cannot be mixed up, and what is seldom needed under More. They said yes to one tab for volume and keys, no Import (Open file does it),
  Back up library / Back up FM-1, Factory beat, and the list of devices only when the FM-1 is not found by itself. Repeat and the tab Everything may go too: they have not used them yet. On the synth no page goes, since saved sounds use its knobs.
- Sounds are judged by ear on a real FM-1, and CPU load is measured there too: neither is settled by a test here.
- 256 slots stay (1.1), and what is new is off by itself. VCO-1's width, ENV-1 and the chorus work as before until one of the new knobs is turned.

## Next: version 1.2, a new look and a Rhythm tab (the owner said yes to the sketches)
On the branch `claude/version-1.2`; the design and the plans are in `docs/superpowers/`. 1.1 is what `main` and the site have.
Nothing a knob or a button does changes (but PLAY, which has the sound's own phrase when no sequence is recorded), and no saved sound does, but for a flanger or a phaser with F.BACK below 0.
- **The FM-1's screen (built; the owner has not judged it yet).** The sound in one short band at the top (the number on three red LED digits as in 1.1, the owner's wish; name, key assign, and ARP, SEQ, REC only when on). The page's band says which button leads to
  it and where in that button's row it is (`SEL` and three small squares) instead of `5/25`. A picture of what the page does, drawn from its values as they turn: the
  wave, the filter's curve, the envelope, the flanger's comb. Under it the four knobs: name, a large value, a thin bar; the one being turned is lit. CPU moves to GLOBAL, and is the most there was in the last two seconds (`eng_load`): one that showed every block flickered (the owner, 2 January 2027).
- **The editor (built; the owner has not judged it yet).** Every control is in the page once; a tab (`TABS`) only chooses which groups show. `tests/editor/tabs.py`. Tabs in the order a sound is built (Sound source, Filter, Volume & keys, Movement, Effects, Rhythm, and Everything: the whole panel as before), with large
  pictures and a line of plain words. Library, the sound, Undo, Redo, Name and Keep on top, the rest under More. A tab and the keyboard fit a laptop without scrolling.
- **The editor's Rhythm tab (built; the owner has not judged it yet).** Drums: eight patterns to click, New beat, Vary, Factory beat. Sequence: a kind, key, scale and three sliders make up 16 steps.
  All of it is heard in the browser, from the firmware's own drums and sequencer, or on the FM-1 when it is connected and "Hear the FM-1" is chosen (the owner's wish after trying it): `there()` in `editor.html` counts the steps and plays every hit and
  note over MIDI, a little ahead of its time, so nothing is written on the FM-1 and it works from 1.0 (`tests/editor/onfm1.py`). GATE, SWING and ACCENT are then the page's, not the FM-1's knobs, and an ARP that is on there arpeggiates the notes.
  Send, Put back, Get and the backup are above, "The rhythm by USB".
- **PLAY held locks the sequence's sound (built; the owner has tried it)**, their wish of 1 January 2027: SPLIT was too complicated for it. Inside the engine it is a key mode of its own, `KM_LOCK`: both tracks on layer 1 with
  a copy of the sound in `jp_p2`, 8 + 8 voices, and no note is let go when it comes or goes. The sequence keeps its own effects (their wish after trying it): `fx_two` and `fx_apart`, a second flanger and chorus (`fl[1]`, `ch[1]`) and its own
  amounts into the one delay and the one reverb; off, it costs nothing and every sample is as before. Nothing of it is stored. A press that may become a hold stops when it is let go. `tests/host.c seqlock`. PLAY held with OCT-, OCT+ moves the notes of both tracks for good (`seq_octave`), all or none,
  and takes back a lock that the same press made. Both are in commits of their own. On the FM-1 "it seems to work well", and the most CPU the owner saw was about 60%, with the sequence, the drums and as many keys as they could press.
- **A second drum kit, HARD (built; the owner has heard it: the rim shot was wrong and is mended)**, their wish of 1 January 2027, in the manner of a 909 (say so nowhere on the device or the site). KIT has the place INST had on DRUM KIT: the black keys
  choose the instrument, on both drum pages. The settings' 240 bytes are all used, so it is in `G_KIT`, a byte that had no knob since before 1.0 and holds 1 or 0 there: 2 is HARD. By USB and in a `.hbk` it is 128 more in the kit's first byte (177),
  so a file from before it is SOFT. SOFT is sample for sample what it was. `tests/host.c kit`. Asked to (1 January 2027), its sounds were held against recordings of a real 909 at
  known places of its knobs (npm `@fluid-music/tr-909`, free, but not to be changed or sold: **never in this repo**), only to measure pitch, envelope and spectrum over time: on average 3.5 dB from them in ten bands, where the first try was 6.7 and SOFT is 7.6.
  So BD's TUNE is how high the tone falls from and how slowly, not where it ends. A 909 has no cowbell: HARD's is made up, as its hats are (the real ones are recordings of cymbals). The editor's Rhythm tab has SOFT and HARD (`setKit`): one switch for all patterns, the same as the FM-1's KIT. They tell each other on CC 119 (`8`, `9`); when one is connected the editor takes over what the FM-1 has,
  and Undo leaves it alone. Send does not write it: without Connect it only says when the FM-1 has the other kit.
- **ENV-3 to the filter (built; the owner has not heard it yet)**, their wish while testing 1.1: the fourth choice of ENV in VCF MODULATION, and ENV-3 is on the editor's Filter tab too.
- The player on the web shows the same screen, so the owner can judge it there first.

## Later (ideas, nothing is decided)
- Also wished for or thought of: soft overdrive, a random sound, an oscilloscope.
- Editor: a panel for what all sounds share: LOW COMP (GAIN, DRUMS), REVERB (TYPE, TIME, TONE), DELAY (TIME, REPEATS, MODE). The synth must learn to receive those
  over USB. LOW COMP is not heard in the browser until then, so the bass can sound thinner there than on the synth.
- STL files of the desk stand on the web page, once it has been printed and fits.
