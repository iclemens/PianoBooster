/*********************************************************************************/
/*!
@file           ScoreFile.cpp

@brief          Opens music notation files (MusicXML, MEI, Humdrum, ABC) as songs.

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

#include "ScoreFile.h"

#include "Cfg.h"
#include "TrackList.h"
#include "Util.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

#ifdef WITH_VEROVIO
#include "toolkit.h"
#endif

namespace ScoreFile {

static const QStringList &scoreExtensions()
{
    static const QStringList extensions = {
        QStringLiteral("musicxml"), QStringLiteral("mxl"), QStringLiteral("xml"),
        QStringLiteral("mei"), QStringLiteral("krn"), QStringLiteral("abc"),
    };
    return extensions;
}

bool isSupported()
{
#ifdef WITH_VEROVIO
    return true;
#else
    return false;
#endif
}

QStringList nameFilters()
{
    QStringList filters;
    if (!isSupported())
        return filters;
    for (const auto &extension : scoreExtensions())
        filters << QStringLiteral("*.") + extension;
    return filters;
}

bool isScoreFile(const QString &fileName)
{
    return isSupported() && scoreExtensions().contains(QFileInfo(fileName).suffix(), Qt::CaseInsensitive);
}

bool isSongFile(const QString &fileName)
{
    return fileName.endsWith(QLatin1String(".mid"), Qt::CaseInsensitive)
        || fileName.endsWith(QLatin1String(".midi"), Qt::CaseInsensitive)
        || fileName.endsWith(QLatin1String(".kar"), Qt::CaseInsensitive)
        || isScoreFile(fileName);
}

QString convertToMidi(const QString &scoreFileName, QString &errorMessage)
{
#ifdef WITH_VEROVIO
    vrv::EnableLog(Cfg::logLevel > 1 ? vrv::LOG_WARNING : vrv::LOG_ERROR);
    vrv::Toolkit toolkit(false);
    const auto resourcePath = Util::dataDir(QStringLiteral("verovio"));
    if (!toolkit.SetResourcePath(QFile::encodeName(resourcePath).toStdString())) {
        errorMessage = QStringLiteral("The Verovio data was not found in \"%1\"").arg(resourcePath);
        return QString();
    }
    if (!toolkit.LoadFile(QFile::encodeName(scoreFileName).toStdString())) {
        errorMessage = QStringLiteral("\"%1\" is not a score Verovio can read").arg(scoreFileName);
        return QString();
    }
    const auto midi = QByteArray::fromBase64(QByteArray::fromStdString(toolkit.RenderToMIDI()));
    if (!midi.startsWith("MThd")) {
        errorMessage = QStringLiteral("No MIDI could be made from \"%1\"").arg(scoreFileName);
        return QString();
    }

    // one cache file per score, so that reopening a song does not pile up files
    const auto cacheDir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
                          + QStringLiteral("/scores");
    QDir().mkpath(cacheDir);
    const auto key = QCryptographicHash::hash(QFileInfo(scoreFileName).absoluteFilePath().toUtf8(),
                                              QCryptographicHash::Sha1).toHex();
    const auto midiFileName = cacheDir + QChar('/') + QString::fromLatin1(key) + QStringLiteral(".mid");
    QFile midiFile(midiFileName);
    if (!midiFile.open(QIODevice::WriteOnly | QIODevice::Truncate) || midiFile.write(midi) != midi.size()) {
        errorMessage = QStringLiteral("Cannot write \"%1\"").arg(midiFileName);
        return QString();
    }
    return midiFileName;
#else
    errorMessage = QStringLiteral("This PianoBooster was built without score support (Verovio)");
    Q_UNUSED(scoreFileName)
    return QString();
#endif
}

int trackChannel(int track)
{
    if (track == 1)
        return CONVENTION_RIGHT_HAND_CHANNEL;
    if (track == 2)
        return CONVENTION_LEFT_HAND_CHANNEL;
    if (track >= 3) {
        // further staves: channels 5 and up, keeping clear of the drum channel 10
        auto channel = CONVENTION_RIGHT_HAND_CHANNEL + track - 2;
        if (channel >= MIDI_DRUM_CHANNEL)
            ++channel;
        return channel < MAX_MIDI_CHANNELS ? channel : MAX_MIDI_CHANNELS - 1;
    }
    return -1;
}

} // namespace ScoreFile
