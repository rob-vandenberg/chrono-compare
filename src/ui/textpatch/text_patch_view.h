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

#pragma once

#include "compare/difference_sections.h"
#include "files/file_error.h"
#include "frame/session_view.h"
#include "patch/patch_parser.h"
#include "text/comparison_decorator.h"
#include "text/grammar_syntax_source.h"
#include "text/text_finder.h"
#include "text/text_pane.h"
#include "text/text_view_options.h"
#include "textcompare/text_compare_rules.h"
#include "textcompare/text_view_state.h"
#include "textdocument/aligned_rows.h"
#include "textdocument/line_bookmarks.h"

#include <QElapsedTimer>
#include <QTimer>

class QLabel;
class QSplitter;

// --- Version ------------------------------------------------------------
// text_patch_view.h 0.0.16

// --- Version history ----------------------------------------------------
// v0.0.16: Initial release

namespace chrono_compare {

class DetailsGrid;
class FindPanel;
class LineDetailsView;
class MessageStrip;
class PaneOverlay;
class TextPaneLink;
class ThumbnailWidget;

// The lines of one side of a patch, numbered as in the file they are of.
class PatchSideModel : public AlignedSideModel
{
    Q_OBJECT

public:
    using AlignedSideModel::AlignedSideModel;

    void setNumbers(const QList<int>& numbers) { m_numbers = numbers; }
    int shownNumber(int line) const override { return m_numbers.value(line, line + 1); }
    int largestNumber(int lineCount) const override { return m_numbers.isEmpty() ? lineCount : m_numbers.last(); }

private:
    QList<int> m_numbers;
};

// The Text Patch view: shows a patch file as the comparison it was made of.
class TextPatchView : public SessionView
{
    Q_OBJECT

public:
    explicit TextPatchView(FrameServices& services, QWidget* parent = nullptr);
    ~TextPatchView() override;

    SessionRecord sessionRecord() const override;
    void openRecord(const SessionRecord& record) override;
    QString title() const override;
    QList<StatusText> statusTexts() const override;

    std::optional<CommandState> commandState(const QString& id) const override;
    bool runCommand(const QString& id, bool checked) override;
    void fillCommandMenu(const QString& id, QMenu& menu) override;

    TextPane& pane(int side) const { return *m_sides[size_t(side)].pane; }
    const QList<PatchFile>& files() const { return m_files; }
    int currentFile() const { return m_current; }
    bool isShown() const { return m_comparison != nullptr; }

protected:
    void changeEvent(QEvent* event) override;
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    struct Side
    {
        TextDocument* document = nullptr;
        LineBookmarks* bookmarks = nullptr;
        PatchSideModel* model = nullptr;
        ComparisonDecorator* decorator = nullptr;
        GrammarSyntaxSource* syntax = nullptr;
        QLabel* name = nullptr;
        TextPane* pane = nullptr;
    };
    struct LoadedPatch
    {
        FileError error{};
        QList<PatchFile> files{};
    };

    void buildSide(int side);
    void buildLayout();
    void applyOptions();
    void applyColors();
    void applyState();
    void announce();
    void load();
    void openPath(const QString& path);
    void showFile(int index);
    void showComparison(const PatchSides& sides, const TextCompareRules& rules, const AnalyzedText& left,
                        const AnalyzedText& right, std::shared_ptr<const TextComparison> comparison);
    void updateDetails();
    int currentSource() const;
    void goToSource(int source, int column);
    void goToSection(bool forward);
    void goToDifference(bool forward);
    void noMore(bool forward);
    bool runSearchCommand(const QString& id);
    bool runViewCommand(const QString& id, bool checked);

    std::array<Side, 2> m_sides;
    AlignedRows* m_rows;
    TextPaneLink* m_link;
    TextFinder* m_finder;
    ThumbnailWidget* m_thumbnail;
    QSplitter* m_splitter;
    LineDetailsView* m_textDetails;
    DetailsGrid* m_hexDetails;
    DetailsGrid* m_alignmentDetails;
    FindPanel* m_findPanel;
    MessageStrip* m_message;
    PaneOverlay* m_overlay;

    QString m_path;
    QList<PatchFile> m_files;
    int m_current = -1;
    int m_jobs = 0;
    std::shared_ptr<const TextComparison> m_comparison;
    QList<DifferenceSection> m_sections;
    std::optional<DifferencePosition> m_visited;
    TextEditingOptions m_editingOptions;
    NextDifferenceOptions m_nextOptions;
    TextViewState m_state;
    int m_activeSide = 0;
    QElapsedTimer m_loadTime;
    double m_loadSeconds = -1;
    QTimer m_announceTimer;
};

} // namespace chrono_compare
