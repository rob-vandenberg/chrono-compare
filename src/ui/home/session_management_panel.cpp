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

#include "home/session_management_panel.h"

#include "frame/command_icon.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// session_management_panel.cpp 0.0.5

// --- Version history ----------------------------------------------------
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

QStringList pathLabels(SessionType type)
{
    if (type == SessionType::FolderMerge || type == SessionType::TextMerge) {
        return {SessionManagementPanel::tr("Left:"), SessionManagementPanel::tr("Right:"),
                SessionManagementPanel::tr("Center:"), SessionManagementPanel::tr("Output:")};
    }
    return {SessionManagementPanel::tr("Left:"), SessionManagementPanel::tr("Right:")};
}

} // namespace

SessionManagementPanel::SessionManagementPanel(SessionStore& store, QWidget* parent)
    : QWidget(parent)
    , m_store(store)
    , m_pin(new QToolButton)
    , m_form(new QFormLayout)
    , m_editorArea(new QVBoxLayout)
    , m_apply(new QPushButton(tr("Apply")))
    , m_revert(new QPushButton(tr("Revert")))
{
    m_pin->setIcon(artIcon(QStringLiteral("command-pin")));
    m_pin->setToolTip(tr("Pin Session Management Panel"));
    m_pin->setCheckable(true);
    m_pin->setAutoRaise(true);
    auto* close = new QToolButton;
    close->setIcon(artIcon(QStringLiteral("command-close-tab")));
    close->setToolTip(tr("Close"));
    close->setAutoRaise(true);

    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("Session Management")), 1);
    top->addWidget(m_pin);
    top->addWidget(close);
    auto* buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(m_apply);
    buttons->addWidget(m_revert);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(top);
    layout->addLayout(m_form);
    layout->addLayout(m_editorArea, 1);
    layout->addLayout(buttons);

    connect(m_pin, &QToolButton::toggled, this, &SessionManagementPanel::pinToggled);
    connect(close, &QToolButton::clicked, this, &SessionManagementPanel::closeRequested);
    connect(m_apply, &QPushButton::clicked, this, &SessionManagementPanel::apply);
    connect(m_revert, &QPushButton::clicked, this, &SessionManagementPanel::fill);
    show(std::nullopt);
}

void SessionManagementPanel::setPinned(bool pinned)
{
    m_pin->setChecked(pinned);
}

void SessionManagementPanel::show(const std::optional<SessionRecord>& record)
{
    m_record = record;
    while (m_form->rowCount() > 0) {
        m_form->removeRow(0);
    }
    m_name = nullptr;
    m_paths.clear();
    delete m_editor;
    m_editor = nullptr;
    if (record) {
        // The defaults of a type have no name and no paths.
        if (!record->storeId.isEmpty()) {
            m_name = new QLineEdit;
            m_form->addRow(tr("Name:"), m_name);
            for (const QString& label : pathLabels(record->type)) {
                m_paths.append(new QLineEdit);
                m_form->addRow(label, m_paths.last());
            }
        }
        m_editor = SessionViewRegistry::instance().createSettingsEditor(record->type, this);
        if (m_editor != nullptr) {
            m_editorArea->addWidget(m_editor);
        }
        fill();
    }
    const bool editable = record && !record->locked && (m_name != nullptr || m_editor != nullptr);
    m_apply->setEnabled(editable);
    m_revert->setEnabled(editable);
}

void SessionManagementPanel::fill()
{
    if (m_name != nullptr) {
        m_name->setText(m_record->name);
        m_name->setPlaceholderText(sessionTitle(*m_record));
        m_name->setReadOnly(m_record->locked);
    }
    for (qsizetype index = 0; index < m_paths.size(); ++index) {
        m_paths.at(index)->setText(m_record->paths.value(index));
        m_paths.at(index)->setReadOnly(m_record->locked);
    }
    if (m_editor != nullptr) {
        m_editor->load(*m_record);
        m_editor->setEnabled(!m_record->locked);
    }
}

void SessionManagementPanel::apply()
{
    SessionRecord record = *m_record;
    if (m_name != nullptr) {
        record.name = m_name->text().trimmed();
        record.paths.clear();
        for (const QLineEdit* path : std::as_const(m_paths)) {
            record.paths.append(path->text());
        }
        // Paths at the end that are not filled in are not there.
        while (!record.paths.isEmpty() && record.paths.last().isEmpty()) {
            record.paths.removeLast();
        }
    }
    if (m_editor != nullptr) {
        m_editor->store(record);
    }
    if (record.storeId.isEmpty()) {
        m_store.setDefaults(record.type, record);
    } else {
        m_store.update(record.storeId, record);
    }
}

} // namespace chrono_compare
