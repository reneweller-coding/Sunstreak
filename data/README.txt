How the data files say where a line belongs
===========================================

Every file in this folder that sets something for some places and not for others writes the places the same way,
and one ranking decides which line counts (src/Where.h).

A list is words separated by commas:

  all                      every place
  fleet:NAME               a part of the world (the fleet of a country in countries.txt): EUROPE, NORTH_AMERICA,
                           BRITISH, LATIN, SOUTH_ASIA, SOUTHEAST_ASIA, EAST_ASIA, OCEANIA, AFRICA, ARABIA, EASTERN,
                           ISLANDS
  country:NAME             a country, as countries.txt writes it
  region:COUNTRY/REGION    a state or province, as the places name it
  place:ID                 a place, by the ID of its "place" line (the first field: SAO_PAULO)
  -country:NAME            a minus in front leaves out: not there, whatever else the list says

A word without a prefix goes on with the kind of the word before it, and the first word of a list is a country:

  USA, CANADA                                two countries
  country:FRANCE, BELGIUM                    the same, spelt out for the first
  region:CHINA/TIBET, QINGHAI                two provinces of China
  fleet:ARABIA, EASTERN, country:TURKEY      two parts of the world and a country

How particular a line is for a place:

  5  it names the place
  4  its region
  3  its country
  2  its part of the world
  1  all
  0  it does not belong there

What a file does with that is its own business and written in its header: most take the most particular line
(of equals mostly the later or the first), some add up every line that fits, people.txt goes scope by scope.
traffic.txt takes the most particular line for each part of a mix on its own: a region or a place says only what differs there.

An unknown fleet, country, region or place is an error: it is logged with the file and the line and counted, and
the unit tests want no errors.

A few files have words of their own beside these: festivals.txt "north N" (every place at least that far north),
customs.txt what comes only at its time (its header).

crossings.txt (what stands at a level crossing: barriers, signs, deck) takes the most particular line, of equals the
later one.

The radio (radio.txt)
---------------------

  WHERE | STATION          the station a place plays in AUTO, where it is another than its country's (countries.txt) or
                           its genre; the most particular line wins, motorways keep theirs

