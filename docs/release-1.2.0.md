<!-- The text for the release v1.2.0 on GitHub, title "URANUS 16 v1.2.0". Nothing reads this file. -->
**New: a screen that shows what the knobs do, an editor in tabs with a Rhythm page, and 105 new sounds.**

- **105 new sounds**: 100 from the 1980s, mixed so that you can start at 1 and go up, and then five fat mono basses. **Press PLAY**, and each of them plays a phrase of its own. A sequence you have recorded plays instead, and is never changed by it: on the SEQUENCER page, turn LENGTH past 16 to `SOUND` to hear the sounds' own, and one click back for yours.
- **Your own sounds stay where they are.** On an FM-1 with saved sounds the older list stays too, and the new sounds go into empty slots from 86 on. To get the new list from 1: connect by USB, open **Library** in the [sound editor](https://jollybob66.github.io/uranus16/editor.html) and press **Get the new sounds**. It makes a file of the FM-1 first, and keeps every sound of your own.
- **The screen**: every page has a picture of what it does, such as the wave, the filter's curve or the envelope, and it moves as you turn. The four values are larger, and small squares show where you are among a button's pages. The CPU figure is on the GLOBAL page and stands still: it is the highest of the last two seconds.
- **The [sound editor](https://jollybob66.github.io/uranus16/editor.html)** has tabs in the order a sound is built, with the same pictures. **Everything** still shows the whole panel.
- **Rhythm**, a new tab in the editor: make drum patterns and a 16-step sequence, hear them in the browser or on the FM-1, and send them to it. **Put back** brings back what the FM-1 had.
- **A second drum kit**, HARD: a punchier set of the same eight drums. SEQ three times to DRUM KIT, then KIT. SOFT is the kit as it was. The instrument is chosen with the black keys, as before; the INST knob made room for KIT. The editor's Rhythm tab has both kits too.
- **Back up FM-1** now takes the drum patterns, the sequence and the DRUM KIT knobs too. Older backups still open.
- **Lock the sequence's sound**: hold PLAY for a second while the sequence runs, and it keeps its sound, with its own reverb, delay and chorus, while you choose and play another. Hold PLAY again, or stop, and it follows PRESETS as before. PLAY therefore stops a running sequence when you let go of the button, not when you press it.
- **Move the sequence an octave**: hold PLAY and press OCT− or OCT+. This works on a sound's own phrase too, until you choose another sound.
- **ENV-3 can move the filter**: the last choice of ENV on the VCF MOD page.
- The sounds of 1.0 and 1.1 are still there for everyone, as [a file for the editor](https://jollybob66.github.io/uranus16/older-sounds.uranus16).

**One change you may hear:** in the flanger and phaser, F.BACK below 0 is now as clear as above it. In 1.1 the effect almost went away at about -50. A sound you saved with F.BACK below 0 will sound different. Every other sound is as it was.

Your own sounds and settings stay. **Back up before you go back to an older version:** saving one sound in 1.1 removes ENV-3 to the filter from all your sounds.

## Install

Back up your sounds in the editor first (**Library**, **Back up FM-1**). Then install `uranus16-1.2.0.fwsc` with M-Flasher or any FM-1 installer, over the version you have. The [manual](https://github.com/JollyBob66/uranus16#readme) has the steps, and there is a [cheat sheet](https://jollybob66.github.io/uranus16/cheatsheet.html) to print.
