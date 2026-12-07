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

#include "foldermerge/merge_legend.h"

#include "frame/command_icon.h"
#include "frame/icon_label.h"

#include <QGridLayout>
#include <QLabel>

// --- Version ------------------------------------------------------------
// merge_legend.cpp 0.1.21

// --- Version history ----------------------------------------------------
// v0.1.21: The picture follows the theme
// v0.0.15: Initial release

namespace chrono_compare {

MergeLegend::MergeLegend(const FolderColorScheme& scheme, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Legend"));
    setAttribute(Qt::WA_DeleteOnClose);
    auto* layout = new QGridLayout(this);
    int row = 0;
    const auto color = [&](const QColor& shown, const QString& text) {
        auto* label = new QLabel(QStringLiteral("▪ ") + text);
        QPalette palette = label->palette();
        palette.setColor(QPalette::WindowText, shown);
        label->setPalette(palette);
        layout->addWidget(label, row++, 0, 1, 2);
    };
    const auto icon = [&](const char* name, const QString& text) {
        auto* picture = new IconLabel;
        picture->setIcon(artIcon(QString::fromLatin1(name)), 16);
        layout->addWidget(picture, row, 0);
        layout->addWidget(new QLabel(text), row++, 1);
    };
    color(scheme.unknown, tr("Unknown"));
    color(scheme.same, tr("Same"));
    color(scheme.leftChange, tr("Left change"));
    color(scheme.rightChange, tr("Right change"));
    color(scheme.mergeable, tr("Mergeable"));
    color(scheme.conflict, tr("Conflict"));
    icon("merge-automatic", tr("Automatic merge"));
    icon("merge-manual", tr("Manual merge required"));
    icon("merge-take-left", tr("Take left"));
    icon("merge-take-center", tr("Take center"));
    icon("merge-take-right", tr("Take right"));
    icon("merge-delete", tr("Delete"));
    layout->setColumnStretch(1, 1);
}

} // namespace chrono_compare
