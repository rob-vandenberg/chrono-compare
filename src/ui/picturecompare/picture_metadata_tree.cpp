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

#include "picturecompare/picture_metadata_tree.h"

#include "hex/hex_colors.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"

#include <QEvent>
#include <QHeaderView>

// --- Version ------------------------------------------------------------
// picture_metadata_tree.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

constexpr int nameWidth = 130;
constexpr int valueWidth = 110;

} // namespace

PictureMetadataTree::PictureMetadataTree(QWidget* parent)
    : QTreeWidget(parent)
{
    setColumnCount(3);
    setHeaderLabels({tr("Metadata"), tr("Left Side"), tr("Right Side")});
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setUniformRowHeights(true);
    setAllColumnsShowFocus(true);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    header()->setStretchLastSection(true);
    setScaledSection(header(), 0, nameWidth);
    setScaledSection(header(), 1, valueWidth);
    whenScaled(this, [this] { showFont(); });
}

void PictureMetadataTree::setRows(const QList<PictureMetadataRow>& rows)
{
    m_rows = rows;
    showRows();
}

void PictureMetadataTree::setOptions(const PictureViewOptions& options)
{
    m_options = options;
    showFont();
    showRows();
}

void PictureMetadataTree::showFont()
{
    setFont(scaledFont(m_options.font()));
}

QString PictureMetadataTree::shown(const QString& text) const
{
    QString line = text;
    if (m_options.visibleWhitespace) {
        line.replace(QLatin1Char(' '), QChar(0x00b7)).replace(QLatin1Char('\t'), QChar(0x2192));
    }
    return line.replace(QLatin1Char('\n'), m_options.visibleWhitespace ? QChar(0x00b6) : QLatin1Char(' '));
}

void PictureMetadataTree::showRows()
{
    QSet<QString> collapsed;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        if (!topLevelItem(i)->isExpanded()) {
            collapsed.insert(topLevelItem(i)->text(0));
        }
    }
    clear();
    const HexColors colors = HexColors::forPalette(palette());
    QHash<QString, QTreeWidgetItem*> groups;
    for (const PictureMetadataRow& row : std::as_const(m_rows)) {
        QTreeWidgetItem*& group = groups[row.group];
        if (group == nullptr) {
            group = new QTreeWidgetItem(this, {row.group});
            group->setExpanded(!collapsed.contains(row.group));
        }
        auto* item = new QTreeWidgetItem(group, {row.name, shown(row.left), shown(row.right)});
        item->setToolTip(1, row.left);
        item->setToolTip(2, row.right);
        for (int column = 0; row.isDifferent && column < 3; ++column) {
            item->setForeground(column, column == 0 ? colors.text : colors.differenceText);
            item->setBackground(column, colors.differenceBackground);
        }
    }
}

QString PictureMetadataTree::selectedText() const
{
    QStringList lines;
    for (QTreeWidgetItemIterator it(const_cast<PictureMetadataTree*>(this)); *it != nullptr; ++it) {
        if ((*it)->isSelected()) {
            lines.append((*it)->parent() == nullptr
                             ? (*it)->text(0)
                             : QStringList{(*it)->text(0), (*it)->toolTip(1), (*it)->toolTip(2)}.join(QLatin1Char('\t')));
        }
    }
    return lines.join(QLatin1Char('\n'));
}

void PictureMetadataTree::changeEvent(QEvent* event)
{
    QTreeWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange) {
        showRows();
    }
}

void PictureMetadataTree::focusInEvent(QFocusEvent* event)
{
    QTreeWidget::focusInEvent(event);
    emit focused();
}

} // namespace chrono_compare
