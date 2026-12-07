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

#include "frame/command_target.h"
#include "frame/session_record.h"

#include <QPointer>
#include <QWidget>

// --- Version ------------------------------------------------------------
// session_view.h 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: What a folder session passes to its file sessions, and their results
// v0.0.9: Settings taken over, saved sessions, changed sessions
// v0.0.5: Initial release

namespace chrono_compare {

class FrameServices;

enum class CloseAnswer {
    Close,
    Stay,
    Later,  // work (a save) must finish first; closeDecided() follows
};

// What a file session found out about its files.
enum class FilesCompared { Same, OnlyUnimportantDifferences, Different };

// One segment of the status bar.
struct StatusText
{
    QString text{};
    int stretch = 1;
};

// What a tab holds. Every session type derives from it and registers itself
// with a SessionViewRegistrar; its commands are a table of its own file.
class SessionView : public QWidget, public CommandTarget
{
    Q_OBJECT

public:
    SessionView(SessionType type, FrameServices& services, QWidget* parent = nullptr);

    SessionType type() const { return m_type; }
    FrameServices& services() const { return m_services; }

    // The folder session a child session was opened from, while it is open.
    SessionView* parentView() const { return m_parentView; }
    void setParentView(SessionView* view) { m_parentView = view; }

    // The session as it is now. Overrides add the settings and the edited paths.
    virtual SessionRecord sessionRecord() const { return m_record; }
    // Starts the session; loading happens off the GUI thread.
    virtual void openRecord(const SessionRecord& record);
    // Takes over edited settings without losing edits of the files; overridden where they change what is shown.
    virtual void applyRecord(const SessionRecord& record);
    // It is the saved session of that id and name from now on.
    void setSaved(const QString& storeId, const QString& name);
    // Of a folder session: a session opened from it, with what it passes on to it. Editing is disabled on a side with
    // "disable-editing" in the map "left" or "right" of the settings.
    virtual SessionRecord childRecord(const SessionRecord& child) const { return child; }
    // Of a folder session: what it remembers for its file sessions.
    void setChildSettings(const QVariantMap& childSettings);
    // The session as it is now counts as saved.
    void markUnchanged();
    bool isSessionChanged() const;

    // The tab's text, and the first part of the window's title.
    virtual QString title() const;
    virtual QString windowCaption() const;

    // The status bar's segments; none: no status bar.
    virtual QList<StatusText> statusTexts() const { return {}; }

    virtual bool isModified() const { return false; }
    // Asks Save, Discard or Cancel when modified; overridden where more is asked.
    virtual CloseAnswer queryClose();

    std::optional<CommandState> commandState(const QString& id) const override;
    bool runCommand(const QString& id, bool checked) override;
    void fillCommandMenu(const QString& id, QMenu& menu) override;
    QWidget* createToolbarWidget(const QString& id, QWidget* parent) override;

signals:
    void titleChanged();
    // The files on disk were compared by the rules of the session; unsaved edits do not count.
    void filesCompared(chrono_compare::FilesCompared result);
    void statusTextsChanged();
    void commandsChanged();   // the state of commands, not which ones there are
    void closeRequested();    // the view wants its tab closed, with the usual questions
    void closeDecided(bool close); // after CloseAnswer::Later

protected:
    // Answers Close when saved, Stay when that failed, Later when it runs on another thread.
    virtual CloseAnswer saveBeforeClose() { return CloseAnswer::Stay; }

private:
    const SessionType m_type;
    FrameServices& m_services;
    SessionRecord m_record;
    SessionRecord m_unchanged;
    QPointer<SessionView> m_parentView;
};

} // namespace chrono_compare
