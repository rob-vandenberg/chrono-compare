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
#include "frame/session_view.h"
#include "text/comparison_decorator.h"
#include "text/grammar_syntax_source.h"
#include "text/text_finder.h"
#include "text/text_pane.h"
#include "text/text_view_options.h"
#include "textcompare/copy_lines.h"
#include "textcompare/text_comparison_runner.h"
#include "textcompare/text_file_side.h"
#include "textcompare/text_view_state.h"
#include "textdocument/aligned_rows.h"
#include "textdocument/comparison_rows.h"

#include <QElapsedTimer>
#include <QTimer>

class QSplitter;

// --- Version ------------------------------------------------------------
// text_compare_view.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.0.16: Settings hold only when the files may be read again
// v0.0.15: Tells its result
// v0.0.12: Initial release

namespace chrono_compare {

class DetailsGrid;
class DifferenceFiles;
class FindPanel;
class LineDetailsView;
class MessageStrip;
class TextPaneLink;
class TextSidePanel;
class ThumbnailWidget;

// The Text Compare session: two files beside each other, compared and edited.
class TextCompareView : public SessionView
{
    Q_OBJECT

public:
    explicit TextCompareView(FrameServices& services, QWidget* parent = nullptr);
    ~TextCompareView() override;

    SessionRecord sessionRecord() const override;
    void openRecord(const SessionRecord& record) override;
    void applyRecord(const SessionRecord& record) override;
    // Two texts without files.
    void openTexts(const QString& left, const QString& leftCaption, const QString& right, const QString& rightCaption);

    QString title() const override;
    QList<StatusText> statusTexts() const override;
    bool isModified() const override;

    std::optional<CommandState> commandState(const QString& id) const override;
    bool runCommand(const QString& id, bool checked) override;
    void fillCommandMenu(const QString& id, QMenu& menu) override;

    TextFileSide& side(int side) const { return *m_sides[size_t(side)].file; }
    TextPane& pane(int side) const;
    const TextComparisonRunner& runner() const { return *m_runner; }
    const TextSessionSettings& sessionSettings() const { return m_settings; }
    const TextViewState& viewState() const { return m_state; }

protected:
    CloseAnswer saveBeforeClose() override;
    void changeEvent(QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct Side
    {
        TextFileSide* file = nullptr;
        AlignedSideModel* model = nullptr;
        ComparisonDecorator* decorator = nullptr;
        GrammarSyntaxSource* syntax = nullptr;
        TextSidePanel* panel = nullptr;
    };
    // Align With waits for a click on the other side.
    struct AlignFrom
    {
        int side = 0;
        int firstLine = 0;
        int count = 1;
    };

    // Building and looks (text_compare_view.cpp)
    void buildSide(int side);
    void buildLayout();
    void applyOptions();
    void applyColors();
    void applyState();
    void storeState();
    TextPaneSettings paneSettings(int side) const;
    void updateEditing();
    void announce();
    void showMessage(const QString& text);

    // Files (text_compare_view_files.cpp)
    QStringList paths() const;
    void setPath(int side, const QString& path);
    // Asks to save what is modified first, then does it.
    void afterSaving(const QList<int>& sides, const std::function<void()>& then);
    void saveSides(QList<int> sides, const std::function<void(bool)>& done);
    void openPath(int side, const QString& path);
    void dropPaths(int side, const QStringList& paths);
    void browse(int side);
    void openClipboard(int side);
    void load(const QList<int>& sides);
    void loadNow(const QList<int>& sides);
    void onLoaded(int side);
    void showSideState(int side);
    void onChangedOnDisk(int side, bool deleted);
    void rememberPath(const QString& path);
    void reload();
    // Asks first when files with unsaved changes have to be read again; a Cancel leaves everything as it is.
    void applySettings(const QVariantMap& map, const QStringList& wantedPaths);
    void applySettings(const TextSessionSettings& settings);
    void fillFormatMenu(int side, QMenu& menu);
    void fillEncodingMenu(int side, QMenu& menu);

    // Comparing and display (text_compare_view_compare.cpp)
    void compare();
    void onCompared();
    void applyRows();
    void updateDetails();
    void updateThumbnail();
    void setFilter(ComparisonRowFilter::Show show);
    int sourceRowOf(int row) const;
    int currentSource() const;
    std::optional<DifferenceSection> currentSection() const;
    QList<RowRange> rangesOfSection(const DifferenceSection& section) const;
    QList<RowRange> rangesOfRows(int firstRow, int lastRow) const;
    // The selected lines, or the current section.
    QList<RowRange> currentRanges() const;
    void goToSource(int source, int column = 0);
    bool goToSection(bool forward);
    bool goToDifference(bool forward, bool replacements);
    void noMoreDifferences(bool forward);
    DifferenceFiles* differenceFiles() const;
    void goToFiles(bool forward);
    void reportResult();

    // Editing (text_compare_view_edit.cpp)
    int activeSide() const { return m_activeSide; }
    TextPane& activePane() const;
    bool isWritable(int side) const;
    // Does it once the comparison is of the documents as they are.
    void whenCurrent(const std::function<void()>& then);
    void copyRanges(int from, const QList<RowRange>& ranges);
    void copyCurrent(int from);
    void copyLine(int from, int row);
    void copyFileAndNext(int from);
    void startAlign();
    void finishAlign(int side, int line);
    void cancelAlign();
    void isolate();
    void addReplacement();
    void toggleIgnored(bool ignored);
    bool isCurrentIgnored() const;
    void compareToClipboard();
    void showInfo();
    void showContextMenu(const QPoint& position);

    // Commands (text_compare_view_commands.cpp)
    bool runSessionCommand(const QString& id);
    bool runFileCommand(const QString& id);
    std::function<void(bool)> savedUnderName(int index);
    bool runEditCommand(const QString& id, bool checked);
    bool runSearchCommand(const QString& id);
    bool runViewCommand(const QString& id, bool checked);
    std::optional<CommandState> editCommandState(const QString& id) const;
    std::optional<CommandState> viewCommandState(const QString& id) const;
    void openOther(SessionType type, const QStringList& paths);
    void fillCompareUsing(QMenu& menu);
    void fillOpenWith(QMenu& menu);

    std::array<Side, 2> m_sides;
    AlignedRows* m_rows;
    TextComparisonRunner* m_runner = nullptr;
    TextPaneLink* m_link;
    TextFinder* m_finder;
    ThumbnailWidget* m_thumbnail;
    QSplitter* m_splitter;
    LineDetailsView* m_textDetails;
    DetailsGrid* m_hexDetails;
    DetailsGrid* m_alignmentDetails;
    FindPanel* m_findPanel;
    MessageStrip* m_message;

    SessionRecord m_opened;        // as it was opened, without what changed since
    TextSessionSettings m_settings;
    QVariantMap m_settingsMap;     // as it is saved
    TextEditingOptions m_editingOptions;
    NextDifferenceOptions m_nextOptions;
    TextViewState m_state;
    ComparisonRowFilter m_filter;
    QList<DifferenceSection> m_sections;
    std::optional<DifferencePosition> m_visited; // the difference the caret was brought to
    int m_activeSide = 0;
    bool m_waitingForFormats = false;
    QList<int> m_sidesToLoad;
    bool m_failed = false; // the comparison was stopped
    bool m_newFiles = false;
    QElapsedTimer m_loadTime;
    double m_loadSeconds = -1;
    std::optional<AlignFrom> m_alignFrom;
    QList<std::function<void()>> m_whenCurrent;
    QTimer m_diskTimer;
    QTimer m_announceTimer;
};

} // namespace chrono_compare
