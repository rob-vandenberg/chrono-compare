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

#include "frame/session_view.h"
#include "text/text_finder.h"
#include "text/text_pane.h"
#include "text/text_view_options.h"
#include "textcompare/copy_lines.h"
#include "textcompare/text_compare_rules.h"
#include "textcompare/text_file_side.h"
#include "textcompare/text_view_state.h"
#include "textmerge/merge_decorator.h"
#include "textmerge/merge_output_panel.h"
#include "textmerge/text_merge_settings.h"

#include <QElapsedTimer>
#include <QTimer>

#include <atomic>

class QSplitter;

// --- Version ------------------------------------------------------------
// text_merge_view.h 0.0.17

// --- Version history ----------------------------------------------------
// v0.0.17: Initial release

namespace chrono_compare {

class DetailsGrid;
class DifferenceFiles;
class FindPanel;
class GrammarSyntaxSource;
class LineDetailsView;
class MessageStrip;
class SyntaxRefresher;
class TextPaneLink;
class TextSidePanel;

// The output's rows: what is typed into a gap goes to its row of the merge.
class MergeOutputModel : public AlignedSideModel
{
    Q_OBJECT

public:
    MergeOutputModel(AlignedRows& rows, MergeOutput& output, QObject* parent = nullptr);
    void prepareInsertionAt(int row) override;

private:
    AlignedRows& m_aligned;
    MergeOutput& m_output;
};

// What the View menu of a merge switches, kept for the next one.
struct MergeViewState
{
    MergeRowFilter::Show show = MergeRowFilter::Show::All;
    bool context = false;
    bool ignoreUnimportant = false;
    bool ignoreSame = false;
    bool favorLeft = false;
    bool favorRight = false;
    bool centerPane = true;

    static MergeViewState load(const QSettings& settings);
    void save(QSettings& settings) const;
};

// The Text Merge session: two or three files and the output they are merged
// into. Its paths are left, right, center and output.
class TextMergeView : public SessionView
{
    Q_OBJECT

public:
    explicit TextMergeView(FrameServices& services, QWidget* parent = nullptr);
    ~TextMergeView() override;

    SessionRecord sessionRecord() const override;
    void openRecord(const SessionRecord& record) override;
    void applyRecord(const SessionRecord& record) override;
    QString title() const override;
    QList<StatusText> statusTexts() const override;
    bool isModified() const override;

    std::optional<CommandState> commandState(const QString& id) const override;
    bool runCommand(const QString& id, bool checked) override;
    void fillCommandMenu(const QString& id, QMenu& menu) override;

    // By MergeSide.
    TextFileSide& file(int side) const { return *m_sides[size_t(side)].file; }
    TextPane& pane(int side) const;
    const MergeOutput& output() const { return *m_output; }
    bool isMerged() const { return m_output->hasMerge() && !m_running; }
    QString outputPath() const { return m_paths[MergeOutputSide]; }

protected:
    CloseAnswer queryClose() override;
    CloseAnswer saveBeforeClose() override;
    void changeEvent(QEvent* event) override;
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    struct Side
    {
        TextFileSide* file = nullptr;
        AlignedSideModel* model = nullptr;
        MergeDecorator* decorator = nullptr;
        GrammarSyntaxSource* syntax = nullptr;
        TextSidePanel* panel = nullptr; // of the inputs
    };
    struct Merged
    {
        std::shared_ptr<const TextMerge> merge;
        std::array<AnalyzedText, 3> inputs;
    };
    struct AlignFrom
    {
        int side = 0;
        int line = 0;
    };

    // Building and looks (text_merge_view.cpp)
    void buildSide(int side);
    void buildInput(int side);
    void buildOutput();
    void buildLayout();
    void applyOptions();
    void applyColors();
    void applyState();
    void storeState();
    void updateEditing();
    void announce();
    void setDetached(bool detached);
    bool isDetached() const { return m_outputPanel->isWindow(); }
    bool hasCenter() const;

