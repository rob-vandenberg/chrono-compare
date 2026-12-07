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

#include "folders/file_operation_requests.h"
#include "folders/find_filename_dialog.h"
#include "folders/folder_base_history.h"
#include "folders/folder_display.h"
#include "folders/folder_settings_tabs.h"
#include "frame/frame_services.h"
#include "frame/difference_files.h"
#include "frame/session_view.h"

#include <QElapsedTimer>
#include <QHash>
#include <QTimer>

#include <functional>

// --- Version ------------------------------------------------------------
// folder_compare_view.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Archives opened as folders
// v0.0.15: Rules-based comparison; the files with differences one after the other
// v0.0.13: The summary counts only
// v0.0.10: Initial release

class QComboBox;
class QLabel;

namespace chrono_compare {

class FolderLogPanel;

// A Folder Compare session.
class FolderCompareView : public SessionView, public DifferenceFiles
{
    Q_OBJECT

public:
    FolderCompareView(FrameServices& services, QWidget* parent = nullptr);
    ~FolderCompareView() override;

    SessionRecord sessionRecord() const override;
    void openRecord(const SessionRecord& record) override;
    void applyRecord(const SessionRecord& record) override;
    QList<StatusText> statusTexts() const override;
    CloseAnswer queryClose() override;
    bool hasDifferenceFiles(const SessionView& child, bool forward, bool onlyThisFolder) const override;
    void openDifferenceFiles(SessionView& child, bool forward, bool onlyThisFolder) override;
    SessionRecord childRecord(const SessionRecord& child) const override;

    std::optional<CommandState> commandState(const QString& id) const override;
    bool runCommand(const QString& id, bool checked) override;
    void fillCommandMenu(const QString& id, QMenu& menu) override;
    QWidget* createToolbarWidget(const QString& id, QWidget* parent) override;

    folders::FolderComparison& comparison() { return m_comparison; }
    FolderRowModel& model() { return m_model; }
    FolderSelection& selection() { return m_selection; }
    FolderDisplay& display() const { return *m_display; }
    FolderLogPanel& logPanel() const { return *m_log; }
    const folders::FolderSettings& settings() const { return m_settings; }
    void applySettings(const folders::FolderSettings& settings);
    BaseFolders baseFolders() const;
    void setBaseFolders(const BaseFolders& folders);

    // Takes over changed colors and fonts.
    void applyScheme();

protected:
    // For the folder sessions that are built on it.
    FolderCompareView(SessionType type, FrameServices& services, QWidget* parent);

    void changeEvent(QEvent* event) override;

    // The settings the comparison is made with.
    virtual folders::FolderSettings comparisonSettings() const { return m_settings; }
    // Whether the commands that change files at once are there.
    virtual bool hasFileOperations() const { return true; }
    virtual void pathsEntered();
    virtual void openNode(const folders::FolderNode& node);
    virtual bool isDifference(const folders::FolderNode& node) const;
    // A folder session on other folders, with the rules of this one.
    virtual void fillFolderRecord(SessionRecord& record, const QString& left, const QString& right) const;
    virtual void onBaseFoldersShown() {}
    virtual void setDroppedFolder(BaseFolders& folders, folders::Side side, const QString& folder) const;
    virtual int otherFiltersTab() const { return folderOtherFiltersTabIndex; }
    virtual void onSummarized() {}
    virtual void showInfo();
    virtual void showLegend();
    virtual void onOperationFinished(const QSet<QString>& changedFolders);

    // What the commands need to know of the selection, counted once for each change.
    struct SelectionSummary
    {
        int rows = 0;
        int folders = 0;
        int files = 0;
        int left = 0;  // selected on this side
        int right = 0;
        int center = 0;
        int sides = 0; // all of them
        qint64 leftFileBytes = 0;
        qint64 rightFileBytes = 0;
        int leftFiles = 0;
        int rightFiles = 0;
        int shownLeftFiles = 0;
        int shownRightFiles = 0;
        qint64 shownLeftBytes = 0;
        qint64 shownRightBytes = 0;
        bool allIgnored = false;
        bool anyPair = false; // a line with an item on both sides
        bool firstIsOpen = false;
    };

    struct Handler
    {
        std::function<void(bool checked)> run;
        std::function<CommandState()> state;
    };

    // Setting up (folder_compare_view.cpp)
    void connectDisplay();
    void connectComparison();
    void loadBaseFolders();
    void startComparison();
    void showSettings();
    void onRowsChanged();
    // Reads again what is in these absolute folders, as far as they are in the comparison.
    void refreshFolders(const QSet<QString>& changedFolders);
    void dropItems(folders::Side target, bool move);
    void dragSelection(folders::Side from);
    void summarize();
    void askFreeSpace();
    void updateOtherFiltersBar();
    void showMessage(const QString& text);

