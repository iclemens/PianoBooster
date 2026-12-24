/*                          oooOOO MidiFile.cpp OOOooo
* Reads a Standard MIDI File

    Copyright (c)   1993, 2008-2013, L. J. Barman, all rights reserved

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
#include <QMessageBox>

#include <algorithm>

#include "MidiFile.h"
#include "ScoreFile.h"

int CMidiFile::m_ppqn = DEFAULT_PPQN;
int CMidiFile::m_lastingNoteCount[MAX_MIDI_CHANNELS];
int CMidiFile::m_noteCount[MAX_MIDI_CHANNELS];

void CMidiFile::countNoteDurations(int channel, int lastingNotes, int notes)
{
    if (channel < 0 || channel >= MAX_MIDI_CHANNELS)
        return;
    m_lastingNoteCount[channel] += lastingNotes;
    m_noteCount[channel] += notes;
}

bool CMidiFile::hasExactDurations(int channel)
{
    if (channel < 0 || channel >= MAX_MIDI_CHANNELS || m_noteCount[channel] < 8)
        return false;
    return m_lastingNoteCount[channel] * 10 >= m_noteCount[channel] * 9;
}
std::vector<CMidiFile::LyricEntry> CMidiFile::m_lyrics;

int CMidiFile::addLyric(const std::string &rawText, int track, int absoluteTime, bool isLyricEvent)
{
    // MIDI files do not say which encoding they use: prefer UTF-8 and fall back to Latin-1
    auto text = QString::fromUtf8(rawText.data(), static_cast<qsizetype>(rawText.size()));
    if (text.contains(QChar::ReplacementCharacter))
        text = QString::fromLatin1(rawText.data(), static_cast<qsizetype>(rawText.size()));
    m_lyrics.push_back(LyricEntry{text, QString(), track, absoluteTime, isLyricEvent});
    return static_cast<int>(m_lyrics.size() - 1);
}

QString CMidiFile::lyric(int index)
{
    if (index < 0 || static_cast<std::size_t>(index) >= m_lyrics.size())
        return QString();
    return m_lyrics[static_cast<std::size_t>(index)].display;
}

void CMidiFile::clearLyrics()
{
    m_lyrics.clear();
}

// Decides which of the collected text events are lyrics and how each syllable is shown.
// Two conventions are handled:
//  - lyric events (FF 05): a syllable ending in a space ends a word, "\r" or "\n" ends a line
//  - karaoke .kar files that use text events (FF 01): "@" starts a header field, a leading
//    "/" or "\\" starts a new line or paragraph and a leading space starts a new word
// Lyric events are used when a file has any; text events only when there are enough of
// them to look like karaoke rather than comments.
void CMidiFile::finalizeLyrics()
{
    static const auto isLineBreak = [](QChar c) { return c == u'\r' || c == u'\n'; };
    static const auto isMarker = [](QChar c) { return c == u'/' || c == u'\\'; };

    const auto hasLyricEvents = std::any_of(m_lyrics.cbegin(), m_lyrics.cend(), [](const LyricEntry &e) { return e.isLyricEvent; });
    const auto isCandidate = [hasLyricEvents](const LyricEntry &e) {
        if (e.isLyricEvent != hasLyricEvents || e.text.startsWith(u'@'))
            return false;
        // a multi-word text right at the start is a title or copyright notice, not a lyric
        return !(e.absoluteTime == 0 && e.text.trimmed().contains(u' '));
    };
    if (!hasLyricEvents) {
        static constexpr auto minKaraokeTextEvents = 10;
        if (std::count_if(m_lyrics.cbegin(), m_lyrics.cend(), isCandidate) < minKaraokeTextEvents) {
            for (auto &e : m_lyrics)
                e.display.clear();
            return;
        }
    }

    for (std::size_t i = 0; i < m_lyrics.size(); ++i) {
        auto &entry = m_lyrics[i];
        entry.display.clear();
        if (!isCandidate(entry))
            continue;
        auto core = entry.text;
        core.removeIf(isLineBreak);
        while (!core.isEmpty() && isMarker(core.front()))
            core.remove(0, 1);
        core = core.trimmed();
        if (core.isEmpty())
            continue; // only a line break
        // does the word carry on in the next syllable of the same track?
        auto endsWord = entry.text.isEmpty() || entry.text.back().isSpace() || isLineBreak(entry.text.back())
                        || !core.back().isLetter();
        if (!endsWord) {
            endsWord = true; // the last syllable of a track ends its word
            for (auto j = i + 1; j < m_lyrics.size(); ++j) {
                const auto &next = m_lyrics[j];
                if (next.track != entry.track || !isCandidate(next))
                    continue;
                const auto c = next.text.isEmpty() ? QChar(u' ') : next.text.front();
                endsWord = c.isSpace() || isMarker(c) || isLineBreak(c);
                break;
            }
        }
        entry.display = endsWord ? core : core + u'-';
    }
}

/* Read 16 bits from the Standard MIDI file */
int CMidiFile::readWord(void)
{
    int value;

    value  = (m_file.get()&0x0ff) <<8 ;
    value |= m_file.get()&0x0ff;
    return value;
}