    // Files (text_merge_view_files.cpp)
    QStringList recordPaths() const;
    void setPath(int side, const QString& path);
    void openPath(int side, const QString& path);
    void browse(int side);
    void load(const QList<int>& sides);
    void loadNow(const QList<int>& sides);
    void onLoaded();
    void showInputState(int side);
    void onChangedOnDisk(int side, bool deleted);
    void applySettings(const QVariantMap& map, const QStringList& paths);
    void chooseTarget(MergeOutputPanel::Target target, const QString& path);
    void setOutputPath(const QString& path);
    void showTarget();
    void saveOutput(const std::function<void(bool)>& done, bool underNewName = false);
    // Asks when the output has changes that a new merge would replace.
    void whenOutputMayGo(const std::function<void()>& then);
    void remember(const QString& path);

    // Merging and display (text_merge_view_merge.cpp)
    void startMerge();
    void stopMerge();
    void onMerged(const Merged& merged, const std::shared_ptr<const TextCompareRules>& rules);
    void applyRows();
    void updateDetails();
    void updateThumbnail();
    int sourceRowOf(int row) const;
    int currentSource() const;
    std::optional<MergeSection> currentSection() const;
    QList<RowRange> currentRanges() const;
    int conflictSections() const;
    void goToSource(int source, int column = 0);
    void goToSection(bool forward, bool conflictsOnly);
    void goToTaken(MergeSource source, bool forward);
    void goToDifference(bool forward);
    void noMore(bool forward);
    void goToFiles(bool forward);
    DifferenceFiles* differenceFiles() const;

    // Editing (text_merge_view_edit.cpp)
    int activeSide() const { return m_activeSide; }
    TextPane& editPane() const;
    void take(MergeTake take);
    void takeLine(MergeTake take);
    void takeFileAndNext(MergeTake take);
    void setConflict(bool conflict);
    bool isConflictHere() const;
    void startAlign();
    void finishAlign(int side, int line);
    void cancelAlign();
    void isolate();
    void toggleIgnored(bool ignored);
    bool isIgnoredHere() const;
    void compareToClipboard();
    void showInfo();
    void swapSides();

    // Commands (text_merge_view_commands.cpp)
    bool runSessionCommand(const QString& id);
    bool runFileCommand(const QString& id);
    bool runEditCommand(const QString& id, bool checked);
    bool runSearchCommand(const QString& id);
    bool runViewCommand(const QString& id, bool checked);
    std::optional<CommandState> sessionCommandState(const QString& id) const;
    std::optional<CommandState> editCommandState(const QString& id) const;
    std::optional<CommandState> viewCommandState(const QString& id) const;

    std::array<Side, mergeSideCount> m_sides;
    AlignedRows* m_rows;
    MergeOutput* m_output = nullptr;
    SyntaxRefresher* m_outputSyntax = nullptr;
    MergeLook m_look;
    TextPaneLink* m_link;
    TextFinder* m_finder;
    QSplitter* m_inputSplitter;
    QSplitter* m_splitter;
    LineDetailsView* m_textDetails;
    DetailsGrid* m_hexDetails;
    MergeOutputPanel* m_outputPanel = nullptr;
    FindPanel* m_findPanel = nullptr;
    MessageStrip* m_message;

    std::array<QString, mergeSideCount> m_paths;
    TextMergeSettings m_settings;
    QVariantMap m_settingsMap;
    TextEditingOptions m_editingOptions;
    NextDifferenceOptions m_nextOptions;
    TextViewState m_state;
    MergeViewState m_mergeState;
    AlignmentConstraints m_leftRight;
    AlignmentConstraints m_centerLeft;
    AlignmentConstraints m_centerRight;
    std::array<QSet<int>, 3> m_ignored;
    std::shared_ptr<const LineClassifier> m_classifier;
    int m_activeSide = MergeOutputSide;
    int m_lastInput = MergeLeft;
    bool m_waitingForFormats = false;
    QList<int> m_sidesToLoad;
    bool m_running = false;
    bool m_newFiles = false;
    bool m_outputSaved = false;
    int m_jobs = 0;
    std::shared_ptr<std::atomic_bool> m_stop;
    std::optional<AlignFrom> m_alignFrom;
    QElapsedTimer m_loadTime;
    double m_loadSeconds = -1;
    QTimer m_diskTimer;
    QTimer m_announceTimer;
};

} // namespace chrono_compare
