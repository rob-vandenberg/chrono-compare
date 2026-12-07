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

#include "picturecompare/section_picture_colors.h"

#include "frame/window_manager.h"
#include "settings/section_file_view_colors.h"
#include "settings/settings_section_registry.h"

#include <QCheckBox>
#include <QLabel>
#include <QTreeWidget>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// section_picture_colors.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

const SettingsSectionRegistrar<PictureColorsSection> registrar(QStringLiteral("picture-compare-colors"),
                                                               QT_TRANSLATE_NOOP("SettingsSections",
                                                                                 "Colors: Picture Compare"),
                                                               440);

enum Element { General, Group, Same, Different, Similar };

} // namespace

PictureColorsSection::PictureColorsSection(const SettingsContext& context)
    : m_settings(context.windows.settings())
    , m_tree(new QTreeWidget)
    , m_label(new QLabel(tr("Background:")))
    , m_color(new ColorChoice)
    , m_checkerboard(new QCheckBox(tr("Show transparency as checkerboarding")))
{
    addHeading(tr("Colors of Picture Compare"));
    m_tree->setHeaderHidden(true);
    m_color->setDefaultAllowed(false);
    auto* right = new QVBoxLayout;
    right->addWidget(m_label);
    right->addWidget(m_color);
    right->addWidget(m_checkerboard);
    right->addStretch(1);
    auto* top = new QHBoxLayout;
    top->addWidget(m_tree, 3);
    top->addLayout(right, 2);
    rows()->addWidget(new QLabel(tr("Elements:")));
    rows()->addLayout(top, 1);
    fillHeight();
    const auto add = [](auto* parent, const QString& text, Element element) {
        auto* item = new QTreeWidgetItem(parent, {text});
        item->setData(0, Qt::UserRole, element);
        return item;
    };
    QTreeWidgetItem* general = add(m_tree, tr("General"), General);
    QTreeWidgetItem* group = add(m_tree, tr("Tolerance mode colors"), Group);
    add(group, tr("Same pixels"), Same);
    add(group, tr("Different pixels"), Different);
    add(group, tr("Similar pixels"), Similar);
    group->setExpanded(true);
    m_tree->setCurrentItem(general);
    connect(m_tree, &QTreeWidget::currentItemChanged, this, &PictureColorsSection::showCurrent);
    connect(m_color, &ColorChoice::picked, this, [this] {
        if (QColor* color = current()) {
            *color = m_color->color();
        }
    });
    connect(m_checkerboard, &QCheckBox::toggled, this, [this](bool checked) { m_colors.checkerboard = checked; });
}

QColor* PictureColorsSection::current()
{
    const QTreeWidgetItem* item = m_tree->currentItem();
    switch (item == nullptr ? Group : Element(item->data(0, Qt::UserRole).toInt())) {
    case General:
        return &m_colors.background;
    case Same:
        return &m_colors.same;
    case Different:
        return &m_colors.different;
    case Similar:
        return &m_colors.similar;
    case Group:
        break;
    }
    return nullptr;
}

void PictureColorsSection::showCurrent()
{
    QColor* color = current();
    m_label->setVisible(color != nullptr);
    m_color->setVisible(color != nullptr);
    if (color != nullptr) {
        m_color->setColor(*color, *color);
    }
    m_checkerboard->setVisible(color == &m_colors.background);
    m_checkerboard->setChecked(m_colors.checkerboard);
}

void PictureColorsSection::load()
{
    m_colors = PictureColors::load(m_settings);
    showCurrent();
}

void PictureColorsSection::apply()
{
    m_colors.save(m_settings);
    PictureColorsNotifier::instance().notify();
}

void PictureColorsSection::showDefaults()
{
    m_colors = {};
    showCurrent();
}

} // namespace chrono_compare
