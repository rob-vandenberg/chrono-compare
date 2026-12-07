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
#include "tablecompare/table_column_widths.h"
#include "tablecompare/table_finder.h"
#include "tablecompare/table_view_options.h"
#include "text/text_view_options.h"

#include <functional>

// --- Version ------------------------------------------------------------
// table_compare_view.h 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.27: Initial release

class QSplitter;

namespace chrono_compare {

class DifferenceFiles;
class MessageStrip;
class TableDetails;
class TableFindPanel;
class TableGrid;
class TableSheetTabs;
class TableSidePanel;
class ThumbnailWidget;

// A Table Compare: two files with tables, cell by cell.
class TableCompareView : public SessionView
{
    Q_OBJECT

public:
    explicit TableCompareView(FrameServices& services, QWidget* parent = nullptr);
    ~TableCompareView() override;

    SessionRecord sessionRecord() const override;
    void openRecord(const SessionRecord& record) override;
    // Takes over edited settings without losing edits of the files.
    void applyRecord(const SessionRecord& record) override;

    QList<StatusText> statusTexts() const override;
    bool isModified() const override { return m_session.isModified(); }

    std::optional<CommandState> commandState(const QString& id) const override;
    bool runCommand(const QString& id, bool checked) override;
    void fillCommandMenu(const QString& id, QMenu& menu) override;

    TableSession& session() { return m_session; }
    TableDisplay& display() { return m_display; }
    TableCursor& cursor() { return m_cursor; }
    TableEditor& editor() { return m_editor; }
    TableFinder& finder() { return m_finder; }
    TableGrid& grid(TableSide side) const;
    TableSidePanel& panel(TableSide side) const { return side == TableSide::Left ? *m_left : *m_right; }
    TableSheetTabs& sheetTabs() const { return *m_sheetTabs; }
    QString messageText() const;

protected:
    CloseAnswer saveBeforeClose() override;
    void changeEvent(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    using Run = std::function<void(bool checked)>;
    void buildWidgets();
    void connectParts();
    void buildCommands();
    void buildSessionCommands();
    void buildFileCommands();
    void buildEditCommands();
    void buildSearchCommands();
    void buildViewCommands();
    void add(const QString& id, Run run, std::function<CommandState()> state = {});

    // Files (table_compare_view_files.cpp)
    void openPath(TableSide side, const QString& path);
    void openPaths(TableSide side, const QStringList& paths);
    void browse(TableSide side);
    void openClipboard(TableSide side);
    void reload();
    // Asks to save what is edited on these sides, and goes on once nothing would be lost.
    void askToSave(const QList<TableSide>& sides, const std::function<void()>& then);
    void save(TableSide side, bool underNewName, const std::function<void(bool)>& done);
    void saveUsingProfile(TableSide side, const QString& path);
    void saveSides(QList<TableSide> sides, const std::function<void(bool)>& done);
    void saved(TableSide side, const QString& path, const TextSaveResult& result);
    void finishSave(TableSide side, bool done);
    void askAboutChange(TableSide side, bool deleted);
    void reportResult();
    DifferenceFiles* differenceFiles() const;
    void goToFiles(bool forward);
    void copyFileAndNext(TableSide from);
    void openOther(SessionType type, const QStringList& paths);
    void rememberPaths();
    void applySettings(const TableSessionSettings& settings);
    void chooseFormat(std::optional<TableSide> side, const QString& id);
    void fillFormats(std::optional<TableSide> side, QMenu& menu);

    // Moving around (table_compare_view_commands.cpp)
    void goToRow(bool forward);
    void goToCell(bool forward);
    void goToSheet(bool forward);
    void goToEdit(bool forward);
    void noMoreDifferences();
    void focusGrid();
    void afterCopy();
    void startAlign();
    void cancelAlign();
    void alignAt(TableSide side, int row);
    void showMenu(const QPoint& position);

    void storeOptions();
    void applyOptions();
    void applyLook();
    void updateThumbnail();
    void onCompared();
    void announce();

    TableSession m_session;
    TableDisplay m_display;
    TableCursor m_cursor;
    TableEditor m_editor;
    TableFinder m_finder;
    TableColumnWidths m_widths;
    TableLook m_look;
    TableViewOptions m_options;
    NextDifferenceOptions m_nextOptions;
    int m_zoom = 0; // points more than the font of the settings

    struct CommandEntry
    {
        Run run;
        std::function<CommandState()> state;
    };
    QHash<QString, CommandEntry> m_commands;
    QVariantMap m_settingsMap;

    ThumbnailWidget* m_thumbnail;
    QSplitter* m_splitter;
    TableSidePanel* m_left;
    TableSidePanel* m_right;
    TableDetails* m_details;
    TableSheetTabs* m_sheetTabs;
    TableFindPanel* m_findPanel;
    MessageStrip* m_message;

    std::array<std::function<void(bool)>, 2> m_saveDone;
    int m_rowAfterReload = -1;
    struct AlignFrom
    {
        TableSide side;
        int fileRow;
    };
    std::optional<AlignFrom> m_alignFrom;
};

} // namespace chrono_compare
