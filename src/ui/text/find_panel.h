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

#include "text/text_finder.h"

#include <QStringList>
#include <QWidget>

// --- Version ------------------------------------------------------------
// find_panel.h 0.0.8

// --- Version history ----------------------------------------------------
// v0.0.8: Initial release

class QCheckBox;
class QComboBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QToolButton;

namespace chrono_compare {

// The panel at the bottom of a view that finds and replaces text.
class FindPanel : public QWidget
{
    Q_OBJECT

public:
    // With one side, or none, there is nothing to choose. The finder outlives the panel.
    FindPanel(TextFinder& finder, const QStringList& sideNames, QWidget* parent = nullptr);

    // Shows the panel for Find or for Replace.
    void open(bool replace, bool useCurrentWord = true);
    void setReplaceAllowed(bool allowed) { m_replaceAllowed = allowed; }

    // What was searched for and replaced by, the newest first, to be kept by the program.
    QStringList findHistory() const;
    QStringList replaceHistory() const;
    void setHistory(const QStringList& find, const QStringList& replace);

signals:
    // The focus goes back to the text.
    void closed();

protected:
    void keyPressEvent(QKeyEvent* event) override;

private:
    void buildFindRow(QGridLayout& layout);
    void buildReplaceRow(QGridLayout& layout);
    void buildOptions(QGridLayout& layout, const QStringList& sideNames);
    QWidget* elementButton();
    void takeRequest();
    void search(bool forward);
    void closePanel();
    static void remember(QComboBox& box);

    TextFinder& m_finder;
    bool m_replaceAllowed = true;
    QComboBox* m_find = nullptr;
    QComboBox* m_replace = nullptr;
    QLabel* m_replaceLabel = nullptr;
    QPushButton* m_replaceButton = nullptr;
    QPushButton* m_replaceAllButton = nullptr;
    QToolButton* m_elements = nullptr;
    QCheckBox* m_regularExpression = nullptr;
    QCheckBox* m_matchCase = nullptr;
    QCheckBox* m_wholeWords = nullptr;
    QCheckBox* m_wrap = nullptr;
    QCheckBox* m_closeAutomatically = nullptr;
    QList<QCheckBox*> m_sides;
    QLabel* m_message = nullptr;
};

} // namespace chrono_compare
