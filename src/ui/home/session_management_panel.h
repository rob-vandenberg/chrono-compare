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

#include "frame/session_record.h"

#include <QWidget>

#include <optional>

// --- Version ------------------------------------------------------------
// session_management_panel.h 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

class QFormLayout;
class QLineEdit;
class QPushButton;
class QToolButton;
class QVBoxLayout;

namespace chrono_compare {

class SessionSettingsEditor;
class SessionStore;

// Edits a saved session, or the defaults of a type, from the Home view.
class SessionManagementPanel : public QWidget
{
    Q_OBJECT

public:
    explicit SessionManagementPanel(SessionStore& store, QWidget* parent = nullptr);

    void show(const std::optional<SessionRecord>& record);
    void setPinned(bool pinned);

signals:
    void pinToggled(bool pinned);
    void closeRequested();

private:
    void apply();
    void fill();

    SessionStore& m_store;
    std::optional<SessionRecord> m_record;
    QToolButton* m_pin;
    QFormLayout* m_form;
    QVBoxLayout* m_editorArea;
    QLineEdit* m_name = nullptr;
    QList<QLineEdit*> m_paths;
    SessionSettingsEditor* m_editor = nullptr;
    QPushButton* m_apply;
    QPushButton* m_revert;
};

} // namespace chrono_compare
