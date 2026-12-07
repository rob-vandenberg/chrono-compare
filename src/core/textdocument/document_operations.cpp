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

#include "textdocument/document_operations.h"

#include "textdocument/line_columns.h"
#include "textdocument/text_document.h"

#include <functional>

// --- Version ------------------------------------------------------------
// document_operations.cpp 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

namespace chrono_compare {

namespace {

void rewriteEach(TextDocument& document, int first, int last, const std::function<void(TextLine&)>& change)
{
    first = std::max(first, 0);
    last = std::min(last, document.lineCount() - 1);
    TextLines lines;
    for (int line = first; line <= last; ++line) {
        lines.push_back({document.line(line), document.ending(line)});
        change(lines.back());
    }
    document.rewriteLines(first, std::move(lines));
}

} // namespace

QString IndentSettings::unit() const
{
    return insertSpaces ? QString(tabStop, QLatin1Char(' ')) : QStringLiteral("\t");
}

QString IndentSettings::filling(int from, int to) const
{
    QString text;
    if (!insertSpaces) {
        for (int next = from - from % tabStop + tabStop; next <= to; next += tabStop) {
            text += QLatin1Char('\t');
            from = next;
        }
    }
    return text + QString(std::max(0, to - from), QLatin1Char(' '));
}

void increaseIndent(TextDocument& document, int firstLine, int lastLine, const IndentSettings& settings)
{
    rewriteEach(document, firstLine, lastLine, [&](TextLine& line) {
        if (!line.text.isEmpty()) {
            line.text.prepend(settings.unit());
        }
    });
}

void decreaseIndent(TextDocument& document, int firstLine, int lastLine, const IndentSettings& settings)
{
    rewriteEach(document, firstLine, lastLine, [&](TextLine& line) {
        const int end = indentationEnd(line.text);
        const int display = displayColumn(line.text, end, settings.tabStop);
        if (display == 0) {
            return;
        }
        const int wanted = std::max(0, display - settings.tabStop);
        int keep = 0;
        while (keep < end && displayColumn(line.text, keep + 1, settings.tabStop) <= wanted) {
            ++keep;
        }
        const int kept = displayColumn(line.text, keep, settings.tabStop);
        line.text.replace(0, end, line.text.left(keep) + QString(wanted - kept, QLatin1Char(' ')));
    });
}

void trimTrailingWhitespace(TextDocument& document)
{
    TextLines lines = document.fileLines();
    trimTrailingWhitespace(lines);
    document.rewriteLines(0, std::move(lines));
}

void convertLeadingSpacesToTabs(TextDocument& document, int tabStop)
{
    TextLines lines = document.fileLines();
    convertLeadingSpacesToTabs(lines, tabStop);
    document.rewriteLines(0, std::move(lines));
}

void convertTabsToSpaces(TextDocument& document, int tabStop)
{
    rewriteEach(document, 0, document.lineCount() - 1, [tabStop](TextLine& line) {
        if (!line.text.contains(QLatin1Char('\t'))) {
            return;
        }
        QString text;
        for (const QChar character : std::as_const(line.text)) {
            if (character == QLatin1Char('\t')) {
                text += QString(tabStop - text.size() % tabStop, QLatin1Char(' '));
            } else {
                text += character;
            }
        }
        line.text = text;
    });
}

void convertLineEndings(TextDocument& document, LineEnding ending)
{
    TextLines lines = document.fileLines();
    convertLineEndings(lines, ending);
    document.rewriteLines(0, std::move(lines));
    document.setNewLineEnding(ending);
}

int previousIndentation(const TextDocument& document, int line, int tabStop)
{
    const auto indentation = [&](int which) {
        return displayColumn(document.line(which), indentationEnd(document.line(which)), tabStop);
    };
    const int current = indentation(line);
    for (int above = line - 1; above >= 0; --above) {
        if (indentationEnd(document.line(above)) < document.lineLength(above) && indentation(above) < current) {
            return indentation(above);
        }
    }
    return 0;
}

} // namespace chrono_compare