The regional stations (stations/*.txt)
--------------------------------------

Read in the order of their names: 00-instruments.txt (instruments and drums), then one station a file. Every station is
an electronic core (drum machine, synth bass, arpeggio, pad, stabs, synth lead) with a region's own instruments, scale
and drums on top. The KEY of a station is the word radio.txt and countries.txt name it by; its number (kept in the
players' settings) is its place in the file order, so a released file is never renamed and new ones come behind.
The format, the mix levels and how to try a station: stations/README.txt.

A mountain on the horizon (a step of a place block in data/places)
------------------------------------------------------------------

Beside "ranges" (the two ridges all round), a place may see its famous mountain on the horizon, all stage long and in
the same direction; the road turns under it. A second line replaces the first (one mountain a place).

  peak SHAPE OFFSET WIDTH HEIGHT ROCK SNOW SNOWLINE [smoke]

  SHAPE     cone (steep volcano, small flat top), broad (wide low volcano), twin (a large cone and a smaller one to its
            right), horn (steep, leaning, one shoulder), massif (jagged tops, the middle one highest), table (flat top,
            steep sides), dome (round rock), ridge (a long wall)
  OFFSET    degrees to the right (+) or left (-) of the direction the stage's road takes on the whole, -40..40
  WIDTH     half its breadth at the foot in degrees, 4..40
  HEIGHT    degrees above the horizon, 3..16
  ROCK SNOW colours RRGGBB
  SNOWLINE  0..1 of its height from where snow lies; 1: none
  smoke     a thin plume drifts from the top

Fog, falling snow and dirty air hide it. A landmark beside the road is not the place for a mountain that is here.

Tunnels of a place (words of a place block in data/places)
    tunnels SHARE       chance that a long straight stretch runs through a tunnel
    bendtunnels N|ALL   so many hairpins of its pass lie in the rock
    shorttunnels N      N short, rough, unlit tunnels in its stage, in clusters, a horn sign before each
    rockgallery         what would be a tunnel is a gallery along the cliff with windows (the road stays the same)

National parks (words of a place block in data/places)
------------------------------------------------------

  park KIND        the place is a national park. KIND: savanna, forest, jungle, mountain, desert, canyon, wetland,
                   coast, steppe, tundra, island
  parkname TEXT    the second line of the board on its gate (NATIONAL PARK, GAME RESERVE, ...); none without it
  roam SPECIES COUNTMIN COUNTMAX NEAREST FARTHEST GAIT WEIGHT
                   animals that move about beside the road: a species of animals.txt, how many to a group, metres
                   beyond the shoulder (nearer than 6 is taken as 6), GAIT graze, walk or run, and how often it comes
                   against the place's other roam lines. They cross the road now and then, too.

In a park nobody strolls or cycles along the road, there is no village or field life, nothing is farmed, few lorries
and no scooters or tractors come, no feast is dressed for and no overhead line runs beside the road. It takes only the
shapes of data/landmarks tagged "park" or "parkonly", and those whose "home" line names the place itself; two thirds
of its traffic are the vehicles with a "drives ... park" line. A gate stands where the stage begins, and a lay-by with
a view every 600 to 900 m (data/landmarks/99z-park.txt).


A track over the ice (a word of a place block in data/places)
  goal SHAPE NEAR FAR METRES   (also a word of a place block) the landmark SHAPE exactly once a stage, METRES before its
                         end, NEAR to FAR metres from the edge: the stage's finale; before the quay where a crossing follows
  piste [gravel|mixed]   no road but a groomed track between flags: packed snow (gravel: frozen gravel between rows of
                         stones, on bare ground; mixed: snow worn thin over dark rock). Nothing that belongs to a road
                         stands or happens there (posts, rails, signs by the table, gantries, lamps, tolls, cameras,
                         police, houses, crops, festivals, parked cars, everyday traffic); "roam" animals may be given
                         without "park".

Roads with habits (surface.txt)
-------------------------------

Speed bumps at the ends of villages, fords and opening bridges, each by WHERE; described at the top of the file.

ROUND THINGS (data/landmarks, data/animals.txt)
-----------------------------------------------
cyl, spire, tube, hoop and halo written with 7 sides or more are drawn close by with the sides their size asks
for; the word "facet" at the end of such a line keeps the corners as written (pagodas, octagonal towers). A species
of data/animals.txt names what its legs stand on with "foot hoof|paw|web|none".

ROCKS, CLIFFS AND DUNES (data/landmarks)
----------------------------------------
Three words of the shape language build grown stone and sand (all their words: data/landmarks/00-language.txt).
x y z is the middle of the foot, then the width along x (towards the road), the height and the length along z.
Each is one closed mesh and the same every time: without "seed K" the seed comes from the line's numbers.

  rock 0 0 0 14 22 12 9A6A4A strata 5 c2 B08060 top 4E7034 table 0.6 rough 1.2
  cliff -6 0 0 10 24 48 A8603A strata 4 notch 0 8 7
  dune 0 0 0 36 9 70 D8A660 c2 A87844



WHAT THE JOURNEY LEAVES ON THE CAR (data/traces.txt)
----------------------------------------------------
Dirt colours, car washes, country stickers and souvenirs; its words are described at its top.
The souvenirs and the washes themselves are shapes (data/landmarks/99zs-*.txt and
99zt-*.txt).


THE LEAGUE (data/league.txt)
----------------------------
The league of the championship screen. "venue | PLACE | KIND | CONTINENT | MONTH | HOUR | WEATHER" lines say where a
season's races can be (KIND CITY PASS WET DRY COAST OPEN, WEATHER CLEAR RAIN SNOW FOG); "rival | DIV | NAME | COUNTRY |
CAR | BIKE | PAINT | TRAIT | ABOUT | BEFORE | THEY BEAT YOU | YOU BEAT THEM" lines are the eleven invented drivers of each
of the three divisions. The season itself is kept in records.txt ("leaguecars=", "leaguebikes=", "trophies=",
"leaguewins="; missing lines: no season yet).

THE GOODS OF THE CAREER (data/goods.txt)
----------------------------------------
What a courier carries, read by src/Career.cpp. One line per thing:

  goods WHERE | NAME | KIND | LINE

WHERE as above, NAME what is carried (30 characters at most), KIND one of PLAIN, FRAGILE, EXPRESS, COLD,
HEAVY, PASSENGER, LINE one sentence why (70 at most), both upper case. Every place needs three lines that
fit, one of them PLAIN (the unit tests check it). The special contracts are not here but in src/Career.cpp.

LANGUAGES (data/lang)
---------------------
CODE.txt (ENGLISH | TRANSLATION), CODE-places.txt (PLACE_ID | NAME) and CODE-guide/*.txt (the travel guide). Their
rules and the glossary: data/lang/README.txt. These files are UTF-8.

ROADS OF THEIR OWN (words of a place block in data/places)

tide                 The stage is a causeway over tidal flats. The sea rises while it is driven (not against the clock:
                     in rallies, championships and daily challenges it follows the distance or stays low). Once over the
                     road there is spray and drag, never damage. Testing: SUNSTREAK_TIDE=1.2 holds the clock at that
                     share of the time a normal drive needs.
ice                  The road is ice on a frozen sea: winter all year, less grip than snow, the water stands still
                     with snow drifts and cracks. Winter tyres count as on snow.
bendtunnels N|ALL    On a serpentine place N hairpins (or all) lie in tunnels inside the rock.
places/*.txt, two words for Antarctica: "piste [gravel|mixed]" - no road but a groomed track of snow; whoever drives here sits on a
snowmobile (their own vehicle is theirs again at the first place without the word; duels, championship, league, rallies
and courier offers choose no such place). "crossing plane" (a sea place of data/seas.txt, beside "ferry" and "train") -
the tour flies over it in a plane on skis; only long ways to and from Antarctica are flown.
