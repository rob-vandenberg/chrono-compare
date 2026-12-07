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

#include "formats/format_grammar_page.h"

#include "formats/format_buttons.h"
#include "formats/grammar_item_dialog.h"
#include "formats/line_weight_dialog.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// format_grammar_page.cpp 0.0.6

// --- Version history ----------------------------------------------------
// v0.0.6: Initial release

namespace chrono_compare {

FormatGrammarPage::FormatGrammarPage(QWidget* parent) : FormatPage(parent)
{
    auto* layout = new QVBoxLayout(this);
    m_items = new QListWidget;
    m_items->setObjectName(QStringLiteral("grammarItems"));
    layout->addWidget(m_items, 3);

    auto* itemButtons = new QHBoxLayout;
    auto* addItem = newFormatButton("add", tr("New grammar item"));
    addItem->setObjectName(QStringLiteral("addGrammarItem"));
    m_removeItem = newFormatButton("remove", tr("Delete grammar item"));
    m_removeItem->setObjectName(QStringLiteral("removeGrammarItem"));
    m_editItem = newFormatButton("edit", tr("Edit grammar item"));
    m_copyItem = newFormatButton("copy", tr("Copy grammar item"));
    m_moveUp = newFormatButton("up", tr("Move up"));
    m_moveDown = newFormatButton("down", tr("Move down"));
    for (QToolButton* button : {addItem, m_removeItem, m_editItem, m_copyItem, m_moveUp, m_moveDown}) {
        itemButtons->addWidget(button);
    }
    itemButtons->addStretch();
    layout->addLayout(itemButtons);

    auto* caption = new QLabel(tr("Line &weights:"));
    m_weightList = new QTreeWidget;
    m_weightList->setRootIsDecorated(false);
    m_weightList->setHeaderLabels({tr("Text matching"), tr("Priority")});
    m_weightList->header()->setStretchLastSection(false);
    m_weightList->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    caption->setBuddy(m_weightList);
    layout->addWidget(caption);
    layout->addWidget(m_weightList, 2);

    auto* weightButtons = new QHBoxLayout;
    auto* addWeight = newFormatButton("add", tr("New line weight"));
    m_removeWeight = newFormatButton("remove", tr("Delete line weight"));
    m_editWeight = newFormatButton("edit", tr("Edit line weight"));
    for (QToolButton* button : {addWeight, m_removeWeight, m_editWeight}) {
        weightButtons->addWidget(button);
    }
    weightButtons->addStretch();
    layout->addLayout(weightButtons);

    connect(m_items, &QListWidget::currentRowChanged, this, &FormatGrammarPage::updateButtons);
    connect(m_weightList, &QTreeWidget::currentItemChanged, this, &FormatGrammarPage::updateButtons);
    connect(addItem, &QToolButton::clicked, this, [this] { editItem(-1, {}); });
    const auto editCurrentItem = [this] {
        if (const int row = m_items->currentRow(); row >= 0) {
            editItem(row, m_grammar[row]);
        }
    };
    connect(m_editItem, &QToolButton::clicked, this, editCurrentItem);
    connect(m_items, &QListWidget::itemDoubleClicked, this, editCurrentItem);
    connect(m_copyItem, &QToolButton::clicked, this, [this] { editItem(-1, m_grammar[m_items->currentRow()]); });
    connect(m_removeItem, &QToolButton::clicked, this, [this] {
        const int row = m_items->currentRow();
        m_grammar.removeAt(row);
        showItems(row);
        notifyChanged();
    });
    connect(m_moveUp, &QToolButton::clicked, this, [this] { moveItem(-1); });
    connect(m_moveDown, &QToolButton::clicked, this, [this] { moveItem(1); });

    const auto currentWeight = [this] { return m_weightList->indexOfTopLevelItem(m_weightList->currentItem()); };
    const auto editCurrentWeight = [this, currentWeight] {
        if (const int row = currentWeight(); row >= 0) {
            editWeight(row, m_weights[row]);
        }
    };
    connect(addWeight, &QToolButton::clicked, this, [this] { editWeight(-1, {}); });
    connect(m_editWeight, &QToolButton::clicked, this, editCurrentWeight);
    connect(m_weightList, &QTreeWidget::itemDoubleClicked, this, editCurrentWeight);
    connect(m_removeWeight, &QToolButton::clicked, this, [this, currentWeight] {
        const int row = currentWeight();
        m_weights.removeAt(row);
        showWeights(row);
        notifyChanged();
    });
    updateButtons();
}

QString FormatGrammarPage::title() const
{
    return tr("Grammar");
}

void FormatGrammarPage::display(const FileFormat& format)
{
    m_grammar = format.text.grammar;
    m_weights = format.text.lineWeights;
    showItems(0);
    showWeights(0);
}

void FormatGrammarPage::store(FileFormat& format) const
{
    format.text.grammar = m_grammar;
    format.text.lineWeights = m_weights;
}

void FormatGrammarPage::showItems(qsizetype current)
{
    m_items->clear();
    for (const GrammarItem& item : std::as_const(m_grammar)) {
        m_items->addItem(grammarItemDescription(item));
    }
    m_items->setCurrentRow(static_cast<int>(std::min(current, m_grammar.size() - 1)));
    updateButtons();
}

void FormatGrammarPage::showWeights(qsizetype current)
{
    m_weightList->clear();
    for (const FormatLineWeight& weight : std::as_const(m_weights)) {
        new QTreeWidgetItem(m_weightList, {weight.text, QString::number(weight.priority)});
    }
    m_weightList->setCurrentItem(
        m_weightList->topLevelItem(static_cast<int>(std::min(current, m_weights.size() - 1))));
    updateButtons();
}

void FormatGrammarPage::updateButtons()
{
    const int row = m_items->currentRow();
    for (QToolButton* button : {m_removeItem, m_editItem, m_copyItem}) {
        button->setEnabled(row >= 0);
    }
    m_moveUp->setEnabled(row > 0);
    m_moveDown->setEnabled(row >= 0 && row + 1 < m_items->count());
    m_removeWeight->setEnabled(m_weightList->currentItem());
    m_editWeight->setEnabled(m_weightList->currentItem());
}

void FormatGrammarPage::editItem(qsizetype index, const GrammarItem& item)
{
    QStringList names = grammarElementNames(m_grammar);
    for (const char* usual : {"Keyword", "Identifier", "Number", "String", "Comment", "Operator"}) {
        if (const QString name = QString::fromLatin1(usual); !names.contains(name)) {
            names.append(name);
        }
    }
    auto* dialog = new GrammarItemDialog(item, names, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog, index] {
        qsizetype row = index;
        if (row >= 0) {
            m_grammar[row] = dialog->item();
        } else {
            row = std::max(0, m_items->currentRow());
            m_grammar.insert(row, dialog->item());
        }
        showItems(row);
        notifyChanged();
    });
    dialog->open();
}

void FormatGrammarPage::editWeight(qsizetype index, const FormatLineWeight& weight)
{
    auto* dialog = new LineWeightDialog(weight, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::accepted, this, [this, dialog, index] {
        qsizetype row = index;
        if (row >= 0) {
            m_weights[row] = dialog->weight();
        } else {
            row = m_weights.size();
            m_weights.append(dialog->weight());
        }
        showWeights(row);
        notifyChanged();
    });
    dialog->open();
}

void FormatGrammarPage::moveItem(int by)
{
    const int row = m_items->currentRow();
    m_grammar.move(row, row + by);
    showItems(row + by);
    notifyChanged();
}

} // namespace chrono_compare
