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

#include "foldermerge/text_file_merge.h"

#include "compare/text_merge.h"
#include "formats/external_conversion.h"
#include "textcompare/text_compare_rules.h"
#include "textcompare/text_side_file.h"

#include <QCoreApplication>
#include <QFile>

#include <array>
#include <new>

// --- Version ------------------------------------------------------------
// text_file_merge.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare::foldermerge {

namespace {

class MergeText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::foldermerge::MergeText)

public:
    static QString notText() { return tr("It is not a text that can be merged automatically."); }
    static QString otherEncodings() { return tr("The versions have different encodings."); }
    static QString conflict() { return tr("The changes are in conflict."); }
};

FileError refused(const QString& path, const QString& reason)
{
    return {FileErrorKind::Other, path, reason};
}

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
    for (const TextLine& line : lines) {
        text.lines.append(line.text);
        text.endings.append(comparedEnding(line.ending));
    }
    return text;
}

FileError mergeLoaded(const TextFileMerge& merge, const FileFormatFinder& formats,
                      const std::function<bool()>& isCancelled)
{
    const std::array<QString, 3> paths{merge.left, merge.center, merge.right};
    std::array<TextFile, 3> files;
    std::array<FileFormat, 3> used;
    for (std::size_t i = 0; i < paths.size(); ++i) {
        const std::optional<FileFormat> format = formats.find(paths[i]);
        if (!format || format->kind != FileFormatKind::Text || needsConversion(*format)) {
            return refused(paths[i], MergeText::notText());
        }
        used[i] = *format;
        FileResult<TextFile> read = readTextFile(paths[i], textReadOptions(*format, {}));
        if (!read.ok()) {
            return read.error;
        }
        files[i] = std::move(*read.value);
        if (files[i].looksBinary) {
            return refused(paths[i], MergeText::notText());
        }
        if (files[i].encoding != files[0].encoding || files[i].textAfterEnd != files[0].textAfterEnd) {
            return refused(paths[i], MergeText::otherEncodings());
        }
    }
    const TextCompareRules rules({}, used[1], used[0]);
    CompareControl control;
    control.isCancelled = isCancelled;
    const auto left = rules.analyze(comparedText(files[0].lines), CompareSide::Right, control);
    const auto center = rules.analyze(comparedText(files[1].lines), CompareSide::Left, control);
    const auto right = rules.analyze(comparedText(files[2].lines), CompareSide::Right, control);
    chrono_compare::MergeSettings settings;
    settings.alignment = rules.settings().alignment;
    settings.importance = rules.settings().importance;
    const auto merged = left && center && right
        ? TextMerge::merge({left->text, center->text, right->text}, settings, control)
        : std::nullopt;
    if (!merged) {
        return makeFileError(FileErrorKind::Cancelled, merge.left);
    }
    if (merged->hasConflicts()) {
        return refused(merge.left, MergeText::conflict());
    }
    TextLines lines;
    const LineEnding usual = dominantLineEnding(files[1].lines);
    for (const MergeOutputLine& line : merged->output()) {
        // The line as its file has it, with its own ending.
        const TextLines& source = files[line.source == MergeSource::Left     ? 0
                                        : line.source == MergeSource::Right ? 2
                                                                            : 1].lines;
        if (!lines.empty() && lines.back().ending == LineEnding::None) {
            lines.back().ending = usual; // it was the last of its file, and is not any more
        }
        lines.push_back(source.at(static_cast<std::size_t>(line.sourceLine)));
    }
    TextSaveOptions options;
    options.encoding = files[0].encoding;
    options.encodingWhenRead = files[0].encoding.name;
    options.textAfterEnd = files[0].textAfterEnd;
    const TextSaveResult saved = saveTextFile(merge.result, lines, options);
    if (!saved.ok()) {
        return saved.error;
    }
    QFile::setPermissions(merge.result, QFile::permissions(merge.left));
    return {};
}

} // namespace

FileError mergeTextFiles(const TextFileMerge& merge, const FileFormatFinder& formats,
                         const std::function<bool()>& isCancelled)
{
    try {
        return mergeLoaded(merge, formats, isCancelled);
    } catch (const std::bad_alloc&) {
        return makeFileError(FileErrorKind::TooLarge, merge.left);
    }
}

} // namespace chrono_compare::foldermerge
