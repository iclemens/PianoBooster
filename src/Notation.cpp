/*********************************************************************************/
/*!
@file           Notation.cpp

@brief          xxx.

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
/*********************************************************************************/

#include "Notation.h"

#include <algorithm>
#include <cmath>
#include "Cfg.h"

#define OPTION_DEBUG_NOTATION     0
#if OPTION_DEBUG_NOTATION
#define ppDEBUG_NOTATION(args)     ppLogDebug  args
#else
#define ppDEBUG_NOTATION(args)
#endif

#define MERGESLOT_NOTE_INDEX        0
#define MERGESLOT_BEATMARK_INDEX    1

bool CSlot::addSymbol(CSymbol symbol)
{
    int i;
    if (m_length >= MAX_SYMBOLS)
        return false;

    // Sort the entries low to high
    for (i = m_length - 1; i >= 0; i--)
    {
        if (m_symbols[i].getNote() <= symbol.getNote())
        {
            // don't add duplicates
            if (m_symbols[i].getNote() == symbol.getNote() &&
                m_symbols[i].getType() == symbol.getType() &&
                m_symbols[i].getHand() == symbol.getHand())
                return true;
            break;
        }
        // move the previous entry up one position
        m_symbols[i+1] = m_symbols[i];
    }
    m_symbols[i+1] = symbol;
    m_length++;
    return true;
}

// find
void CSlot::analyse()
{
    int i;
    int rightIndex = 0;
    int leftIndex = 0;
    int rightTotal = 0;
    int leftTotal = 0;

    for (i = 0; i < m_length; i++)
    {
        if (m_symbols[i].getType() >= PB_SYMBOL_noteHead)
        {
            if (m_symbols[i].getHand() == PB_PART_right)
                rightTotal++;
            else if (m_symbols[i].getHand() == PB_PART_left)
                leftTotal++;
        }
    }
    for (i = 0; i < m_length; i++)
    {
        if (m_symbols[i].getType() >= PB_SYMBOL_noteHead)
        {
            if (m_symbols[i].getHand() == PB_PART_right)
                m_symbols[i].setIndex(rightIndex++, rightTotal);
            else if (m_symbols[i].getHand() == PB_PART_left)
                m_symbols[i].setIndex(leftIndex++, leftTotal );
        }
    }
}

bool CNotation::m_cfg_displayCourtesyAccidentals = false;

///////////////////////////////////////////////////////////////////////////

CSlot CNotation::nextBeatMarker()
{
    const int cfg_barGap = CMidiFile::ppqnAdjust(30);

    CSlot slot;

    m_beatPerBarCounter++;

    if (m_beatPerBarCounter >= m_bar.getTimeSigTop())
        m_beatPerBarCounter = -1;

    if (m_beatPerBarCounter == -1)    // Sneak in a bar line
        slot.setSymbol( m_bar.getBeatLength() - cfg_barGap, CSymbol( PB_SYMBOL_barLine, PB_PART_both, 0 ));
    else if (m_beatPerBarCounter == 0)
        slot.setSymbol( cfg_barGap, CSymbol( PB_SYMBOL_barMarker, PB_PART_both, 0 ));
    else
        slot.setSymbol( m_bar.getBeatLength(), CSymbol( PB_SYMBOL_beatMarker, PB_PART_both, 0 ));
    return slot;
}

int CNotation::nextMergeSlot()
{
    int nearestIndex = 0;
    CSlot nearestSlot = m_mergeSlots[0];
    for(int i = 1; i < arraySize(m_mergeSlots); i++)
    {
        // find the slot with the lowest delta time
        if (m_mergeSlots[i].getDeltaTime() < nearestSlot.getDeltaTime())
        {
            nearestSlot = m_mergeSlots[i];
            nearestIndex = i;
        }
    }

    // Now subtract the delta time from all the others
    for(int i = 0; i < arraySize(m_mergeSlots); ++i)
    {
        if (i == nearestIndex)
            continue;
        m_mergeSlots[i].addDeltaTime( -nearestSlot.getDeltaTime() );
    }
    return nearestIndex;
}

