// SPDX-License-Identifier: AGPL-3.0-only
//
// Chrono Compare, a program that compares and merges files and folders.
// Copyright (C) 2026 Rob Vandenberg <RobVandenberg64@gmail.com>
//
// This program is free software: you can redistribute it and/or modify it
// under the terms of the GNU Affero General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU Affero
// General Public License for more details.
//
// You should have received a copy of the GNU Affero General Public License
// along with this program. If not, see <https://www.gnu.org/licenses/>.

#include "mediacompare/media_names.h"

#include <QCoreApplication>
#include <QHash>
#include <QLocale>
#include <QRegularExpression>

#include <algorithm>
#include <iterator>

// --- Version ------------------------------------------------------------
// media_names.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

struct KnownField
{
    const char* key;
    const char* caption;
    const char* id3;    // the names, separated by spaces
    const char* vorbis;
    const char* mp4;
};

// In the order they are shown.
constexpr KnownField knownFields[] = {
    {"title", QT_TRANSLATE_NOOP("MediaFields", "Title"), "TIT2 TT2", "TITLE", "@nam"},
    {"subtitle", QT_TRANSLATE_NOOP("MediaFields", "Subtitle"), "TIT3 TT3", "SUBTITLE", ""},
    {"artist", QT_TRANSLATE_NOOP("MediaFields", "Artist"), "TPE1 TP1", "ARTIST", "@ART"},
    {"album", QT_TRANSLATE_NOOP("MediaFields", "Album"), "TALB TAL", "ALBUM", "@alb"},
    {"genre", QT_TRANSLATE_NOOP("MediaFields", "Genre"), "TCON TCO", "GENRE", "@gen gnre"},
    {"track-number", QT_TRANSLATE_NOOP("MediaFields", "Track number"), "TRCK TRK", "TRACKNUMBER", "trkn"},
    {"track-total", QT_TRANSLATE_NOOP("MediaFields", "Track total"), "", "TRACKTOTAL TOTALTRACKS", ""},
    {"disc-number", QT_TRANSLATE_NOOP("MediaFields", "Disc number"), "TPOS TPA", "DISCNUMBER", "disk"},
    {"disc-total", QT_TRANSLATE_NOOP("MediaFields", "Disc total"), "", "DISCTOTAL TOTALDISCS", ""},
    {"recording-year", QT_TRANSLATE_NOOP("MediaFields", "Recording year"), "TYER TYE TDRC", "DATE YEAR", "@day"},
    {"recording-date", QT_TRANSLATE_NOOP("MediaFields", "Recording date"), "TDAT TDA TRDA TRD", "", ""},
    {"recording-time", QT_TRANSLATE_NOOP("MediaFields", "Recording time"), "TIME TIM", "", ""},
    {"release-time", QT_TRANSLATE_NOOP("MediaFields", "Release time"), "TDRL", "RELEASEDATE", ""},
    {"original-year", QT_TRANSLATE_NOOP("MediaFields", "Original release year"), "TORY TOR TDOR",
     "ORIGINALDATE ORIGINALYEAR", ""},
    {"album-artist", QT_TRANSLATE_NOOP("MediaFields", "Album artist"), "TPE2 TP2", "ALBUMARTIST ALBUM_ARTIST", "aART"},
    {"composer", QT_TRANSLATE_NOOP("MediaFields", "Composer"), "TCOM TCM", "COMPOSER", "@wrt"},
    {"lyricist", QT_TRANSLATE_NOOP("MediaFields", "Lyricist"), "TEXT TXT", "LYRICIST", ""},
    {"conductor", QT_TRANSLATE_NOOP("MediaFields", "Conductor"), "TPE3 TP3", "CONDUCTOR", "@con"},
    {"remixer", QT_TRANSLATE_NOOP("MediaFields", "Remixer"), "TPE4 TP4", "REMIXER", ""},
    {"original-album", QT_TRANSLATE_NOOP("MediaFields", "Original album"), "TOAL TOT", "", ""},
    {"original-artist", QT_TRANSLATE_NOOP("MediaFields", "Original artist"), "TOPE TOA", "", ""},
    {"original-lyricist", QT_TRANSLATE_NOOP("MediaFields", "Original lyricist"), "TOLY TOL", "", ""},
    {"grouping", QT_TRANSLATE_NOOP("MediaFields", "Grouping"), "TIT1 TT1 GRP1", "GROUPING", "@grp"},
    {"compilation", QT_TRANSLATE_NOOP("MediaFields", "Compilation"), "TCMP TCP", "COMPILATION", "cpil"},
    {"comment", QT_TRANSLATE_NOOP("MediaFields", "Comment"), "COMM COM", "COMMENT", "@cmt"},
    {"description", QT_TRANSLATE_NOOP("MediaFields", "Description"), "", "DESCRIPTION", "desc"},
    {"long-description", QT_TRANSLATE_NOOP("MediaFields", "Long description"), "", "", "ldes"},
    {"lyrics", QT_TRANSLATE_NOOP("MediaFields", "Lyrics"), "USLT ULT", "LYRICS UNSYNCEDLYRICS", "@lyr"},
    {"beats-per-minute", QT_TRANSLATE_NOOP("MediaFields", "Beats per minute"), "TBPM TBP", "BPM", "tmpo"},
    {"initial-key", QT_TRANSLATE_NOOP("MediaFields", "Initial key"), "TKEY TKE", "INITIALKEY", ""},
    {"mood", QT_TRANSLATE_NOOP("MediaFields", "Mood"), "TMOO", "MOOD", ""},
    {"language", QT_TRANSLATE_NOOP("MediaFields", "Language"), "TLAN TLA", "LANGUAGE", ""},
    {"isrc", QT_TRANSLATE_NOOP("MediaFields", "ISRC"), "TSRC TRC", "ISRC", ""},
    {"publisher", QT_TRANSLATE_NOOP("MediaFields", "Publisher"), "TPUB TPB", "PUBLISHER ORGANIZATION LABEL", ""},
    {"copyright", QT_TRANSLATE_NOOP("MediaFields", "Copyright"), "TCOP TCR", "COPYRIGHT", "cprt @cpy"},
    {"encoded-by", QT_TRANSLATE_NOOP("MediaFields", "Encoded by"), "TENC TEN", "ENCODED-BY ENCODEDBY", "@enc"},
    {"encoder", QT_TRANSLATE_NOOP("MediaFields", "Encoder settings"), "TSSE TSS", "ENCODER", "@too"},
    {"encoding-time", QT_TRANSLATE_NOOP("MediaFields", "Encoding time"), "TDEN", "", ""},
    {"tagging-time", QT_TRANSLATE_NOOP("MediaFields", "Tagging time"), "TDTG", "", ""},
    {"stated-length", QT_TRANSLATE_NOOP("MediaFields", "Stated length"), "TLEN TLE", "", ""},
    {"playlist-delay", QT_TRANSLATE_NOOP("MediaFields", "Playlist delay"), "TDLY TDY", "", ""},
    {"file-type", QT_TRANSLATE_NOOP("MediaFields", "File type"), "TFLT TFT", "", ""},
    {"media-type", QT_TRANSLATE_NOOP("MediaFields", "Media type"), "TMED TMT", "MEDIA", "stik"},
    {"original-file-name", QT_TRANSLATE_NOOP("MediaFields", "Original file name"), "TOFN TOF", "", ""},
    {"owner", QT_TRANSLATE_NOOP("MediaFields", "Owner"), "TOWN", "", ""},
    {"performers", QT_TRANSLATE_NOOP("MediaFields", "Performers"), "TMCL", "PERFORMER", ""},
    {"involved-people", QT_TRANSLATE_NOOP("MediaFields", "Involved people"), "IPLS IPL TIPL", "", ""},
    {"radio-station", QT_TRANSLATE_NOOP("MediaFields", "Radio station"), "TRSN", "", ""},
    {"radio-owner", QT_TRANSLATE_NOOP("MediaFields", "Radio station owner"), "TRSO", "", ""},
    {"set-subtitle", QT_TRANSLATE_NOOP("MediaFields", "Set subtitle"), "TSST", "DISCSUBTITLE", ""},
    {"produced-notice", QT_TRANSLATE_NOOP("MediaFields", "Produced notice"), "TPRO", "", ""},
    {"title-sort", QT_TRANSLATE_NOOP("MediaFields", "Title sort order"), "TSOT TST", "TITLESORT", "sonm"},
    {"artist-sort", QT_TRANSLATE_NOOP("MediaFields", "Artist sort order"), "TSOP TSP", "ARTISTSORT", "soar"},
    {"album-sort", QT_TRANSLATE_NOOP("MediaFields", "Album sort order"), "TSOA TSA", "ALBUMSORT", "soal"},
    {"album-artist-sort", QT_TRANSLATE_NOOP("MediaFields", "Album artist sort order"), "TSO2 TS2", "ALBUMARTISTSORT",
     "soaa"},
    {"composer-sort", QT_TRANSLATE_NOOP("MediaFields", "Composer sort order"), "TSOC TSC", "COMPOSERSORT", "soco"},
    {"show", QT_TRANSLATE_NOOP("MediaFields", "Show"), "", "", "tvsh"},
    {"show-sort", QT_TRANSLATE_NOOP("MediaFields", "Show sort order"), "", "", "sosn"},
    {"season", QT_TRANSLATE_NOOP("MediaFields", "Season"), "", "", "tvsn"},
    {"episode", QT_TRANSLATE_NOOP("MediaFields", "Episode"), "", "", "tves"},
    {"episode-id", QT_TRANSLATE_NOOP("MediaFields", "Episode ID"), "", "", "tven"},
    {"network", QT_TRANSLATE_NOOP("MediaFields", "Network"), "", "", "tvnn"},
    {"gapless", QT_TRANSLATE_NOOP("MediaFields", "Gapless playback"), "", "", "pgap"},
    {"podcast", QT_TRANSLATE_NOOP("MediaFields", "Podcast"), "PCST", "", "pcst"},
    {"rating", QT_TRANSLATE_NOOP("MediaFields", "Rating"), "POPM POP", "RATING", "rtng"},
    {"play-count", QT_TRANSLATE_NOOP("MediaFields", "Play count"), "PCNT CNT", "", ""},
    {"purchase-date", QT_TRANSLATE_NOOP("MediaFields", "Purchase date"), "", "", "purd"},
    {"commercial-page", QT_TRANSLATE_NOOP("MediaFields", "Commercial page"), "WCOM WCM", "", ""},
    {"copyright-page", QT_TRANSLATE_NOOP("MediaFields", "Copyright page"), "WCOP WCP", "", ""},
    {"file-page", QT_TRANSLATE_NOOP("MediaFields", "File page"), "WOAF WAF", "", ""},
    {"artist-page", QT_TRANSLATE_NOOP("MediaFields", "Artist page"), "WOAR WAR", "", ""},
    {"source-page", QT_TRANSLATE_NOOP("MediaFields", "Source page"), "WOAS WAS", "", ""},
    {"radio-page", QT_TRANSLATE_NOOP("MediaFields", "Radio station page"), "WORS", "", ""},
    {"payment-page", QT_TRANSLATE_NOOP("MediaFields", "Payment page"), "WPAY", "", ""},
    {"publisher-page", QT_TRANSLATE_NOOP("MediaFields", "Publisher page"), "WPUB WPB", "", ""},
    {"link", QT_TRANSLATE_NOOP("MediaFields", "Link"), "WXXX WXX", "", ""},
    {"picture", QT_TRANSLATE_NOOP("MediaFields", "Picture"), "APIC PIC", "", "covr"},
    {"private", QT_TRANSLATE_NOOP("MediaFields", "Private"), "PRIV", "", ""},
    {"unique-file-identifier", QT_TRANSLATE_NOOP("MediaFields", "Unique file identifier"), "UFID UFI", "", ""},
    {"music-cd-identifier", QT_TRANSLATE_NOOP("MediaFields", "Music CD identifier"), "MCDI MCI", "", ""},
    {"general-object", QT_TRANSLATE_NOOP("MediaFields", "General object"), "GEOB GEO", "", ""},
    {"synchronized-lyrics", QT_TRANSLATE_NOOP("MediaFields", "Synchronized lyrics"), "SYLT SLT", "", ""},
    {"terms-of-use", QT_TRANSLATE_NOOP("MediaFields", "Terms of use"), "USER", "", ""},
    {"chapter", QT_TRANSLATE_NOOP("MediaFields", "Chapter"), "CHAP", "", ""},
    {"table-of-contents", QT_TRANSLATE_NOOP("MediaFields", "Table of contents"), "CTOC", "", ""},
    // The facts of the sound.
    {"audio-data", QT_TRANSLATE_NOOP("MediaFields", "Data"), "", "", ""},
    {"audio-length", QT_TRANSLATE_NOOP("MediaFields", "Length"), "", "", ""},
    {"audio-bit-rate", QT_TRANSLATE_NOOP("MediaFields", "Bit rate"), "", "", ""},
    {"audio-sample-rate", QT_TRANSLATE_NOOP("MediaFields", "Sample rate"), "", "", ""},
    {"audio-channels", QT_TRANSLATE_NOOP("MediaFields", "Channels"), "", "", ""},
    {"audio-bits", QT_TRANSLATE_NOOP("MediaFields", "Bits per sample"), "", "", ""},
    {"audio-md5", QT_TRANSLATE_NOOP("MediaFields", "MD5 of the sound"), "", "", ""},
};

