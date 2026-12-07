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

#include "frame/command_bars.h"

#include "frame/command_icon.h"
#include "settings/scaled_sizes.h"

#include <QAction>
#include <QActionGroup>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QToolBar>
#include <QToolButton>

#include <algorithm>

// --- Version ------------------------------------------------------------
// command_bars.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: A menu without visible items is hidden
// v0.1.23: Every size follows the scale
// v0.0.10: A toggle with a menu
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

constexpr int toolbarIconSize = 22;

const std::vector<const char*>& menuBarOrder()
{
    static const std::vector<const char*> order{menus::session, menus::file, menus::actions, menus::edit,
                                                menus::search,  menus::view, menus::tools,   menus::help};
    return order;
}

QString pathKey(const std::vector<const char*>& path)
{
    QStringList parts;
    for (const char* part : path) {
        parts.append(QString::fromUtf8(part));
    }
    return parts.join(QLatin1Char('\n'));
}

// The menu's own items stay; what was filled in the last time goes.
void refillMenu(QMenu& menu, CommandTarget& target, const QString& id)
{
    QList<QAction*> fixed;
    const QList<QAction*> actions = menu.actions();
    for (QAction* action : actions) {
        menu.removeAction(action);
        if (action->property("fixed").toBool()) {
            fixed.append(action);
        } else if (action->menu() != nullptr) {
            action->menu()->deleteLater();
        } else if (action->parent() == &menu) {
            action->deleteLater();
        }
    }
    target.fillCommandMenu(id, menu);
    if (!menu.isEmpty() && !fixed.isEmpty()) {
        menu.addSeparator();
    }
    menu.addActions(fixed);
}

} // namespace

CommandBars::CommandBars(QMainWindow& window, CommandTarget& target, const CommandRegistry& registry,
                         CommandSettings& settings)
    : QObject(&window)
    , m_window(window)
    , m_target(target)
    , m_registry(registry)
    , m_settings(settings)
    , m_toolbar(new QToolBar(tr("Toolbar"), &window))
{
    m_toolbar->setObjectName(QStringLiteral("toolbar"));
    m_toolbar->setMovable(false);
    setScaledIconSize(m_toolbar, toolbarIconSize);
    m_toolbar->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_toolbar, &QToolBar::customContextMenuRequested, this, &CommandBars::showToolbarMenu);
    window.addToolBar(m_toolbar);
}

void CommandBars::build(SessionType type)
{
    m_type = type;
    removeAll();
    m_commands = m_registry.commandsFor(type);
    createActions();
    buildMenus();
    buildToolbar();
    updateStates();
}

// Deleted later, because this can run from within one of these very actions.
void CommandBars::removeAll()
{
    m_window.menuBar()->clear();
    for (QMenu* menu : std::as_const(m_menus)) {
        menu->deleteLater();
    }
    m_menus.clear();
    m_groups.clear();
    m_toolbar->clear();
    for (QMenu* menu : std::as_const(m_toolbarMenus)) {
        menu->deleteLater();
    }
    m_toolbarMenus.clear();
    for (QAction* action : std::as_const(m_actions)) {
        m_window.removeAction(action);
        action->setShortcuts(QList<QKeySequence>());
        action->deleteLater();
    }
    m_actions.clear();
}

void CommandBars::createActions()
{
    for (const Command* command : std::as_const(m_commands)) {
        auto* action = new QAction(artIcon(command->iconName), commandText(command->caption), this);
        action->setIconText(commandToolbarCaption(*command));
        action->setToolTip(commandPlainCaption(*command));
        action->setStatusTip(commandText(command->description));
        action->setCheckable(command->kind == CommandKind::Toggle || command->kind == CommandKind::ToggleWithMenu);
        action->setProperty("fixed", true);
        // No item is moved to another menu for its name.
        action->setMenuRole(QAction::NoRole);
        QList<QKeySequence> shortcuts;
        for (const QString& shortcut : m_settings.shortcuts(m_type, *command)) {
            shortcuts.append(QKeySequence::fromString(shortcut, QKeySequence::PortableText));
        }
        action->setShortcuts(shortcuts);
        const QString id = command->id;
        connect(action, &QAction::triggered, this, [this, id](bool checked) {
            m_target.runCommand(id, checked);
            updateStates();
        });
        // Also a command that is in no menu keeps its shortcut.
        m_window.addAction(action);
        m_actions.insert(id, action);
    }
}