accidentalModifer_t CNotation::detectSuppressedNatural(int note)
{
    if (note <= 0 || note +1 >= MAX_MIDI_NOTES)
        return PB_ACCIDENTAL_MODIFER_noChange;

    accidentalModifer_t modifer = PB_ACCIDENTAL_MODIFER_noChange;

    while (m_earlyBarChangeDelta >= m_bar.getBarLength())
    {
        m_earlyBarChangeDelta -= m_bar.getBarLength();
        m_earlyBarChangeCounter++;
    }

    CNoteState * pNoteState = &m_noteState[note];
    CNoteState * pBackLink = pNoteState->getBackLink();

    int direction = -CStavePos::getStaveAccidentalDirection(note);
    ppDEBUG_NOTATION(("Note %d %d %d", note, direction, pBackLink));
    // check if this note has occurred in this bar before
    if (pNoteState->getBarChange() == m_earlyBarChangeCounter)
    {
        if (pBackLink)
        {
            ppDEBUG_NOTATION(("Force %d", note));
            modifer = PB_ACCIDENTAL_MODIFER_force;
        }
        else if (direction != 0 && m_cfg_displayCourtesyAccidentals == false)
        {
            ppDEBUG_NOTATION(("Suppress %d %d", note, direction));
            modifer = PB_ACCIDENTAL_MODIFER_suppress;
        }
    }

    if (direction != 0)
    {
        // we are display a accidental so force the note above (or below) to display
        m_noteState[note + direction].setBackLink(pNoteState); // point back to this note
        m_noteState[note + direction].setBarChange(m_earlyBarChangeCounter);
        ppDEBUG_NOTATION(("setting backlink %d %d", note + direction, direction));
    }
    if (pBackLink)
    {
        pNoteState->setBackLink(nullptr);
        pBackLink->setBarChange(-1); // this prevents further suppression on the original note
    }

    pNoteState->setBarChange(m_earlyBarChangeCounter);
    return modifer;
}

int CNotation::cfg_param[NOTATE_MAX_PARAMS];

void CNotation::setupNotationParamaters()
{
    cfg_param[NOTATE_demisemiquaverBoundary]    = CMidiFile::ppqnAdjust(DEFAULT_PPQN/8 + DEFAULT_PPQN/8 + 1);
    cfg_param[NOTATE_threesixtyforthBoundary]   = CMidiFile::ppqnAdjust(DEFAULT_PPQN/8 + DEFAULT_PPQN/16 + 1);
    cfg_param[NOTATE_semiquaverBoundary]        = CMidiFile::ppqnAdjust(DEFAULT_PPQN/4 + 2);
    cfg_param[NOTATE_threethirtysecondBoundary] = CMidiFile::ppqnAdjust(DEFAULT_PPQN/4 + DEFAULT_PPQN/8 + 2);
    cfg_param[NOTATE_quaverBoundary]            = CMidiFile::ppqnAdjust(DEFAULT_PPQN/2 + 5);
    cfg_param[NOTATE_threesixteenthBoundary]    = CMidiFile::ppqnAdjust(DEFAULT_PPQN/2 + DEFAULT_PPQN/4 + 5);
    cfg_param[NOTATE_crotchetBoundary]          = CMidiFile::ppqnAdjust(DEFAULT_PPQN + 10);
    cfg_param[NOTATE_threeeighthBoundary]       = CMidiFile::ppqnAdjust(DEFAULT_PPQN + DEFAULT_PPQN/2 + 10);
    cfg_param[NOTATE_minimBoundary]             = CMidiFile::ppqnAdjust(DEFAULT_PPQN*2 + 10);
    cfg_param[NOTATE_threequaterBoundary]       = CMidiFile::ppqnAdjust(DEFAULT_PPQN*3 + 10);
    cfg_param[NOTATE_semibreveBoundary]         = CMidiFile::ppqnAdjust(DEFAULT_PPQN*4 + 10);
    cfg_param[NOTATE_breveBoundary]             = CMidiFile::ppqnAdjust(DEFAULT_PPQN*8 + 10);
}

/*! The next slot after the one at this index in the queue with notes for the hand, reading
 *  ahead for up to two bars of 4/4. Returns nullptr when there is none.
 */
CSlot *CNotation::nextSlotWithNotes(int index, whichPart_t hand)
{
    const qint64 lookAhead = CMidiFile::getPulsesPerQuarterNote() * 8;
    const auto time = m_slotQueue->indexPtr(index)->getAbsTime();
    for (auto i = index + 1;; ++i) {
        if (i == m_slotQueue->length()) {
            if (m_slotQueue->indexPtr(i - 1)->getAbsTime() - time > lookAhead || m_slotQueue->space() <= 2)
                return nullptr;
            findNoteSlots();
            if (i == m_slotQueue->length())
                return nullptr; // nothing more to read yet
        }
        CSlot *const slot = m_slotQueue->indexPtr(i);
        if (slot->getAbsTime() - time > lookAhead)
            return nullptr;
        for (auto j = 0; j < slot->length(); j++) {
            if (slot->getSymbolType(j) >= PB_SYMBOL_noteHead && slot->getSymbol(j).getHand() == hand)
                return slot;
        }
    }
}

