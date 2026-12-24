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
