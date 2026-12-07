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

#include "folders/folder_format_list.h"

#include "formats/file_format_store.h"
#include "sessions/settings_folder.h"
#include "settings/scaled_sizes.h"

#include <QFutureWatcher>
#include <QHeaderView>
#include <QtConcurrentRun>

// --- Version ------------------------------------------------------------
// folder_format_list.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.13: Initial release

namespace chrono_compare {

namespace {

constexpr int nameWidth = 200;
constexpr int idRole = Qt::UserRole;
constexpr int enabledRole = Qt::UserRole + 1;

} // namespace

FolderFormatList::FolderFormatList(QWidget* parent)
    : QTreeWidget(parent)
{
    setHeaderLabels({tr("Name"), tr("Mask")});
    setRootIsDecorated(false);
    setUniformRowHeights(true);
    setScaledSection(header(), 0, nameWidth);
    connect(this, &QTreeWidget::itemChanged, this, &FolderFormatList::takeChange);
    auto* watcher = new QFutureWatcher<StoredFileFormats>(this);
    connect(watcher, &QFutureWatcher<StoredFileFormats>::finished, this, [this, watcher] {
        m_formats = watcher->result().formats;
        watcher->deleteLater();
        fill();
    });
    watcher->setFuture(QtConcurrent::run(loadFileFormats, settingsFolder()));
}

void FolderFormatList::setOverrides(const QHash<QString, bool>& overrides)
{
    m_overrides = overrides;
    fill();
}

void FolderFormatList::fill()
{
    const QSignalBlocker blocker(this);
    clear();
    for (const FileFormat& format : std::as_const(m_formats)) {
        auto* item = new QTreeWidgetItem(this, {format.name, format.mask});
        item->setData(0, idRole, format.id);
        item->setData(0, enabledRole, format.enabled);
        item->setCheckState(0, m_overrides.value(format.id, format.enabled) ? Qt::Checked : Qt::Unchecked);
        showDifference(item);
    }
}

void FolderFormatList::takeChange(QTreeWidgetItem* item)
{
    const QString id = item->data(0, idRole).toString();
    const bool isOn = item->checkState(0) == Qt::Checked;
    if (isOn == item->data(0, enabledRole).toBool()) {
        m_overrides.remove(id);
    } else {
        m_overrides.insert(id, isOn);
    }
    const QSignalBlocker blocker(this);
    showDifference(item);
}

void FolderFormatList::showDifference(QTreeWidgetItem* item)
{
    QFont font = this->font();
    font.setBold(m_overrides.contains(item->data(0, idRole).toString()));
    item->setFont(0, font);
}

} // namespace chrono_compare
