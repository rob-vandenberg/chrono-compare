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

#include "frame/session_view.h"

#include <QDialog>

// --- Version ------------------------------------------------------------
// session_settings_dialog.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: A tab can be shown first; defaults without what belongs to one session
// v0.0.9: Initial release

class QComboBox;

namespace chrono_compare {

class SessionSettingsEditor;

// What edited settings hold for.
enum class SettingsScope { ThisView, TheseFiles, AllFiles, Defaults };

// The settings of the session in a view, with the tabs its type supplies.
class SessionSettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SessionSettingsDialog(SessionView& view, QWidget* parent = nullptr);

    static bool isAvailable(SessionType type);

    QComboBox* scopeBox() const { return m_scope; }
    // Of the session's own tabs.
    void showTab(int index);
    SessionSettingsEditor* editor() const { return m_editor; }

    void accept() override;

private:
    QPointer<SessionView> m_view;
    SessionSettingsEditor* m_editor;
    QComboBox* m_scope;
};

} // namespace chrono_compare
