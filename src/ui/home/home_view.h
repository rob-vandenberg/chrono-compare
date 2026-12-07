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

// --- Version ------------------------------------------------------------
// home_view.h 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

class QSplitter;

namespace chrono_compare {

class SessionManagementPanel;
class SessionSummary;
class SessionTree;
class SessionTypeButtons;

// Starts new sessions and opens, finds and manages the saved ones.
class HomeView : public SessionView
{
    Q_OBJECT

public:
    explicit HomeView(FrameServices& services, QWidget* parent = nullptr);

    QString title() const override;
    QList<StatusText> statusTexts() const override;
    std::optional<CommandState> commandState(const QString& id) const override;
    bool runCommand(const QString& id, bool checked) override;

    SessionTypeButtons& typeButtons() const { return *m_buttons; }
    SessionTree& tree() const { return *m_tree; }

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dropEvent(QDropEvent* event) override;

private:
    void start(const SessionRecord& record);
    void startType(SessionType type, const QStringList& paths);
    void startFitting(const QStringList& paths);
    void showCurrentSession();
    void showManagement(bool shown);
    void editCurrent();
    void setPinned(bool pinned);
    void setMaximized(bool maximized);
    void arrangePanels();
    void showMessage(const QString& message);

    SessionTree* m_tree;
    SessionSummary* m_summary;
    SessionManagementPanel* m_management;
    SessionTypeButtons* m_buttons;
    QString m_message;
    bool m_managementShown = false;
    bool m_maximized = true;
};

} // namespace chrono_compare
