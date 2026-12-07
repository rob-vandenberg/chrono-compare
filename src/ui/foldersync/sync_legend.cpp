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

#include "foldersync/sync_legend.h"

#include "frame/command_icon.h"
#include "frame/icon_label.h"

#include <QGridLayout>
#include <QLabel>

// --- Version ------------------------------------------------------------
// sync_legend.cpp 0.1.21

// --- Version history ----------------------------------------------------
// v0.1.21: The picture follows the theme
// v0.0.13: Initial release

namespace chrono_compare {

namespace {

constexpr int legendIcon = 16;

} // namespace

SyncLegend::SyncLegend(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Legend"));
    setAttribute(Qt::WA_DeleteOnClose);
    auto* layout = new QGridLayout(this);
    int row = 0;
    const auto add = [&](const char* icon, const QString& text) {
        auto* picture = new IconLabel;
        picture->setIcon(artIcon(QString::fromLatin1(icon)), legendIcon);
        layout->addWidget(picture, row, 0);
        layout->addWidget(new QLabel(text), row++, 1);
    };
    add("sync-copy-left", tr("Right file will be copied to the left"));
    add("sync-copy-right", tr("Left file will be copied to the right"));
    add("sync-move-left", tr("Right file will be moved to the left"));
    add("sync-move-right", tr("Left file will be moved to the right"));
    add("sync-delete", tr("File on that side will be deleted"));
    add("sync-prompt", tr("Files will be left alone unless you pick an override from the Actions menu"));
    add("sync-folder-copy-left", tr("Right folder contains files that will be copied to the left"));
    add("sync-folder-copy-right", tr("Left folder contains files that will be copied to the right"));
    add("sync-folder-delete", tr("Folder on that side contains files that will be deleted"));
    add("sync-folder-copy-delete-right",
        tr("Left folder contains files that will be copied to the right and files that will be deleted"));
    add("sync-folder-copy-delete-left",
        tr("Right folder contains files that will be copied to the left and files that will be deleted"));
    layout->setColumnStretch(1, 1);
}

} // namespace chrono_compare
