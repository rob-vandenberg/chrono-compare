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

#include "folders/folder_columns.h"

#include "settings/program_scale.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFontMetrics>
#include <QLocale>
#include <QSettings>

#include <sys/stat.h>

// --- Version ------------------------------------------------------------
// folder_columns.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

constexpr int cellPadding = 14;
constexpr int narrowestName = 60;
constexpr qint64 longestFullSize = 999'999'999;

constexpr const char* shownKey = "folder-columns/shown";

// Part of the settings file.
QString columnId(Column column)
{
    switch (column) {
    case Column::Name:
        return QStringLiteral("name");
    case Column::Extension:
        return QStringLiteral("extension");
    case Column::Size:
        return QStringLiteral("size");
    case Column::Crc:
        return QStringLiteral("crc");
    case Column::Modified:
        return QStringLiteral("modified");
    case Column::Attributes:
        return QStringLiteral("attributes");
    case Column::Owner:
        return QStringLiteral("owner");
    case Column::Group:
        return QStringLiteral("group");
    }
    return {};
}

QString widthKey(Column column)
{
    return QStringLiteral("folder-columns/width-%1").arg(columnId(column));
}

// As ls writes it.
QString modeText(const FolderEntry& entry)
{
    QString text;
    switch (entry.type) {
    case EntryType::File:
        text = QStringLiteral("-");
        break;
    case EntryType::Folder:
        text = QStringLiteral("d");
        break;
    case EntryType::SymbolicLink:
        text = QStringLiteral("l");
        break;
    case EntryType::Fifo:
        text = QStringLiteral("p");
        break;
    case EntryType::Socket:
        text = QStringLiteral("s");
        break;
    case EntryType::BlockDevice:
        text = QStringLiteral("b");
        break;
    case EntryType::CharacterDevice:
        text = QStringLiteral("c");
        break;
    }
    const quint32 mode = entry.mode;
    const auto triple = [&](int shift, quint32 special, char withExecute, char without) {
        text += QLatin1Char((mode >> shift) & 4 ? 'r' : '-');
        text += QLatin1Char((mode >> shift) & 2 ? 'w' : '-');
        const bool executes = (mode >> shift) & 1;
        if (mode & special) {
            text += QLatin1Char(executes ? withExecute : without);
        } else {
            text += QLatin1Char(executes ? 'x' : '-');
        }
    };
    triple(6, S_ISUID, 's', 'S');
    triple(3, S_ISGID, 's', 'S');
    triple(0, S_ISVTX, 't', 'T');
    return text;
}

QString nameText(const FolderEntry& entry)
{
    if (entry.linkTarget.isEmpty()) {
        return entry.name;
    }
    return QStringLiteral("%1 ( -> %2)").arg(entry.name, QString::fromUtf8(entry.linkTarget));
}

// The sample a column is as wide as before the person changes it.
QString widestText(Column column)
{
    switch (column) {
    case Column::Name:
        return QString(30, QLatin1Char('x'));
    case Column::Extension:
        return QStringLiteral("xxxxx");
    case Column::Size:
        return folderSizeText(longestFullSize);
    case Column::Crc:
        return QStringLiteral("DDDDDDDD");
    case Column::Modified:
        return folderTimeText(QDateTime(QDate(2028, 12, 28), QTime(22, 58, 58)).toMSecsSinceEpoch());
    case Column::Attributes:
        return QStringLiteral("drwxrwxrwx");
    case Column::Owner:
    case Column::Group:
        return QStringLiteral("www-data-x");
    }
    return {};
}

} // namespace

const QList<Column>& allFolderColumns()
{
    static const QList<Column> columns{Column::Name,     Column::Extension,  Column::Size,  Column::Crc,
                                       Column::Modified, Column::Attributes, Column::Owner, Column::Group};
    return columns;
}

QString folderColumnCaption(Column column)
{
    switch (column) {
    case Column::Name:
        return QCoreApplication::translate("FolderColumns", "Name");
    case Column::Extension:
        return QCoreApplication::translate("FolderColumns", "Ext");
    case Column::Size:
        return QCoreApplication::translate("FolderColumns", "Size");
    case Column::Crc:
        return QCoreApplication::translate("FolderColumns", "CRC");
    case Column::Modified:
        return QCoreApplication::translate("FolderColumns", "Modified");
    case Column::Attributes:
        return QCoreApplication::translate("FolderColumns", "Attributes");
    case Column::Owner:
        return QCoreApplication::translate("FolderColumns", "Owner");
    case Column::Group:
        return QCoreApplication::translate("FolderColumns", "Group");
    }
    return {};
}