constexpr const char* pictureTypes[] = {
    QT_TRANSLATE_NOOP("MediaFields", "Other"),
    QT_TRANSLATE_NOOP("MediaFields", "File icon"),
    QT_TRANSLATE_NOOP("MediaFields", "Other file icon"),
    QT_TRANSLATE_NOOP("MediaFields", "Front cover"),
    QT_TRANSLATE_NOOP("MediaFields", "Back cover"),
    QT_TRANSLATE_NOOP("MediaFields", "Leaflet page"),
    QT_TRANSLATE_NOOP("MediaFields", "Media"),
    QT_TRANSLATE_NOOP("MediaFields", "Lead artist"),
    QT_TRANSLATE_NOOP("MediaFields", "Artist"),
    QT_TRANSLATE_NOOP("MediaFields", "Conductor"),
    QT_TRANSLATE_NOOP("MediaFields", "Band"),
    QT_TRANSLATE_NOOP("MediaFields", "Composer"),
    QT_TRANSLATE_NOOP("MediaFields", "Lyricist"),
    QT_TRANSLATE_NOOP("MediaFields", "Recording location"),
    QT_TRANSLATE_NOOP("MediaFields", "During recording"),
    QT_TRANSLATE_NOOP("MediaFields", "During performance"),
    QT_TRANSLATE_NOOP("MediaFields", "Screen capture"),
    QT_TRANSLATE_NOOP("MediaFields", "Bright colored fish"),
    QT_TRANSLATE_NOOP("MediaFields", "Illustration"),
    QT_TRANSLATE_NOOP("MediaFields", "Band logo"),
    QT_TRANSLATE_NOOP("MediaFields", "Publisher logo"),
};

