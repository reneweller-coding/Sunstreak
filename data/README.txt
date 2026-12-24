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

An unknown fleet, country, region or place is an error: it is logged with the file and the line and counted, and
the unit tests want no errors.

A few files have words of their own beside these: festivals.txt "north N" (every place at least that far north).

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
