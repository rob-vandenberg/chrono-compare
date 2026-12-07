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

#include "formats/format_page.h"

// --- Version ------------------------------------------------------------
// format_grammar_page.h 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

class QListWidget;
class QToolButton;
class QTreeWidget;

namespace chrono_compare {

// The grammar items and the line weights of a text format.
class FormatGrammarPage : public FormatPage
{
    Q_OBJECT

public:
    explicit FormatGrammarPage(QWidget* parent = nullptr);

    QString title() const override;
    void store(FileFormat& format) const override;

protected:
    void display(const FileFormat& format) override;

private:
    void showItems(qsizetype current);
    void showWeights(qsizetype current);
    void updateButtons();
    // index: the item that is replaced, or -1 for a new one above the current one.
    void editItem(qsizetype index, const GrammarItem& item);
    void editWeight(qsizetype index, const FormatLineWeight& weight);
    void moveItem(int by);

    Grammar m_grammar;
    QList<FormatLineWeight> m_weights;
    QListWidget* m_items;
    QToolButton* m_removeItem;
    QToolButton* m_editItem;
    QToolButton* m_copyItem;
    QToolButton* m_moveUp;
    QToolButton* m_moveDown;
    QTreeWidget* m_weightList;
    QToolButton* m_removeWeight;
    QToolButton* m_editWeight;
};

} // namespace chrono_compare