void CommandBars::separate(QMenu* menu, int position)
{
    const int group = position / 100;
    if (m_groups.contains(menu) && m_groups.value(menu) != group) {
        menu->addSeparator()->setProperty("fixed", true);
    }
    m_groups.insert(menu, group);
}

QMenu* CommandBars::menuAt(const std::vector<const char*>& path, int position)
{
    const QString key = pathKey(path);
    if (QMenu* menu = m_menus.value(key)) {
        return menu;
    }
    QMenu* menu = nullptr;
    if (path.size() == 1) {
        menu = m_window.menuBar()->addMenu(commandText(path.front()));
    } else {
        QMenu* parent = menuAt({path.begin(), path.end() - 1}, position);
        separate(parent, position);
        menu = parent->addMenu(commandText(path.back()));
    }
    menu->menuAction()->setProperty("fixed", true);
    m_menus.insert(key, menu);
    return menu;
}

void CommandBars::buildMenus()
{
    QList<const Command*> sorted;
    for (const Command* command : std::as_const(m_commands)) {
        if (m_settings.isInMenu(m_type, *command) && command->kind != CommandKind::ToolbarWidget) {
            sorted.append(command);
        }
    }
    std::ranges::stable_sort(sorted, {}, [](const Command* command) { return command->menuPosition; });
    for (const char* menu : menuBarOrder()) {
        const auto inThisMenu = [menu](const Command* command) {
            return QByteArrayView(command->menuPath.front()) == QByteArrayView(menu);
        };
        if (std::ranges::any_of(sorted, inThisMenu)) {
            menuAt({menu}, 0);
        }
    }
    for (const Command* command : std::as_const(sorted)) {
        if (command->kind != CommandKind::Submenu) {
            QMenu* menu = menuAt(command->menuPath, command->menuPosition);
            separate(menu, command->menuPosition);
            menu->addAction(m_actions.value(command->id));
            continue;
        }
        std::vector<const char*> path = command->menuPath;
        path.push_back(command->caption);
        QMenu* submenu = menuAt(path, command->menuPosition);
        const QString id = command->id;
        connect(submenu, &QMenu::aboutToShow, this, [this, submenu, id] { refillMenu(*submenu, m_target, id); });
    }
    for (QMenu* menu : std::as_const(m_menus)) {
        connect(menu, &QMenu::aboutToShow, this, &CommandBars::updateStates);
    }
}

QMenu* CommandBars::createCommandMenu(const Command& command, QWidget* parent)
{
    auto* menu = new QMenu(parent);
    const QString id = command.id;
    connect(menu, &QMenu::aboutToShow, this, [this, menu, id] { refillMenu(*menu, m_target, id); });
    m_toolbarMenus.append(menu);
    return menu;
}

void CommandBars::addToolbarCommand(const Command& command)
{
    QAction* action = m_actions.value(command.id);
    if (command.kind == CommandKind::ToolbarWidget) {
        if (QWidget* widget = m_target.createToolbarWidget(command.id, m_toolbar)) {
            m_toolbar->addWidget(widget);
        }
        return;
    }
    m_toolbar->addAction(action);
    auto* button = qobject_cast<QToolButton*>(m_toolbar->widgetForAction(action));
    if (button == nullptr) {
        return;
    }
    if (command.kind == CommandKind::ActionWithMenu || command.kind == CommandKind::ToggleWithMenu) {
        button->setMenu(createCommandMenu(command, button));
        button->setPopupMode(QToolButton::MenuButtonPopup);
    } else if (command.kind == CommandKind::Submenu) {
        button->setMenu(createCommandMenu(command, button));
        button->setPopupMode(QToolButton::InstantPopup);
    }
}

