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

#include "tablecompare/table_grid.h"
#include "textcompare/text_side_panel.h"

// --- Version ------------------------------------------------------------
// table_side_panel.h 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

// One side: the path, what is known of the file, and its grid.
class TableSidePanel : public QWidget
{
    Q_OBJECT

public:
    TableSidePanel(TableSide side, TableDisplay& display, TableCursor& cursor, TableEditor& editor,
                   TableColumnWidths& widths, QWidget* parent = nullptr);

    TableGrid& grid() const { return *m_grid; }
    PaneOverlay& overlay() const { return *m_overlay; }
    void setHistory(const QStringList& paths);
    void setInfoVisible(bool visible);
    void showSide();
    QString infoText() const;

signals:
    void pathEntered(const QString& path);
    void openClicked();
    void openClipboardClicked();
    void saveClicked();
    void filesDropped(const QStringList& paths);
    void formatMenuAboutToShow(QMenu* menu);
    void encodingMenuAboutToShow(QMenu* menu);
    void cancelClicked();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QWidget* buildPathBar();
    QWidget* buildInfo();
    void showOverlay();

    const TableSide m_side;
    TableSession& m_session;
    TableGrid* m_grid;
    PaneOverlay* m_overlay;
    QComboBox* m_path = nullptr;
    QToolButton* m_open = nullptr;
    QToolButton* m_save = nullptr;
    QWidget* m_info = nullptr;
    QLabel* m_stamp = nullptr;
    QLabel* m_size = nullptr;
    QToolButton* m_format = nullptr;
    QToolButton* m_encoding = nullptr;
    QLabel* m_ending = nullptr;
};

} // namespace chrono_compare