// The time from the slot at this index in the queue to the next one with notes for the hand, or -1.
qint64 CNotation::timeToNextNote(int index, whichPart_t hand)
{
    const CSlot *const next = nextSlotWithNotes(index, hand);
    return next ? next->getAbsTime() - m_slotQueue->indexPtr(index)->getAbsTime() : -1;
}

/*! Spells the notes of the slot at this index in the queue and works out their accidentals,
 *  as a score would: a black key leading a semitone up to the next note of the hand is the
 *  sharp of the note below (D# E), one leading down the flat of the note above (Eb D), and
 *  otherwise the key decides. An accidental is shown when it differs from the one in force
 *  on that line of the stave in the bar so far, starting with the key signature's.
 *  Bars are counted from the start of the song, like the bar lines.
 */
void CNotation::spellNotes(int index)
{
    static constexpr int keyAlteration = 99;
    static constexpr bool blackKey[] = { false, true, false, true, false, false, true, false, true, false, true, false };
    // the white keys (C = 1 .. B = 7) a key signature alters, in order
    static constexpr int sharpOrder[] = { 4, 1, 5, 2, 6, 3, 7 };
    static constexpr int flatOrder[] = { 7, 3, 6, 2, 5, 1, 4 };
    static constexpr int whiteKeyLetter[] = { 1, 0, 2, 0, 3, 4, 0, 5, 0, 6, 0, 7 };

    CSlot *const slot = m_slotQueue->indexPtr(index);
    int top, bottom;
    m_bar.getTimeSig(&top, &bottom);
    const qint64 ppqn = CMidiFile::getPulsesPerQuarterNote();
    const qint64 barLength = (bottom > 0 ? ppqn * 4 / bottom : ppqn) * (top > 0 ? top : 4);
    const auto bar = slot->getAbsTime() / barLength;
    if (bar != m_spellBar) {
        m_spellBar = bar;
        for (auto &hand : m_barAlteration)
            std::fill(std::begin(hand), std::end(hand), keyAlteration);
    }
    auto key = CStavePos::getKeySignature();
    if (key == NOT_USED)
        key = 0;
    key = std::clamp(key, -7, 7);

    for (int i = 0; i < slot->length(); i++) {
        CSymbol *const symbol = slot->getSymbolPtr(i);
        if (symbol->getType() < PB_SYMBOL_noteHead)
            continue;
        const auto part = symbol->getHand();
        if (part != PB_PART_right && part != PB_PART_left)
            continue;
        const auto hand = part == PB_PART_left ? 1 : 0;
        const auto note = symbol->getNote();
        const auto pitchClass = note % MIDI_OCTAVE;

        auto spelling = 0;
        if (blackKey[pitchClass]) {
            if (CSlot *const next = nextSlotWithNotes(index, part)) {
                for (auto j = 0; j < next->length() && !spelling; j++) {
                    if (next->getSymbolType(j) < PB_SYMBOL_noteHead || next->getSymbol(j).getHand() != part)
                        continue;
                    if (next->getSymbol(j).getNote() == note + 1)
                        spelling = 1;
                    else if (next->getSymbol(j).getNote() == note - 1)
                        spelling = -1;
                }
            }
        }
        // the white key the note is written on, and by how much it is altered
        auto alteration = spelling;
        if (!spelling && blackKey[pitchClass])
            alteration = CStavePos::midiNote2Name(note).accidental == 1 ? 1 : -1;
        const auto whiteKey = note - alteration;
        if (whiteKey < 0 || whiteKey >= MAX_MIDI_NOTES)
            continue;
        const auto letter = whiteKeyLetter[whiteKey % MIDI_OCTAVE];

        auto inForce = m_barAlteration[hand][whiteKey];
        if (inForce == keyAlteration) {
            inForce = 0;
            for (auto k = 0; k < std::abs(key); ++k) {
                if ((key > 0 ? sharpOrder[k] : flatOrder[k]) == letter)
                    inForce = key > 0 ? 1 : -1;
            }
        }
        auto shown = 0;
        if (alteration != inForce)
            shown = alteration == 0 ? 2 : alteration;
        m_barAlteration[hand][whiteKey] = alteration;
        symbol->setSpelling(spelling ? spelling : (blackKey[pitchClass] ? alteration : 0), shown);
    }
}

