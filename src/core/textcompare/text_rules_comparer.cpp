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

#include "textcompare/text_rules_comparer.h"

#include "compare/text_merge.h"
#include "folders/folder_source.h"
#include "formats/external_conversion.h"
#include "textcompare/text_compare_rules.h"
#include "textcompare/text_side_file.h"

#include <QFile>
#include <QTemporaryDir>

#include <new>

// --- Version ------------------------------------------------------------
// text_rules_comparer.cpp 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Each text of a merge by its own format
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

using folders::ContentFile;
using folders::ContentOutcome;
using folders::ContentResult;
using folders::JobToken;

constexpr qint64 blockSize = 256 * 1024;

// A file of a folder, read; or why it is not.
struct ReadFile
{
    std::optional<TextFile> text;
    FileFormat format;
    ContentResult result = ContentResult::Error;
    QString error;
};

ComparedLineEnding comparedEnding(LineEnding ending)
{
    switch (ending) {
    case LineEnding::LineFeed:
        return ComparedLineEnding::Lf;
    case LineEnding::CarriageReturnLineFeed:
        return ComparedLineEnding::CrLf;
    case LineEnding::CarriageReturn:
        return ComparedLineEnding::Cr;
    default:
        return ComparedLineEnding::None;
    }
}

ComparedText comparedText(const TextLines& lines)
{
    ComparedText text;
    text.lines.reserve(qsizetype(lines.size()));
    text.endings.reserve(qsizetype(lines.size()));
    for (const TextLine& line : lines) {
        text.lines.append(line.text);
        text.endings.append(comparedEnding(line.ending));
    }
    return text;
}

std::optional<QByteArray> readBytes(const ContentFile& file, const JobToken& token, ReadFile& read)
{
    const std::unique_ptr<QIODevice> device = file.source->open(file.path, &read.error);
    if (!device) {
        return std::nullopt;
    }
    QByteArray bytes;
    for (;;) {
        if (!token.mayContinue()) {
            read.result = ContentResult::Cancelled;
            return std::nullopt;
        }
        const QByteArray block = device->read(blockSize);
        if (block.isEmpty()) {
            break;
        }
        bytes += block;
    }
    if (!device->atEnd()) {
        read.error = device->errorString();
        return std::nullopt;
    }
    return bytes;
}

// The bytes as the format's conversion makes them.
std::optional<QByteArray> converted(const QByteArray& bytes, const ContentFile& file, const FileFormat& format,
                                    const JobToken& token, ReadFile& read)
{
    const QTemporaryDir folder;
    QFile source(folder.filePath(file.entry.name.isEmpty() ? QStringLiteral("file") : file.entry.name));
    if (!folder.isValid() || !source.open(QIODevice::WriteOnly) || source.write(bytes) != bytes.size()
        || !source.flush()) {
        read.error = folder.isValid() ? source.errorString() : folder.errorString();
        return std::nullopt;
    }
    source.close();
    const FileResult<ConvertedFile> made
        = runConversion({.commandLine = format.conversion.loading, .sourceFile = source.fileName(), .originalFile = QString()});
    if (!token.mayContinue()) {
        read.result = ContentResult::Cancelled;
        return std::nullopt;
    }
    if (!made.ok()) {
        read.error = made.error.reason;
        return std::nullopt;
    }
    QFile result(made.value->path);
    if (!result.open(QIODevice::ReadOnly)) {
        read.error = result.errorString();
        return std::nullopt;
    }
    return result.readAll();
}

class TextRulesComparer : public folders::RulesComparer
{
public:
    TextRulesComparer(FileFormatFinderSource formats, const TextSessionSettings& settings)
        : m_formats(std::move(formats))
        , m_settings(settings)
    {
    }

    ContentOutcome compare(const ContentFile& first, const ContentFile& second, const JobToken& token) const override
    {
        try {
            return compareTexts(first, second, token);
        } catch (const std::bad_alloc&) {
            return {ContentResult::Error, makeFileError(FileErrorKind::TooLarge, {}).reason, {}, {}};
        }
    }