    // The commands (folder_compare_commands.cpp)
    void registerCommands();
    void registerSessionCommands();
    void registerActionCommands();
    void registerOperationCommands();
    void registerEditCommands();
    void registerViewCommands();
    void add(const QString& id, std::function<void()> run, std::function<bool()> enabled = {});
    void addToggle(const QString& id, std::function<void(bool)> run, std::function<bool()> checked);
    void addOperation(const QString& id, FileOperation operation);
    void addDynamicOperation(const QString& id, FileOperation toRight, FileOperation toLeft, FileOperation toSide,
                             const QString& verb, const QString& icon);
    bool operationIsAvailable(FileOperation operation) const;
    void runOperation(FileOperation operation);
    FileOperationRequest operationRequest(FileOperation operation) const;
    void answerTo(FileOperationRequest& request);
    QList<FileOperationItem> operationItems() const;
    void changeView(const std::function<void(folders::ViewSettings&)>& change);
    folders::DisplayFilter lastDifferenceFilter() const { return m_lastDifferenceFilter; }
    bool isShowing(folders::DisplayFilter filter) const;
    void showFilter(folders::DisplayFilter filter);
    void setColumnShown(folders::Column column, bool shown);

    // What they do (folder_compare_actions.cpp)
    void activate(const folders::FolderNode* node);
    bool openArchive(const folders::FolderNode& node);
    void openSelection();
    void openPair(const QString& left, const QString& right, bool areFolders);
    // Finds out on another thread which session fits the files, and goes on with it.
    void withSessionType(const QString& left, const QString& right, const std::function<void(SessionType)>& then);
    const folders::FolderNode* nextDifferenceFiles(const SessionView& child, bool forward, bool onlyThisFolder) const;
    // The rules of the file sessions opened from here, with the formats of this session.
    std::shared_ptr<const folders::RulesComparer> makeRules() const;
    void updateRules();
    void followChild(SessionView* child, const QString& left, const QString& right);
    void takeResult(const QString& left, const QString& right, FilesCompared result);
    QString pathInside(folders::Side side, const QString& path) const;
    void openSession(SessionType type, const QString& left, const QString& right, SessionOrigin origin);
    void openWithType(SessionType type);
    void openWithApplication();
    void fillOpenWith(QMenu& menu);
    void openFoldersInNewView();
    void setSelectionAsBase(bool onOtherSide);
    struct Item
    {
        const folders::FolderNode* node = nullptr;
        folders::Side side = folders::Side::Left;
    };
    QList<Item> selectedItems() const;
    // The two items a command on a pair works on; false: there is no such pair.
    bool selectedPair(Item& first, Item& second) const;
    void quickCompare();
    void compareTo();
    void comparePair(const Item& first, const Item& second);
    void alignWith();
    void align(const Item& first, const Item& second);
    QString absolutePath(const Item& item) const;
    folders::ContentFile contentFile(const Item& item) const;
    void compareContents();
    void exclude();
    void copyFilenames();
    void setIgnored(bool ignored);
    void refreshSelection();
    void fullRefresh();
    void selectStatuses(folders::ItemStatus left, folders::ItemStatus right, bool onLeft, bool onRight);
    void goToDifference(bool forward);
    void findFilename();
    void findAgain(bool forward);
    void goTo(const folders::FolderNode* node);
    void browse(folders::Side side);
    void browseUsingProfile(folders::Side side);
    void goUp(bool left, bool right);
    void goInHistory(qsizetype steps);
    void showHistoryMenu(const QPoint& position, bool back);
    void dropPaths(const QStringList& paths, folders::Side side);
    void editSettings(int firstTab);
    void showContextMenu(const QPoint& position);
    void showColumnsMenu(const QPoint& position);
    void sortBy(folders::Column column, folders::Side side);
    void applyFilterText(const QString& text);
    void fillFilterEdit();

    folders::FolderSettings m_settings;
    folders::FolderComparison m_comparison;
    std::shared_ptr<const folders::RulesComparer> m_rules;
    QHash<QString, bool> m_rulesOverrides;
    QVariantMap m_rulesSettings;
    FolderRowModel m_model;
    FolderSelection m_selection;
    FolderDisplay* m_display;
    FolderLogPanel* m_log;
    QWidget* m_filtersBar;
    QLabel* m_filtersLabel;
    QPointer<QComboBox> m_filterEdit;
    FolderBaseHistory m_history;
    QHash<QString, Handler> m_handlers;
    SelectionSummary m_summary;
    QTimer m_summaryTimer;
    QTimer m_statusTimer;
    QTimer m_refreshTimer;
    QElapsedTimer m_contentTimer;
    bool m_comparesContents = false;
    bool m_selectFirst = false;
    bool m_closesAfterOperation = false;
    FilenameSearch m_search;
    folders::DisplayFilter m_lastDifferenceFilter = folders::DisplayFilter::Differences;
    folders::PerSide<QString> m_freeSpace;
    folders::PerSide<std::shared_ptr<const folders::FolderSource>> m_sources;
    QString m_message;
    std::function<void(Item)> m_whenPicked;
    QPointer<QWidget> m_legend;
    QPointer<QWidget> m_settingsDialog;
};

} // namespace chrono_compare
