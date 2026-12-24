/*********************************************************************************/
/*!
@file           MidiFile.h

@brief          xxxxx.

@author         L. J. Barman

    Copyright (c)   2008-2013, L. J. Barman, all rights reserved

    This file is part of the PianoBooster application

    PianoBooster is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    PianoBooster is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with PianoBooster.  If not, see <http://www.gnu.org/licenses/>.

*/
/////////////////////////////////////////////////////////////////////////////

#ifndef __MIDIFILE_H__
#define __MIDIFILE_H__

#include <string>
#include <fstream>
#include <vector>

#include <QString>

#include "MidiEvent.h"
#include "MidiTrack.h"
#include "Merge.h"

#define DEFAULT_PPQN        96      /* Standard value for pulse per quarter note */
#define MAX_TRACKS  40

// Reads data from a standard MIDI file
class CMidiFile : public CMerge
{
public:
    CMidiFile()
    {
        midiError(SMF_NO_ERROR);
        m_ppqn = DEFAULT_PPQN;
        setSize(MAX_TRACKS);
        for (int i = 0; i < arraySize(m_tracks); i++)
            m_tracks[i] = 0;
        m_numberOfTracks = 0;
    }

    void openMidiFile(const std::string &filename);
    int readWord(void);
    int readHeader(void);
    void rewind();
    static int getPulsesPerQuarterNote(){return m_ppqn;}
    template<typename T = int>
    static T ppqnAdjust(float value) {
        return static_cast<T>((value * static_cast<float>(CMidiFile::getPulsesPerQuarterNote()))/DEFAULT_PPQN );
    }
    QString getSongTitle() {return m_songTitle;}

    void setLogLevel(int level){CMidiTrack::setLogLevel(level);}
    midiErrors_t getMidiError() { return m_midiError;}
    int numberOfTracks() const {return m_numberOfTracks;}

    // Lyrics (experimental). The tracks register every lyric (FF 05) and text (FF 01)
    // event here while the file is read and put its index into a MIDI_PB_lyric event.
    // Once the whole file is read finalizeLyrics() works out the text to display.
    static int addLyric(const std::string &rawText, int track, int absoluteTime, bool isLyricEvent);
    // The cleaned up syllable to show for the given index; empty means show nothing.
    static QString lyric(int index);

    // Whether a channel's notes last as long as written, as in files exported from notation
    // software, rather than as played, so that a gap after a note is a rest. The tracks count
    // the notes that look like written lengths while the file is read.
    static void countNoteDurations(int channel, int lastingNotes, int notes);
    static bool hasExactDurations(int channel);

private:
    static int m_lastingNoteCount[MAX_MIDI_CHANNELS];
    static int m_noteCount[MAX_MIDI_CHANNELS];

    struct LyricEntry {
        QString text;       // decoded text with karaoke markers still in place
        QString display;    // what to draw (filled in by finalizeLyrics)
        int track;
        int absoluteTime;
        bool isLyricEvent;  // FF 05 rather than FF 01
    };
    static void clearLyrics();
    static void finalizeLyrics();
    static std::vector<LyricEntry> m_lyrics;

    bool checkMidiEventFromStream(int streamIdx);
    CMidiEvent fetchMidiEventFromStream(int streamIdx);
    void midiError(midiErrors_t error) {m_midiError = error;}
    std::fstream m_file;
    bool m_isScore = false; // the file is a score converted to MIDI
    static int m_ppqn;
    midiErrors_t m_midiError;
    CMidiTrack* m_tracks[MAX_TRACKS];
    QString m_songTitle;
    int m_numberOfTracks;
};

#endif // __MIDIFILE_H__