// The numbers ID3v1 gave them, with the later additions.
constexpr const char* genres[] = {
    "Blues", "Classic Rock", "Country", "Dance", "Disco", "Funk", "Grunge", "Hip-Hop", "Jazz", "Metal", "New Age",
    "Oldies", "Other", "Pop", "R&B", "Rap", "Reggae", "Rock", "Techno", "Industrial", "Alternative", "Ska",
    "Death Metal", "Pranks", "Soundtrack", "Euro-Techno", "Ambient", "Trip-Hop", "Vocal", "Jazz+Funk", "Fusion",
    "Trance", "Classical", "Instrumental", "Acid", "House", "Game", "Sound Clip", "Gospel", "Noise", "AlternRock",
    "Bass", "Soul", "Punk", "Space", "Meditative", "Instrumental Pop", "Instrumental Rock", "Ethnic", "Gothic",
    "Darkwave", "Techno-Industrial", "Electronic", "Pop-Folk", "Eurodance", "Dream", "Southern Rock", "Comedy",
    "Cult", "Gangsta", "Top 40", "Christian Rap", "Pop/Funk", "Jungle", "Native American", "Cabaret", "New Wave",
    "Psychedelic", "Rave", "Showtunes", "Trailer", "Lo-Fi", "Tribal", "Acid Punk", "Acid Jazz", "Polka", "Retro",
    "Musical", "Rock & Roll", "Hard Rock", "Folk", "Folk-Rock", "National Folk", "Swing", "Fast Fusion", "Bebop",
    "Latin", "Revival", "Celtic", "Bluegrass", "Avantgarde", "Gothic Rock", "Progressive Rock", "Psychedelic Rock",
    "Symphonic Rock", "Slow Rock", "Big Band", "Chorus", "Easy Listening", "Acoustic", "Humour", "Speech", "Chanson",
    "Opera", "Chamber Music", "Sonata", "Symphony", "Booty Bass", "Primus", "Porn Groove", "Satire", "Slow Jam",
    "Club", "Tango", "Samba", "Folklore", "Ballad", "Power Ballad", "Rhythmic Soul", "Freestyle", "Duet",
    "Punk Rock", "Drum Solo", "A Cappella", "Euro-House", "Dance Hall", "Goa", "Drum & Bass", "Club-House",
    "Hardcore", "Terror", "Indie", "BritPop", "Afro-Punk", "Polsk Punk", "Beat", "Christian Gangsta Rap",
    "Heavy Metal", "Black Metal", "Crossover", "Contemporary Christian", "Christian Rock", "Merengue", "Salsa",
    "Thrash Metal", "Anime", "JPop", "Synthpop",
};