/*! Works out the written length of the notes in the slot at this index in the queue.
 *  Files from notation software have the written lengths already. Otherwise notes are
 *  often played shorter than written (staccato, karaoke melodies), so a note is measured
 *  up to the next one in the same hand, unless the gap is long and the note short, which
 *  most likely is a rest, or the note is held on under the next ones. Then the nearest
 *  written length is picked.
 */
void CNotation::calculateScoreNoteLength(int index)
{
    if (!Cfg::experimentalNoteLength)
        return;

    // Triplets cannot be shown, so a triplet quaver is drawn as a quaver rather than
    // as the nearest exact value, a dotted semiquaver.
    struct Length { double beats; musicalSymbol_t symbol; };
    static constexpr Length lengths[] = {
        { 0.125, PB_SYMBOL_demisemiquaver }, { 0.1875, PB_SYMBOL_threesixtyforth },
        { 0.25, PB_SYMBOL_semiquaver }, { 0.375, PB_SYMBOL_threethirtysecond },
        { 0.5, PB_SYMBOL_quaver }, { 0.75, PB_SYMBOL_threesixteenth },
        { 1.0, PB_SYMBOL_crotchet }, { 1.5, PB_SYMBOL_threeeighth },
        { 2.0, PB_SYMBOL_minim }, { 3.0, PB_SYMBOL_threequater },
        { 4.0, PB_SYMBOL_semibreve }, { 8.0, PB_SYMBOL_breve },
        // triplets
        { 1.0 / 6.0, PB_SYMBOL_semiquaver }, { 1.0 / 3.0, PB_SYMBOL_quaver },
        { 2.0 / 3.0, PB_SYMBOL_crotchet }, { 4.0 / 3.0, PB_SYMBOL_minim },
    };
    const qint64 beat = CMidiFile::getPulsesPerQuarterNote();
    qint64 gaps[2] = { 0, 0 }; // worked out on first use, for the right and left hand

    CSlot *const slot = m_slotQueue->indexPtr(index);
    for (int i = 0; i < slot->length(); i++)
    {
        CSymbol* symbol = slot->getSymbolPtr(i);

        if (symbol->getType() != PB_SYMBOL_noteHead)
            break; // done already, or not a note (they come first)

        auto duration = static_cast<qint64>(symbol->getMidiDuration());
        const auto hand = symbol->getHand() == PB_PART_left ? 1 : 0;
        if (!gaps[hand])
            gaps[hand] = timeToNextNote(index, symbol->getHand());
        if (const auto gap = gaps[hand]; gap > 0 && !symbol->hasExactDuration()) {
            if (duration * 2 > gap * 3)
                ; // held on while the next notes start: another voice
            else if (gap <= beat || duration * 2 >= gap)
                duration = gap;
            else
                duration = std::min(gap, std::max(duration, beat));
        }
        if (duration <= 0)
            continue;

        const auto beats = static_cast<double>(duration) / static_cast<double>(beat);
        auto best = lengths[0];
        for (const auto &length : lengths) {
            if (std::abs(std::log(beats / length.beats)) < std::abs(std::log(beats / best.beats)))
                best = length;
        }
        symbol->setNoteLength(best.symbol);
    }
}