    std::optional<bool> canMerge(const ContentFile& left, const ContentFile& center, const ContentFile& right,
                                 const JobToken& token) const override
    {
        try {
            return mergesWithoutConflict(left, center, right, token);
        } catch (const std::bad_alloc&) {
            return std::nullopt;
        }
    }

private:
    ReadFile read(const ContentFile& file, const FileFormatFinder& finder, const JobToken& token) const
    {
        ReadFile read;
        const std::optional<FileFormat> format = finder.find(QString::fromUtf8(file.path));
        if (!format || format->kind != FileFormatKind::Text) {
            read.result = ContentResult::NotCompared;
            return read;
        }
        read.format = *format;
        std::optional<QByteArray> bytes = readBytes(file, token, read);
        if (bytes && needsConversion(*format)) {
            bytes = converted(*bytes, file, *format, token, read);
        }
        if (!bytes) {
            return read;
        }
        FileResult<TextFile> text = decodeText(*bytes, textReadOptions(*format, {}));
        if (!text.ok()) {
            read.error = text.error.reason;
        } else if (text.value->looksBinary && format->isFallback) {
            // No format knows the file, and it is not a text.
            read.result = ContentResult::NotCompared;
        } else {
            read.text = std::move(text.value);
        }
        return read;
    }

    static CompareControl controlOf(const JobToken& token)
    {
        CompareControl control;
        control.isCancelled = [&token] { return !token.mayContinue(); };
        return control;
    }

    ContentOutcome compareTexts(const ContentFile& first, const ContentFile& second, const JobToken& token) const
    {
        const std::shared_ptr<const FileFormatFinder> finder = m_formats();
        const ReadFile left = read(first, *finder, token);
        const ReadFile right = left.text ? read(second, *finder, token) : ReadFile{};
        if (!left.text || !right.text) {
            const ReadFile& failed = left.text ? right : left;
            return {failed.result, failed.error, {}, {}};
        }
        const TextCompareRules rules(m_settings, left.format, right.format);
        const CompareControl control = controlOf(token);
        const auto one = rules.analyze(comparedText(left.text->lines), CompareSide::Left, control);
        const auto other = rules.analyze(comparedText(right.text->lines), CompareSide::Right, control);
        const auto comparison = one && other
            ? TextComparison::compare(one->text, other->text, rules.settings(), control)
            : std::nullopt;
        if (!comparison) {
            return {ContentResult::Cancelled, {}, {}, {}};
        }
        ContentResult result = ContentResult::RulesSame;
        for (const ComparisonRow& row : comparison->rows()) {
            if (row.kind == DifferenceKind::Important) {
                result = ContentResult::Important;
                break;
            }
            if (row.kind == DifferenceKind::Unimportant) {
                result = ContentResult::Unimportant;
            }
        }
        return {result, {}, {}, {}};
    }

    std::optional<bool> mergesWithoutConflict(const ContentFile& leftFile, const ContentFile& centerFile,
                                              const ContentFile& rightFile, const JobToken& token) const
    {
        const std::shared_ptr<const FileFormatFinder> finder = m_formats();
        const ReadFile left = read(leftFile, *finder, token);
        const ReadFile center = left.text ? read(centerFile, *finder, token) : ReadFile{};
        const ReadFile right = center.text ? read(rightFile, *finder, token) : ReadFile{};
        if (!left.text || !center.text || !right.text) {
            return std::nullopt;
        }
        const TextCompareRules rules(m_settings, {center.format, left.format, right.format});
        const CompareControl control = controlOf(token);
        const auto one = rules.analyze(comparedText(left.text->lines), 1, control);
        const auto base = rules.analyze(comparedText(center.text->lines), 0, control);
        const auto other = rules.analyze(comparedText(right.text->lines), 2, control);
        if (!one || !base || !other) {
            return std::nullopt;
        }
        MergeSettings settings;
        settings.alignment = rules.settings().alignment;
        settings.importance = rules.settings().importance;
        const auto merge = TextMerge::merge({one->text, base->text, other->text}, settings, control);
        return merge ? std::optional(!merge->hasConflicts()) : std::nullopt;
    }

    FileFormatFinderSource m_formats;
    TextSessionSettings m_settings;
};

} // namespace

std::shared_ptr<const folders::RulesComparer> makeTextRulesComparer(FileFormatFinderSource formats,
                                                                    const TextSessionSettings& settings)
{
    return std::make_shared<TextRulesComparer>(std::move(formats), settings);
}

} // namespace chrono_compare
