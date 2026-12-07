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

#include "tablecompare/table_finder.h"

#include <QWidget>

// --- Version ------------------------------------------------------------
// table_find_panel.h 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Tells while it searches; finding waits while other work runs
// v0.2.27: Initial release

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;

namespace chrono_compare {

// The panel at the bottom of the view that finds and replaces text in cells.
class TableFindPanel : public QWidget
{
    Q_OBJECT

public:
    explicit TableFindPanel(TableFinder& finder, QWidget* parent = nullptr);

    void open(bool replacing, const QString& suggested);
    void setReplaceAllowed(bool allowed);
    void setFindAllowed(bool allowed);

signals:
    // The focus goes back to the tables.
    void closed();

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    void takeRequest();
    void search(bool forward);
    void closePanel();

    TableFinder& m_finder;
    QComboBox* m_find;
    QComboBox* m_replace;
    QPushButton* m_next;
    QPushButton* m_previous;
    QLabel* m_replaceLabel;
    QPushButton* m_replaceButton;
    QPushButton* m_replaceAllButton;
    QCheckBox* m_regularExpression;
    QCheckBox* m_matchCase;
    QCheckBox* m_wholeWords;
    QCheckBox* m_wrap;
    QCheckBox* m_left;
    QCheckBox* m_right;
    QCheckBox* m_closeAutomatically;
    QLabel* m_message;
};

} // namespace chrono_compare
