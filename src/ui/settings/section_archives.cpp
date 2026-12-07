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


#include "settings/section_archives.h"

#include "frame/window_manager.h"
#include "places/archive_types.h"
#include "places/place_services.h"
#include "settings/scaled_sizes.h"
#include "settings/settings_section_registry.h"

#include <QHeaderView>
#include <QLabel>
#include <QStyledItemDelegate>
#include <QTreeWidget>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// section_archives.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Initial release

namespace chrono_compare {

namespace {

constexpr int nameColumn = 0;
constexpr int maskColumn = 1;

const SettingsSectionRegistrar<ArchivesSection> registrar(QStringLiteral("archives"),
                                                          QT_TRANSLATE_NOOP("SettingsSections", "Archive Types"), 850);

// The names of the kinds stay as they are.
class MaskDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        return index.column() == maskColumn ? QStyledItemDelegate::createEditor(parent, option, index) : nullptr;
    }
};

} // namespace

ArchivesSection::ArchivesSection(const SettingsContext& context)
    : m_settings(context.windows.settings())
    , m_types(new QTreeWidget)
{
    addHeading(tr("Archive Types"));
    auto* note = new QLabel(tr("The file types of each kind of archive, separated by semicolons. A kind without file "
                               "types is not opened."));
    note->setWordWrap(true);
    rows()->addWidget(note);
    m_types->setObjectName(QStringLiteral("archive-types"));
    m_types->setColumnCount(2);
    m_types->setHeaderLabels({tr("Name"), tr("Mask")});
    m_types->setRootIsDecorated(false);
    m_types->setUniformRowHeights(true);
    m_types->setItemDelegate(new MaskDelegate(m_types));
    m_types->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed
                             | QAbstractItemView::AnyKeyPressed | QAbstractItemView::SelectedClicked);
    setScaledSection(m_types->header(), nameColumn, 200);
    // A click on the name is meant for the mask: there is nothing else to edit.
    connect(m_types, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* item, int column) {
        if (column == nameColumn) {
            m_types->editItem(item, maskColumn);
        }
    });
    rows()->addWidget(m_types, 1);
    fillHeight();
}

void ArchivesSection::show(const QMap<QString, QString>& masks)
{
    m_types->clear();
    const places::ArchiveTypes types = places::ArchiveTypes::withMasks(masks);
    for (const places::ArchiveType& type : types.types()) {
        auto* item = new QTreeWidgetItem(m_types, {type.name, type.mask});
        item->setData(nameColumn, Qt::UserRole, type.id);
        item->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);
    }
    // The names stay in view.
    m_types->setAutoScroll(false);
    m_types->setCurrentItem(m_types->topLevelItem(0), maskColumn);
    m_types->setAutoScroll(true);
}

void ArchivesSection::load()
{
    show(places::ArchiveTypes::current()->changedMasks());
}

void ArchivesSection::apply()
{
    QMap<QString, QString> masks;
    for (int row = 0; row < m_types->topLevelItemCount(); ++row) {
        const QTreeWidgetItem* item = m_types->topLevelItem(row);
        masks.insert(item->data(nameColumn, Qt::UserRole).toString(), item->text(maskColumn).simplified());
    }
    places::ArchiveTypes::setCurrent(places::ArchiveTypes::withMasks(masks));
    PlaceServices::saveArchiveTypes(m_settings);
}

void ArchivesSection::showDefaults()
{
    show({});
}

} // namespace chrono_compare
