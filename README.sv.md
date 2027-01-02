# URANUS 16

*[English](README.md) · Svenska*

## [Öppna ljudeditorn](https://jollybob66.github.io/uranus16/editor.html)

[![Ljudeditorn: ett ljud steg för steg, med en bild av vad varje reglage gör](https://jollybob66.github.io/uranus16/editor.png)](https://jollybob66.github.io/uranus16/editor.html)

Bygg ett ljud steg för steg, med en bild av vad varje reglage gör, ett bibliotek för dina egna ljud och din FM-1 ansluten med USB. Editorn körs i webbläsaren, utan att något behöver installeras, och är på engelska. [Så fungerar den](#ljudeditorn)

**[Spela synten i webbläsaren](https://jollybob66.github.io/uranus16/)** · **[Fusklapp](https://jollybob66.github.io/uranus16/cheatsheet.html)** (två sidor att skriva ut, på engelska) · **[Ladda ner firmwaren](https://github.com/JollyBob66/uranus16/releases/latest)**

**URANUS 16** är en egen polysynt med analog karaktär och sexton röster, för **M-VAVE FM-1**. Inspirationen är de stora polysyntarna från tidigt 80-tal, framför allt Roland Jupiter-8. Den bygger på [fm1-dock](https://github.com/joakimeriksson/fm1-dock) (Joakim Eriksson) och [Dinghy](https://github.com/zvenson/dinghy) (zvenson). Firmwaren går att installera på två sätt:

- som en **egen firmware** (`uranus16.fwsc`), där hela FM-1 blir en URANUS 16, eller
- som en **modul** (`uranus88.dock`) i fm1-dock, bredvid de andra syntarna där.

GPL-3.0. Projektet är inofficiellt och inte knutet till Roland eller M-VAVE. Du installerar firmware på egen risk.

## Ljudet

- **16 röster**: 8 på varje CPU-kärna. VOICES (på GLOBAL-sidan) väljer 8, 12 eller 16, eller **AUTO**, där antalet röster minskar av sig självt om processorn inte hinner med. SPLIT och DUAL får 8 + 8.
- **VOICE DEPTH** som på en prologue: DUO i POLY (en andra, förstämd röst per tangent, och med 12 röster eller fler en tredje över 60 %: TRIO), sub-oscillatorer i SOLO (−1 och −2 oktaver), detune upp till 50 cent i UNISON och ackordtyp i CHORD (5th, sus2, m, Maj, sus4, m7, 7, 7sus4, Maj7, aug, dim, m7♭5, mMaj7, Maj7♭5).
- **VCO-1**: triangel, såg, puls och fyrkant. Har cross mod från VCO-2.
- **VCO-2**: sinus, såg, puls och brus. Har sync till VCO-1 och fininställning.
- **Lägen**: 64'–2' för båda VCO:erna.
- **VCO-modulator**: LFO och ENV-3 styr tonhöjden för VCO-1, VCO-2 eller båda.
- **Pulsbredd**, en för varje VCO: ställs för hand eller styrs av LFO eller ENV-3. VCO-2:ans är `=VCO-1`, alltså samma som VCO-1:ans, tills du vrider på den.
- **Filter**: ett icke-resonant HPF följt av ett resonant 4-poligt lågpassfilter (24 dB, eller ett uttag på 12 dB) med mjuk mättning. Filtret självsvänger på högsta resonans.
- **Filtermodulation**: ENV-1, ENV-1 upp och ner, ENV-2 eller ENV-3, LFO, key follow och anslag.
- **Anslag**: ett hårt tryck låter starkare och ljusare än ett löst, mest på klaviaturljud, basar och brass, lite på mattor och inte alls på orglar. Ställs med VELO på VCA/KEY och VCF MOD. På FM-1:ans egna tangenter känner de två nedre raderna av det; den översta (de sju högsta tangenterna) spelar alltid lika.
- **Tre ADSR**, med key follow på tiderna: ENV-1 till filtret, ENV-2 till VCA:n och ENV-3 till tonhöjd och pulsbredd, och till filtret om du väljer den där. Med ATTACK längst ner står ENV-3 på `=ENV-1`: den följer ENV-1, som på originalet. Vrid på någon av dess rattar så går den sin egen väg, från där ENV-1 var.
- **LFO**: triangel, såg, fyrkant, slump och KEY (ett nytt slumpvärde för varje ton), med fördröjning per röst och VCA-modulation (tremolo).
- **ANALOG**: låter tonhöjd och filter glida lite olika i varje röst.
- **Key assign**: POLY1 (roterande), POLY2, UNISON, SOLO och CHORD, plus portamento. I UNISON och SOLO spelas toner som överlappar legato. **UNI TR** och **SOLO TR** är samma sak men med ny ansats på varje tangent.
- **Intervall på VCO-2** (en kvart eller kvint från VCO-1) och en **omvänd ENV-1** till filtret (−ENV-1), för de klassiska kvinterna och bakvända svepen.
- **Stereochorus** i BBD-stil med lägena I, II och I+II.
- **Flanger och phaser** (fanns inte på originalet) i stereo, med RATE, DEPTH och återkoppling åt båda hållen (F.BACK, 0 i mitten: fylligt åt höger, ihåligt åt vänster; från 1.2 hörs det lika tydligt åt vänster som åt höger). De ligger före chorusen, så båda kan vara på samtidigt. Sparas med ljudet.
- **Delay** i takt med tempot eller MIDI-klockan (fanns inte på originalet): 1/32 till 1/4 med trioler och punkterade noter, i mitten eller ping-pong, mörkare för varje upprepning. AMOUNT sparas med ljudet.
- **Reverb** (fanns inte på originalet): ROOM, HALL eller PLATE, med TIME och TONE. Hur mycket varje ljud får (AMOUNT) sparas med ljudet: inget på baserna, mer på pads och klockor.
- **LOW COMP**, sist före utgången: lyfter basen och håller i den, med en GAIN-ratt, en nål som visar hur hårt den jobbar och ett val om trummorna ska gå genom den. Avstängd tills du vrider upp den.
- **Arpeggiator**: UP, DOWN, U&D och RANDOM över 1–4 oktaver, med HOLD.
- **En slinga till varje ljud** (från 1.2): PLAY spelar det som ljudet är gjort för, upp till fyra takter med ackord. SWING fungerar på den, och med SEQ KEY på TRANSP flyttar tangenterna den till en annan tonart. LENGTH på sidan SEQUENCER visar då `SOUND`. När du spelar in med REC, eller skickar en sekvens från editorn, spelar PLAY din till alla ljud, och inget ljud ändrar den någonsin. Vrid LENGTH förbi 16 för att höra ljudens egna igen; ett klick tillbaka är din. De 85 äldre ljuden har ingen slinga.
- **Stegsekvenser**: 16 steg som spelas in från tangenterna, med paus, bindning, gate, swing och transponering från tangenterna.
- **Split och dual** som på originalet: KEY MODE (GLO tre gånger) ger WHOLE, SPLIT (LOWER-ljudet under splitpunkten, panelens ljud ovanför) eller DUAL (båda på varje tangent), med åtta röster per ljud. LOWER är ett sparat ljud, 1–256, med egen oktav.
- **Två sekvensspår**: spår 1 spelas som tangenterna (genom splitten), spår 2 spelar alltid LOWER-ljudet. REC spelar in spår 1, REC igen spår 2.
- **Lås sekvensens ljud** (från 1.2): håll in PLAY en sekund medan den spelar, så behåller sekvensen sitt ljud medan du väljer och spelar ett annat. Skärmen visar dess nummer, till exempel `SEQ 53`. Håll in PLAY igen, eller stoppa, så följer den PRESETS som förut. Medan ljudet är låst har varje ljud åtta röster och behåller sin egen chorus och flanger och sin egen mängd delay och reverb. Går inte i SPLIT eller DUAL.
- **Flytta sekvensen en oktav** (från 1.2): håll in PLAY och tryck OCT− eller OCT+. Alla toner flyttas och stannar där, och tangenterna behåller sin egen oktav. Ett ljuds egen slinga flyttas tills du väljer ett annat ljud. Om sekvensen står still startar PLAY den.
- **Trummaskin i analog 80-talsstil**: BD, SD, LT, CP, RS, CB, CH och OH med TUNE, DECAY och LEVEL för varje, åtta mönster om 16 steg med accentrad, på samma klocka som arpeggiator och sekvenser (swing också). Två kit att välja mellan, SOFT och det hårdare HARD (KIT, från version 1.2). Kanal 10 via MIDI spelar trummorna.
- **256 ljudplatser, numrerade 1–256**: 105 nya ljud och 151 egna platser på 106–256 (se *Ljuden* nedan, också för en FM-1 med sparade ljud från före 1.2). Vrid PRESETS snabbt för att hoppa. Ljud som är sparade med en tidigare version är som de var. Går du tillbaka till en tidigare version finns dina ljud kvar, men utan det som den versionen inte känner till. Säkerhetskopiera dem först: om du sparar ett ljud där kan det som kommit senare försvinna för gott, också ur andra ljud.
- **Rattar som följer handen**: ett klick är ett steg där reglaget har steg (vågformer, lägen). Där det är steglöst ger långsam vridning finlir, och snabb vridning tar hela området på ungefär ett varv.
- **Mjuka rattar**: cutoff, resonans, PW, mixer, nivå med flera glider över ungefär 30 ms i stället för att hoppa i steg, både från panelen och via MIDI.
- **Eftertryck**: ett hårt tryck på tangenten ger ett eget mjukt vibrato (5,5 Hz, upp till 20 cent). Vanligt spel påverkar inte tonhöjden.
- **LIGHTS** (GLO fyra gånger): skärmens ljusstyrka i 8 steg, knappbelysning OFF / GLOW / FULL, tangent-LED:er OFF / PLAYED / STEPS (även sequencerns steg) / GLOW (alla tangenter svagt) / ALL (alla tangenter lyser) och dimning efter 1, 5 eller 15 minuter.

## Ljuden

Från version 1.2 har URANUS 16 105 nya ljud: 100 från 1980-talet, blandade så att du kan börja på 1 och gå uppåt: syntpop, italodisco, filmmusik, ballader, arkadspel, tidig house. Sist kommer fem feta basar som spelar en tangent i taget. Alla är programmerade för URANUS 16, utan samplingar. Namnen antyder en stämning eller en plats.

**Tryck på PLAY**, så spelar ljudet en egen slinga. Välj ett annat ljud, så tar dess slinga över vid nästa takt. TEMPO bestämmer du, och trummorna spelar med som du har ställt in dem (DRUM MACHINE › PLAY). När du har spelat in en egen sekvens spelar PLAY den i stället, tills du vrider LENGTH på sidan SEQUENCER förbi 16, till `SOUND`.

| Platser | Ljud |
| --- | --- |
| 1–25 | URANUS RISE, BASILDON SEQ, MONTREAL 83, FINAL FLIGHT, MANCHESTER, POCKET BLIP, MUNICH DISCO, TOKYO GLASS, UPSTAIRS, DUSSELDORF, OSLO RIFF, WIEN STRINGS, ENOUGH PLUCK, JUMP START, LEATHER BASS, MERSEY CHOIR, MIAMI NIGHTS, LYON LASER, HAMBURG NITE, ROBOT CHOIR, BEVERLY LEAD, CAR STRINGS, BERLIN METAL, POWER BALLAD, BLADE CITY |
| 26–50 | RIMINI BASS, SHEFFIELD LD, ALPINE PAD, FOUNDRY HIT, TOY PARADE, STADIUM SOLO, ROLLER DISCO, ACID CELLAR, CANDLE LIGHT, HIGH SCORE, MARINA DRIVE, DINER ORGAN, GRID LINES, FRETLESS 86, CRYSTAL RAIN, DETROIT CHRD, PYRO BRASS, SAUCER, BRONX ROCK, SATIN STRGS, RAVE SIREN, ATTIC LIGHTS, ROOFTOP SAX, COIN DROP, LAST DANCE |
| 51–75 | SPEEDBOAT, SKINNY TIE, OFFWORLD, CHICAGO ORG, WINTER TRAIN, SLAP TALK, MUSIC BOX 82, SOHO STAB, PAN PIPE 85, BOSS LEVEL, PROM NIGHT, MODEM LOVE, CRYPT ORGAN, TURBO LEAD, IBIZA SUNSET, TALKING BOX, GHENT STOMP, ICE SKATER, PASTEL POLY, HARBOR HARP, POPLOCK, DEEP TRENCH, JACK BASS, STOCKHOLM 84, CABIN KNIFE |
| 76–100 | HAIRSPRAY, NIGHT PATROL, SILICON KID, RHEIN PAD, BIG HIT 86, COLOGNE SEQ, CRACKED PNO, BAT WINGS, VIDEO DATE, BOOMBOX SUB, NEWSROOM 6, DESERT MOON, EYELINER, QUIZ SHOW, MILANO NITE, SUNSET STRIP, PAPER DOLLS, ZAP ATTACK, RAIN GUITAR, PARIS METRO, LAUNCH PAD, PICK ME UP, FOG MACHINE, GALAXY HALL, LAST TRAIN |
| 101–105 | SAN JOSE LOW, ESSEX BASS, RIPSAW BASS, SLIDE RULE, FUNK CIRCUIT |
| 106–256 | dina egna (börjar som INIT) |

**Har du redan sparade ljud på din FM-1?** Då flyttas inget när du uppdaterar: dina ljud och de äldre fabriksljuden ligger kvar där de är, och de nya läggs på tomma platser från 86 och uppåt. Vill du ha den nya listan från 1 ansluter du FM-1 med USB och trycker på **Get the new sounds** i editorns **Library**. Den gör först en fil av FM-1 som den är. Dina egna ljud behålls, och de som är i vägen flyttas till en plats efter de nya.

<details><summary>Den äldre listan, från version 1.0 och 1.1</summary>

Alla fabriksljud är programmerade för URANUS 16. 1–48 är imitationer av de ljudtyper som originalet från 1981 levererades med, justerade genom att mäta klangens ljushet, filterrörelse och attack mot inspelningar av instrumentet. Inga av tillverkarens egna inställningar används, och ljuden har ingen chorus eftersom originalet saknade det.

| Platser | Grupp | Ljud |
| --- | --- | --- |
| 1–48 | Klassiker | NEG SYNC, NEG PLUCK, WET FUNK, SYNC SWEEP, NEW WAVE SYN, SYNC LEAD, FUSION LEAD, FUNK LEAD, CLAV, HARPSICHORD, ECHO PIANO, MELLOW EP, HONKY TONK, XYLO, SITAR, HARP, LO STRINGS, MID STRINGS, HI STRINGS, MELLOW STRGS, LO BRASS, HI BRASS, S&H BRASS, SYNTH BRASS, CHORUS ORGAN, BELL ORGAN, COMBO ORGAN, PIPE ORGAN, DRAWBAR ORG, SOLO VOICE, CHOIR VOICES, SPACE CHIME, GONG, POLY RHYTHM, TAPE ECHO, SOLAR WIND, FAT FIFTHS, WARM FIFTHS, MELLOW BLIP, HARD BLIP, CLARINET, FLUTE, WHISTLE, CELLO, VIOLIN, CHIME, UPRIGHT BASS, HARMONICA |
| 49–52 | Brass | ARENA BRASS, SLOW BRASS, TWIN SAW, STAB 12DB |
| 53–56 | Pads | POLY SWEEP, SPACE STRING, BOWED GLASS, GLASS PAD |
| 57–60 | Leads | UNISON LEAD, SQUARE LEAD, PWM LEAD, RESO LEAD |
| 61–64 | Bas | BASS EIGHT, SUB BASS, ACID URANUS, PLUCK BASS |
| 65–68 | Keys och klockor | GLASS BELLS, MUSIC BOX, BRIGHT KEYS, RESO PLUCK |
| 69–72 | Arpeggio | ARP PLUCK, ARP BLIP, RANDOM BLIPS, SEQ OCTAVE |
| 73–76 | Atmosfär | DEEP SPACE, DARK DRONE, OCEAN, MOVIE TITLES |
| 77–81 | 80-tal | HERO BRASS, ITALO BASS, NEW ROMANTIC, POP SAW LEAD, EYES BASS |
| 82–85 | Flanger och phaser | JET STRINGS, RIPPER LEAD, PHASE PIANO, METAL BASS |

Du kan ha dem även på en FM-1 med den nya listan: ladda ner [older-sounds.uranus16](https://jollybob66.github.io/uranus16/older-sounds.uranus16) och öppna den i editorn (**More**, **Open file**).

</details>

En uppdatering skriver aldrig över dina egna ljud: ett nytt fabriksljud läggs bara på en plats som fortfarande är tom.

## Ljudeditorn

[Ljudeditorn](https://jollybob66.github.io/uranus16/editor.html) körs i webbläsaren, utan att något behöver installeras. Den har alla 60 reglage som ett ljud består av, och du hör ljudet där eller på din FM-1.

- **Flikarna** följer hur ett ljud byggs: Sound source, Filter, Volume & keys, Movement, Effects och Rhythm. Varje del av ett ljud har samma bild som på FM-1, och den följer med när du vrider. **Everything** visar hela panelen på en gång.
- **Rhythm** gör trumtakter och en sekvens, och du hör dem medan du gör dem: i webbläsaren, eller på FM-1 när den är ansluten och **Hear the FM-1** är valt. Klicka på stegen, eller tryck på **New beat** och **Make a new one**. För sekvensen väljer du sort (Bass, Arpeggio, Melody, Acid, Slow pads), tonart och skala, hur många toner, hur stora hopp och hur mycket överraskning. **Vary** ändrar lite. **Factory beat** ger en takt stegen som den hade från början. **SOFT** och **HARD** är de två trumkiten: det du väljer hörs direkt, och ändrar KIT också på en ansluten FM-1 (version 1.2).
- **Send to the FM-1** i Rhythm skickar takten som visas och väljer den där, eller sekvensen, som då ersätter båda spåren och LENGTH. Inget annat ändras på FM-1. **Put back** lägger tillbaka det som FM-1 hade där. **Get both from the FM-1** hämtar dess takter och sekvens. Det kräver version 1.2 på FM-1, och att URANUS 16 är vald där.
- **More** innehåller Compare (ljudet som det var när det laddades), Vary, Start from scratch, filer och länkar.
- **Anslut FM-1** med USB och tryck på **Connect the FM-1** (Chrome eller Edge). Det du vrider på skärmen vrids på synten, och tvärtom. Namnet följer med, och ett ljud du väljer med PRESETS öppnas i editorn.
- **Spara ett ljud på FM-1** genom att trycka SAVE två gånger. Ett nytt ljud visar `---` tills dess, och SAVE föreslår den första lediga platsen, eller platsen som redan har samma namn. Med PRESETS väljer du en annan. `NOT SAVED: NO ROOM` betyder att andra syntars ljud fyller FM-1: alla delar på nio platser, och URANUS 16 använder upp till fyra.
- **Ditt bibliotek** sparas i just den webbläsaren. **Back up library** sparar allt i en fil, och **Open file** under More öppnar den. Ett enstaka ljud kan sparas som fil eller skickas som länk.
- **Alla ljud som är sparade på FM-1** kan läggas i en fil: öppna **Library** och tryck på **Back up FM-1** (med USB, i Chrome eller Edge). **Restore from file** visar vilka platser som ändras innan något skrivs, och gör först en fil av FM-1 som den är. Det fungerar med alla versioner sedan 1.0. Från version 1.2 är trumtakterna, sekvensen och rattarna i DRUM KIT också med i filen. Inställningarna är det inte.
- REVERB, DELAY och LOW COMP har inställningar som är gemensamma för alla ljud. De finns bara på FM-1.

## MIDI

- **In**: noter, pitch bend, modhjul (CC 1), eftertryck, sustain (CC 64), programbyte med bank select (CC 0: 0 för 1–128, 1 för 129–256) och en CC för varje ljudparameter (se tabellen). Kanal 10 spelar trummaskinen.
- **Ut**: tangenterna som noter och varje vridning på en ljudparameter som dess CC, så att en DAW kan spela in rattrörelserna.
- **MIDI-klocka** (USB och Bluetooth): arpeggiator, sekvenser och trummaskin följer klockan, med swing. Start, Stop och Continue styr PLAY. TEMPO visar då `EXT` och det uppmätta tempot. Utan klocka i en halv sekund går den tillbaka till sitt eget tempo. (fm1-dock släpper inte igenom klockan från DIN-uttaget.)

| Sida | Reglage 1 | Reglage 2 | Reglage 3 | Reglage 4 |
| --- | --- | --- | --- | --- |
| VCO-1 | 14 vågform | 15 läge | 16 cross mod | 17 PW |
| VCO-2 | 18 vågform | 19 läge | 20 fin | 21 sync |
| PULSE WIDTH | 17 bredd 1 | 25 PWM 1 | 3 bredd 2 | 9 PWM 2 |
| VCO MOD | 22 LFO | 23 ENV-3 | 24 mål | 25 PWM-källa |
| MIXER | 26 VCO-1 | 27 VCO-2 | 28 HPF | 29 nivå |
| VCF | 74 cutoff | 71 resonans | 30 lutning | 31 env mod |
| VCF MOD | 85 env (92: 64–127 är ENV-3) | 86 LFO | 87 key follow | 88 anslag |
| ENV-1 | 102 A | 103 D | 104 S | 105 R |
| ENV-2 | 73 A | 75 D | 79 S | 72 R |
| ENV-3 | 80 A | 81 D | 82 S | 83 R |
| LFO | 76 takt | 78 fördröjning | 89 vågform | 90 tremolo |
| CHORUS | 106 läge | 107 djup | 108 takt | 93 mix |
| FLANGER | 116 läge | 117 takt | 95 djup | 118 återkoppling |
| VCA / KEY | 109 anslag | 110 env key follow | 5 portamento | 111 analog |
| KEY ASSIGN | 112 läge | 113 voice depth | 114 bend | 115 hjul |
| DELAY | | | | 94 mängd |
| REVERB | | | | 91 mängd |

CC-värdet 0–127 skalas till reglagets omfång, så att till exempel CC 14 väljer mellan de fyra vågformerna.

## Panelen

Skärmen, uppifrån och ner:
- **Ljudet**: numret och namnet, och en prick när ljudet har ändrats. Under namnet står hur tangenterna spelar, och ARP, SEQ eller REC när de är på. Batteriet sitter till höger.
- **Sidan**: namnet, och knappen som leder dit. Varje ruta är en av den knappens sidor, och den fyllda är den du står på.
- **En bild** av vad sidan gör: vågen, filtrets kurva, envelopen, trummorna. Den följer med när du vrider. Medan du spelar in visar den stegen på alla sidor.
- **De fyra rattarna**, KNOB 1–4. Den du vrider på lyser upp.

| | |
| --- | --- |
| KNOB 1–4 | sidans fyra reglage |
| SELECT | byter sida (25 sidor) |
| ALGORITHM | filtrets cutoff, på alla sidor |
| PRESETS | ljud 1–256 (vrid snabbt för att hoppa) |
| EDIT | VCO-1 › VCO-2 › PULSE WIDTH › VCO MOD › MIXER |
| SEL | VCF › VCF MOD › VCA/KEY |
| ENV | ENV-1 › ENV-2 › ENV-3 |
| LFO | LFO |
| FX | CHORUS › FLANGER › DELAY › REVERB › LOW COMP |
| GLO | KEY ASSIGN › GLOBAL (röster, stämning, sekvenserns tangentläge, stereobredd) › KEY MODE (WHOLE / SPLIT / DUAL, LOWER-ljud, splitpunkt, oktav) › LIGHTS (skärm, knappar, tangenter, dimning) |
| ARP | arpeggiatorn på/av |
| SEQ | SEQUENCER › DRUM MACHINE › DRUM KIT. På trumsidorna är de 16 vita tangenterna steg och de svarta tangenterna väljer instrument (BD SD LT CP RS CB CH OH AC). |
| PLAY | startar/stoppar trummaskinen och ljudets egen slinga, eller sekvensen som du har spelat in; hålls den in medan sekvensen spelar låser den sekvensens ljud, eller släpper det; hålls den in med OCT− eller OCT+ flyttas sekvensen en oktav (DRUM MACHINE › PLAY väljer BOTH, DRUMS eller SEQ) |
| REC | stegsinspelning av spår 1, REC igen spår 2, REC igen sparar: tangenterna skriver steg, SEL ger en paus och EDIT en bindning |
| SAVE | tryck SAVE, välj plats med PRESETS och tryck SAVE igen. Andra knappar avbryter. Ett nytt ljud från editorn börjar på den första lediga platsen. |
| OCT− / OCT+ | oktav |
| HOME | tillbaka till första sidan (VCO-1). Håll in för fm1-docks meny. |

Säkerhetsnät från fm1-dock:
- Håll **OCT−** när du slår på FM-1 för att starta USB-räddningen, där du kan installera vilken firmware som helst.
- [The Firmware Hub](https://thefirmwarehub.com/#official) tar dig tillbaka till originalets V15. Dina ljud i URANUS 16 sparas där V15 har sina 128 ljud, så ljudnamnen i V15 kan se ut som rappakalja, och V15:s egen *Reset Patches* hjälper inte. M-VAVE:s [FM1 Workbench](https://open.m-vave.com/fm1-workbench) lägger tillbaka dem (Chrome, *Device update* › *Restore factory voices*, med V15 igång). **Det skriver över dina egna ljud i URANUS 16, så spara dem först med Back up all sounds i [ljudeditorn](https://jollybob66.github.io/uranus16/editor.html).** Då måste URANUS 16 finnas på FM-1: gör det innan du går tillbaka till V15. Om V15 redan är på den installerar du URANUS 16 igen, gör en backup och går sedan tillbaka.
- URANUS 16 läser inte andra firmwares ljud, projekt eller samplingar.
- Batteriet visas uppe till höger: tre streck, två, ett, och rött med LOW BATTERY när det är dags att ladda. Under laddning visar det mer än vad batteriet har. Ladda FM-1 innan du installerar något.
- Trumtakter, sekvensen och inställningar sparas när allt har varit tyst i ungefär tre sekunder. Stoppa trummorna innan du stänger av FM-1, annars försvinner de senaste ändringarna. Ljud sparas med SAVE.

## Bygga

Kompilatorn för chippet (JieLi:s clang) finns bara för Linux x86-64. GitHub bygger firmwaren:

1. Workflowen `.github/workflows/build.yml` bygger vid varje push med Firmware Hubbens delade workflow ([zvenson/fm1-build](https://github.com/zvenson/fm1-build)). fm1-dock hämtas på en fast commit.
2. Ladda ner artefakten **packages** från körningen under fliken Actions. Där ligger `uranus16.fwsc`. En tagg `v1.0` publicerar den också som release, med en build attestation.

Webbversionen och fusklappen byggs ur samma källkod av `.github/workflows/pages.yml` (`web/build.sh` gör det på din egen dator).

## Installera

1. **Prova först.** [Webbversionen](https://jollybob66.github.io/uranus16/) är samma källkod byggd för webbläsaren. Vill du köra själva paketet öppnar du det i [fm1-emu](https://joakimeriksson.github.io/fm1-emu/) med **Open .fwsc…** och ställer klockan på 240 MHz (det kräver en snabb dator).
2. **Gör en backup och ha vägen tillbaka redo.** M-VAVE:s V15 finns på [thefirmwarehub.com](https://thefirmwarehub.com/#official) och i [m-vave/fm1_open](https://github.com/m-vave/fm1_open).
3. **Installera** med M-Flasher (välj `uranus16.fwsc` med CHOOSE FILE), eller kör `pip3 install mido python-rtmidi` och sedan `python3 tools/fm1_install.py uranus16.fwsc` från en fm1-dock-checkout. Skriptet frågar innan det skriver något. Du kan också installera fm1-dock från [dess sida](https://joakimeriksson.github.io/fm1-dock/#install) och släppa `uranus88.dock` på konsolen där.

## Status

Testad på en riktig FM-1: version 1.2 toppade på omkring 60 % CPU med sekvensen, trummorna och så många tangenter som möjligt på en gång (belastningen syns på GLOBAL-sidan: den högsta under de senaste två sekunderna). Med VOICES AUTO tar firmwaren bort röster om den inte hinner med. Ljudmotorn, skärmen, MIDI-klockan och CC:erna testas också på en dator med AddressSanitizer och UBSan. Paketet startar och spelar också i fm1-emu med båda flashchippen som finns i FM-1. Den riktiga har det äldre: är din från slutet av 2026 eller senare får du gärna berätta hur det går.

## Tack

- **fm1-dock** (värden och modulgränssnittet): Joakim Eriksson.
- **Dinghy**: zvenson.
- **Felucca**: Leo Kuroshita / Hügelton Instruments.
- **SLOOP**: isod89.
- Webbsidans typsnitt: **Michroma** och **Barlow Condensed**, SIL Open Font License.
