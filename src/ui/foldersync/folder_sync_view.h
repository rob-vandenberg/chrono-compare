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
#include "foldersync/sync_plan.h"

// --- Version ------------------------------------------------------------
// folder_sync_view.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare {

class SyncPanel;

// A Folder Sync session: a comparison of two folders, with what a synchronization would do to each line.
class FolderSyncView : public FolderCompareView
{
    Q_OBJECT

public:
    FolderSyncView(FrameServices& services, QWidget* parent = nullptr);

    SessionRecord sessionRecord() const override;
    void openRecord(const SessionRecord& record) override;
    void applyRecord(const SessionRecord& record) override;
    QString title() const override;

    // What is going to happen, as the lines are now.
    const foldersync::SyncPlan& plan() const;
    const foldersync::SyncSettings& syncSettings() const { return m_sync; }
    SyncPanel& panel() const { return *m_panel; }

    // The person chooses what happens to the selected lines.
    void choose(foldersync::SyncAction action);
    // Everything is read and compared, and nothing is in the way.
    bool canSync() const;
    void syncNow();

protected:
    folders::FolderSettings comparisonSettings() const override;
    bool hasFileOperations() const override { return false; }
    void pathsEntered() override;
    int otherFiltersTab() const override;
    void onSummarized() override;
    void showInfo() override;
    void showLegend() override;
    void onOperationFinished(const QSet<QString>& changedFolders) override;

private:
    struct Choice
    {
        foldersync::SyncAction action = foldersync::SyncAction::LeaveAlone;
        folders::ItemStatus status = folders::ItemStatus::Unknown; // it only holds as long as the line is like this
    };

    void registerSyncCommands();
    void addChoice(const QString& id, foldersync::SyncAction action);
    void invalidatePlan();
    void showPlan();
    void showSyncSettings();
    void updatePending();
    void acceptEdits();
    void cancelEdits();
    void forgetHiddenChoices();
    void goToConflict(bool forward);
    std::size_t layer() const;
    folders::ItemStatus statusOf(const folders::FolderNode& node) const { return node.status[layer()]; }
    foldersync::SyncAction effectiveAction(const folders::FolderNode& node) const;
    void chooseFor(const folders::FolderNode& node, foldersync::SyncAction action);
    void drawActions(QPainter& painter, const QRect& area, const FolderRow& row) const;

    foldersync::SyncSettings m_sync;
    QHash<FolderRowKey, Choice> m_choices;
    BaseFolders m_choicesFor;
    mutable std::unique_ptr<foldersync::SyncPlan> m_plan; // null: to be made
    SyncPanel* m_panel;
    QTimer m_planTimer;
    bool m_isPending = false;
    // Of the selected lines.
    QSet<foldersync::SyncAction> m_possible;
    QSet<foldersync::SyncAction> m_chosen;
};

} // namespace chrono_compare
