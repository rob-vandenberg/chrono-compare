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


#include "settings/section_backups.h"

#include "files/backup_options.h"
#include "frame/window_manager.h"
#include "settings/path_edit.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "settings/settings_section_registry.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QGridLayout>
#include <QLabel>
#include <QRadioButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// section_backups.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

const SettingsSectionRegistrar<BackupsSection> registrar(QStringLiteral("backups"),
                                                         QT_TRANSLATE_NOOP("SettingsSections", "Backups"), 600);

} // namespace

BackupsSection::BackupsSection(const SettingsContext& context)
    : m_windows(context.windows)
    , m_beforeCopy(new QCheckBox(tr("Backup files before copy")))
    , m_beforeSave(new QCheckBox(tr("Backup files before save")))
    , m_namingArea(new QWidget)
    , m_naming(new QButtonGroup(this))
    , m_folder(new PathEdit(PathEdit::Kind::Folder))
{
    addHeading(tr("Backups"));
    rows()->addWidget(m_beforeCopy);
    rows()->addWidget(m_beforeSave);
    addScaledSpacing(rows(), QFontMetrics(programFontAtFullSize()).height() / 2);

    auto* grid = new QGridLayout(m_namingArea);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->addWidget(new QLabel(tr("Backup \"abc.txt\" as:")), 0, 0, 1, 3);
    const auto add = [&](BackupNaming naming, const QString& text, int row, int column, int columns = 1) {
        auto* button = new QRadioButton(text);
        m_naming->addButton(button, static_cast<int>(naming));
        grid->addWidget(button, row, column, 1, columns);
    };
    add(BackupNaming::TildeExtension, QStringLiteral("abc.~txt"), 1, 0);
    add(BackupNaming::AppendTilde, QStringLiteral("abc.txt~"), 1, 1);
    add(BackupNaming::AppendBak, QStringLiteral("abc.txt.bak"), 1, 2);
    add(BackupNaming::PrependTilde, QStringLiteral("~abc.txt"), 2, 0);
    add(BackupNaming::ReplaceExtension, QStringLiteral("abc.bak"), 2, 1);
    add(BackupNaming::BakExtension, QStringLiteral("abc.bak.txt"), 2, 2);
    add(BackupNaming::OwnFolder, tr("abc.txt in this folder:"), 3, 0, 3);
    grid->addWidget(m_folder, 4, 0, 1, 3);
    rows()->addWidget(m_namingArea);

    connect(m_beforeCopy, &QCheckBox::toggled, this, &BackupsSection::updateEnabled);
    connect(m_beforeSave, &QCheckBox::toggled, this, &BackupsSection::updateEnabled);
    connect(m_naming, &QButtonGroup::idToggled, this, &BackupsSection::updateEnabled);
}

void BackupsSection::updateEnabled()
{
    m_namingArea->setEnabled(m_beforeCopy->isChecked() || m_beforeSave->isChecked());
    m_folder->setEnabled(m_naming->checkedId() == static_cast<int>(BackupNaming::OwnFolder));
}

void BackupsSection::show(const BackupSettings& backup)
{
    m_beforeCopy->setChecked(backup.beforeCopy);
    m_beforeSave->setChecked(backup.beforeSave);
    m_naming->button(static_cast<int>(backup.naming))->setChecked(true);
    m_folder->setPath(backup.folder);
    updateEnabled();
}

void BackupsSection::load()
{
    show(loadBackupSettings(m_windows.settings()));
}

void BackupsSection::apply()
{
    BackupSettings backup;
    backup.beforeCopy = m_beforeCopy->isChecked();
    backup.beforeSave = m_beforeSave->isChecked();
    backup.naming = static_cast<BackupNaming>(m_naming->checkedId());
    backup.folder = m_folder->path();
    saveBackupSettings(m_windows.settings(), backup);
}

void BackupsSection::showDefaults()
{
    show({});
}

} // namespace chrono_compare
