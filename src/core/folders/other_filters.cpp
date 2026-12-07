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

#include "other_filters.h"

#include <QStringDecoder>

#include <algorithm>
#include <optional>

// --- Version ------------------------------------------------------------
// other_filters.cpp 0.0.3

// --- Version history ----------------------------------------------------
// v0.0.3: Initial release

namespace chrono_compare::folders {

namespace {

constexpr qint64 chunkSize = 256 * 1024;
// A file without line ends is searched in pieces of this many characters.
constexpr qsizetype longestLine = 1024 * 1024;

// Whether the expression is found on a line of the file; nothing when the file cannot be read.
std::optional<bool> contains(const QRegularExpression &expression, const FolderSource &source,
                             const QByteArray &path, const JobToken &token)
{
    QString error;
    const std::unique_ptr<QIODevice> file = source.open(path, &error);
    if (!file)
        return std::nullopt;
    std::vector<char> chunk(static_cast<std::size_t>(chunkSize));
    std::optional<QStringDecoder> decoder;
    QString text;
    while (token.mayContinue()) {
        const qint64 count = file->read(chunk.data(), chunkSize);
        if (count < 0)
            return std::nullopt;
        if (count == 0)
            return expression.match(text).hasMatch();
        const QByteArrayView bytes(chunk.data(), count);
        if (!decoder)
            decoder.emplace(QStringConverter::encodingForData(bytes).value_or(QStringConverter::Utf8));
        text += QString(decoder->decode(bytes));
        qsizetype end = text.lastIndexOf(QLatin1Char('\n'));
        if (end < 0 && text.size() >= longestLine)
            end = text.size();
        if (end >= 0) {
            if (expression.match(text.first(end)).hasMatch())
                return true;
            text.remove(0, std::min(end + 1, text.size()));
        }
    }
    return std::nullopt;
}

} // namespace

OtherFilters::OtherFilters(const QList<OtherFilter> &filters, const QDateTime &now)
{
    for (const OtherFilter &filter : filters) {
        Prepared prepared{filter, 0, {}};
        const QDateTime moment = filter.daysAgo ? now.date().addDays(-filter.days).startOfDay() : filter.date;
        prepared.moment = moment.toMSecsSinceEpoch();
        if (filter.kind == OtherFilter::Kind::Containing || filter.kind == OtherFilter::Kind::NotContaining) {
            QString pattern = filter.regularExpression ? filter.text : QRegularExpression::escape(filter.text);
            if (filter.wholeWords)
                pattern = QStringLiteral("\\b(?:%1)\\b").arg(pattern);
            QRegularExpression::PatternOptions options = QRegularExpression::MultilineOption;
            options.setFlag(QRegularExpression::CaseInsensitiveOption, !filter.matchCase);
            prepared.expression = QRegularExpression(pattern, options);
            if (filter.text.isEmpty() || !prepared.expression.isValid())
                continue; // an unfinished search excludes nothing
        }
        const bool dated = filter.kind == OtherFilter::Kind::OlderThan || filter.kind == OtherFilter::Kind::NewerThan;
        if (dated && !moment.isValid())
            continue;
        filters_.push_back(std::move(prepared));
    }
    // What has to read files comes last.
    std::stable_partition(filters_.begin(), filters_.end(), [](const Prepared &prepared) {
        return prepared.expression.pattern().isEmpty();
    });
}

bool OtherFilters::excludes(const FolderEntry &file, const FolderSource &source, const QByteArray &path,
                            const JobToken &token) const
{
    if (!file.error.isEmpty())
        return false;
    for (const Prepared &prepared : filters_) {
        const OtherFilter &filter = prepared.filter;
        bool applies = false;
        switch (filter.kind) {
        case OtherFilter::Kind::OlderThan:
            applies = file.modified < prepared.moment;
            break;
        case OtherFilter::Kind::NewerThan:
            applies = file.modified > prepared.moment;
            break;
        case OtherFilter::Kind::SmallerThan:
            applies = file.size < filter.bytes;
            break;
        case OtherFilter::Kind::LargerThan:
            applies = file.size > filter.bytes;
            break;
        case OtherFilter::Kind::IsType:
            applies = file.type == filter.type;
            break;
        case OtherFilter::Kind::IsNotType:
            applies = file.type != filter.type;
            break;
        case OtherFilter::Kind::Containing:
        case OtherFilter::Kind::NotContaining:
            if (file.type == EntryType::File) {
                const std::optional<bool> found = contains(prepared.expression, source, path, token);
                applies = found && *found == (filter.kind == OtherFilter::Kind::Containing);
            }
            break;
        }
        if (applies)
            return true;
    }
    return false;
}

} // namespace chrono_compare::folders
