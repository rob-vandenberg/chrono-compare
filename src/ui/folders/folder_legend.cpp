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

#include "folders/folder_legend.h"

#include <QGridLayout>
#include <QLabel>

// --- Version ------------------------------------------------------------
// folder_legend.cpp 0.0.10

// --- Version history ----------------------------------------------------
// v0.0.10: Initial release

namespace chrono_compare {

namespace {

constexpr int legendIcon = 16;

} // namespace

FolderLegend::FolderLegend(const FolderColorScheme& scheme, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Legend"));
    setAttribute(Qt::WA_DeleteOnClose);
    auto* layout = new QGridLayout(this);
    FolderIcons icons;
    int row = 0;
    const auto caption = [&](const QString& text) {
        auto* label = new QLabel(text);
        QFont bold = label->font();
        bold.setBold(true);
        label->setFont(bold);
        layout->addWidget(label, row++, 0, 1, 2);
    };
    const auto folder = [&](const FolderIcon& icon, const QString& text) {
        auto* picture = new QLabel;
        picture->setPixmap(icons.pixmap(icon, legendIcon, devicePixelRatioF()));
        layout->addWidget(picture, row, 0);
        layout->addWidget(new QLabel(text), row++, 1);
    };
    const auto file = [&](const QColor& color, const QString& text) {
        auto* label = new QLabel(QStringLiteral("▪ ") + text);
        QPalette palette = label->palette();
        palette.setColor(QPalette::WindowText, color);
        label->setPalette(palette);
        layout->addWidget(label, row++, 0, 1, 2);
    };
    caption(tr("Files"));
    file(scheme.same, tr("Same"));
    file(scheme.newer, tr("Newer or different"));
    file(scheme.older, tr("Older or not compared"));
    file(scheme.orphan, tr("Orphan: does not exist on the other side"));
    file(scheme.filteredOut, tr("Filtered out"));
    caption(tr("Folders"));
    const auto icon = [](const QList<QColor>& colors) {
        FolderIcon made;
        for (const QColor& color : colors) {
            made.colors.append(folderIconColor(color));
        }
        return made;
    };
    folder(icon({scheme.same}), tr("Holds only the same files"));
    folder(icon({scheme.newer}), tr("Holds newer or different files"));
    folder(icon({scheme.older}), tr("Holds older files"));
    folder(icon({scheme.orphan}), tr("Holds orphans"));
    folder(icon({scheme.newer, scheme.older}), tr("Holds newer or different, and older files"));
    folder(icon({scheme.newer, scheme.orphan}), tr("Holds newer or different files, and orphans"));
    folder(icon({scheme.orphan, scheme.older}), tr("Holds older files, and orphans"));
    folder(icon({scheme.newer, scheme.orphan, scheme.older}), tr("Holds newer or different, older, and orphans"));
    FolderIcon notScanned;
    notScanned.colors.append(scheme.notScanned.rgb());
    folder(notScanned, tr("Not scanned"));
    FolderIcon hollow;
    hollow.isHollow = true;
    folder(hollow, tr("Being scanned"));
    FolderIcon link = icon({scheme.same});
    link.isLink = true;
    folder(link, tr("Symbolic link"));
    FolderIcon error = icon({scheme.same});
    error.hasError = true;
    folder(error, tr("Could not be read"));
    layout->setColumnStretch(1, 1);
}

} // namespace chrono_compare