int CMidiFile::readHeader(void)
{
    int i, c;
    for ( i=0; i < 4; i++)
    {
        c = m_file.get();
        if (c !="MThd"[i] )
        {
            midiError(SMF_CORRUPTED_MIDI_FILE);
            return 0;
        }
    }
    /* length */
    if ( readWord() != 0)
    {
        midiError(SMF_CORRUPTED_MIDI_FILE);
        return 0;
    }
    if ( readWord() != 6)
    {
        midiError(SMF_CORRUPTED_MIDI_FILE);
        return 0;
    }

    readWord();    /* midi file format */

    i = readWord();          /* ntrks (see Standard MIDI File Spec) */
    m_ppqn=readWord();          /* division */

    ppLogInfo("Tracks %d PPQN %d", i, m_ppqn);

    if (i == 0)
    {
        midiError(SMF_CORRUPTED_MIDI_FILE);
        return 0;
    }

    return i;
}

void CMidiFile::openMidiFile(const std::string &filename)
{
    if (m_file.is_open())
        m_file.close();
    m_file.clear();  // clear any errors

    // a score is converted to MIDI first; its staves become the hands (see ScoreFile.h)
    auto midiFileName = filename;
    m_isScore = ScoreFile::isScoreFile(QString::fromStdString(filename));
    if (m_isScore)
    {
        QString errorMessage;
        const auto converted = ScoreFile::convertToMidi(QString::fromStdString(filename), errorMessage);
        if (converted.isEmpty())
        {
            QMessageBox::warning(nullptr, QMessageBox::tr("Score File Error"),
                     QMessageBox::tr("Cannot open the score \"%1\": %2")
                         .arg(QString::fromStdString(filename), errorMessage));
            midiError(SMF_CANNOT_OPEN_FILE);
            return;
        }
        midiFileName = converted.toStdString();
    }

    m_file.open(midiFileName.c_str(), std::ios_base::in | std::ios_base::binary);
    if (m_file.fail() == true)
    {
        QMessageBox::warning(nullptr, QMessageBox::tr("MIDI File Error"),
                 QMessageBox::tr("Cannot open \"%1\"").arg(QString::fromStdString(filename)));
        midiError(SMF_CANNOT_OPEN_FILE);
        return;
    }
    rewind();
    if (getMidiError() != SMF_NO_ERROR)
        QMessageBox::warning(nullptr, QMessageBox::tr("MIDI File Error"),
                 QMessageBox::tr("MIDI file \"%1\" is corrupted").arg(QString::fromStdString(filename)));
}

void CMidiFile::rewind()
{
    m_numberOfTracks = 0;
    dword_t trackLength;
    std::streampos filePos;

    midiError(SMF_NO_ERROR);
    m_ppqn = DEFAULT_PPQN;
    clearLyrics();
    for (auto channel = 0; channel != MAX_MIDI_CHANNELS; ++channel)
        m_lastingNoteCount[channel] = m_noteCount[channel] = 0;

    m_file.seekg (0, std::ios::beg);

    const auto ntrks = readHeader();
    if (ntrks == 0)
    {
        midiError(SMF_CORRUPTED_MIDI_FILE);
        ppLogError("Zero tracks in SMF file");
        return;
    }
    if (ntrks < 0 || ntrks > arraySize(m_tracks))
    {
        midiError(SMF_ERROR_TOO_MANY_TRACK);
        ppLogError("Too many tracks in SMF file");
        return;
    }
    m_numberOfTracks = ntrks;
    for (int trk = 0; trk < arraySize(m_tracks); ++trk)
    {
        delete m_tracks[trk];
        m_tracks[trk] = nullptr;
    }
    filePos = m_file.tellg();
    for (auto trk = 0; trk < ntrks; ++trk)
    {
        m_tracks[trk] = new CMidiTrack(m_file, trk);
        if (m_isScore)
            m_tracks[trk]->setChannelOverride(ScoreFile::trackChannel(trk));
        trackLength = m_tracks[trk]->getTrackLength();
        m_tracks[trk]->decodeTrack();
        if (m_tracks[trk]->failed())
        {
            midiError(m_tracks[trk]->getMidiError());

            break;
        }
        //now move onto the next track
        filePos += static_cast<std::streamoff>(trackLength);
        m_file.seekg (filePos, std::ios::beg);
    }
    m_songTitle = m_tracks[0]->getTrackName();
    finalizeLyrics();
    initMergedEvents();
}

bool CMidiFile::checkMidiEventFromStream(int streamIdx)
{
    if (streamIdx < 0 || streamIdx >= MAX_TRACKS)
    {
        assert("streamIdx out of range");
        return false;
    }
    if (m_tracks[streamIdx] != nullptr && m_tracks[streamIdx]->length() > 0)
        return true;
    return false;
}

CMidiEvent CMidiFile::fetchMidiEventFromStream(int trackNo)
{
    return m_tracks[trackNo]->pop(trackNo);
}
