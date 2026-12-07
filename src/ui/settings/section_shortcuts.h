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

#include "settings/settings_section.h"
#include "settings/staged_commands.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// section_shortcuts.h 0.3.38

// --- Version history ----------------------------------------------------
// v0.3.38: Initial release: Settings > Keyboard shortcuts, as Chrono IP Scanner's page

class QComboBox;
class QScrollArea;

namespace chrono_compare {

// The box that catches a key: a key is given by pressing it. Escape cancels it and is never caught; a modifier alone
// or a key that writes something is no shortcut and is passed over. Its Cancel button never takes the keyboard, so
// Space, Enter and Tab are caught too.
class CatchKeyDialog : public QDialog
{
    Q_OBJECT

public:
    CatchKeyDialog(const QString& commandWords, QWidget* parent);
    // The key pressed in Qt's portable text, or nothing when the box was cancelled.
    QString key() const { return m_key; }

protected:
    bool event(QEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    QString m_key;
};

// Settings > Keyboard shortcuts: the commands of the view picked at the top, each under its menu, its keys each on a
// line of its own with a x to take it away, and a + to add one. Nothing is kept before OK.
class ShortcutsSection : public SettingsSection
{
    Q_OBJECT

public:
    explicit ShortcutsSection(const SettingsContext& context);

    void load() override;
    void apply() override;
    void showDefaults() override;

    // False when the person does not take the key from the command that has it; holder is that command.
    using Reassign = std::function<bool(const QString& key, const Command& holder, const Command& taker)>;
    void setReassignQuestion(Reassign question) { m_reassign = std::move(question); }

    QComboBox* viewBox() const { return m_view; }
    QScrollArea* list() const { return m_scroll; }
    // The keys of a command in the view shown, in Qt's portable text.
    QStringList keys(const QString& id) const;
    // + of a command: catches a key and gives it.
    void addKey(const QString& id);
    // Gives a key to a command of the view shown; a key another command has is asked about first.
    void giveKey(const QString& id, const QString& key);
    // x of one key of a command.
    void removeKey(const QString& id, const QString& key);

private:
    SessionType currentType() const;
    const Command* commandOf(const QString& id) const;
    // Its menu and words, as the question about a key in use names it.
    QString placeOf(const Command& command) const;
    bool mayTake(const Command& command, const QString& key);
    void setKeys(const Command& command, const QStringList& keys);
    void showRows();

    StagedCommands m_staged;
    Reassign m_reassign;
    QComboBox* m_view;
    QScrollArea* m_scroll;
};

} // namespace chrono_compare
