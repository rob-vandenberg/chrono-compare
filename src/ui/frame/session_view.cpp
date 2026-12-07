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

#include "frame/session_view.h"

#include "sessions/session_json.h"

#include <QMessageBox>

// --- Version ------------------------------------------------------------
// session_view.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Settings taken over, saved sessions, changed sessions
// v0.0.5: Initial release

namespace chrono_compare {

SessionView::SessionView(SessionType type, FrameServices& services, QWidget* parent)
    : QWidget(parent)
    , m_type(type)
    , m_services(services)
{
    m_record.type = type;
}

void SessionView::openRecord(const SessionRecord& record)
{
    m_record = record;
    emit titleChanged();
}

void SessionView::applyRecord(const SessionRecord& record)
{
    m_record = record;
    emit titleChanged();
}

void SessionView::setSaved(const QString& storeId, const QString& name)
{
    m_record.storeId = storeId;
    m_record.name = name;
    emit titleChanged();
    emit commandsChanged();
}

void SessionView::setChildSettings(const QVariantMap& childSettings)
{
    m_record.childSettings = childSettings;
}

void SessionView::markUnchanged()
{
    m_unchanged = sessionRecord();
    // What can be saved and locked goes by the record.
    emit commandsChanged();
}

bool SessionView::isSessionChanged() const
{
    return !isSameSession(sessionRecord(), m_unchanged);
}

QString SessionView::title() const
{
    return sessionTitle(sessionRecord());
}

QString SessionView::windowCaption() const
{
    const QString caption = sessionTypeCaption(m_type);
    const QString text = title();
    return text == caption ? caption : QStringLiteral("%1 - %2").arg(text, caption);
}

CloseAnswer SessionView::queryClose()
{
    if (!isModified()) {
        return CloseAnswer::Close;
    }
    const auto answer = QMessageBox::warning(
        this, tr("Save Changes"), tr("%1 has changes that are not saved. Save them?").arg(title()),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (answer == QMessageBox::Save) {
        return saveBeforeClose();
    }
    return answer == QMessageBox::Discard ? CloseAnswer::Close : CloseAnswer::Stay;
}

std::optional<CommandState> SessionView::commandState(const QString&) const
{
    return std::nullopt;
}

bool SessionView::runCommand(const QString&, bool)
{
    return false;
}

void SessionView::fillCommandMenu(const QString&, QMenu&) {}

QWidget* SessionView::createToolbarWidget(const QString&, QWidget*)
{
    return nullptr;
}

} // namespace chrono_compare
