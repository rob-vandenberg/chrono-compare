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

#include "foldersync/sync_panel.h"

#include "folders/folder_filter_presets.h"
#include "foldersync/sync_texts.h"
#include "frame/command_icon.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"

#include <QComboBox>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QToolButton>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// sync_panel.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.13: Initial release

namespace chrono_compare {

using foldersync::SyncPreset;

namespace {

constexpr int totalsLines = 4;
constexpr int syncIconSize = 24;

} // namespace

SyncPanel::SyncPanel(QSettings& settings, QWidget* parent)
    : QWidget(parent)
    , m_settings(settings)
    , m_operations(new QComboBox)
    , m_filters(new QComboBox)
    , m_description(new QLabel)
    , m_totals(new QLabel)
    , m_accept(new QPushButton(artIcon(QStringLiteral("sync-accept")), tr("&Accept")))
    , m_cancel(new QPushButton(artIcon(QStringLiteral("sync-cancel")), tr("&Cancel")))
    , m_sync(new QPushButton(artIcon(QStringLiteral("sync-run")), tr("S&ync Now")))
{
    for (const SyncPreset preset : allSyncPresets()) {
        m_operations->addItem(artIcon(SyncTexts::presetIcon(preset)), SyncTexts::preset(preset),
                              static_cast<int>(preset));
    }
    m_filters->setEditable(true);
    m_filters->setInsertPolicy(QComboBox::NoInsert);
    m_filters->setCompleter(nullptr);
    m_filters->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    m_filters->setToolTip(tr("File types, separated by semicolons; a minus sign (-) in front of one excludes it"));
    const auto button = [](const char* icon, const QString& toolTip) {
        auto* made = new QToolButton;
        made->setIcon(artIcon(QString::fromLatin1(icon)));
        made->setToolTip(toolTip);
        made->setAutoRaise(true);
        return made;
    };
    auto* rules = button("command-rules", tr("Rules"));
    auto* filters = button("folder-filters", tr("Filters"));
    setScaledIconSize(m_sync, syncIconSize);
    m_totals->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    whenScaled(m_totals, [this] {
        m_totals->setMinimumHeight(QFontMetrics(scaledFont(programFontAtFullSize())).lineSpacing() * totalsLines);
    });
    auto* operationsLabel = new QLabel(tr("&Operations:"));
    operationsLabel->setBuddy(m_operations);
    auto* filtersLabel = new QLabel(tr("Fil&ters:"));
    filtersLabel->setBuddy(m_filters);
    auto* layout = new QGridLayout(this);
    setScaledMargins(layout, {8, 6, 8, 6});
    layout->addWidget(operationsLabel, 0, 1);
    layout->addWidget(m_operations, 1, 1);
    layout->addWidget(rules, 1, 2);
    layout->addWidget(filtersLabel, 0, 4);
    layout->addWidget(m_filters, 1, 4);
    layout->addWidget(filters, 1, 5);
    layout->addWidget(m_accept, 1, 7);
    layout->addWidget(m_cancel, 1, 8);
    layout->addWidget(m_description, 2, 1, 1, 6);
    layout->addWidget(m_totals, 3, 1, 1, 6);
    layout->addWidget(m_sync, 2, 8, 2, 1);
    m_sync->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    layout->setColumnStretch(0, 2);
    layout->setColumnStretch(1, 4);
    setScaledColumnMinimumWidth(layout, 3, 24);
    layout->setColumnStretch(4, 6);
    setScaledColumnMinimumWidth(layout, 6, 24);
    connect(m_operations, &QComboBox::activated, this, [this] {
        showDescription();
        emit edited();
    });
    connect(m_filters, &QComboBox::editTextChanged, this, &SyncPanel::edited);
    connect(m_filters, &QComboBox::activated, this, [this](int row) {
        if (const QString mask = m_filters->itemData(row).toString(); !mask.isEmpty()) {
            m_filters->setEditText(mask);
        }
    });
    connect(m_filters->lineEdit(), &QLineEdit::returnPressed, this, &SyncPanel::accepted);
    connect(m_accept, &QPushButton::clicked, this, &SyncPanel::accepted);
    connect(m_cancel, &QPushButton::clicked, this, &SyncPanel::cancelled);
    connect(m_sync, &QPushButton::clicked, this, &SyncPanel::syncRequested);
    connect(rules, &QToolButton::clicked, this, &SyncPanel::rulesRequested);
    connect(filters, &QToolButton::clicked, this, &SyncPanel::filtersRequested);
    setPending(false);
}

void SyncPanel::showDescription()
{
    m_description->setText(SyncTexts::presetDescription(preset()));
}

void SyncPanel::showSettings(const foldersync::SyncRules& rules, const QString& filters)
{
    const QSignalBlocker operationsBlocker(m_operations);
    const QSignalBlocker filtersBlocker(m_filters);
    m_shownPreset = foldersync::presetOf(rules);
    m_shownFilters = filters;
    m_operations->setCurrentIndex(m_operations->findData(static_cast<int>(m_shownPreset)));
    m_filters->clear();
    m_filters->addItem(QStringLiteral("*.*"), QStringLiteral("*.*"));
    for (const FolderFilterPreset& preset : folderFilterPresets(m_settings)) {
        m_filters->addItem(preset.name, preset.mask);
    }
    m_filters->setEditText(filters);
    m_filters->lineEdit()->setCursorPosition(0);
    showDescription();
}

void SyncPanel::showTotals(const QStringList& texts)
{
    m_totals->setText(texts.join(QLatin1Char('\n')));
}

void SyncPanel::setSyncEnabled(bool enabled)
{
    m_sync->setEnabled(enabled);
}

void SyncPanel::setPending(bool pending)
{
    m_accept->setEnabled(pending);
    m_cancel->setEnabled(pending);
}

bool SyncPanel::isEdited() const
{
    return preset() != m_shownPreset || filters() != m_shownFilters;
}

SyncPreset SyncPanel::preset() const
{
    return static_cast<SyncPreset>(m_operations->currentData().toInt());
}

QString SyncPanel::filters() const
{
    return m_filters->currentText().trimmed();
}

} // namespace chrono_compare
