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

#include "hex/hex_finder.h"

#include <QWidget>

// --- Version ------------------------------------------------------------
// hex_find_panel.h 0.0.11

// --- Version history ----------------------------------------------------
// v0.0.11: Initial release

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;

namespace chrono_compare {

// Finds and replaces bytes, below the panes.
class HexFindPanel : public QWidget
{
    Q_OBJECT

public:
    explicit HexFindPanel(HexFinder& finder, QWidget* parent = nullptr);

    void open(bool replacing);
    void setReplaceAllowed(bool allowed);
    QComboBox* findBox() const { return m_find; }
    QComboBox* replaceBox() const { return m_replace; }
    QComboBox* kindBox() const { return m_kind; }

signals:
    void closed();

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    // False: what is written is no pattern; it was said why.
    bool takeRequest();
    void search(bool forward);
    void closePanel();

    HexFinder& m_finder;
    QComboBox* m_find;
    QComboBox* m_replace;
    QComboBox* m_kind;
    QLabel* m_replaceLabel;
    QPushButton* m_replaceButton;
    QPushButton* m_replaceAllButton;
    QCheckBox* m_matchCase;
    QCheckBox* m_wrap;
    QCheckBox* m_left;
    QCheckBox* m_right;
    QCheckBox* m_closeAutomatically;
    QLabel* m_message;
};

} // namespace chrono_compare
