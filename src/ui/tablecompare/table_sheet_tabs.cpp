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

#include "tablecompare/table_sheet_tabs.h"

#include "settings/program_scale.h"

#include <QPainter>
#include <QPixmap>

// --- Version ------------------------------------------------------------
// table_sheet_tabs.cpp 0.2.27

// --- Version history ----------------------------------------------------
// v0.2.27: Initial release

namespace chrono_compare {

TableSheetTabs::TableSheetTabs(TableDisplay& display, QWidget* parent)
    : QTabBar(parent)
    , m_display(display)
{
    setShape(QTabBar::RoundedSouth);
    setExpanding(false);
    setDrawBase(false);
    setUsesScrollButtons(true);
    setFocusPolicy(Qt::NoFocus);
    connect(&display, &TableDisplay::changed, this, &TableSheetTabs::showSheets);
    connect(this, &QTabBar::currentChanged, this, [this](int index) {
        if (!m_showing) {
            m_display.setSheet(index);
        }
    });
    hide();
}

void TableSheetTabs::setLook(const TableLook& look)
{
    m_look = look;
    showSheets();
}

void TableSheetTabs::showSheets()
{
    m_showing = true;
    const TableComparison& comparison = m_display.session().comparison();
    while (count() > int(comparison.size())) {
        removeTab(count() - 1);
    }
    while (count() < int(comparison.size())) {
        addTab(QString());
    }
    const int size = m_look.spotSize();
    for (int i = 0; i < count(); ++i) {
        const TableSheetComparison& sheet = comparison[size_t(i)];
        QString name = sheet.name;
        setTabText(i, name.replace(QLatin1Char('&'), QLatin1String("&&")));
        const DifferenceKind kind =
            m_display.session().hasBothSides() ? m_display.shown(sheet.kind()) : DifferenceKind::Same;
        const bool isOrphan = sheet.place.left < 0 || sheet.place.right < 0;
        QPixmap spot(size, size);
        spot.fill(m_look.spotColor(kind, isOrphan));
        setTabIcon(i, spot);
    }
    setIconSize(QSize(size, size));
    setCurrentIndex(m_display.sheet());
    setVisible(count() > 1);
    m_showing = false;
}

} // namespace chrono_compare
