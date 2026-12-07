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

#include "hex/hex_settings_tabs.h"

#include "hex/hex_formats.h"
#include "settings/scaled_sizes.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QSpinBox>
#include <QToolButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// hex_settings_tabs.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.14: The tabs every session type has
// v0.0.11: Initial release

namespace chrono_compare {

HexSettings hexSettingsOf(const SessionRecord& record)
{
    return HexSettings::fromJson(QJsonObject::fromVariantMap(record.settings));
}

void storeHexSettings(SessionRecord& record, const HexSettings& settings)
{
    record.settings.insert(settings.toJson().toVariantMap());
}

QList<SessionSettingsTab*> createHexSettingsTabs()
{
    return {new HexSpecsTab, new HexFormatTab, new HexComparisonTab};
}

// Specs ---------------------------------------------------------------------

HexSpecsTab::HexSpecsTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_left(new QLineEdit)
    , m_right(new QLineEdit)
    , m_leftDisabled(new QCheckBox(tr("Disable editing")))
    , m_rightDisabled(new QCheckBox(tr("Disable editing")))
    , m_description(new QPlainTextEdit)
{
    auto* layout = new QVBoxLayout(this);
    const auto addSide = [&](const QString& caption, QLineEdit* edit, QCheckBox* disabled) {
        auto* label = new QLabel(caption);
        label->setBuddy(edit);
        auto* button = new QToolButton;
        button->setText(QStringLiteral("..."));
        button->setToolTip(tr("Browse for the file"));
        connect(button, &QToolButton::clicked, this, [this, edit] { browse(edit); });
        auto* row = new QHBoxLayout;
        row->addWidget(edit);
        row->addWidget(button);
        layout->addWidget(label);
        layout->addLayout(row);
        layout->addWidget(disabled);
    };
    addSide(tr("&Left file:"), m_left, m_leftDisabled);
    addSide(tr("&Right file:"), m_right, m_rightDisabled);
    auto* swap = new QToolButton;
    swap->setText(tr("Swap"));
    swap->setToolTip(tr("Exchanges the left and right files"));
    connect(swap, &QToolButton::clicked, this, [this] {
        const QString left = m_left->text();
        const bool leftDisabled = m_leftDisabled->isChecked();
        m_left->setText(m_right->text());
        m_right->setText(left);
        m_leftDisabled->setChecked(m_rightDisabled->isChecked());
        m_rightDisabled->setChecked(leftDisabled);
    });
    layout->addWidget(swap);
    auto* label = new QLabel(tr("D&escription:"));
    label->setBuddy(m_description);
    layout->addWidget(label);
    layout->addWidget(m_description, 1);
    m_description->setTabChangesFocus(true);
}

void HexSpecsTab::browse(QLineEdit* edit)
{
    const QString path = QFileDialog::getOpenFileName(this, tr("Open File"), edit->text());
    if (!path.isEmpty()) {
        edit->setText(path);
    }
}

void HexSpecsTab::load(const SessionRecord& record)
{
    const HexSettings settings = hexSettingsOf(record);
    m_left->setText(record.paths.value(0));
    m_right->setText(record.paths.value(1));
    m_leftDisabled->setChecked(settings.leftEditingDisabled);
    m_rightDisabled->setChecked(settings.rightEditingDisabled);
    m_description->setPlainText(settings.description);
}

void HexSpecsTab::store(SessionRecord& record) const
{
    HexSettings settings = hexSettingsOf(record);
    record.paths = {m_left->text().trimmed(), m_right->text().trimmed()};
    settings.leftEditingDisabled = m_leftDisabled->isChecked();
    settings.rightEditingDisabled = m_rightDisabled->isChecked();
    settings.description = m_description->toPlainText();
    storeHexSettings(record, settings);
}

// Format --------------------------------------------------------------------

HexFormatTab::HexFormatTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_left(new QComboBox)
    , m_right(new QComboBox)
    , m_same(new QCheckBox(tr("&Same as left file format")))
{
    for (QComboBox* box : {m_left, m_right}) {
        box->addItem(tr("Detected"), QString());
        for (const FileFormat& format : hexFileFormats()) {
            if (format.kind == FileFormatKind::Hex && format.enabled) {
                box->addItem(format.name, format.id);
            }
        }
    }
    auto* leftLabel = new QLabel(tr("&Left file format:"));
    leftLabel->setBuddy(m_left);
    auto* rightLabel = new QLabel(tr("&Right file format:"));
    rightLabel->setBuddy(m_right);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(leftLabel);
    layout->addWidget(m_left);
    layout->addWidget(rightLabel);
    layout->addWidget(m_right);
    layout->addWidget(m_same);
    layout->addStretch();
    connect(m_same, &QCheckBox::toggled, m_right, &QWidget::setDisabled);
    m_same->setChecked(true);
}

void HexFormatTab::load(const SessionRecord& record)
{
    const HexSettings settings = hexSettingsOf(record);
    const auto show = [](QComboBox* box, const QString& id) { box->setCurrentIndex(std::max(0, box->findData(id))); };
    show(m_left, settings.leftFormat);
    show(m_right, settings.sameFormat ? settings.leftFormat : settings.rightFormat);
    m_same->setChecked(settings.sameFormat);
}

void HexFormatTab::store(SessionRecord& record) const
{
    HexSettings settings = hexSettingsOf(record);
    settings.leftFormat = m_left->currentData().toString();
    settings.rightFormat = m_right->currentData().toString();
    settings.sameFormat = m_same->isChecked();
    storeHexSettings(record, settings);
}

// Comparison ----------------------------------------------------------------

HexComparisonTab::HexComparisonTab(QWidget* parent)
    : SessionSettingsTab(parent)
    , m_alignment(new QButtonGroup(this))
    , m_memoryLimit(new QSpinBox)
{
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Alignment:")));
    const auto add = [&](ByteAlignment alignment, const QString& text, const QString& hint) {
        auto* button = new QRadioButton(text);
        button->setToolTip(hint);
        m_alignment->addButton(button, int(alignment));
        layout->addWidget(button);
    };
    add(ByteAlignment::None, tr("&None"), tr("Aligns the bytes one by one."));
    add(ByteAlignment::Fast, tr("&Fast"), tr("A simpler but quicker alignment, for really large files."));
    add(ByteAlignment::Complete, tr("&Complete"), tr("Aligns the bytes with a complex algorithm."));
    m_memoryLimit->setRange(0, 1024);
    auto* label = new QLabel(tr("Files up to this size are loaded without file &locks:"));
    label->setToolTip(tr("They are read into memory, so that other programs can change them."));
    label->setBuddy(m_memoryLimit);
    auto* row = new QHBoxLayout;
    row->addWidget(m_memoryLimit);
    row->addWidget(new QLabel(tr("MB")));
    row->addStretch();
    addScaledSpacing(layout, 8);
    layout->addWidget(label);
    layout->addLayout(row);
    layout->addStretch();
}

void HexComparisonTab::load(const SessionRecord& record)
{
    const HexSettings settings = hexSettingsOf(record);
    m_alignment->button(int(settings.alignment))->setChecked(true);
    m_memoryLimit->setValue(settings.memoryLimit);
}

void HexComparisonTab::store(SessionRecord& record) const
{
    HexSettings settings = hexSettingsOf(record);
    settings.alignment = ByteAlignment(std::max(0, m_alignment->checkedId()));
    settings.memoryLimit = m_memoryLimit->value();
    storeHexSettings(record, settings);
}

} // namespace chrono_compare
