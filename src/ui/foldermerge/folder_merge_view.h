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

#include "folders/folder_compare_view.h"
#include "foldermerge/merge_plan.h"

// --- Version ------------------------------------------------------------
// folder_merge_view.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Archives are merged as files
// v0.0.15: Initial release

namespace chrono_compare {

class MergeTargetBar;

// A Folder Merge session: two versions of a folder, with or without their common ancestor, and an output folder.
class FolderMergeView : public FolderCompareView
{
    Q_OBJECT

public:
    FolderMergeView(FrameServices& services, QWidget* parent = nullptr);

    SessionRecord sessionRecord() const override;
    void openRecord(const SessionRecord& record) override;
    void applyRecord(const SessionRecord& record) override;
    QString title() const override;
    folders::FolderSettings comparisonSettings() const override;
    QList<StatusText> statusTexts() const override;
    void fillCommandMenu(const QString& id, QMenu& menu) override;

    const foldermerge::MergeSettings& mergeSettings() const { return m_merge; }
    // Where the result goes; empty: nowhere yet.
    QString outputFolder() const;
    foldermerge::MergeTarget target() const;
    void setTarget(foldermerge::MergeTarget target, const QString& output);

    // The selected items, after a question.
    void mergeSelection();
    void copySelectionToOutput();

protected:
    bool hasFileOperations() const override { return false; }
    void pathsEntered() override;
    void openNode(const folders::FolderNode& node) override;
    bool isDifference(const folders::FolderNode& node) const override;
    void fillFolderRecord(SessionRecord& record, const QString& left, const QString& right) const override;
    void onBaseFoldersShown() override;
    void setDroppedFolder(BaseFolders& folders, folders::Side side, const QString& folder) const override;
    void showInfo() override;
    void showLegend() override;

private:
    void registerMergeCommands();
    void registerFolderCommands();
    void registerFilterCommands();
    void showMergeFilter(folders::MergeDisplayFilter filter);
    bool isShowingMerge(folders::MergeDisplayFilter filter) const;
    void showPanes();
    QString* folderOf(BaseFolders& folders, folders::Side side) const;
    void browseFor(QString BaseFolders::*folder);
    void browseUsingProfileFor(QString BaseFolders::*folder);
    void takeBrowsed(QString BaseFolders::*folder, const QString& chosen);
    void goUpIn(const QList<QString BaseFolders::*>& which);
    void openMergeSession(const BaseFolders& folders, SessionOrigin origin);
    void compareToOutput(const QString& folder);
    void setSelectionAsBases();
    bool canChangeOutput() const;
    // The selected folders are read whole; false, and told, when not.
    bool readSelection(QHash<FolderRowKey, const folders::FolderNode*>& nodes, QHash<FolderRowKey, SideMark>& sides);
    foldermerge::MergePlan newPlan() const;
    // Asks, when it must be asked; false: no.
    bool isConfirmed(const QString& title, const foldermerge::MergePlan& plan, bool ask);
    void tellWhatIsLeft(const foldermerge::MergePlan& plan);
    void carryOut(const QString& title, const foldermerge::MergePlan& plan);
    void runActions(const QString& title, const QList<operations::Action>& actions,
                    const std::shared_ptr<const void>& keptAlive);
    void drawAction(QPainter& painter, const QRect& area, const FolderRow& row) const;

    foldermerge::MergeSettings m_merge;
    MergeTargetBar* m_targetBar;
    folders::MergeDisplayFilter m_lastChanges = folders::MergeDisplayFilter::Changes;
    bool m_isMerging = false; // texts are put together
};

} // namespace chrono_compare
