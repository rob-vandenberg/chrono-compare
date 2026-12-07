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

#include "remote/ftp_listing.h"

#include "remote/remote_error.h"

#include <QRegularExpression>
#include <QTimeZone>

// --- Version ------------------------------------------------------------
// ftp_listing.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Initial release

namespace chrono_compare::remote {

using places::ItemType;

namespace {

constexpr quint32 usualFile = 0644;
constexpr quint32 usualFolder = 0755;

int monthOf(const QByteArray& name)
{
    static const QByteArray months = "janfebmaraprmayjunjulaugsepoctnovdec";
    const qsizetype found = months.indexOf(name.left(3).toLower());
    return found < 0 || found % 3 != 0 ? 0 : int(found / 3) + 1;
}

qint64 milliseconds(const QDate& date, const QTime& time, const FtpListingClock& clock)
{
    if (!date.isValid() || !time.isValid()) {
        return 0;
    }
    if (clock.usesLocalTimeZone) {
        return QDateTime(date, time).toMSecsSinceEpoch();
    }
    return QDateTime(date, time, QTimeZone::utc()).toMSecsSinceEpoch() - qint64(clock.offset) * 60'000;
}

quint32 permissionsOf(const QByteArray& letters)
{
    quint32 mode = 0;
    for (int i = 0; i < 9 && i < letters.size(); ++i) {
        const char letter = letters.at(i);
        if (letter != '-' && letter != 'S' && letter != 'T') {
            mode |= 0400U >> i;
        }
    }
    return mode;
}

std::optional<FtpEntry> finished(FtpEntry entry)
{
    return isSafeName(entry.item.name) ? std::optional(entry) : std::nullopt;
}

std::optional<FtpEntry> parseUnixLine(const QByteArray& line, const NameDecoder& decode,
                                      const FtpListingClock& clock)
{
    // Type and permissions, links, owner, perhaps a group, size, time, name.
    static const QRegularExpression pattern(QStringLiteral(
        "^([-dlbcps])([-rwxsStT]{9})[+.@]?\\s+(?:\\d+\\s+)?(\\S+)\\s+(?:(\\S+)\\s+)?(\\d+)\\s+"
        "(?:([A-Za-z]{3})[a-z]*\\s+(\\d{1,2})\\s+(?:(\\d{4})|(\\d{1,2}):(\\d{2})(?::(\\d{2})(?:\\s+(\\d{4}))?)?)"
        "|(\\d{4})-(\\d{2})-(\\d{2})\\s+(\\d{2}):(\\d{2})(?::(\\d{2})\\S*)?(?:\\s+[+-]\\d{4})?)\\s(.+)$"));
    // As Latin-1 every byte stays one character.
    const QRegularExpressionMatch match = pattern.match(QString::fromLatin1(line));
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    const auto number = [&match](int index) { return match.captured(index).toInt(); };
    FtpEntry entry;
    const QChar type = match.captured(1).at(0);
    entry.item.type = type == QLatin1Char('d') ? ItemType::Folder
        : type == QLatin1Char('l')             ? ItemType::Link
        : type == QLatin1Char('-')             ? ItemType::File
                                               : ItemType::Other;
    entry.item.permissions = permissionsOf(match.captured(2).toLatin1());
    entry.item.owner = decode(match.captured(3).toLatin1());
    entry.item.group = decode(match.captured(4).toLatin1());
    entry.item.size = entry.item.isFolder() ? 0 : match.captured(5).toLongLong();
    QDate date;
    QTime time(0, 0);
    if (!match.captured(13).isEmpty()) {
        date = QDate(number(13), number(14), number(15));
        time = QTime(number(16), number(17), number(18));
    } else {
        const int month = monthOf(match.captured(6).toLatin1());
        if (!match.captured(8).isEmpty()) {
            date = QDate(number(8), month, number(7));
            entry.hasWholeTime = false;
        } else {
            time = QTime(number(9), number(10), number(11));
            int year = number(12);
            if (year == 0) {
                // Without a year it was within the last months.
                year = clock.now.date().year();
                if (QDate(year, month, number(7)) > clock.now.date().addDays(1)) {
                    --year;
                }
            }
            date = QDate(year, month, number(7));
        }
    }
    entry.item.modified = milliseconds(date, time, clock);
    QByteArray name = match.captured(19).toLatin1();
    if (entry.item.type == ItemType::Link) {
        if (const qsizetype arrow = name.indexOf(" -> "); arrow > 0) {
            entry.item.linkTarget = name.mid(arrow + 4);
            name.truncate(arrow);
        }
    }
    entry.item.name = decode(name);
    return finished(entry);
}

std::optional<FtpEntry> parseDosLine(const QByteArray& line, const NameDecoder& decode, const FtpListingClock& clock)
{
    static const QRegularExpression pattern(QStringLiteral(
        "^(\\d{2})-(\\d{2})-(\\d{2}|\\d{4})\\s+(\\d{1,2}):(\\d{2})\\s*([AaPp][Mm])?\\s+(<DIR>|[\\d,.]+)\\s+(.+)$"));
    const QRegularExpressionMatch match = pattern.match(QString::fromLatin1(line));
    if (!match.hasMatch()) {
        return std::nullopt;
    }
    int year = match.captured(3).toInt();
    if (year < 100) {
        year += year < 70 ? 2000 : 1900;
    }
    int hour = match.captured(4).toInt();
    const QString half = match.captured(6).toLower();
    if (!half.isEmpty()) {
        hour = hour % 12 + (half == QLatin1String("pm") ? 12 : 0);
    }
    FtpEntry entry;
    const bool isFolder = match.captured(7) == QLatin1String("<DIR>");
    entry.item.type = isFolder ? ItemType::Folder : ItemType::File;
    entry.item.permissions = isFolder ? usualFolder : usualFile;
    entry.item.size
        = isFolder ? 0 : match.captured(7).remove(QLatin1Char(',')).remove(QLatin1Char('.')).toLongLong();
    entry.item.modified = milliseconds(QDate(year, match.captured(1).toInt(), match.captured(2).toInt()),
                                       QTime(hour, match.captured(5).toInt()), clock);
    entry.item.name = decode(match.captured(8).toLatin1());
    return finished(entry);
}

} // namespace

qint64 ftpTime(const QByteArray& digits)
{
    const QDate date = QDate::fromString(QString::fromLatin1(digits.left(8)), QStringLiteral("yyyyMMdd"));
    const QTime time = QTime::fromString(QString::fromLatin1(digits.mid(8, 6)), QStringLiteral("HHmmss"));
    if (!date.isValid() || !time.isValid()) {
        return 0;
    }
    qint64 result = QDateTime(date, time, QTimeZone::utc()).toMSecsSinceEpoch();
    if (digits.size() > 15 && digits.at(14) == '.') {
        result += digits.mid(15, 3).leftJustified(3, '0').toInt();
    }
    return result;
}

QByteArray toFtpTime(qint64 milliseconds)
{
    return QDateTime::fromMSecsSinceEpoch(milliseconds, QTimeZone::utc())
        .toString(QStringLiteral("yyyyMMddHHmmss"))
        .toLatin1();
}

std::optional<FtpEntry> parseFacts(const QByteArray& line, const NameDecoder& decode)
{
    // "type=file;size=3;modify=20260101120000; name", MLST with a space in front.
    const QByteArray text = line.startsWith(' ') ? line.mid(1) : line;
    const qsizetype space = text.indexOf(' ');
    if (space <= 0 || !text.first(space).contains('=') || !text.first(space).endsWith(';')) {
        return std::nullopt;
    }
    FtpEntry entry;
    bool hasPermissions = false;
    const QList<QByteArray> facts = text.first(space).split(';');
    for (const QByteArray& fact : facts) {
        const qsizetype equals = fact.indexOf('=');
        if (equals <= 0) {
            continue;
        }
        const QByteArray key = fact.first(equals).toLower();
        const QByteArray value = fact.mid(equals + 1);
        if (key == "type") {
            const QByteArray type = value.toLower();
            if (type == "cdir" || type == "pdir") {
                return std::nullopt;
            }
            if (type == "dir") {
                entry.item.type = ItemType::Folder;
            } else if (type.startsWith("os.unix=slink") || type.startsWith("os.unix=symlink")) {
                entry.item.type = ItemType::Link;
                const qsizetype colon = value.indexOf(':');
                entry.item.linkTarget = colon < 0 ? QByteArray() : value.mid(colon + 1);
            } else if (type != "file") {
                entry.item.type = ItemType::Other;
            }
        } else if (key == "size") {
            entry.item.size = value.toLongLong();
        } else if (key == "modify") {
            entry.item.modified = ftpTime(value);
        } else if (key == "unix.mode") {
            entry.item.permissions = value.toUInt(nullptr, 8) & 07777;
            hasPermissions = true;
        } else if (key == "unix.owner" || key == "unix.ownername") {
            entry.item.owner = QString::fromUtf8(value);
        } else if (key == "unix.group" || key == "unix.groupname") {
            entry.item.group = QString::fromUtf8(value);
        }
    }
    if (entry.item.isFolder()) {
        entry.item.size = 0;
    }
    if (!hasPermissions) {
        entry.item.permissions = entry.item.isFolder() ? usualFolder : usualFile;
    }
    // MLST names the whole path.
    const QByteArray name = text.mid(space + 1);
    entry.item.name = decode(name.mid(name.lastIndexOf('/') + 1));
    return finished(entry);
}

std::optional<FtpEntry> parseListLine(const QByteArray& line, const NameDecoder& decode, const FtpListingClock& clock)
{
    if (std::optional<FtpEntry> entry = parseUnixLine(line, decode, clock)) {
        return entry;
    }
    return parseDosLine(line, decode, clock);
}

} // namespace chrono_compare::remote
