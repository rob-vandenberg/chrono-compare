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


#include "settings/section_commands.h"

#include "frame/command_icon.h"
#include "frame/window_manager.h"
#include "settings/program_scale.h"
#include "settings/settings_section_registry.h"

#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QSignalBlocker>
#include <QTreeWidget>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// section_commands.cpp 0.3.38

// --- Version history ----------------------------------------------------
// v0.3.38: The shortcuts moved to Settings > Keyboard shortcuts
// v0.1.23: Every size follows the scale
// v0.0.9: Initial release

namespace chrono_compare {

namespace {

enum Column { NameColumn, MenuColumn, ToolbarColumn };

constexpr int commandRole = Qt::UserRole + 1;
constexpr int customMode = 3; // after the three of DisplayFilterMode

const SettingsSectionRegistrar<CommandsSection> registrar(
    settings_sections::commands, QT_TRANSLATE_NOOP("SettingsSections", "Toolbars, Shortcuts, Menus"), 900);

const Command* commandOf(const QTreeWidgetItem* item)
{
    return item == nullptr ? nullptr
                           : static_cast<const Command*>(item->data(NameColumn, commandRole).value<const void*>());
}

QString menuName(const Command& command)
{
    return command.menuPath.empty() ? QString()
                                    : commandText(command.menuPath.front()).remove(QLatin1Char('&'));
}

} // namespace

CommandsSection::CommandsSection(const SettingsContext& context)
    : m_settings(context.windows.commandSettings())
    , m_staged(CommandRegistry::instance(), m_settings)
    , m_view(new QComboBox)
    , m_search(new QLineEdit)
    , m_list(new QTreeWidget)
    , m_description(new QLabel)
    , m_modeLabel(new QLabel(tr("&Display filter mode:")))
    , m_mode(new QComboBox)
    , m_largeButtons(new QCheckBox(tr("Large buttons with text labels (all views)")))
{
    addHeading(tr("Toolbars, Shortcuts, Menus"));
    for (const SessionType type : allSessionTypes()) {
        m_view->addItem(artIcon(sessionTypeIconName(type)), sessionTypeCaption(type), static_cast<int>(type));
    }
    auto* viewLabel = new QLabel(tr("Select &view:"));
    viewLabel->setBuddy(m_view);
    m_search->setPlaceholderText(tr("Search"));
    m_search->setClearButtonEnabled(true);
    m_search->addAction(artIcon(QStringLiteral("command-search")), QLineEdit::LeadingPosition);
    auto* top = new QHBoxLayout;
    top->addWidget(viewLabel);
    top->addWidget(m_view);
    top->addStretch(1);
    top->addWidget(m_search, 1);
    rows()->addLayout(top);

    m_list->setHeaderLabels({tr("Name"), tr("Menu"), tr("Toolbar")});
    m_list->setRootIsDecorated(false);
    m_list->setUniformRowHeights(true);
    m_list->setAllColumnsShowFocus(true);
    // The name takes what the other columns leave.
    m_list->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    m_list->header()->setSectionResizeMode(NameColumn, QHeaderView::Stretch);
    m_list->header()->setStretchLastSection(false);
    for (const int column : {MenuColumn, ToolbarColumn}) {
        m_list->header()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
    }
    whenScaled(m_list, [this] { m_list->setMinimumHeight(QFontMetrics(scaledFont(programFontAtFullSize())).height() * 12); });
    rows()->addWidget(m_list, 1);
    m_description->setWordWrap(true);
    m_description->setTextFormat(Qt::PlainText);
    // Two lines, so that the fields below stay where they are.
    whenScaled(m_description, [this] {
        m_description->setMinimumHeight(QFontMetrics(scaledFont(programFontAtFullSize())).lineSpacing() * 2);
    });
    m_description->setAlignment(Qt::AlignTop);
    rows()->addWidget(m_description);

    // In the order of DisplayFilterMode.
    m_mode->addItems({tr("DropDown"), tr("Favorites"), tr("Toggles"), tr("Custom")});
    m_modeLabel->setBuddy(m_mode);
    auto* modeRow = new QHBoxLayout;
    modeRow->addWidget(m_modeLabel);
    modeRow->addWidget(m_mode);
    modeRow->addStretch(1);
    rows()->addLayout(modeRow);
    addSeparator();
    rows()->addWidget(m_largeButtons);
    fillHeight();

    connect(m_view, &QComboBox::currentIndexChanged, this, &CommandsSection::fillList);
    connect(m_search, &QLineEdit::textChanged, this, &CommandsSection::filterList);
    connect(m_list, &QTreeWidget::currentItemChanged, this, &CommandsSection::showCurrent);
    connect(m_list, &QTreeWidget::itemChanged, this, &CommandsSection::takeChecks);
    connect(m_mode, &QComboBox::activated, this, &CommandsSection::takeDisplayFilterMode);
}

SessionType CommandsSection::currentType() const
{
    return static_cast<SessionType>(m_view->currentData().toInt());
}

const Command* CommandsSection::currentCommand() const
{
    return commandOf(m_list->currentItem());
}

void CommandsSection::fillList()
{
    const QString current = currentCommand() == nullptr ? QString() : currentCommand()->id;
    const QSignalBlocker blocker(m_list);
    m_list->clear();
    for (const Command* command : m_staged.commands(currentType())) {
        auto* item = new QTreeWidgetItem(m_list, {commandPlainCaption(*command)});
        item->setIcon(NameColumn, artIcon(command->iconName));
        item->setData(NameColumn, commandRole, QVariant::fromValue(static_cast<const void*>(command)));
        showItem(item);
    }
    m_list->sortItems(NameColumn, Qt::AscendingOrder);
    for (int row = 0; row < m_list->topLevelItemCount(); ++row) {
        QTreeWidgetItem* item = m_list->topLevelItem(row);
        if (row == 0 || commandOf(item)->id == current) {
            m_list->setCurrentItem(item);
        }
    }
    filterList();
    showCurrent();
    showDisplayFilterMode();
}

void CommandsSection::filterList()
{
    const QString text = m_search->text().trimmed();
    for (int row = 0; row < m_list->topLevelItemCount(); ++row) {
        QTreeWidgetItem* item = m_list->topLevelItem(row);
        item->setHidden(!item->text(NameColumn).contains(text, Qt::CaseInsensitive)
                        && !commandText(commandOf(item)->description).contains(text, Qt::CaseInsensitive));
    }
}

void CommandsSection::showItem(QTreeWidgetItem* item)
{
    const Command* command = commandOf(item);
    const StagedCommands::State state = m_staged.state(currentType(), command);
    if (!command->menuPath.empty() && command->kind != CommandKind::ToolbarWidget) {
        item->setText(MenuColumn, menuName(*command));
        item->setCheckState(MenuColumn, state.inMenu ? Qt::Checked : Qt::Unchecked);
    }
    if (command->toolbarPosition != 0) {
        item->setCheckState(ToolbarColumn, state.onToolbar ? Qt::Checked : Qt::Unchecked);
    }
}

void CommandsSection::showCurrent()
{
    const Command* command = currentCommand();
    if (command == nullptr) {
        m_description->clear();
        return;
    }
    const QString description = commandText(command->description);
    m_description->setText(command->sessionTypes.isEmpty() ? tr("%1 Affects all views.").arg(description)
                                                           : description);
}

void CommandsSection::showDisplayFilterMode()
{
    const bool shown = m_staged.hasDisplayFilters(currentType());
    m_modeLabel->setVisible(shown);
    m_mode->setVisible(shown);
    m_mode->setCurrentIndex(m_staged.hasCustomDisplayFilters(currentType())
                                ? customMode
                                : static_cast<int>(m_staged.displayFilterMode(currentType())));
}

void CommandsSection::takeChecks(QTreeWidgetItem* item)
{
    const Command* command = commandOf(item);
    StagedCommands::State state = m_staged.state(currentType(), command);
    if (!command->menuPath.empty() && command->kind != CommandKind::ToolbarWidget) {
        state.inMenu = item->checkState(MenuColumn) == Qt::Checked;
    }
    if (command->toolbarPosition != 0) {
        state.onToolbar = item->checkState(ToolbarColumn) == Qt::Checked;
    }
    m_staged.setState(currentType(), command, state);
    showDisplayFilterMode();
}

void CommandsSection::takeDisplayFilterMode(int index)
{
    if (index != customMode) {
        m_staged.setDisplayFilterMode(currentType(), static_cast<DisplayFilterMode>(index));
    }
    fillList();
}

void CommandsSection::load()
{
    m_staged.load();
    m_largeButtons->setChecked(m_settings.hasLargeToolbarButtons());
    fillList();
}

void CommandsSection::apply()
{
    m_staged.apply(StagedPart::Placement);
    if (m_largeButtons->isChecked() != m_settings.hasLargeToolbarButtons()) {
        m_settings.setLargeToolbarButtons(m_largeButtons->isChecked());
    }
}

void CommandsSection::showDefaults()
{
    m_staged.showDefaults(StagedPart::Placement);
    m_largeButtons->setChecked(true);
    fillList();
}

} // namespace chrono_compare
