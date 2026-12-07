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


#include "settings/section_general.h"

#include "frame/translated_texts.h"
#include "frame/window_manager.h"
#include "settings/appearance.h"
#include "settings/program_scale.h"
#include "settings/settings_section_registry.h"
#include "update/updater.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QRadioButton>
#include <QSettings>
#include <QSlider>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// section_general.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: Check for updates: Daily, Weekly, Monthly, Never
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

constexpr int marksEvery = 25;
constexpr int pageStep = 50;

const SettingsSectionRegistrar<GeneralSection> registrar(settings_sections::general,
                                                         QT_TRANSLATE_NOOP("SettingsSections", "General"), 100);

} // namespace

GeneralSection::GeneralSection(const SettingsContext& context)
    : m_appearance(context.appearance)
    , m_settings(context.windows.settings())
    , m_language(new QComboBox)
    , m_light(new QRadioButton(tr("Light")))
    , m_dark(new QRadioButton(tr("Dark")))
    , m_system(new QRadioButton(tr("Follow the system")))
    , m_scale(new QSlider(Qt::Horizontal))
    , m_updates(new QComboBox)
    , m_scaleText(new QLabel)
{
    addHeading(tr("Language"));
    for (const Appearance::Language& language : Appearance::languages()) {
        m_language->addItem(language.name, language.code);
    }
    auto* languageRow = new QHBoxLayout;
    languageRow->addWidget(m_language);
    languageRow->addStretch(1);
    rows()->addLayout(languageRow);
    addSeparator();

    addHeading(tr("Theme"));
    for (QRadioButton* button : {m_light, m_dark, m_system}) {
        rows()->addWidget(button);
    }
    addSeparator();

    addHeading(tr("UI Scaling"));
    m_scale->setRange(smallestProgramScale, largestProgramScale);
    m_scale->setTickInterval(marksEvery);
    m_scale->setTickPosition(QSlider::TicksAbove);
    m_scale->setSingleStep(programScaleStep);
    m_scale->setPageStep(pageStep);
    auto* scaleRow = new QHBoxLayout;
    scaleRow->addWidget(m_scale, 1);
    scaleRow->addWidget(m_scaleText);
    rows()->addLayout(scaleRow);
    addSeparator();

    // How often the program looks on GitHub by itself.
    addHeading(tr("Check for updates"));
    // Measured again when its words change: another language's are wider.
    m_updates->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    for (const CheckFrequency each :
         {CheckFrequency::Daily, CheckFrequency::Weekly, CheckFrequency::Monthly, CheckFrequency::Never}) {
        m_updates->addItem({}, static_cast<int>(each));
    }
    showTranslated(this, [this] {
        const QString frequencies[] = {tr("Daily"), tr("Weekly"), tr("Monthly"), tr("Never")};
        for (int index = 0; index < m_updates->count(); ++index) {
            m_updates->setItemText(index, frequencies[index]);
        }
        m_updates->updateGeometry();
    });
    auto* updatesRow = new QHBoxLayout;
    updatesRow->addWidget(m_updates);
    updatesRow->addStretch(1);
    rows()->addLayout(updatesRow);

    connect(m_light, &QRadioButton::clicked, this, [this] { m_appearance.setTheme(Theme::Light); });
    connect(m_dark, &QRadioButton::clicked, this, [this] { m_appearance.setTheme(Theme::Dark); });
    connect(m_system, &QRadioButton::clicked, this, [this] { m_appearance.setTheme(Theme::System); });
    connect(m_scale, &QSlider::valueChanged, this, &GeneralSection::showScale);
    // While it is dragged nothing is scaled: the slider would move away from under the pointer.
    connect(m_scale, &QSlider::sliderReleased, this, [this] { m_appearance.setScale(m_scale->value()); });
}

void GeneralSection::showScale()
{
    if (const int valid = validProgramScale(m_scale->value()); valid != m_scale->value()) {
        m_scale->setValue(valid);
        return;
    }
    m_scaleText->setText(tr("%1%").arg(m_scale->value()));
    if (!m_scale->isSliderDown()) {
        m_appearance.setScale(m_scale->value());
    }
}

void GeneralSection::showTheme(Theme theme)
{
    (theme == Theme::Light ? m_light : theme == Theme::Dark ? m_dark : m_system)->setChecked(true);
    m_appearance.setTheme(theme);
}

void GeneralSection::load()
{
    m_themeBefore = m_appearance.theme();
    m_scaleBefore = m_appearance.scale();
    m_language->setCurrentIndex(qMax(0, m_language->findData(m_appearance.language())));
    showTheme(m_themeBefore);
    m_scale->setValue(m_scaleBefore);
    showScale();
    const int updates =
        m_settings.value(update_settings::frequency, static_cast<int>(update_settings::defaultFrequency)).toInt();
    m_updates->setCurrentIndex(qMax(0, m_updates->findData(updates)));
}

void GeneralSection::apply()
{
    m_appearance.setLanguage(m_language->currentData().toString());
    m_appearance.save();
    m_settings.setValue(update_settings::frequency, m_updates->currentData().toInt());
}

void GeneralSection::showDefaults()
{
    m_language->setCurrentIndex(0);
    showTheme(Theme::System);
    m_scale->setValue(100);
    m_updates->setCurrentIndex(m_updates->findData(static_cast<int>(update_settings::defaultFrequency)));
}

void GeneralSection::revert()
{
    m_appearance.setTheme(m_themeBefore);
    m_appearance.setScale(m_scaleBefore);
}

} // namespace chrono_compare
