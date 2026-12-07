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

#include "settings/section_next_difference.h"

#include "frame/window_manager.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "settings/settings_section_registry.h"

#include <QCheckBox>
#include <QLabel>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// section_next_difference.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

const SettingsSectionRegistrar<NextDifferenceSection> registrar(QStringLiteral("next-difference"),
                                                                QT_TRANSLATE_NOOP("SettingsSections",
                                                                                  "Next Difference"),
                                                                550);

} // namespace

NextDifferenceSection::NextDifferenceSection(const SettingsContext& context)
    : m_settings(context.windows.settings())
    , m_goToFirst(new QCheckBox(tr("When loading new files, go to first difference")))
    , m_afterCopy(new QCheckBox(tr("Go to next difference in files after copying to other side")))
    , m_onlyFolder(new QCheckBox(tr("Limit \"Next Difference Files\" to current folder")))
    , m_wrapAround(new QCheckBox(tr("Wrap around to first difference")))
    , m_showMessage(new QCheckBox(tr("Show message panel")))
{
    addHeading(tr("Next Difference"));
    for (QCheckBox* box : {m_goToFirst, m_afterCopy, m_onlyFolder}) {
        rows()->addWidget(box);
    }
    addScaledSpacing(rows(), QFontMetrics(programFontAtFullSize()).height() / 2);
    rows()->addWidget(new QLabel(tr("When no more differences:")));
    rows()->addWidget(m_wrapAround);
    rows()->addWidget(m_showMessage);
}

void NextDifferenceSection::show(const NextDifferenceOptions& options)
{
    m_goToFirst->setChecked(options.goToFirstWhenLoaded);
    m_afterCopy->setChecked(options.goToNextAfterCopy);
    m_onlyFolder->setChecked(options.onlyCurrentFolder);
    m_wrapAround->setChecked(options.wrapAround);
    m_showMessage->setChecked(options.showMessage);
}

void NextDifferenceSection::load()
{
    show(NextDifferenceOptions::load(m_settings));
}

void NextDifferenceSection::apply()
{
    NextDifferenceOptions options;
    options.goToFirstWhenLoaded = m_goToFirst->isChecked();
    options.goToNextAfterCopy = m_afterCopy->isChecked();
    options.onlyCurrentFolder = m_onlyFolder->isChecked();
    options.wrapAround = m_wrapAround->isChecked();
    options.showMessage = m_showMessage->isChecked();
    options.save(m_settings);
    TextViewOptionsNotifier::instance().notify();
}

void NextDifferenceSection::showDefaults()
{
    show({});
}

} // namespace chrono_compare
