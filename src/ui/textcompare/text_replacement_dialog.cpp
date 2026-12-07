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

#include "textcompare/text_replacement_dialog.h"

#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QRadioButton>
#include <QRegularExpression>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// text_replacement_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

constexpr int firstWidth = 460;

// A field with a menu of the usual terms of regular expressions.
QWidget* withElements(QLineEdit* edit, QCheckBox* regularExpression, const QString& tip,
                      const QList<std::pair<QString, QString>>& elements)
{
    auto* row = new QWidget;
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(edit, 1);
    auto* button = new QToolButton;
    button->setArrowType(Qt::DownArrow);
    button->setPopupMode(QToolButton::InstantPopup);
    button->setToolTip(tip);
    auto* menu = new QMenu(button);
    for (const auto& [element, meaning] : elements) {
        QAction* action = menu->addAction(QStringLiteral("%1\t%2").arg(meaning, element));
        QObject::connect(action, &QAction::triggered, edit, [edit, regularExpression, text = element] {
            regularExpression->setChecked(true);
            edit->insert(text);
            edit->setFocus();
        });
    }
    button->setMenu(menu);
    layout->addWidget(button);
    return row;
}

QLabel* problemLabel()
{
    auto* label = new QLabel;
    label->setTextFormat(Qt::PlainText);
    label->setWordWrap(true);
    label->setVisible(false);
    return label;
}

// Why the text can match nothing; empty when it can.
QString problemOf(const QString& text, bool isExpression)
{
    if (text.isEmpty()) {
        return TextReplacementDialog::tr("Enter the text to find.");
    }
    if (const QRegularExpression expression(text); isExpression && !expression.isValid()) {
        return TextReplacementDialog::tr("The regular expression is not valid: %1 (at character %2).")
            .arg(expression.errorString())
            .arg(expression.patternErrorOffset() + 1);
    }
    return {};
}

} // namespace

TextReplacementDialog::TextReplacementDialog(const TextReplacement& replacement, QWidget* parent)
    : QDialog(parent)
    , m_find(new QLineEdit(replacement.find))
    , m_replaceWith(new QLineEdit(replacement.replaceWith))
    , m_matchCase(new QCheckBox(tr("&Match character case")))
    , m_wholeWords(new QCheckBox(tr("&Whole words only")))
    , m_regularExpression(new QCheckBox(tr("Regular &expression")))
    , m_left(new QRadioButton(tr("&Left side")))
    , m_right(new QRadioButton(tr("&Right side")))
    , m_either(new QRadioButton(tr("E&ither side")))
    , m_problem(problemLabel())
{
    setWindowTitle(tr("Text Replacement"));
    m_matchCase->setChecked(replacement.matchCase);
    m_wholeWords->setChecked(replacement.wholeWords);
    m_regularExpression->setChecked(replacement.regularExpression);
    QRadioButton* side = replacement.side == ReplacementSide::Left ? m_left
        : replacement.side == ReplacementSide::Right               ? m_right
                                                                   : m_either;
    side->setChecked(true);

    auto* form = new QFormLayout(this);
    const QString tip = tr("Insert Regular Expression Element");
    auto* findLabel = new QLabel(tr("&Text to find:"));
    findLabel->setBuddy(m_find);
    form->addRow(findLabel, withElements(m_find, m_regularExpression, tip,
                                         {{QStringLiteral("."), tr("Any character")},
                                          {QStringLiteral("\\w"), tr("Letter, digit or underscore")},
                                          {QStringLiteral("\\d"), tr("Digit")},
                                          {QStringLiteral("\\s"), tr("Whitespace")},
                                          {QStringLiteral("^"), tr("Start of line")},
                                          {QStringLiteral("$"), tr("End of line")},
                                          {QStringLiteral("*"), tr("Zero or more times")},
                                          {QStringLiteral("+"), tr("One or more times")},
                                          {QStringLiteral("()"), tr("Group")}}));
    auto* replaceLabel = new QLabel(tr("Replace wit&h:"));
    replaceLabel->setBuddy(m_replaceWith);
    form->addRow(replaceLabel, withElements(m_replaceWith, m_regularExpression, tip,
                                            {{QStringLiteral("$0"), tr("What was found")},
                                             {QStringLiteral("$1"), tr("First group")},
                                             {QStringLiteral("$2"), tr("Second group")}}));
    form->addRow(QString(), m_matchCase);
    form->addRow(QString(), m_wholeWords);
    form->addRow(QString(), m_regularExpression);
    auto* sides = new QHBoxLayout;
    for (QRadioButton* button : {m_left, m_right, m_either}) {
        sides->addWidget(button);
    }
    sides->addStretch(1);
    form->addRow(tr("Side:"), sides);
    form->addRow(m_problem);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &TextReplacementDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &TextReplacementDialog::reject);
    form->addRow(buttons);
    setScaledWindowSize(this, {firstWidth, 0});
}

TextReplacement TextReplacementDialog::replacement() const
{
    TextReplacement replacement;
    replacement.find = m_find->text();
    replacement.replaceWith = m_replaceWith->text();
    replacement.matchCase = m_matchCase->isChecked();
    replacement.wholeWords = m_wholeWords->isChecked();
    replacement.regularExpression = m_regularExpression->isChecked();
    replacement.side = m_left->isChecked() ? ReplacementSide::Left
        : m_right->isChecked()             ? ReplacementSide::Right
                                           : ReplacementSide::Either;
    return replacement;
}

void TextReplacementDialog::accept()
{
    const QString problem = problemOf(m_find->text(), m_regularExpression->isChecked());
    m_problem->setText(problem);
    m_problem->setVisible(!problem.isEmpty());
    if (problem.isEmpty()) {
        QDialog::accept();
    } else {
        m_find->setFocus();
    }
}

UnimportantTextDialog::UnimportantTextDialog(const UnimportantText& text, QWidget* parent)
    : QDialog(parent)
    , m_text(new QLineEdit(text.text))
    , m_regularExpression(new QCheckBox(tr("&Regular expression")))
    , m_matchCase(new QCheckBox(tr("&Match character case")))
    , m_problem(problemLabel())
{
    setWindowTitle(tr("Unimportant Text"));
    m_regularExpression->setChecked(text.regularExpression);
    m_matchCase->setChecked(text.matchCase);
    auto* form = new QFormLayout(this);
    form->addRow(tr("&Text to find:"), m_text);
    form->addRow(QString(), m_matchCase);
    form->addRow(QString(), m_regularExpression);
    form->addRow(m_problem);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &UnimportantTextDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &UnimportantTextDialog::reject);
    form->addRow(buttons);
    setScaledWindowSize(this, {firstWidth, 0});
}

UnimportantText UnimportantTextDialog::text() const
{
    return {m_text->text(), m_regularExpression->isChecked(), m_matchCase->isChecked()};
}

void UnimportantTextDialog::accept()
{
    const QString problem = problemOf(m_text->text(), m_regularExpression->isChecked());
    m_problem->setText(problem);
    m_problem->setVisible(!problem.isEmpty());
    if (problem.isEmpty()) {
        QDialog::accept();
    } else {
        m_text->setFocus();
    }
}

} // namespace chrono_compare
