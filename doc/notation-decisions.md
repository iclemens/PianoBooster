# Notation: decisions and specification

Decisions for this fork's goal of proper music notation (see TODO.md, "Goals").
One entry per decision; newest last. Change an entry by adding a new one that
supersedes it.

## Decisions

1. **Goal.** Engraving-quality notation: correct spelling, rests, ties, slurs,
   tuplets, pickups, beaming, dynamics, fingering. Reading real sheet music is
   part of learning the piano. (2026-12-24)

2. **Score files are songs in their own right.** PianoBooster opens MusicXML
   (`.musicxml`, `.xml`, `.mxl`), MEI (`.mei`) and Humdrum (`.krn`) files
   directly, as it opens MIDI files. (2026-12-24)

3. **One file per song, never paired.** A score is never combined with a MIDI
   file, by file name or otherwise, e.g. to add a band accompaniment. What is
   played is what is in the opened file. (2026-12-24)

4. **Verovio** (LGPL-3.0, rism-digital/verovio, actively maintained) is used to
   read score files and to generate the MIDI that drives playback, following
   and scoring. Later it also renders the score (decision 7). It is bundled
   and built with CMake. (2026-12-24)

5. **MIDI files keep the built-in renderer** (Bravura glyphs, inferred note
   lengths, beams and spelling). MIDI carries no notation, so it is guessed.
   (2026-12-24)

6. **Hands come from staves.** Staff 1 is the right hand, staff 2 the left.
   Verovio writes one MIDI track per staff but may put both on channel 0, so
   the importer assigns channels per track: right hand channel 4, left hand
   channel 3 (PianoBooster's piano-part convention, 1-based). A score with a
   single staff is right hand only. (2026-12-24)

7. **Rendering (planned).** Verovio lays the piece out as one system without
   line breaks; Qt Svg draws it in the score area; Verovio's timemap maps play
   time to x position for scrolling and to note ids for hit/miss colouring.

8. **Music font:** Bravura (SMuFL, SIL OFL), for both renderers.

9. **Score sources.** Prefer public-domain/CC0 editions. Every score in the
   music books has its origin and licence in that folder's `SOURCES.txt`.
   Files with non-free or unknown licences are for personal use and are not
   distributed with the program.

## Findings

- MIDI-to-MusicXML conversion (MuseScore import) is near-perfect for MIDI
  exported from notation software, and poor for played-in MIDI. It never
  recovers slurs, dynamics, pickups or correct enharmonic spelling.
- Verovio does not add beams by itself; a score without beam information gets
  a flag on every note. MuseScore's import does add them.
- MuseScore and Verovio refuse an MEI file with a comment before the root
  element.
- Verovio MIDI (6.5.0): type 1, 120 ticks per quarter, track 0 tempo only,
  then one track per staff. MusicXML gives channels 0 and 1; MEI and Humdrum
  give channel 0 for both staves (hence decision 6).

## Open questions

- Does Verovio's MIDI play repeats and first/second endings in score order?
- Is the timemap precise enough for PianoBooster's note following?
- What to do with scores of more than two staves.