void CommandBars::buildToolbar()
{
    m_toolbar->setToolButtonStyle(m_settings.hasLargeToolbarButtons() ? Qt::ToolButtonTextUnderIcon
                                                                      : Qt::ToolButtonIconOnly);
    QList<const Command*> sorted;
    for (const Command* command : std::as_const(m_commands)) {
        if (m_settings.isOnToolbar(m_type, *command)) {
            sorted.append(command);
        }
    }
    std::ranges::stable_sort(sorted, {}, [](const Command* command) { return command->toolbarPosition; });
    int group = 0;
    for (qsizetype index = 0; index < sorted.size(); ++index) {
        const int own = sorted.at(index)->toolbarPosition / 100;
        if (index > 0 && own != group) {
            m_toolbar->addSeparator();
        }
        group = own;
        addToolbarCommand(*sorted.at(index));
    }
    m_toolbar->setVisible(!sorted.isEmpty() && m_settings.isToolbarVisible(m_type));
}

void CommandBars::updateStates()
{
    for (const Command* command : std::as_const(m_commands)) {
        const std::optional<CommandState> known = m_target.commandState(command->id);
        CommandState state = known.value_or(CommandState{.enabled = false});
        std::vector<const char*> path = command->menuPath;
        path.push_back(command->caption);
        if (QMenu* submenu = command->kind == CommandKind::Submenu ? m_menus.value(pathKey(path)) : nullptr) {
            submenu->menuAction()->setEnabled(state.enabled);
            submenu->menuAction()->setVisible(state.visible);
        }
        QAction* action = m_actions.value(command->id);
        action->setEnabled(state.enabled);
        action->setVisible(state.visible);
        if (action->isCheckable()) {
            action->setChecked(state.checked);
        }
        action->setText(state.caption.isEmpty() ? commandText(command->caption) : state.caption);
        if (const QString icon = state.iconName.isEmpty() ? command->iconName : state.iconName;
            action->property("icon-name").toString() != icon) {
            action->setProperty("icon-name", icon);
            action->setIcon(artIcon(icon));
        }
    }
    // A menu all of whose items are hidden is not shown (Search of a Picture Compare).
    const QList<QAction*> bar = m_window.menuBar()->actions();
    for (QAction* menu : bar) {
        const QList<QAction*> items = menu->menu() == nullptr ? QList<QAction*>() : menu->menu()->actions();
        menu->setVisible(items.isEmpty() || std::ranges::any_of(items, [](const QAction* item) {
            return item->isVisible() && !item->isSeparator();
        }));
    }
}

void CommandBars::showToolbarMenu(const QPoint& position)
{
    QMenu menu(&m_window);
    const bool hasFilters =
        std::ranges::any_of(m_commands, [](const Command* command) { return command->isDisplayFilter(); });
    if (hasFilters) {
        auto* group = new QActionGroup(&menu);
        const bool custom = m_settings.hasCustomDisplayFilters(m_type);
        const auto addMode = [&](const QString& text, DisplayFilterMode mode) {
            QAction* action = menu.addAction(text);
            action->setCheckable(true);
            action->setActionGroup(group);
            action->setChecked(!custom && m_settings.displayFilterMode(m_type) == mode);
            connect(action, &QAction::triggered, this, [this, mode] { m_settings.setDisplayFilterMode(m_type, mode); });
        };
        addMode(tr("&DropDown Display Filters"), DisplayFilterMode::DropDown);
        addMode(tr("&Favorites Display Filters"), DisplayFilterMode::Favorites);
        addMode(tr("&Toggles Display Filters"), DisplayFilterMode::Toggles);
        menu.addSeparator();
    }
    QAction* large = menu.addAction(tr("&Large Buttons with Text Labels"));
    large->setCheckable(true);
    large->setChecked(m_settings.hasLargeToolbarButtons());
    connect(large, &QAction::triggered, this, [this](bool on) { m_settings.setLargeToolbarButtons(on); });
    menu.addSeparator();
    // The same as the options; enabled once they are built.
    QAction* toolbarOptions = menu.addAction(tr("Toolbar &Options..."));
    const std::optional<CommandState> options = m_target.commandState(QStringLiteral("tools.toolbar-options"));
    toolbarOptions->setEnabled(options && options->enabled);
    connect(toolbarOptions, &QAction::triggered, this,
            [this] { m_target.runCommand(QStringLiteral("tools.toolbar-options"), false); });
    menu.exec(m_toolbar->mapToGlobal(position));
}

} // namespace chrono_compare
