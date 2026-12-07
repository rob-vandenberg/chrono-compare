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

#include "foldersync/sync_session_record.h"
#include "foldersync/sync_settings_tabs.h"
#include "foldersync/sync_texts.h"
#include "frame/command_icon.h"

#include <QComboBox>
#include <QFormLayout>
#include <QLabel>

#include <array>

// --- Version ------------------------------------------------------------
// sync_operations_tab.cpp 0.0.13

// --- Version history ----------------------------------------------------
// v0.0.13: Initial release

namespace chrono_compare {

using folders::ItemStatus;
using foldersync::SyncAction;
using foldersync::SyncPreset;
using foldersync::SyncRules;

namespace {

// What is done with files of each result.
class OperationsTab : public SessionSettingsTab
{
    Q_OBJECT

public:
    explicit OperationsTab(QWidget* parent);

    QString caption() const override { return tr("Sync"); }
    void load(const SessionRecord& record) override;
    void store(SessionRecord& record) const override;

private:
    struct Rule
    {
        QComboBox* box = nullptr;
        SyncAction SyncRules::*member = nullptr;
    };

    SyncRules rules() const;
    void show(const SyncRules& rules);

    QComboBox* m_presets = new QComboBox;
    std::array<Rule, 6> m_rules;
};

OperationsTab::OperationsTab(QWidget* parent)
    : SessionSettingsTab(parent)
{
    auto* layout = new QFormLayout(this);
    for (const SyncPreset preset : allSyncPresets()) {
        m_presets->addItem(artIcon(SyncTexts::presetIcon(preset)), SyncTexts::preset(preset),
                           static_cast<int>(preset));
    }
    layout->addRow(tr("&Presets:"), m_presets);
    std::size_t next = 0;
    const auto add = [this, layout, &next](const QString& caption, ItemStatus status,
                                           SyncAction SyncRules::*member) {
        auto* box = new QComboBox;
        for (const SyncAction action : foldersync::possibleActions(status)) {
            box->addItem(SyncTexts::action(action), static_cast<int>(action));
        }
        layout->addRow(caption, box);
        m_rules[next++] = {box, member};
        connect(box, &QComboBox::activated, this, [this] {
            m_presets->setCurrentIndex(m_presets->findData(static_cast<int>(foldersync::presetOf(rules()))));
        });
    };
    add(tr("If file on &left is newer:"), ItemStatus::LeftNewer, &SyncRules::leftNewer);
    add(tr("If file on &right is newer:"), ItemStatus::RightNewer, &SyncRules::rightNewer);
    add(tr("If file was a&dded on left:"), ItemStatus::LeftOrphan, &SyncRules::leftOrphan);
    add(tr("If file was added on ri&ght:"), ItemStatus::RightOrphan, &SyncRules::rightOrphan);
    add(tr("If files are di&fferent:"), ItemStatus::Different, &SyncRules::different);
    add(tr("If files are the sa&me:"), ItemStatus::Same, &SyncRules::same);
    connect(m_presets, &QComboBox::activated, this, [this] {
        const auto preset = static_cast<SyncPreset>(m_presets->currentData().toInt());
        if (preset != SyncPreset::Custom) {
            show(foldersync::rulesOf(preset));
        }
    });
}

SyncRules OperationsTab::rules() const
{
    SyncRules rules;
    for (const Rule& rule : m_rules) {
        rules.*rule.member = static_cast<SyncAction>(rule.box->currentData().toInt());
    }
    return rules;
}

void OperationsTab::show(const SyncRules& rules)
{
    for (const Rule& rule : m_rules) {
        rule.box->setCurrentIndex(rule.box->findData(static_cast<int>(rules.*rule.member)));
    }
    m_presets->setCurrentIndex(m_presets->findData(static_cast<int>(foldersync::presetOf(rules))));
}

void OperationsTab::load(const SessionRecord& record)
{
    show(syncSettingsOf(record).rules);
}

void OperationsTab::store(SessionRecord& record) const
{
    foldersync::SyncSettings settings = syncSettingsOf(record);
    settings.rules = rules();
    storeSyncSettings(settings, record);
}

} // namespace

SessionSettingsTab* createSyncOperationsTab(QWidget* parent)
{
    return new OperationsTab(parent);
}

} // namespace chrono_compare

#include "sync_operations_tab.moc"
