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

#include "operations/operation_question_dialogs.h"

#include "operations/operation_text.h"
#include "settings/scaled_sizes.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QStyle>
#include <QVBoxLayout>

#include <functional>

// --- Version ------------------------------------------------------------
// operation_question_dialogs.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.7: Initial release

namespace chrono_compare::operations {

namespace {

QString factsText(const QString& caption, const FileFacts& facts)
{
    QString text = caption + QLatin1Char(' ') + facts.path;
    if (facts.size >= 0 && facts.modified.isValid()) {
        text += QLatin1Char('\n')
            + OperationQuestionDialog::tr("%1 bytes, %2")
                  .arg(QLocale().toString(facts.size), QLocale().toString(facts.modified, QLocale::ShortFormat));
    }
    return text;
}

QString questionText(const Question& question)
{
    const QuestionReasons reasons = question.reasons;
    QStringList lines;
    if (reasons.testFlag(QuestionReason::NoTrash)) {
        lines.append(question.isFolder
                         ? OperationQuestionDialog::tr("This folder cannot be moved to the trash. Delete it permanently?")
                         : OperationQuestionDialog::tr("This file cannot be moved to the trash. Delete it permanently?"));
    } else if (question.action == ActionKind::Delete) {
        lines.append(question.isFolder
                         ? OperationQuestionDialog::tr("This folder holds read-only files. Delete it anyway?")
                         : OperationQuestionDialog::tr("This file is read-only. Delete it anyway?"));
    } else {
        if (reasons.testFlag(QuestionReason::Newer))
            lines.append(OperationQuestionDialog::tr("The file to be replaced is newer."));
        if (reasons.testFlag(QuestionReason::ReadOnly))
            lines.append(OperationQuestionDialog::tr("The file to be replaced is read-only."));
        if (reasons == QuestionReason::Exists)
            lines.append(OperationQuestionDialog::tr("The file already exists."));
        lines.append(OperationQuestionDialog::tr("Replace it?"));
    }
    return lines.join(QLatin1Char('\n'));
}

struct Choice
{
    QString text;
    std::function<void()> chosen;
};

// The text with an icon above the choices; the last one answers Escape and has the focus.
void build(QDialog* dialog, QStyle::StandardPixmap icon, const QStringList& paragraphs, const QList<Choice>& choices)
{
    auto* picture = new QLabel;
    picture->setPixmap(dialog->style()->standardIcon(icon).pixmap(32, 32));
    auto* text = new QVBoxLayout;
    for (const QString& paragraph : paragraphs) {
        auto* label = new QLabel(paragraph);
        label->setTextFormat(Qt::PlainText);
        label->setTextInteractionFlags(Qt::TextSelectableByMouse);
        label->setWordWrap(true);
        text->addWidget(label);
    }
    auto* top = new QHBoxLayout;
    top->addWidget(picture, 0, Qt::AlignTop);
    top->addLayout(text, 1);
    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    for (const Choice& choice : choices) {
        auto* button = new QPushButton(choice.text);
        button->setAutoDefault(false);
        QObject::connect(button, &QPushButton::clicked, dialog, choice.chosen);
        buttons->addWidget(button);
        if (&choice == &choices.last())
            button->setFocus();
    }
    auto* layout = new QVBoxLayout(dialog);
    layout->addLayout(top);
    layout->addLayout(buttons);
    setScaledMinimumWidth(dialog, 480);
}

} // namespace

OperationQuestionDialog::OperationQuestionDialog(const Question& question, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(OperationText::name(question.action));
    QStringList paragraphs;
    if (question.target.path.isEmpty()) {
        paragraphs = {factsText(question.isFolder ? tr("Folder:") : tr("File:"), question.source)};
    } else {
        paragraphs = {factsText(tr("Replace:"), question.target), factsText(tr("With:"), question.source)};
    }
    paragraphs.append(questionText(question));
    QList<Choice> choices;
    const std::pair<QString, Answer> answers[] = {
        {tr("&Yes"), Answer::Yes},           {tr("Yes to &All"), Answer::YesToAll}, {tr("&No"), Answer::No},
        {tr("N&o to All"), Answer::NoToAll}, {tr("Cancel"), Answer::Cancel},
    };
    for (const auto& [text, answer] : answers) {
        choices.append({text, [this, given = answer] {
                            m_answer = given;
                            accept();
                        }});
    }
    build(this, QStyle::SP_MessageBoxQuestion, paragraphs, choices);
}

OperationErrorDialog::OperationErrorDialog(const FailedItem& item, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(OperationText::name(item.action));
    QList<Choice> choices;
    const std::pair<QString, ErrorAnswer> answers[] = {
        {tr("&Skip"), ErrorAnswer::Skip},
        {tr("Skip &All"), ErrorAnswer::SkipAll},
        {tr("&Retry"), ErrorAnswer::Retry},
        {tr("Abort"), ErrorAnswer::Abort},
    };
    for (const auto& [text, answer] : answers) {
        choices.append({text, [this, given = answer] {
                            m_answer = given;
                            accept();
                        }});
    }
    build(this, QStyle::SP_MessageBoxWarning, {item.path, item.error.reason}, choices);
}

} // namespace chrono_compare::operations