QString translated(const char* text)
{
    return QCoreApplication::translate("MediaFields", text);
}

struct Names
{
    QHash<QString, qsizetype> byKey;
    QHash<QString, qsizetype> byName[3]; // of each MediaTagKind
};

const Names& names()
{
    static const Names made = [] {
        Names names;
        for (size_t i = 0; i < std::size(knownFields); ++i) {
            const KnownField& field = knownFields[i];
            names.byKey.insert(QString::fromLatin1(field.key), qsizetype(i));
            const char* inFile[] = {field.id3, field.vorbis, field.mp4};
            for (int kind = 0; kind < 3; ++kind) {
                for (const QString& name : QString::fromLatin1(inFile[kind]).split(u' ', Qt::SkipEmptyParts)) {
                    names.byName[kind].insert(name, qsizetype(i));
                }
            }
        }
        return names;
    }();
    return made;
}

QString baseOf(const QString& key)
{
    return key.section(QLatin1Char(':'), 0, 0);
}

qsizetype orderOf(const QString& key)
{
    return names().byKey.value(baseOf(key), qsizetype(std::size(knownFields)));
}

} // namespace

MediaField mediaField(MediaTagKind kind, const QString& name)
{
    const QString inTable = kind == MediaTagKind::Vorbis ? name.toUpper() : name;
    const qsizetype place = names().byName[int(kind)].value(inTable, -1);
    MediaField field;
    if (place >= 0) {
        field.key = QString::fromLatin1(knownFields[place].key);
        field.caption = translated(knownFields[place].caption);
    } else if (kind == MediaTagKind::Vorbis) {
        field = customMediaField(name);
    } else {
        field.key = QStringLiteral("frame:") + name;
        field.caption = name;
    }
    return field;
}

