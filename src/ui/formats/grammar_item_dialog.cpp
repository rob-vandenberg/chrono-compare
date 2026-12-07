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

#include "formats/grammar_item_dialog.h"

#include "settings/scaled_sizes.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// grammar_item_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.6: Initial release

namespace chrono_compare {

GrammarItemDialog::GrammarItemDialog(const GrammarItem& item, const QStringList& elementNames, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Grammar Item"));
    auto* layout = new QVBoxLayout(this);

    auto* elementCaption = new QLabel(tr("&Element name:"));
    m_element = new QComboBox;
    m_element->setObjectName(QStringLiteral("elementName"));
    m_element->setEditable(true);
    m_element->addItems(elementNames);
    elementCaption->setBuddy(m_element);
    layout->addWidget(elementCaption);
    layout->addWidget(m_element);

    auto* category = new QGroupBox(tr("Category"));
    auto* categoryLayout = new QHBoxLayout(category);
    auto* radios = new QVBoxLayout;
    m_kinds = new QButtonGroup(this);
    m_pages = new QStackedWidget;
    const auto addKind = [this, radios](GrammarItemKind kind, const QString& text, QWidget* page) {
        auto* radio = new QRadioButton(text);
        m_kinds->addButton(radio, static_cast<int>(kind));
        radios->addWidget(radio);
        m_pages->addWidget(page);
    };
    // In the order of GrammarItemKind.
    addKind(GrammarItemKind::Basic, tr("&Basic"), newBasicPage());
    addKind(GrammarItemKind::Delimited, tr("&Delimited"), newDelimitedPage());
    addKind(GrammarItemKind::List, tr("&List"), newListPage());
    addKind(GrammarItemKind::Columns, tr("&Columns"), newColumnsPage());
    addKind(GrammarItemKind::Lines, tr("Li&nes"), newLinesPage());
    radios->addStretch();
    categoryLayout->addLayout(radios);
    categoryLayout->addWidget(m_pages, 1);
    layout->addWidget(category, 1);

    m_matchCase = new QCheckBox(tr("&Match character case"));
    m_regularExpression = new QCheckBox(tr("&Regular expression"));
    m_caseSensitive = new QCheckBox(tr("&This element is case sensitive"));
    layout->addWidget(m_matchCase);
    layout->addWidget(m_regularExpression);
    layout->addWidget(m_caseSensitive);

    m_problem = new QLabel;
    m_problem->setObjectName(QStringLiteral("problem"));
    m_problem->setWordWrap(true);
    m_problem->setVisible(false);
    layout->addWidget(m_problem);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &GrammarItemDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &GrammarItemDialog::reject);
    connect(m_kinds, &QButtonGroup::idClicked, this, &GrammarItemDialog::showKind);
    connect(m_toEndOfLine, &QCheckBox::toggled, this, &GrammarItemDialog::updateEnabled);

    show(item);
    setScaledWindowSize(this, {520, 420});
}

QWidget* GrammarItemDialog::newBasicPage()
{
    auto* page = new QWidget;
    auto* form = new QFormLayout(page);
    m_basicText = new QLineEdit;
    m_basicText->setObjectName(QStringLiteral("basicText"));
    form->addRow(tr("Text matching:"), m_basicText);
    return page;
}

QWidget* GrammarItemDialog::newDelimitedPage()
{
    auto* page = new QWidget;
    auto* form = new QFormLayout(page);
    m_startText = new QLineEdit;
    m_startText->setObjectName(QStringLiteral("startText"));
    m_endText = new QLineEdit;
    m_endText->setObjectName(QStringLiteral("endText"));
    m_stopAtEndOfLine = new QCheckBox(tr("Stop at end of line"));
    m_escape = new QLineEdit;
    m_escape->setMaxLength(1);
    form->addRow(tr("Starting delimiter:"), m_startText);
    form->addRow(tr("Ending delimiter:"), m_endText);
    form->addRow(QString(), m_stopAtEndOfLine);
    form->addRow(tr("Escape character:"), m_escape);
    return page;
}

QWidget* GrammarItemDialog::newListPage()
{
    auto* page = new QWidget;
    auto* layout = new QVBoxLayout(page);
    m_tokens = new QPlainTextEdit;
    layout->addWidget(new QLabel(tr("Text in list, one on each line:")));
    layout->addWidget(m_tokens);
    return page;
}