void CNotation::findNoteSlots()
{
    const auto noteColor = Cfg::colorTheme().noteColor;
    auto midi = CMidiEvent();
    auto slot = CSlot();

    while (m_midiInputQueue->length()) {
        midi = m_midiInputQueue->pop();
        m_currentDeltaTime += midi.deltaTime();
        m_earlyBarChangeDelta += midi.deltaTime();
        if (midi.type() == MIDI_PB_chordSeparator || midi.type() == MIDI_PB_EOF) {
            if (m_currentSlot.length() > 0) {
                // the cord separator arrives very late so we are behind the times
                m_currentSlot.analyse();
                pushSlot(m_currentSlot);
                m_currentSlot.clear();
            }
            if (midi.type() == MIDI_PB_EOF) {
                slot.setSymbol(0, CSymbol( PB_SYMBOL_theEndMarker, PB_PART_both, 0 ));
                pushSlot(slot);
            }
            break;
        } else if (midi.type() == MIDI_PB_timeSignature) {
            m_bar.setTimeSig(midi.data1(), midi.data2());
        } else if (midi.type() == MIDI_PB_keySignature) {
            CStavePos::setKeySignature(midi.data1(), midi.data2());
        } else if (midi.type() == MIDI_PB_lyric) {
            if (!Cfg::experimentalLyrics || CMidiFile::lyric(midi.data1()).isEmpty())
                continue;
            const auto lyric = CSymbol::lyric(midi.data1());
            if (m_currentSlot.length() > 0 && m_currentDeltaTime == 0) {
                // sung on the chord that has just started
                m_currentSlot.addSymbol(lyric);
                continue;
            }
            // otherwise it starts a slot of its own; notes at the same time join it
            if (m_currentSlot.length() > 0) {
                m_currentSlot.analyse();
                pushSlot(m_currentSlot);
                m_currentSlot.clear();
            }
            m_currentSlot.addSymbol(lyric);
            m_currentSlot.addDeltaTime(m_currentDeltaTime);
            m_currentDeltaTime = 0;
        } else if (midi.type() == MIDI_NOTE_ON) {
            const auto hand = CNote::findHand( midi, m_displayChannel, PB_PART_both);
            if (hand == PB_PART_none) {
                continue;
            }
            const auto symbolType = musicalSymbol_t(midi.channel() == MIDI_DRUM_CHANNEL ? PB_SYMBOL_drum : PB_SYMBOL_noteHead);
            auto symbol = CSymbol(symbolType, hand, midi.note());
            symbol.setColor(noteColor);
            symbol.setMidiDuration(midi.getDuration());
            symbol.setExactDuration(CMidiFile::hasExactDurations(midi.channel()));

            // check if this note has occurred in this bar before
            symbol.setAccidentalModifer(detectSuppressedNatural(midi.note()));

            if (!m_currentSlot.addSymbol(symbol)) {
                ppLogWarn("[%d] Over the Max symbols limit", m_displayChannel + 1);
            }
            m_currentSlot.addDeltaTime(m_currentDeltaTime);
            m_currentDeltaTime = 0;
            if (hand == PB_PART_left && midi.note() < MIDI_BOTTOM_C) {
                m_currentSlot.setAv8Left(MIDI_OCTAVE);
            }
        }
    }
}

void CNotation::pushSlot(CSlot &slot)
{
    m_slotTime += slot.getDeltaTime();
    slot.setAbsTime(m_slotTime);
    m_slotQueue->push(slot);
}

/*! Joins the quavers (and shorter notes) of each hand within a beat into beamed groups,
 *  or within a dotted crotchet in compound time such as 6/8. The bar is not known here,
 *  so beats are counted from the start of the song.
 */
void CNotation::findBeams()
{
    if (m_slotQueue->length() == 0 || m_slotQueue->indexPtr(0)->getAbsTime() < m_beamedUntil)
        return;

    int top, bottom;
    m_bar.getTimeSig(&top, &bottom);
    const qint64 ppqn = CMidiFile::getPulsesPerQuarterNote();
    auto group = bottom > 0 ? ppqn * 4 / bottom : ppqn;
    if (bottom == 8 && top % 3 == 0)
        group *= 3;
    const auto groupStart = m_slotQueue->indexPtr(0)->getAbsTime() / group * group;
    const auto groupEnd = groupStart + group;
    m_beamedUntil = groupEnd;

    // read ahead until the whole group is in the queue
    while (m_slotQueue->indexPtr(m_slotQueue->length() - 1)->getAbsTime() < groupEnd
           && m_slotQueue->space() > 2) {
        const auto queued = m_slotQueue->length();
        findNoteSlots();
        if (m_slotQueue->length() == queued)
            break;
    }

    for (auto hand = 0; hand != 2; ++hand) {
        const auto part = hand == 0 ? PB_PART_right : PB_PART_left;
        CSlot *groupSlots[CBeam::maxNotes] = {};
        CBeam beam;
        qint64 runEnd = 0;
        const auto finishGroup = [&] {
            if (beam.count >= 2) {
                for (auto i = 0; i != beam.count; ++i) {
                    beam.index = i;
                    groupSlots[i]->beam(hand) = beam;
                }
            }
            beam = CBeam();
        };
        for (int i = 0, len = m_slotQueue->length(); i != len; ++i) {
            CSlot *const slot = m_slotQueue->indexPtr(i);
            const auto time = slot->getAbsTime();
            if (time >= groupEnd)
                break;
            calculateScoreNoteLength(i);

            // the shortest note of this hand decides whether the chord is beamed
            auto shortest = 0, low = 0, high = 0;
            for (int j = 0; j < slot->length(); j++) {
                CSymbol *const symbol = slot->getSymbolPtr(j);
                if (symbol->getType() <= PB_SYMBOL_noteHead || symbol->getHand() != part)
                    continue;
                if (!shortest) {
                    shortest = symbol->getType();
                    low = high = symbol->getNote();
                } else {
                    shortest = std::min(shortest, static_cast<int>(symbol->getType()));
                    low = std::min(low, symbol->getNote());
                    high = std::max(high, symbol->getNote());
                }
            }
            if (!shortest)
                continue;
            const auto beams = noteFlagCount(shortest);
            // a longer note, or a gap that must be a rest, ends the group
            if (!beams || (beam.count && time > runEnd + ppqn / 16)) {
                finishGroup();
                if (!beams)
                    continue;
            }
            if (beam.count == CBeam::maxNotes)
                finishGroup();
            const auto first = beam.count ? groupSlots[0]->getAbsTime() : time;
            groupSlots[beam.count] = slot;
            beam.offset[beam.count] = time - first;
            beam.lowNote[beam.count] = low;
            beam.highNote[beam.count] = high;
            beam.beams[beam.count] = beams;
            ++beam.count;
            runEnd = time + static_cast<qint64>(noteLengthInBeats(shortest) * static_cast<double>(ppqn));
        }
        finishGroup();
    }
}

