/*********************************************************************************/
/*!
@file           ScoreFile.h

@brief          Opens music notation files (MusicXML, MEI, Humdrum, ABC) as songs.

    A score file is a song on its own: it is converted to MIDI with Verovio, and that
    MIDI is what PianoBooster plays and follows. It is never paired with a MIDI file of
    the same name. See doc/notation-decisions.md.

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with PianoBooster.  If not, see <http://www.gnu.org/licenses/>.

*/
/*********************************************************************************/

#ifndef __SCORE_FILE_H__
#define __SCORE_FILE_H__

#include <QString>
#include <QStringList>

namespace ScoreFile {

// Whether this build can open score files at all
bool isSupported();

// The file name patterns of the score formats, e.g. "*.musicxml" (empty if not supported)
QStringList nameFilters();

// Whether the file name has the extension of a score format this build can open
bool isScoreFile(const QString &fileName);

// Whether the file name has the extension of any song file: MIDI or score
bool isSongFile(const QString &fileName);

// Converts the score into a MIDI file in the cache directory and returns that file's path.
// On failure it returns an empty string and sets errorMessage.
QString convertToMidi(const QString &scoreFileName, QString &errorMessage);

// The channel for the notes of a track of the converted MIDI file, or -1 to keep the file's.
// Verovio writes one track per staff after a tempo track: staff 1 is the right hand and
// staff 2 the left hand (PianoBooster's channel 4 and 3 convention).
int trackChannel(int track);

} // namespace ScoreFile

#endif // __SCORE_FILE_H__
