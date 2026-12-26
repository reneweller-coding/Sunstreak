The regional radio stations
===========================

Every station is driving electronic music of the Amiga racing game era (drum machine, synth bass, arpeggio, pad, a
hook) with two or three local marks on top: a lead instrument, a scale, a drum pattern. Never folklore with a beat under
it, never a copied tune, riff or sample. A station is one file here; no code is needed for a new one.

FILES
  00-instruments.txt   the melodic instruments ("inst") and the struck ones ("drum") all stations share
  NN-name.txt          one station each. The files are read in the order of their names, and a station's number (which
                       the players' settings keep) follows from it: once released, a file keeps its name and new ones
                       come behind. Prefixes: 10-28 the nineteen first, 40-69 the thirty regional ones in the order of
                       the design table, 70-79 the ten genre ones, 80-99 the many of single regions.
  UTF-8, LF, ASCII names. "#" starts a comment. A line with a mistake is logged, counted (the tests fail) and left out;
  a station without a scale or chords is left out as a whole.

A WORKED EXAMPLE (40-musette.txt, shortened)

  station MUSETTE | MUSETTE FILTER | EUROPE   # KEY | NAME ON THE RADIO | AREA
  tempo 120 126                               # felt beats a minute, a track picks one
  metre 4 16                                  # steps a beat, steps a bar
  order CLUB
  scale "0 2 3 5 7 8 10"                      # semitones above the key
  chords "0m 8 3 7"                           # root in semitones above the key + kind
  chords "0m7 5m7 7 0m"                       # up to any number; a track picks one
  kick HOUSE 1.0 "9...9...9...9..."
  snare CLAP 0.9 "....9.......9..." "....9.......9.3."
  hat 0.8 "..8...8...8...8."
  crash 0.8
  bass FM 1.0 36 "..r...o...r..ro." "r..r..o...r.f.o."
  arp PULSE 0.5 60 "0.1.2.3.2.1.0.1."
  pad STRINGS 0.8 55
  stab FILTER 1.0 60 "x-.x-.x-..x-.x-."
  synth SQUARE 0.8 76
  pump 0.6
  drive 0.3
  lead MUSETTE 67 0.30 0.2 1.0                # instrument, midi of the tonic, level, chance of a slide, from
  motif "x.x.x.x-x.x.x---"                    # one-bar rhythms of the tunes
  hook "x..x..x.x..x...."                     # one-bar rhythm of the hook
  reverb 0.22
  echo 0.14 3                                 # send, steps between echoes
  trim 1.0                                    # set it with measure.py --trim

Where the station plays is said in data/radio.txt ("country:FRANCE | MUSETTE"). A line may name several stations
("region:FRANCE/BRITTANY | BRETON CELTIC"): AUTO changes between them from track to track, the first about half of the
time.

A STATION FROM ANOTHER
  like KEY       right after the station line: starts from that station's block (which must be read before), so that a
                 family shares its drum kit. It must still say its own motif, hook and at least one pattern of drums,
                 bass or arpeggio. The first own scale, chords, motif, hook or perc line takes the place of all copied
                 ones; every other line replaces the one it names.

DRIVING MUSIC (binding)
  MOTOR  hat, arp or bass (bass only for want of the others) must have something in (nearly) every eighth, in set A and
         set B; without it the station is left out. The motor runs through every part, quietly in the breakdown.
  KICK   the program keeps a soft kick going where a breakdown is longer than four bars, and through the rise.
  TEMPO  at least 108 felt beats a minute. Trip hop, downtempo and dembow 92-104 with a motor of sixteenths; drum and
         bass 166-176.
  SPEED  the game's speed opens the filters of bass, arp and pad and brings the hats forward, then sixteenths between
         them. Nothing to write for it.
  Chords move every one or two bars. Keep the hook above C5 and the bass dry: the car's engine lives between them.

PATTERNS
  One letter a step, "." a rest. A pattern is a whole number of bars and goes round; it starts anew with every part of the
  arrangement. Most lines take two: set A and set B (a track picks one); B may be left out when both bars are as long.
  Never put "#" into a pattern.

THE ELECTRONIC CORE            all optional; a level of 1 sits where the mix wants it, say only more or less
  kick  TYPE level "p"         HOUSE, NINE (909 click), EIGHT (long 808), EIGHTIES, HARD (driven), BREAK, SOFT
  snare TYPE level "p"         CLAP, GATED (eighties room cut short), SNAP, BREAK, RIM, NOISE     digits 1..9: how hard
  hat | openhat | ride | tom   level "p"                                                          digits 1..9
                             In all drum and perc patterns D, T, Q are rolls of two, three and four strokes within
                             the step (d, t, q the same, soft).
  crash level                  struck on the first beat of a part
  bass  TYPE level midi "p"    OCTAVE, ROLL (psytrance), ACID, REESE, SUB, EIGHT (808 glide), LOG (amapiano), FM,
                               SQUARE, DRIVE (distorted big beat)
                               midi: where the key's root lies (36 is usual)
                               r root, o octave, f fifth above, F fifth below, t third, s seventh, - hold, ~ hold and
                               slide into the next note. ACID only: capitals are accents (R O F T S).
  arp   TYPE level midi "p"    PLUCK, PULSE, TRACKER (chord cycled in every step, hard left and right), GLASS, SQUELCH
                               digits 0..9: the chord's tones counted up through the octaves (triad: 3 = root above);
                               - hold
  pad   TYPE level midi ["g"]  SAW, PWM, CHOIR, STRINGS, ORGAN; g: a gate, "." closes it (x or - open)
  stab  TYPE level midi "p"    RAVE, HOUSEPIANO, BRASS, ORGAN, FILTER (French house); x a chord, X harder, - hold
  synth TYPE level midi        SUPER, SQUARE (glides), SYNC, WHISTLE, BRASS: the electronic lead; it shares the tune with
                               the local lead
  lift 0..4      the key goes up so many semitones with the last drop, and home again with the next round
  pump 0..1      side chain: bass, arp, pad and stabs step back for the bass drum
  crush 0..1     8-bit colour on arpeggio and hats
  drive 0..1     soft saturation of the sum
  vinyl 0..1     crackle