CSlot CNotation::nextNoteSlot()
{
    // only if the slot queue is empty should we try to find some more
    if (m_slotQueue->length() == 0)
        findNoteSlots();

    if (m_slotQueue->length() > 0)
    {
        calculateScoreNoteLength(0);
        if (Cfg::experimentalNoteLength)
            findBeams();
        spellNotes(0);
        return m_slotQueue->pop();
    }
    else
        return CSlot(); // this is an empty slot which means end of file
}

CSlot CNotation::nextSlot()
{
    int mergeIdx;
    CSlot slot;

    if (m_mergeSlots[MERGESLOT_BEATMARK_INDEX].length() == 0)
    {
        // load up the two slots on start up
        m_mergeSlots[MERGESLOT_NOTE_INDEX] = nextNoteSlot();
        m_mergeSlots[MERGESLOT_BEATMARK_INDEX] = nextBeatMarker();

        // This inserts the beat marksers into the queue early (so they get drawn underneath)
        m_mergeSlots[MERGESLOT_BEATMARK_INDEX].addDeltaTime(
            -CMidiFile::getPulsesPerQuarterNote() * BEAT_MARKER_OFFSET / DEFAULT_PPQN);
    }

    if (m_mergeSlots[0].getSymbolType(0) == PB_SYMBOL_theEndMarker)
        return m_mergeSlots[0];

    mergeIdx = nextMergeSlot();
    slot = m_mergeSlots[mergeIdx];
    if (mergeIdx == 0)
        m_mergeSlots[mergeIdx] = nextNoteSlot();
    else
        m_mergeSlots[mergeIdx] = nextBeatMarker();
    return slot;
}

void CNotation::midiEventInsert(CMidiEvent event)
{
    if (m_findScrollerChord.findChord(event, m_displayChannel, PB_PART_both ) == true)
    {
        // the Score works differently we just send down a chord separator
        CMidiEvent separator;
        separator.chordSeparator(event);
        m_midiInputQueue->push(separator);
    }

    m_midiInputQueue->push(event);
}

void CNotation::reset()
{
    const int cfg_earlBarLead = CMidiFile::ppqnAdjust(8);

    m_currentDeltaTime = 0;
    m_slotTime = 0;
    m_beamedUntil = -1;
    m_spellBar = -1;
    m_midiInputQueue->clear();
    m_slotQueue->clear();
    for (auto &slot : m_mergeSlots)
        slot.clear();
    m_currentSlot.clear();
    m_beatPerBarCounter=0;
    m_earlyBarChangeCounter = 0;
    m_earlyBarChangeDelta = cfg_earlBarLead; // We want to detect the bar change early

    m_bar.reset();
    m_findScrollerChord.reset();
    for (auto &noteState : m_noteState)
        noteState.clear();
    setupNotationParamaters();
}

void CNotation::resetNoteColor(CColor color)
{
    m_currentSlot.setNoteColor(0, color);
    for (auto i = 0, len = m_slotQueue->length(); i != len; ++i) {
        m_slotQueue->indexPtr(i)->setNoteColor(0, color);
    }
    for (auto &slot : m_mergeSlots) {
        slot.setNoteColor(0, color);
    }
}
