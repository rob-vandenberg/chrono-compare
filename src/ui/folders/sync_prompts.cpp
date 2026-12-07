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

#include "folders/sync_prompts.h"

#include "foldersync/sync_texts.h"

#include <QDialogButtonBox>
#include <QLabel>
#include <QLocale>
#include <QPointer>
#include <QPushButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// sync_prompts.cpp 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare {

using folders::ItemStatus;
using foldersync::SyncAction;
using foldersync::SyncPrompt;

namespace {

QString sideText(const QString& caption, const SyncPrompt::Side& side, bool isFolder)
{
    if (!side.exists) {
        return SyncPromptDialog::tr("%1 %2\ndoes not exist").arg(caption, side.path);
    }
    const QString text = caption + QLatin1Char(' ') + side.path;
    return isFolder ? text
                    : SyncPromptDialog::tr("%1\n%2 bytes, %3")
                          .arg(text, QLocale().toString(side.size),
                               QLocale().toString(QDateTime::fromMSecsSinceEpoch(side.modified),
                                                  QLocale::ShortFormat));
}

bool changesLeft(SyncAction action)
{
    return action == SyncAction::CopyToLeft || action == SyncAction::MoveToLeft || action == SyncAction::MoveToRight
        || action == SyncAction::DeleteLeft || action == SyncAction::DeleteBoth;
}

bool changesRight(SyncAction action)
{
    return action == SyncAction::CopyToRight || action == SyncAction::MoveToRight
        || action == SyncAction::MoveToLeft || action == SyncAction::DeleteRight
        || action == SyncAction::DeleteBoth;
}

// What Yes to All means, where that is clear.
std::optional<SyncAction> yesTo(ItemStatus status)
{
    switch (status) {
    case ItemStatus::LeftNewer:
    case ItemStatus::LeftOrphan:
        return SyncAction::CopyToRight;
    case ItemStatus::RightNewer:
    case ItemStatus::RightOrphan:
        return SyncAction::CopyToLeft;
    default:
        return std::nullopt;
    }
}

} // namespace

SyncPromptDialog::SyncPromptDialog(const SyncPrompt& prompt, const QList<SyncAction>& choices, int left,
                                   QWidget* parent)
    : QDialog(parent)
    , m_all(new QCheckBox(tr("Do the same for all %1 that follow").arg(left)))
{
    setWindowTitle(tr("Synchronize"));
    const auto addText = [](QLayout* layout, const QString& text) {
        auto* label = new QLabel(text);
        label->setTextFormat(Qt::PlainText);
        label->setWordWrap(true);
        layout->addWidget(label);
    };
    auto* layout = new QVBoxLayout(this);
    addText(layout, tr("What is to be done with \"%1\"?")
                        .arg(prompt.left.relativePath.section(QLatin1Char('/'), -1)));
    addText(layout, sideText(tr("Left:"), prompt.left, prompt.isFolder));
    addText(layout, sideText(tr("Right:"), prompt.right, prompt.isFolder));
    m_all->setVisible(left > 0);
    layout->addWidget(m_all);
    auto* buttons = new QDialogButtonBox;
    for (const SyncAction action : choices) {
        QPushButton* button = buttons->addButton(SyncTexts::action(action), QDialogButtonBox::ActionRole);
        button->setAutoDefault(false);
        connect(button, &QPushButton::clicked, this, [this, action] {
            m_decision = action;
            accept();
        });
    }
    QPushButton* leave = buttons->addButton(SyncTexts::action(SyncAction::LeaveAlone), QDialogButtonBox::ActionRole);
    connect(leave, &QPushButton::clicked, this, &QDialog::accept);
    leave->setDefault(true);
    connect(buttons->addButton(QDialogButtonBox::Cancel), &QPushButton::clicked, this, &QDialog::reject);
    layout->addWidget(buttons);
    leave->setFocus();
}

std::optional<QList<operations::Action>> askSyncPrompts(const QList<SyncPrompt>& prompts,
                                                        const SyncPromptSetup& setup, QWidget* parent)
{
    const QPointer<QWidget> window(parent);
    QList<operations::Action> actions;
    std::optional<SyncAction> forAll;
    for (qsizetype index = 0; index < prompts.size(); ++index) {
        const SyncPrompt& prompt = prompts.at(index);
        QList<SyncAction> choices;
        for (const SyncAction action : foldersync::possibleActions(prompt.status)) {
            const bool isReal = action != SyncAction::LeaveAlone && action != SyncAction::Prompt;
            if (isReal && (setup.mayChangeLeft || !changesLeft(action))
                && (setup.mayChangeRight || !changesRight(action))) {
                choices.append(action);
            }
        }
        std::optional<SyncAction> decision;
        if (setup.confirmation == SynchronizeConfirmation::NoToAll) {
            decision = SyncAction::LeaveAlone;
        } else if (setup.confirmation == SynchronizeConfirmation::YesToAll) {
            decision = yesTo(prompt.status);
        }
        if (!decision && forAll) {
            decision = forAll;
        }
        if (decision && *decision != SyncAction::LeaveAlone && !choices.contains(*decision)) {
            decision.reset(); // it does not fit this one
        }
        if (!decision) {
            SyncPromptDialog dialog(prompt, choices, static_cast<int>(prompts.size() - index - 1), parent);
            if (dialog.exec() != QDialog::Accepted || !window) {
                return std::nullopt;
            }
            decision = dialog.decision();
            if (dialog.isForAll()) {
                forAll = decision;
            }
        }
        if (*decision == SyncAction::LeaveAlone) {
            setup.log(SyncPromptDialog::tr("Left alone: %1")
                          .arg(prompt.left.exists ? prompt.left.path : prompt.right.path));
        }
        actions.append(foldersync::actionsFor(prompt, *decision));
    }
    return actions;
}

} // namespace chrono_compare