THE LOCAL MARKS
  lead INST midi level [grace semitones]     the region's lead instrument
  leadonly PART [PART ...]                   the lead only in these parts (THEME CHORUS BREAKDOWN DROP SECOND); the synth
                                             has the others
  second INST THIRDS|ANSWER level            a second voice (only in the SECOND part of the dance orders)
  comp INST midi level pan "A" ["B"]         a chord part (also comp2): D/U down and up stroke, d soft, x block, c chop,
                                             0..3 a tone of the chord, 4..6 the lower three an octave up
  strum / strum2 seconds                     between two strings of a stroke
  acousticbass INST level "A" ["B"]          r, F fifth above, f fifth below, o, t, n next chord's root, l a semitone
                                             under it, - hold
  perc DRUM level pan "A" ["B"]              up to six lanes (three are plenty); digits 1..9, o ringing
  drone level                                the instrument called DRONE on the key's root

TUNES AND CHORDS
  chords: root 0..11 with m, M7, m7, 7, s (suspended), p (root and fifth), nothing = major. Choose chords whose tones lie
  in the scale; with several scales, chords that suit all of them (scale and chords are drawn independently).
  A tune is composed per track: motif, answer, the motif moved, cadence; strong steps lie on the chord; at most about an
  octave and a fourth. The hook is two bars that return in choruses and drops. Without "motif"/"hook" lines the rhythms
  are made up; given ones are worth the trouble. (The old stations still say "tune CLASSIC" with "rhythm" lines.)

ORDERS (bars)
  CLUB    intro 8, theme 8, lift 8, breakdown 8, rise 4, drop 8, second 8, outro 4
  SONG    intro 4, theme 8, chorus 8, theme 8, chorus 8, breakdown 8, rise 4, drop 8, outro 4
  BREAKS  intro 8, chorus 8, theme 8, breakdown 8, rise 4, drop 8, second 8, outro 4
  SLOW    intro 8, theme 8, chorus 8, breakdown 4, rise 4, drop 8, outro 8
  CLASSIC the old stations' 40 to 44 bars without breakdown
  Theme parts: the local lead. Lift and chorus: the synth lead. Drop: both, an octave apart. The program makes the fills,
  the snare roll, the noise riser, the opening filter and the half beat of silence before the drop.

THE MIX (RMS of each part against the whole, in the busy parts)
  drums -5..-8 dB   bass -6..-9   arp+pad+stab -9..-13   local lead -9..-12   synth lead -9..-13
  hats -12..-20     local chord parts -11..-18           percussion -13..-18, at most three lanes
  At least 60 % of the energy above 120 Hz and 90 % below it from the electronic core. Loudness within 1 LU of the genre
  stations, true peak below -1 dBFS. Cost at most 1.3 times the dearest old station.

TRYING A STATION (no window, no sound; needs one build of the tests, python with numpy, scipy, Pillow, and ffmpeg)
  python tools/radio/measure.py --quick MUSETTE GOA --out C:/somewhere/out     one track each, the trim to write
  python tools/radio/measure.py MUSETTE --out C:/somewhere/out --trim
  It renders two tracks with this tree's data (SUNSTREAK_DATA), prints loudness, the stems against the table, electronic
  share, grid, wrong notes and cost beside SUNSET FM, AMIGA TECHNO, TRANCE GATE and BIG BEAT, draws KEY-SEED.png
  (spectrogram, stems, piano roll of eight bars) and leaves the WAV files there to listen to. --seeds 3,4 other tracks.
  Or one file by hand:  SunstreakTests --station MUSETTE 1 120 OUTDIR [--stems]
  Put the printed trim into the station's file, run again.

INSTRUMENTS
  inst NAME KIND level bright decay extra tremolo. KINDS: PLUCKED (bright 0..1, decay a loss per period below 1, extra an
  octave partial), REEDS (bright = filter Hz, decay = attack ms, extra detune), BOWED, BRASS, SAXO, FLUTE, ORGAN, SYNTH,
  SLIDE, TUBA, UPRIGHT, SUB, SYNBASS, PIANO, MALLET, DRONE, DOUBLEREED (duduk), MONOCHORD (extra = semitones it bends),
  MOUTHORGAN, GONG, GLASS, LUTEBASS, HISS (bright = band Hz), JAWHARP (drone, moving formant; bright = Hz), SHAWM
  (suona, mizmar, bombard; bright = Hz), BAGPIPE (no gaps; extra = its drones' level), HARP (rings long: kora, joropo,
  triple harp by bright and decay), SLIDEGUITAR, OVERTONE (fujara), ALPHORN (keeps to natural tones; bright = Hz),
  BAMBOO (slapped tube), PLANK (wooden bar). A ukulele is a PLUCKED one. Behind the numbers, optionally:
  "buzz 0..1" (mbira shells, marimba membranes) and "drone 0..1" (drone strings on the key's root: Hardanger fiddle,
  two-string lutes).
  drum NAME KIND pitch bend decay tone noiseHz noise noiseDecay. KINDS: SKIN, CLAP, METAL, SCRAPE, SHAKE, WOOD, GONG (small
  gong). Bend up or down by the sign of "bend"; jingles are SHAKE or METAL, clappers CLAP or WOOD, bells METAL.
