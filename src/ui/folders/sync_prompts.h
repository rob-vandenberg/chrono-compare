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

#include "foldersync/sync_plan.h"
#include "frame/file_operation_options.h"

#include <QCheckBox>
#include <QDialog>

#include <functional>
#include <optional>

// --- Version ------------------------------------------------------------
// sync_prompts.h 0.0.15

// --- Version history ----------------------------------------------------
// v0.0.15: Initial release

namespace chrono_compare {

// Asks what is to be done with one line of a synchronization.
class SyncPromptDialog : public QDialog
{
    Q_OBJECT

public:
    // choices: what may be done; Leave Alone and Cancel are always there.
    SyncPromptDialog(const foldersync::SyncPrompt& prompt, const QList<foldersync::SyncAction>& choices, int left,
                     QWidget* parent = nullptr);

    foldersync::SyncAction decision() const { return m_decision; }
    bool isForAll() const { return m_all->isChecked(); }

private:
    foldersync::SyncAction m_decision = foldersync::SyncAction::LeaveAlone;
    QCheckBox* m_all;
};

struct SyncPromptSetup
{
    SynchronizeConfirmation confirmation = SynchronizeConfirmation::Prompt;
    bool mayChangeLeft = true;
    bool mayChangeRight = true;
    std::function<void(const QString&)> log;
};

// Asks about every line, as far as the options do not answer; what is left alone is logged. Nothing: the person
// cancelled, and the synchronization must not be done at all.
std::optional<QList<operations::Action>> askSyncPrompts(const QList<foldersync::SyncPrompt>& prompts,
                                                        const SyncPromptSetup& setup, QWidget* parent);

} // namespace chrono_compare
