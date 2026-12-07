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

#include "frame/session_view_registry.h"

// --- Version ------------------------------------------------------------
// session_view_registry.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Asked whether a type has a settings editor
// v0.0.5: Initial release

namespace chrono_compare {

SessionViewRegistry& SessionViewRegistry::instance()
{
    static SessionViewRegistry registry;
    return registry;
}

void SessionViewRegistry::add(SessionType type, SessionViewFactory factory)
{
    m_factories.insert(type, std::move(factory));
}

bool SessionViewRegistry::isAvailable(SessionType type) const
{
    return m_factories.contains(type);
}

SessionView* SessionViewRegistry::createView(SessionType type, FrameServices& services, QWidget* parent) const
{
    const auto factory = m_factories.constFind(type);
    return factory == m_factories.constEnd() ? nullptr : factory->createView(services, parent);
}

bool SessionViewRegistry::hasSettingsEditor(SessionType type) const
{
    const auto factory = m_factories.constFind(type);
    return factory != m_factories.constEnd() && factory->createSettingsEditor;
}

SessionSettingsEditor* SessionViewRegistry::createSettingsEditor(SessionType type, QWidget* parent) const
{
    const auto factory = m_factories.constFind(type);
    if (factory == m_factories.constEnd() || !factory->createSettingsEditor) {
        return nullptr;
    }
    return factory->createSettingsEditor(parent);
}

} // namespace chrono_compare
