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

#include "textmerge/merge_display.h"
#include "textmerge/merge_output.h"
#include "textmerge/text_merge_settings.h"

#include <QtTest>

// --- Version ------------------------------------------------------------
// test_merge_output.cpp 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

using namespace chrono_compare;

namespace {

ComparedText text(const QStringList& lines)
{
    ComparedText made;
    made.lines = lines;
    return made;
}

// An output being edited, of a merge of three texts.
struct Merging
{
    Merging(const QStringList& left, const std::optional<QStringList>& center, const QStringList& right)
    {
        MergeSources sources{text(left), std::nullopt, text(right)};
        if (center) {
            sources.center = text(*center);
        }
        MergeSettings settings;
        settings.conflictDistance = 1;
        output.setMerge(*TextMerge::merge(sources, settings));
    }
    QStringList lines() const
    {
        QStringList made;
        for (int line = 0; line < document.fileLineCount(); ++line) {
            made.append(document.line(line));
        }
        return made;
    }
    // What the merge says must be what the document says.
    void check() const
    {
        QStringList made;
        for (const MergeOutputLine& line : output.merge().output()) {
            made.append(line.text);
        }
        QCOMPARE(made, lines());
    }

    TextDocument document;
    MergeOutput output{document};
};

const QStringList center{"a", "b", "c", "d", "e", "f", "g", "h"};

} // namespace

class TestMergeOutput : public QObject
{
    Q_OBJECT

private slots:
    void changesAreTakenByThemselves()
    {
        const Merging merging({"a", "B", "c", "d", "e", "f", "g", "h"}, center,
                              {"a", "b", "c", "d", "e", "f", "g", "h", "i"});
        QCOMPARE(merging.lines(), (QStringList{"a", "B", "c", "d", "e", "f", "g", "h", "i"}));
        QVERIFY(!merging.document.isModified());
        QVERIFY(!merging.output.isTouched());
        QCOMPARE(merging.output.sourceOfLine(1), MergeSource::Left);
        QCOMPARE(merging.output.sourceOfLine(8), MergeSource::Right);
    }

    void withoutACenterLinesOfOneSideAreTaken()
    {
        Merging merging({"alpha", "beta left", "gamma"}, std::nullopt, {"alpha", "beta right", "gamma", "extra"});
        QCOMPARE(merging.lines(), (QStringList{"alpha", "beta left", "gamma", "extra"}));
        QCOMPARE(merging.output.merge().statistics().conflictSections, 1);
        merging.output.take(1, 1, MergeTake::LeftThenRight);
        QCOMPARE(merging.lines(), (QStringList{"alpha", "beta left", "beta right", "gamma", "extra"}));
        QVERIFY(!merging.output.merge().hasConflicts());
        merging.check();
    }

    void takesAreUndoneWithTheirConflicts()
    {
        Merging merging({"a", "L", "c"}, QStringList{"a", "b", "c"}, {"a", "R", "c"});
        QVERIFY(merging.output.merge().hasConflicts());
        merging.output.take(1, 1, MergeTake::Right);
        QCOMPARE(merging.lines(), (QStringList{"a", "R", "c"}));
        merging.output.take(1, 1, MergeTake::RightThenLeft);
        QCOMPARE(merging.lines(), (QStringList{"a", "R", "L", "c"}));
        merging.document.undo();
        merging.check();
        QVERIFY(!merging.output.merge().hasConflicts());
        merging.document.undo();
        merging.check();
        QCOMPARE(merging.lines(), (QStringList{"a", "b", "c"}));
        QVERIFY(merging.output.merge().hasConflicts());
        merging.document.redo();
        merging.check();
        QVERIFY(!merging.output.merge().hasConflicts());
    }

    void typedTextBelongsToItsRows()
    {
        Merging merging({"a", "L", "c", "d"}, QStringList{"a", "b", "c", "d"}, {"a", "R", "c", "d"});
        merging.document.replace({{1, 0}, {1, 1}}, QStringLiteral("one\ntwo"));
        merging.check();
        QCOMPARE(merging.output.sourceOfLine(1), MergeSource::Edited);
        QCOMPARE(merging.output.sourceOfLine(3), MergeSource::Center);
        // A line taken out, one joined with the next, and lines put in at the end.
        merging.document.replace({{0, 0}, {1, 0}}, QString());
        merging.check();
        merging.document.replace({{1, 3}, {2, 0}}, QString());
        merging.check();
        merging.document.replace({merging.document.end(), merging.document.end()}, QStringLiteral("x\ny\n"));
        merging.check();
        // Taking replaces what was typed there.
        merging.output.take(1, 1, MergeTake::Left);
        merging.check();
        while (merging.document.canUndo()) {
            merging.document.undo();
            merging.check();
        }
        QCOMPARE(merging.lines(), (QStringList{"a", "b", "c", "d"}));
    }

    void everythingDeletedAndTypedAgain()
    {
        Merging merging({"a", "b"}, QStringList{"a", "b"}, {"a", "b"});
        merging.document.replace({{0, 0}, merging.document.end()}, QString());
        merging.check();
        merging.document.replace({{0, 0}, {0, 0}}, QStringLiteral("new\n"));
        merging.check();
        Merging nothing({}, QStringList{}, {});
        nothing.document.replace({{0, 0}, {0, 0}}, QStringLiteral("typed\n"));
        QCOMPARE(nothing.lines(), QStringList{"typed"});
    }

    void filtersShowTheirRows()
    {
        const Merging merging({"a", "B", "c", "d", "L", "f", "g", "h"}, center,
                              {"a", "b", "c", "d", "R", "f", "g", "H"});
        const TextDocument empty;
        const std::array<const TextDocument*, mergeSideCount> documents{&empty, &empty, &empty, &merging.document};
        const auto shown = [&](MergeRowFilter::Show show) {
            MergeRowFilter filter;
            filter.show = show;
            filter.showFilteredLineCounts = false;
            QList<int> rows;
            for (const AlignedRow& row : mergeDisplayRows(merging.output, filter, documents)) {
                if (row.source >= 0) {
                    rows.append(row.source);
                }
            }
            return rows;
        };
        using Show = MergeRowFilter::Show;
        QCOMPARE(shown(Show::All).size(), 8);
        QCOMPARE(shown(Show::Changes), (QList<int>{1, 4, 7}));
        QCOMPARE(shown(Show::Conflicts), QList<int>{4});
        QCOMPARE(shown(Show::LeftChanges), (QList<int>{1, 4}));
        QCOMPARE(shown(Show::RightChanges), (QList<int>{4, 7}));
        QCOMPARE(shown(Show::Mergeable), (QList<int>{1, 7}));
        QCOMPARE(shown(Show::Unchanged).size(), 5);
        QVERIFY(shown(Show::None).isEmpty());
    }

    void settingsSurvive()
    {
        TextMergeSettings settings;
        settings.centerEncoding = QStringLiteral("UTF-16LE");
        settings.conflictDistance = 4;
        settings.text.trailingWhitespace = true;
        QVariantMap map;
        settings.store(map);
        const TextMergeSettings again = TextMergeSettings::fromMap(map);
        QCOMPARE(again.encoding(1), settings.centerEncoding);
        QCOMPARE(again.conflictDistance, 4);
        QVERIFY(again.text.trailingWhitespace);
    }
};

QTEST_GUILESS_MAIN(TestMergeOutput)
#include "test_merge_output.moc"