QWidget* GrammarItemDialog::newColumnsPage()
{
    auto* page = new QWidget;
    auto* form = new QFormLayout(page);
    m_firstColumn = new QSpinBox;
    m_lastColumn = new QSpinBox;
    m_firstColumn->setRange(1, 1'000'000'000);
    m_lastColumn->setRange(1, 1'000'000'000);
    m_toEndOfLine = new QCheckBox(tr("To end of line"));
    form->addRow(tr("Starting column:"), m_firstColumn);
    form->addRow(tr("Ending column:"), m_lastColumn);
    form->addRow(QString(), m_toEndOfLine);
    return page;
}

QWidget* GrammarItemDialog::newLinesPage()
{
    auto* page = new QWidget;
    auto* form = new QFormLayout(page);
    m_linesText = new QLineEdit;
    m_orFirstLine = new QCheckBox(tr("or line 1"));
    m_lineCount = new QSpinBox;
    m_lineCount->setRange(1, 1'000'000'000);
    form->addRow(tr("Text matching:"), m_linesText);
    form->addRow(QString(), m_orFirstLine);
    form->addRow(tr("Number of lines:"), m_lineCount);
    return page;
}

void GrammarItemDialog::show(const GrammarItem& item)
{
    m_element->setCurrentText(item.element);
    m_kinds->button(static_cast<int>(item.kind))->setChecked(true);
    // A form feed and the like cannot be typed: they are shown as they are kept.
    m_basicText->setText(item.text);
    m_startText->setText(item.text);
    m_linesText->setText(item.text);
    m_endText->setText(item.endText);
    m_stopAtEndOfLine->setChecked(item.stopAtEndOfLine);
    m_escape->setText(item.escapeCharacter);
    m_tokens->setPlainText(item.tokens.join(QLatin1Char('\n')));
    m_firstColumn->setValue(item.firstColumn);
    m_lastColumn->setValue(item.lastColumn);
    m_toEndOfLine->setChecked(item.toEndOfLine);
    m_orFirstLine->setChecked(item.orFirstLine);
    m_lineCount->setValue(item.lineCount);
    m_matchCase->setChecked(item.matchCase);
    m_regularExpression->setChecked(item.regularExpression);
    m_caseSensitive->setChecked(item.caseSensitive);
    showKind(static_cast<int>(item.kind));
}

void GrammarItemDialog::showKind(int kind)
{
    // What was typed as the text goes along to the other category.
    const auto textOf = [this](int page) -> QLineEdit* {
        switch (static_cast<GrammarItemKind>(page)) {
        case GrammarItemKind::Basic:
            return m_basicText;
        case GrammarItemKind::Delimited:
            return m_startText;
        case GrammarItemKind::Lines:
            return m_linesText;
        case GrammarItemKind::List:
        case GrammarItemKind::Columns:
            return nullptr;
        }
        return nullptr;
    };
    QLineEdit* from = textOf(m_pages->currentIndex());
    QLineEdit* to = textOf(kind);
    if (from && to && to->text().isEmpty()) {
        to->setText(from->text());
    }
    m_pages->setCurrentIndex(kind);
    updateEnabled();
}

void GrammarItemDialog::updateEnabled()
{
    const bool hasText = m_kinds->checkedId() != static_cast<int>(GrammarItemKind::Columns);
    m_matchCase->setEnabled(hasText);
    m_regularExpression->setEnabled(hasText);
    m_lastColumn->setEnabled(!m_toEndOfLine->isChecked());
}

GrammarItem GrammarItemDialog::item() const
{
    GrammarItem item;
    item.element = m_element->currentText().trimmed();
    item.kind = static_cast<GrammarItemKind>(m_kinds->checkedId());
    item.matchCase = m_matchCase->isChecked();
    item.regularExpression = m_regularExpression->isChecked();
    item.caseSensitive = m_caseSensitive->isChecked();
    switch (item.kind) {
    case GrammarItemKind::Basic:
        item.text = m_basicText->text();
        break;
    case GrammarItemKind::Delimited:
        item.text = m_startText->text();
        item.endText = m_endText->text();
        item.stopAtEndOfLine = m_stopAtEndOfLine->isChecked();
        item.escapeCharacter = m_escape->text();
        break;
    case GrammarItemKind::List: {
        const QStringList lines = m_tokens->toPlainText().split(QLatin1Char('\n'));
        for (const QString& line : lines) {
            if (!line.trimmed().isEmpty()) {
                item.tokens.append(line.trimmed());
            }
        }
        break;
    }
    case GrammarItemKind::Columns:
        item.matchCase = false;
        item.regularExpression = false;
        item.firstColumn = m_firstColumn->value();
        item.lastColumn = m_lastColumn->value();
        item.toEndOfLine = m_toEndOfLine->isChecked();
        break;
    case GrammarItemKind::Lines:
        item.text = m_linesText->text();
        item.orFirstLine = m_orFirstLine->isChecked();
        item.lineCount = m_lineCount->value();
        break;
    }
    return item;
}

void GrammarItemDialog::accept()
{
    const QString problem = grammarItemProblem(item());
    m_problem->setText(problem);
    m_problem->setVisible(!problem.isEmpty());
    if (problem.isEmpty()) {
        QDialog::accept();
    }
}

} // namespace chrono_compare
