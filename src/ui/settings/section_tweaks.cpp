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


#include "settings/section_tweaks.h"

#include "frame/window_manager.h"
#include "sessions/file_session_store.h"
#include "sessions/session_options.h"
#include "settings/path_edit.h"
#include "settings/settings_section_registry.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QSpinBox>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// section_tweaks.cpp 0.0.9

// --- Version history ----------------------------------------------------
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

constexpr int mostAutoSaved = 10000;

const SettingsSectionRegistrar<TweaksSection> registrar(QStringLiteral("tweaks"),
                                                        QT_TRANSLATE_NOOP("SettingsSections", "Tweaks"), 1100);

} // namespace

TweaksSection::TweaksSection(const SettingsContext& context)
    : m_context(context)
    , m_maximumAutoSaved(new QSpinBox)
    , m_sharedFile(new PathEdit(PathEdit::Kind::File))
{
    addHeading(tr("Metrics"));
    m_maximumAutoSaved->setRange(0, mostAutoSaved);
    auto* row = new QHBoxLayout;
    row->addWidget(m_maximumAutoSaved);
    row->addWidget(new QLabel(tr("max auto-saved sessions")), 1);
    rows()->addLayout(row);
    addSeparator();
    addHeading(tr("Shared Sessions File"));
    rows()->addWidget(m_sharedFile);
}

void TweaksSection::show(const SessionOptions& options)
{
    m_maximumAutoSaved->setValue(options.maximumAutoSaved);
    m_sharedFile->setPath(options.sharedFile);
}

void TweaksSection::load()
{
    show(SessionOptions::load(m_context.windows.settings()));
}

void TweaksSection::apply()
{
    SessionOptions options;
    options.maximumAutoSaved = m_maximumAutoSaved->value();
    options.sharedFile = m_sharedFile->path();
    options.save(m_context.windows.settings());
    m_context.sessions.setAutoSavedLimit(options.maximumAutoSaved);
    m_context.sessions.setSharedFile(options.sharedFile);
}

void TweaksSection::showDefaults()
{
    show({});
}

} // namespace chrono_compare
