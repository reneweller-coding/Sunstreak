Languages
=========

Every text of the game is English in the code and is the key of a language's table. A new language needs only files
here (the settings find it, AUTOMATIC picks it where it is the system's language; see the list in src/Lang.cpp,
systemLanguage(), which knows de es fr it nl pl pt):

  CODE.txt          ENGLISH | TRANSLATION, a line each, UTF-8, LF. "#" at the start of a line is a comment.
                    The first entry is "@NAME | the language's own name".
  CODE-places.txt   PLACE_ID | NAME for the places the language calls something else (all others keep their name).
  CODE-guide/*.txt  PLACE_ID | SENTENCE, the travel guide as in data/guide/ (at most 120 characters, two lines on
                    screen); what is missing shows in English.

"SunstreakTests --lang-report" lists the texts without an entry and the wrong lines. Run it after new texts came in.
tests/lang-exceptions.txt says which literals of the code are names of things and need no entry.

How a line is looked up
-----------------------
As a whole first. If there is none, the line is taken apart where two or more spaces stand, or a dash between spaces
("STAGE 3  -  MUNICH  -  BAVARIA"), and each piece is looked up: a key never holds two spaces in a row. A hint
("[ENTER] SELECT   [ESC] BACK") has each button and each run of words as a key of its own.

A key with printf placeholders (%d %s %.1f) is the format: the translation keeps the same placeholders in the same
order (word the sentence so that it works). What goes into a %s is translated where the code says so
(lang::text); names the player typed, codes, number plates, place boards, shop signs and song titles never are.

Rules
-----
- Upper case, short and natural, as a well-made game in that language would say it; address the player informally
  where one has to ("du"). No word-for-word English.
- German is often longer than English: shorten the words, not the font. Look at menus, HUD and buttons.
- German: no blanks in compounds (REGENSCHAUER, not REGEN SCHAUER); in capitals SS stands for the sharp s.
- The font draws A-Z, digits, the usual punctuation and the Latin letters with accents, umlauts, cedillas and carons.

Words (German)
--------------
  stage            Etappe
  checkpoint       Checkpoint
  combo            Combo
  boost            Boost
  drift            Drift, driften
  slipstream       Windschatten
  near miss        knapp vorbei (in lists: Beinahe-Unfälle)
  close call       haarscharf (oncoming traffic)
  overtake         überholen (the counter: ÜBERHOLT)
  endless run      Endlosfahrt
  daily challenge  Tagesrennen
  rally            Rallye
  journey          Reise
  championship     Meisterschaft
  race             Rennen
  track lab        Streckenlabor
  garage           Garage
  passport         Reisepass
  stamp            Stempel
  postcard         Postkarte
  album            Album
  achievement      Auszeichnung
  local hero       Lokalmatador
  hitchhiker       Tramper
  patch (club)     Aufnäher
  decal            Dekor
  level crossing   Bahnübergang
  speed camera     Blitzer
  landmark         Sehenswürdigkeit
