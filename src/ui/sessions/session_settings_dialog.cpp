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


#include "sessions/session_settings_dialog.h"

#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "sessions/child_session_settings.h"
#include "sessions/session_settings_tabs.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// session_settings_dialog.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.13: A tab can be shown first; defaults without what belongs to one session
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

constexpr QSize firstSize(560, 560);

} // namespace

bool SessionSettingsDialog::isAvailable(SessionType type)
{
    return SessionViewRegistry::instance().hasSettingsEditor(type);
}

SessionSettingsDialog::SessionSettingsDialog(SessionView& view, QWidget* parent)
    : QDialog(parent)
    , m_view(&view)
    , m_editor(SessionViewRegistry::instance().createSettingsEditor(view.type(), this))
    , m_scope(new QComboBox)
{
    setWindowTitle(tr("Session Settings - %1").arg(sessionTypeCaption(view.type())));
    const auto addScope = [this](const QString& text, SettingsScope scope) {
        m_scope->addItem(text, static_cast<int>(scope));
    };
    addScope(tr("Use for this view only"), SettingsScope::ThisView);
    if (view.parentView() != nullptr) {
        addScope(tr("Use for these files within parent session"), SettingsScope::TheseFiles);
        addScope(tr("Use for all files within parent session"), SettingsScope::AllFiles);
    }
    addScope(tr("Update session defaults"), SettingsScope::Defaults);
    // The parent can be closed while this is open.
    if (SessionView* parentView = view.parentView()) {
        connect(parentView, &QObject::destroyed, this, [this] {
            for (const SettingsScope scope : {SettingsScope::TheseFiles, SettingsScope::AllFiles}) {
                m_scope->removeItem(m_scope->findData(static_cast<int>(scope)));
            }
        });
    }
    connect(&view, &QObject::destroyed, this, &QDialog::reject);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &SessionSettingsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    auto* bottom = new QHBoxLayout;
    bottom->addWidget(m_scope);
    bottom->addStretch(1);
    bottom->addWidget(buttons);
    auto* layout = new QVBoxLayout(this);
    if (auto* tabs = qobject_cast<SessionSettingsTabs*>(m_editor)) {
        tabs->showSpecs();
    }
    if (m_editor != nullptr) {
        m_editor->load(view.sessionRecord());
        layout->addWidget(m_editor, 1);
    }
    layout->addLayout(bottom);
    setScaledWindowSize(this, firstSize.expandedTo(sizeHint() * 100 / programScale()));
}

void SessionSettingsDialog::showTab(int index)
{
    if (auto* tabs = qobject_cast<SessionSettingsTabs*>(m_editor)) {
        tabs->showTab(index);
    }
}

void SessionSettingsDialog::accept()
{
    if (m_view != nullptr && m_editor != nullptr) {
        SessionRecord record = m_view->sessionRecord();
        m_editor->store(record);
        m_view->applyRecord(record);
        const auto scope = static_cast<SettingsScope>(m_scope->currentData().toInt());
        SessionView* parentView = m_view->parentView();
        if (scope == SettingsScope::Defaults) {
            // Without what belongs to this session alone.
            SessionRecord defaults;
            defaults.type = record.type;
            defaults.settings = record.settings;
            m_view->services().sessionStore().setDefaults(record.type, defaults);
        } else if (scope != SettingsScope::ThisView && parentView != nullptr) {
            SessionRecord parentRecord = parentView->sessionRecord();
            if (scope == SettingsScope::TheseFiles) {
                rememberForTheseFiles(parentRecord, record);
            } else {
                rememberForAllFiles(parentRecord, record);
            }
            parentView->setChildSettings(parentRecord.childSettings);
        }
    }
    QDialog::accept();
}

} // namespace chrono_compare
