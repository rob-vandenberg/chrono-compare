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

#include <QHash>

#include <functional>

// --- Version ------------------------------------------------------------
// session_view_registry.h 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Asked whether a type has a settings editor
// v0.0.5: Initial release

namespace chrono_compare {

// The editor of a session's settings in the Home view's management panel and
// in the Session Settings dialog.
class SessionSettingsEditor : public QWidget
{
    Q_OBJECT

public:
    using QWidget::QWidget;
    virtual void load(const SessionRecord& record) = 0;
    virtual void store(SessionRecord& record) const = 0;
};

struct SessionViewFactory
{
    std::function<SessionView*(FrameServices& services, QWidget* parent)> createView;
    std::function<SessionSettingsEditor*(QWidget* parent)> createSettingsEditor; // may be left out
};

// The session types that are built, each put here from its own file.
class SessionViewRegistry
{
public:
    static SessionViewRegistry& instance();

    void add(SessionType type, SessionViewFactory factory);
    bool isAvailable(SessionType type) const;
    SessionView* createView(SessionType type, FrameServices& services, QWidget* parent) const;
    bool hasSettingsEditor(SessionType type) const;
    SessionSettingsEditor* createSettingsEditor(SessionType type, QWidget* parent) const;

private:
    QHash<SessionType, SessionViewFactory> m_factories;
};

// In the file of a session type:
//   static const SessionViewRegistrar<TextCompareView> registrar(SessionType::TextCompare);
// The view's constructor takes (FrameServices&, QWidget* parent).
template <typename View>
class SessionViewRegistrar
{
public:
    explicit SessionViewRegistrar(SessionType type,
                                  std::function<SessionSettingsEditor*(QWidget*)> createSettingsEditor = {})
    {
        SessionViewRegistry::instance().add(
            type, {[](FrameServices& services, QWidget* parent) -> SessionView* { return new View(services, parent); },
                   std::move(createSettingsEditor)});
    }
};

} // namespace chrono_compare
