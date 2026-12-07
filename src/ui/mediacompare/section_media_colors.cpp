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

#include "mediacompare/section_media_colors.h"

#include "frame/window_manager.h"
#include "mediacompare/media_view_options.h"
#include "settings/exact_font.h"
#include "settings/settings_section_registry.h"
#include "text/text_view_options.h"

#include <QColorDialog>
#include <QEvent>
#include <QHBoxLayout>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QStyle>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// section_media_colors.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

const SettingsSectionRegistrar<MediaColorsSection> registrar(
    QStringLiteral("media-colors"), QT_TRANSLATE_NOOP("SettingsSections", "Colors, Fonts: Media Compare"), 440);

} // namespace

MediaColorsSection::MediaColorsSection(const SettingsContext& context)
    : m_windows(context.windows)
    , m_elements(new QListWidget)
    , m_color(new QPushButton(tr("&Color...")))
    , m_standard(new QPushButton(tr("&Standard Color")))
{
    addHeading(tr("Colors and Font of Media Compare"));
    auto* font = new QPushButton(tr("&Listing Font..."));
    auto* side = new QVBoxLayout;
    side->addWidget(m_color);
    side->addWidget(m_standard);
    side->addStretch();
    side->addWidget(font);
    auto* area = new QHBoxLayout;
    area->addWidget(m_elements, 1);
    area->addLayout(side);
    rows()->addLayout(area, 1);
    fillHeight();
    for (const MediaColorElement& element : mediaColorElements()) {
        m_elements->addItem(tr(element.caption));
    }
    m_elements->setCurrentRow(0);
    connect(m_elements, &QListWidget::currentRowChanged, this, &MediaColorsSection::showCurrent);
    connect(m_elements, &QListWidget::itemActivated, this, &MediaColorsSection::chooseColor);
    connect(m_color, &QPushButton::clicked, this, &MediaColorsSection::chooseColor);
    connect(m_standard, &QPushButton::clicked, this, [this] {
        const auto color = mediaColorElements().at(m_elements->currentRow()).color;
        m_colors.*color = MediaColors::standard(palette()).*color;
        showElements();
    });
    connect(font, &QPushButton::clicked, this, [this] {
        if (const std::optional<QFont> chosen = chooseFont(this, m_font, tr("Listing Font"))) {
            m_font = *chosen;
        }
    });
}

void MediaColorsSection::showElements()
{
    for (int row = 0; row < m_elements->count(); ++row) {
        const int side = style()->pixelMetric(QStyle::PM_SmallIconSize);
        QPixmap swatch(side, side);
        swatch.fill(m_colors.*mediaColorElements().at(row).color);
        m_elements->item(row)->setIcon(swatch);
    }
    showCurrent();
}

void MediaColorsSection::showCurrent()
{
    const int row = m_elements->currentRow();
    m_color->setEnabled(row >= 0);
    const auto color = mediaColorElements().at(std::max(0, row)).color;
    m_standard->setEnabled(row >= 0 && m_colors.*color != MediaColors::standard(palette()).*color);
}

void MediaColorsSection::chooseColor()
{
    const int row = m_elements->currentRow();
    if (row < 0) {
        return;
    }
    const auto element = mediaColorElements().at(row).color;
    const QColor color = QColorDialog::getColor(m_colors.*element, this, m_elements->item(row)->text());
    if (color.isValid()) {
        m_colors.*element = color;
        showElements();
    }
}

void MediaColorsSection::changeEvent(QEvent* event)
{
    SettingsSection::changeEvent(event);
    // The theme was changed on another page: these are the colors of the theme shown.
    if (event->type() == QEvent::PaletteChange) {
        m_colors = MediaColors::load(m_windows.settings(), palette());
        showElements();
    }
}

void MediaColorsSection::load()
{
    m_colors = MediaColors::load(m_windows.settings(), palette());
    m_font = MediaViewOptions::load(m_windows.settings()).font();
    showElements();
}

void MediaColorsSection::apply()
{
    m_colors.save(m_windows.settings(), palette());
    MediaViewOptions options = MediaViewOptions::load(m_windows.settings());
    options.setFont(m_font);
    options.save(m_windows.settings());
    TextViewOptionsNotifier::instance().notify();
}

void MediaColorsSection::showDefaults()
{
    m_colors = MediaColors::standard(palette());
    m_font = MediaViewOptions().font();
    showElements();
}

} // namespace chrono_compare
