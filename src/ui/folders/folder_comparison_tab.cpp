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

#include "folders/folder_settings_tabs.h"

#include "settings/scaled_sizes.h"

#include <QCheckBox>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QRadioButton>
#include <QSpinBox>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// folder_comparison_tab.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.13: A tab of the Session Settings dialog
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

namespace {

constexpr int longestTolerance = 99999;
constexpr int indentWidth = 20;

class ComparisonTab : public FolderSettingsTab
{
    Q_OBJECT

public:
    explicit ComparisonTab(QWidget* parent);

    QString caption() const override { return tr("Comparison"); }
    void loadSettings(const FolderSettings& settings) override;
    void storeSettings(FolderSettings& settings) const override;

private:
    QCheckBox* m_size = new QCheckBox(tr("Compare file &size"));
    QCheckBox* m_timestamps = new QCheckBox(tr("Compare &timestamps"));
    QSpinBox* m_tolerance = new QSpinBox;
    QCheckBox* m_daylight = new QCheckBox(tr("Ignore daylight saving difference (1 hour)"));
    QCheckBox* m_timezone = new QCheckBox(tr("Ignore timezone differences"));
    QCheckBox* m_nameCase = new QCheckBox(tr("Compare filename &case"));
    QCheckBox* m_permissions = new QCheckBox(tr("Compare &permissions"));
    QCheckBox* m_owner = new QCheckBox(tr("Compare o&wner"));
    QCheckBox* m_group = new QCheckBox(tr("Compare &group"));
    QCheckBox* m_extensions = new QCheckBox(tr("Align filenames with different &extensions"));
    QCheckBox* m_normalization = new QCheckBox(tr("Align filenames with different &Unicode normalization forms"));
    QCheckBox* m_contents = new QCheckBox(tr("Compare c&ontents:"));
    QRadioButton* m_crc = new QRadioButton(tr("CRC comparison"));
    QRadioButton* m_binary = new QRadioButton(tr("Binary comparison"));
    QRadioButton* m_rules = new QRadioButton(tr("Rules-based comparison"));
    QCheckBox* m_skip = new QCheckBox(tr("Skip if quick tests indicate files are the same"));
    QCheckBox* m_override = new QCheckBox(tr("O&verride quick test results"));
};

QLayout* indented(QWidget* widget)
{
    auto* layout = new QHBoxLayout;
    addScaledSpacing(layout, indentWidth);
    layout->addWidget(widget, 1);
    return layout;
}

ComparisonTab::ComparisonTab(QWidget* parent)
    : FolderSettingsTab(parent)
{
    m_tolerance->setRange(0, longestTolerance);
    auto* tolerance = new QHBoxLayout;
    addScaledSpacing(tolerance, indentWidth);
    tolerance->addWidget(m_tolerance);
    tolerance->addWidget(new QLabel(tr("second tolerance")));
    tolerance->addStretch();
    auto* quick = new QVBoxLayout;
    quick->addWidget(new QLabel(tr("Quick tests:")));
    quick->addWidget(m_size);
    quick->addWidget(m_timestamps);
    quick->addLayout(tolerance);
    quick->addLayout(indented(m_daylight));
    quick->addLayout(indented(m_timezone));
    quick->addWidget(m_nameCase);
    auto* unixData = new QVBoxLayout;
    unixData->addWidget(new QLabel(tr("Compare Unix metadata:")));
    unixData->addWidget(m_permissions);
    unixData->addWidget(m_owner);
    unixData->addWidget(m_group);
    unixData->addStretch();
    auto* columns = new QHBoxLayout;
    columns->addLayout(quick, 3);
    columns->addLayout(unixData, 2);
    auto* line = new QFrame;
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    auto* layout = new QVBoxLayout(this);
    layout->addLayout(columns);
    layout->addWidget(m_extensions);
    layout->addWidget(m_normalization);
    layout->addWidget(line);
    layout->addWidget(new QLabel(tr("Tests that require reading files:")));
    layout->addWidget(m_contents);
    for (QWidget* widget : {static_cast<QWidget*>(m_crc), static_cast<QWidget*>(m_binary),
                            static_cast<QWidget*>(m_rules), static_cast<QWidget*>(m_skip)}) {
        layout->addLayout(indented(widget));
        widget->setEnabled(false);
        connect(m_contents, &QCheckBox::toggled, widget, &QWidget::setEnabled);
    }
    layout->addWidget(m_override);
    layout->addStretch();
    for (QWidget* widget : {static_cast<QWidget*>(m_tolerance), static_cast<QWidget*>(m_daylight),
                            static_cast<QWidget*>(m_timezone)}) {
        widget->setEnabled(false);
        connect(m_timestamps, &QCheckBox::toggled, widget, &QWidget::setEnabled);
    }
}

void ComparisonTab::loadSettings(const FolderSettings& settings)
{
    const ComparisonSettings& comparison = settings.comparison;
    m_size->setChecked(comparison.compareSize);
    m_timestamps->setChecked(comparison.compareTimestamps);
    m_tolerance->setValue(comparison.timestampToleranceSeconds);
    m_daylight->setChecked(comparison.ignoreDaylightSaving);
    m_timezone->setChecked(comparison.ignoreTimezone);
    m_nameCase->setChecked(comparison.compareNameCase);
    m_permissions->setChecked(comparison.comparePermissions);
    m_owner->setChecked(comparison.compareOwner);
    m_group->setChecked(comparison.compareGroup);
    m_extensions->setChecked(comparison.alignDifferentExtensions);
    m_normalization->setChecked(comparison.alignDifferentNormalization);
    m_contents->setChecked(comparison.compareContents);
    m_crc->setChecked(comparison.contentMethod == ContentMethod::Crc);
    m_binary->setChecked(comparison.contentMethod == ContentMethod::Binary);
    m_rules->setChecked(comparison.contentMethod == ContentMethod::Rules);
    m_skip->setChecked(comparison.skipContentsIfQuickTestsSame);
    m_override->setChecked(comparison.overrideQuickTests);
}

void ComparisonTab::storeSettings(FolderSettings& settings) const
{
    ComparisonSettings& comparison = settings.comparison;
    comparison.compareSize = m_size->isChecked();
    comparison.compareTimestamps = m_timestamps->isChecked();
    comparison.timestampToleranceSeconds = m_tolerance->value();
    comparison.ignoreDaylightSaving = m_daylight->isChecked();
    comparison.ignoreTimezone = m_timezone->isChecked();
    comparison.compareNameCase = m_nameCase->isChecked();
    comparison.comparePermissions = m_permissions->isChecked();
    comparison.compareOwner = m_owner->isChecked();
    comparison.compareGroup = m_group->isChecked();
    comparison.alignDifferentExtensions = m_extensions->isChecked();
    comparison.alignDifferentNormalization = m_normalization->isChecked();
    comparison.compareContents = m_contents->isChecked();
    comparison.contentMethod = m_crc->isChecked()    ? ContentMethod::Crc
                             : m_binary->isChecked() ? ContentMethod::Binary
                                                     : ContentMethod::Rules;
    comparison.skipContentsIfQuickTestsSame = m_skip->isChecked();
    comparison.overrideQuickTests = m_override->isChecked();
}

} // namespace

FolderSettingsTab* createFolderComparisonTab(QWidget* parent)
{
    return new ComparisonTab(parent);
}

} // namespace chrono_compare

#include "folder_comparison_tab.moc"