MediaField mediaField(const QString& key, const QString& detail)
{
    MediaField field;
    field.key = detail.isEmpty() ? key : QStringLiteral("%1:%2").arg(key, detail);
    field.caption = mediaCaption(field.key);
    return field;
}

MediaField customMediaField(const QString& name)
{
    MediaField field;
    field.key = QStringLiteral("text:") + name.toCaseFolded();
    field.caption = name.isEmpty() ? translated(QT_TRANSLATE_NOOP("MediaFields", "User text")) : name;
    return field;
}

MediaField pictureMediaField(int type, const QString& mimeType, const QString& description, const QByteArray& bytes)
{
    MediaField field = mediaField(QStringLiteral("picture"), QString::number(type));
    QStringList parts{mimeType, description,
                      QCoreApplication::translate("MediaFields", "%1 bytes").arg(QLocale().toString(bytes.size()))};
    parts.removeAll(QString());
    field.value = parts.join(QStringLiteral(", "));
    field.bytes = bytes;
    field.isPicture = true;
    return field;
}

QString mediaCaption(const QString& key)
{
    const QString base = baseOf(key);
    QString detail = key.mid(base.size() + 1);
    const qsizetype place = names().byKey.value(base, -1);
    if (place < 0) {
        return detail.isEmpty() ? base : detail;
    }
    bool isNumber = false;
    const int type = detail.toInt(&isNumber);
    if (base == QLatin1String("picture") && isNumber && type >= 0 && type < int(std::size(pictureTypes))) {
        detail = translated(pictureTypes[type]);
    }
    const QString caption = translated(knownFields[place].caption);
    return detail.isEmpty() ? caption : QStringLiteral("%1 (%2)").arg(caption, detail);
}

QStringList knownMediaKeys()
{
    QStringList keys;
    for (const KnownField& field : knownFields) {
        keys.append(QString::fromLatin1(field.key));
    }
    return keys;
}

bool isMediaFieldBefore(const MediaField& one, const MediaField& other)
{
    const qsizetype first = orderOf(one.key);
    const qsizetype second = orderOf(other.key);
    return first != second ? first < second : one.key < other.key;
}

QString mediaGenre(int number)
{
    return number >= 0 && number < int(std::size(genres)) ? QString::fromLatin1(genres[number]) : QString();
}

QString mediaGenre(const QString& text)
{
    static const QRegularExpression number(QStringLiteral("^(?:\\((\\d{1,3})\\)(.*)|(\\d{1,3}))$"));
    const QRegularExpressionMatch match = number.match(text);
    if (!match.hasMatch()) {
        return text;
    }
    const QString refined = match.captured(2).trimmed();
    const QString name = mediaGenre((match.captured(1) + match.captured(3)).toInt());
    return !refined.isEmpty() ? refined : name.isEmpty() ? text : name;
}

} // namespace chrono_compare
