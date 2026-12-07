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


#include "places/snapshot_dialog.h"

#include "settings/path_edit.h"
#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// snapshot_dialog.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare {

namespace {

QString keyOf(const char* name)
{
    return QStringLiteral("save-snapshot/") + QLatin1String(name);
}

} // namespace

SnapshotDialog::SnapshotDialog(const Setup& setup, QSettings& settings, QWidget* parent)
    : QDialog(parent)
    , m_setup(setup)
    , m_settings(settings)
    , m_folder(new PathEdit(PathEdit::Kind::Folder))
    , m_crcs(new QCheckBox(tr("&CRCs")))
    , m_archives(new QCheckBox(tr("&Archive contents")))
    , m_empty(new QCheckBox(tr("&Empty folders")))
    , m_links(new QCheckBox(tr("&Symbolic link targets")))
    , m_excluded(new QCheckBox(tr("&Items excluded by file filters")))
{
    setWindowTitle(tr("Save Snapshot"));
    m_folder->setObjectName(QStringLiteral("folder"));
    m_folder->setPath(setup.leftFolder.isEmpty() ? setup.rightFolder : setup.leftFolder);
    auto* label = new QLabel(tr("&Folder to save:"));
    label->setBuddy(m_folder);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(label);
    layout->addWidget(m_folder);
    if (setup.session) {
        auto* bases = new QHBoxLayout;
        const auto addBase = [this, bases](const QString& text, const QString& folder) {
            auto* button = new QPushButton(text);
            button->setAutoDefault(false);
            button->setEnabled(!folder.isEmpty());
            connect(button, &QPushButton::clicked, this, [this, folder] { m_folder->setPath(folder); });
            bases->addWidget(button);
        };
        addBase(tr("&Left base folder"), setup.leftFolder);
        addBase(tr("&Right base folder"), setup.rightFolder);
        bases->addStretch();
        layout->addLayout(bases);
    }
    auto* include = new QGroupBox(tr("Include"));
    auto* boxes = new QVBoxLayout(include);
    m_crcs->setChecked(settings.value(keyOf("crcs"), false).toBool());
    m_archives->setChecked(settings.value(keyOf("archive-contents"), false).toBool());
    m_empty->setChecked(settings.value(keyOf("empty-folders"), true).toBool());
    m_links->setChecked(settings.value(keyOf("link-targets"), false).toBool());
    m_excluded->setChecked(settings.value(keyOf("excluded-items"), false).toBool());
    for (QCheckBox* box : {m_crcs, m_archives, m_empty, m_links}) {
        boxes->addWidget(box);
    }
    boxes->addWidget(m_excluded);
    m_excluded->setVisible(setup.session.has_value());
    layout->addWidget(include);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        store();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addStretch();
    layout->addWidget(buttons);
    const auto enable = [this, buttons] {
        buttons->button(QDialogButtonBox::Ok)->setEnabled(QDir::isAbsolutePath(m_folder->path()));
    };
    for (QLineEdit* edit : m_folder->findChildren<QLineEdit*>()) {
        connect(edit, &QLineEdit::textChanged, this, enable);
    }
    enable();
    setScaledMinimumWidth(this, 460);
}

void SnapshotDialog::store()
{
    m_settings.setValue(keyOf("crcs"), m_crcs->isChecked());
    m_settings.setValue(keyOf("archive-contents"), m_archives->isChecked());
    m_settings.setValue(keyOf("empty-folders"), m_empty->isChecked());
    m_settings.setValue(keyOf("link-targets"), m_links->isChecked());
    m_settings.setValue(keyOf("excluded-items"), m_excluded->isChecked());
}

SnapshotRequest SnapshotDialog::request() const
{
    SnapshotRequest request;
    request.folder = QDir::cleanPath(m_folder->path());
    request.crcs = m_crcs->isChecked();
    request.archiveContents = m_archives->isChecked();
    request.emptyFolders = m_empty->isChecked();
    request.linkTargets = m_links->isChecked();
    if (m_setup.session && !m_excluded->isChecked()) {
        request.filters = m_setup.session;
    }
    return request;
}

} // namespace chrono_compare