FolderColumns FolderColumns::load(const QSettings& settings)
{
    FolderColumns columns;
    if (settings.contains(QLatin1String(shownKey))) {
        const QStringList ids = settings.value(QLatin1String(shownKey)).toStringList();
        columns.shown.clear();
        for (const Column column : allFolderColumns()) {
            if (column == Column::Name || ids.contains(columnId(column))) {
                columns.shown.append(column);
            }
        }
    }
    for (const Column column : allFolderColumns()) {
        if (const int width = settings.value(widthKey(column)).toInt(); width > 0) {
            columns.widths.insert(column, width);
        }
    }
    return columns;
}

void FolderColumns::save(QSettings& settings) const
{
    QStringList ids;
    for (const Column column : shown) {
        ids.append(columnId(column));
    }
    settings.setValue(QLatin1String(shownKey), ids);
    for (auto width = widths.constBegin(); width != widths.constEnd(); ++width) {
        settings.setValue(widthKey(width.key()), width.value());
    }
}

void FolderColumns::setShown(Column column, bool on)
{
    QList<Column> next;
    for (const Column each : allFolderColumns()) {
        if (each == Column::Name || (each == column ? on : isShown(each))) {
            next.append(each);
        }
    }
    shown = next;
}

int FolderColumns::width(Column column, const QFontMetrics& metrics) const
{
    if (const auto found = widths.constFind(column); found != widths.constEnd()) {
        return scaledSize(*found);
    }
    const QString caption = folderColumnCaption(column);
    return std::max(metrics.horizontalAdvance(widestText(column)), metrics.horizontalAdvance(caption)) + scaledSize(cellPadding);
}

QList<FolderColumns::Place> FolderColumns::places(int paneWidth, const QFontMetrics& metrics) const
{
    int others = 0;
    for (const Column column : shown) {
        others += column == Column::Name ? 0 : width(column, metrics);
    }
    QList<Place> result;
    int left = 0;
    for (const Column column : shown) {
        const int own = column == Column::Name ? std::max(scaledSize(narrowestName), paneWidth - others) : width(column, metrics);
        result.append({column, left, own});
        left += own;
    }
    return result;
}

QString folderSizeText(qint64 bytes)
{
    const QLocale locale;
    if (bytes <= longestFullSize) {
        return locale.toString(bytes);
    }
    return locale.formattedDataSize(bytes, 2, QLocale::DataSizeTraditionalFormat);
}

QString folderTimeText(qint64 millisecondsSinceEpoch)
{
    const QLocale locale;
    QString format = locale.dateFormat(QLocale::ShortFormat);
    if (!format.contains(QLatin1String("yyyy"))) {
        format.replace(QLatin1String("yy"), QLatin1String("yyyy"));
    }
    const QDateTime time = QDateTime::fromMSecsSinceEpoch(millisecondsSinceEpoch);
    const bool usesHalfDays = locale.timeFormat(QLocale::ShortFormat).contains(QLatin1Char('a'), Qt::CaseInsensitive);
    return locale.toString(time, format + QLatin1Char(' ')
                                     + (usesHalfDays ? QStringLiteral("h:mm:ss AP") : QStringLiteral("HH:mm:ss")));
}

QString shortSizeText(qint64 bytes)
{
    const QLocale locale;
    if (bytes < 1024) {
        return QCoreApplication::translate("FolderColumns", "%n bytes", nullptr, static_cast<int>(bytes));
    }
    // Three digits that mean something, as 95.8 GB and 238 KB.
    double value = static_cast<double>(bytes) / 1024;
    while (value >= 1024) {
        value /= 1024;
    }
    const int decimals = value < 10 ? 2 : (value < 100 ? 1 : 0);
    return locale.formattedDataSize(bytes, decimals, QLocale::DataSizeTraditionalFormat);
}

QString folderCellText(const FolderNode& node, Side side, Column column)
{
    const FolderEntry* entry = node.entry(side);
    if (entry == nullptr) {
        return {};
    }
    switch (column) {
    case Column::Name:
        return nameText(*entry);
    case Column::Extension: {
        const qsizetype period = entry->name.lastIndexOf(QLatin1Char('.'));
        return node.isFolder || period <= 0 ? QString() : entry->name.mid(period + 1);
    }
    case Column::Size:
        if (!node.isFolder) {
            return folderSizeText(entry->size);
        }
        return node.scanState == ScanState::Scanned && node.summary->sizeIsKnown(side)
                 ? folderSizeText(node.summary->bytes[index(side)])
                 : QString();
    case Column::Crc:
        return entry->crc ? QStringLiteral("%1").arg(*entry->crc, 8, 16, QLatin1Char('0')).toUpper() : QString();
    case Column::Modified:
        return folderTimeText(entry->modified);
    case Column::Attributes:
        return modeText(*entry);
    case Column::Owner:
        return entry->owner;
    case Column::Group:
        return entry->group;
    }
    return {};
}

} // namespace chrono_compare
