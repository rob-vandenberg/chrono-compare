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

#include "settings/section_shortcuts.h"

#include "frame/command_icon.h"
#include "frame/window_manager.h"
#include "settings/elided_label.h"
#include "settings/program_scale.h"
#include "settings/settings_section_registry.h"
#include "settings/shortcut_edit.h"

#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <optional>

// --- Version ------------------------------------------------------------
// section_shortcuts.cpp 0.4.39

// --- Version history ----------------------------------------------------
// v0.4.39: A long name ends in "…" so the keys, x and + always stay in sight
// v0.3.38: Initial release: Settings > Keyboard shortcuts, as Chrono IP Scanner's page

namespace chrono_compare {

namespace {

const SettingsSectionRegistrar<ShortcutsSection> registrar(
    settings_sections::shortcuts, QT_TRANSLATE_NOOP("SettingsSections", "Keyboard shortcuts"), 950);

// The small square x and + buttons, at 100%.
constexpr int buttonPixels = 22;

// The menus in the order of the menu bar.
constexpr std::array menuOrder = {menus::session, menus::file,   menus::actions, menus::edit,
                                  menus::search,  menus::view,   menus::tools,   menus::help};

bool canHaveKey(const Command& command)
{
    return command.kind != CommandKind::Submenu && command.kind != CommandKind::ToolbarWidget;
}

int menuIndex(const Command& command)
{
    if (command.menuPath.empty()) {
        return static_cast<int>(menuOrder.size());
    }
    const auto found = std::ranges::find_if(
        menuOrder, [&command](const char* menu) { return qstrcmp(menu, command.menuPath.front()) == 0; });
    return static_cast<int>(found - menuOrder.begin());
}

QString plain(const char* text)
{
    return commandText(text).remove(QLatin1Char('&'));
}

QString headingOf(const Command& command)
{
    return command.menuPath.empty() ? QString() : plain(command.menuPath.front());
}

QString subheadingOf(const Command& command)
{
    return command.menuPath.size() < 2 ? QString() : plain(command.menuPath.at(1));
}

QToolButton* squareButton(const QString& text, const QString& name)
{
    auto* button = new QToolButton;
    button->setText(text);
    button->setObjectName(name);
    button->setFocusPolicy(Qt::NoFocus);
    button->setFixedSize(scaledSize(buttonPixels), scaledSize(buttonPixels));
    return button;
}

} // namespace

CatchKeyDialog::CatchKeyDialog(const QString& commandWords, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Press the new key"));
    auto* layout = new QVBoxLayout(this);
    //: %1 is the name of a command
    auto* says = new QLabel(tr("Press a key for \"%1\"").arg(commandWords));
    says->setTextFormat(Qt::PlainText);
    says->setWordWrap(true);
    layout->addWidget(says);
    auto* cancel = new QPushButton(tr("Cancel"));
    cancel->setObjectName(QStringLiteral("cancel-catching-a-key"));
    cancel->setFocusPolicy(Qt::NoFocus);
    cancel->setAutoDefault(false);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    auto* buttons = new QHBoxLayout;
    buttons->addStretch(1);
    buttons->addWidget(cancel);
    layout->addLayout(buttons);
}

bool CatchKeyDialog::event(QEvent* event)
{
    // A key that is a shortcut somewhere, or Tab, must come here and not do what it does.
    if (event->type() == QEvent::ShortcutOverride) {
        event->accept();
        return true;
    }
    if (event->type() == QEvent::KeyPress) {
        keyPressEvent(static_cast<QKeyEvent*>(event));
        return true;
    }
    return QDialog::event(event);
}

void CatchKeyDialog::keyPressEvent(QKeyEvent* event)
{
    event->accept();
    if (event->key() == Qt::Key_Escape && event->modifiers() == Qt::NoModifier) {
        reject();
        return;
    }
    const QString key = pressedShortcut(*event);
    if (key.isEmpty()) {
        return; // nothing that is a shortcut pressed yet
    }
    m_key = key;
    accept();
}

ShortcutsSection::ShortcutsSection(const SettingsContext& context)
    : m_staged(CommandRegistry::instance(), context.windows.commandSettings())
    , m_view(new QComboBox)
    , m_scroll(new QScrollArea)
{
    m_reassign = [this](const QString& key, const Command& holder, const Command& taker) {
        QMessageBox asking(QMessageBox::Question, tr("Keyboard shortcuts"), tr("This key has already been assigned"),
                           QMessageBox::Ok | QMessageBox::Cancel, this);
        asking.setObjectName(QStringLiteral("key-already-assigned"));
        //: %1 is the key; %2 and %3 are commands, each with its menu
        asking.setInformativeText(tr("%1 is assigned to \"%2\". Reassign it to \"%3\"?")
                                      .arg(shortcutText(key), placeOf(holder), placeOf(taker)));
        asking.setDefaultButton(QMessageBox::Cancel);
        return asking.exec() == QMessageBox::Ok;
    };
    addHeading(tr("Keyboard shortcuts"));
    for (const SessionType type : allSessionTypes()) {
        m_view->addItem(artIcon(sessionTypeIconName(type)), sessionTypeCaption(type), static_cast<int>(type));
    }
    auto* viewLabel = new QLabel(tr("Select &view:"));
    viewLabel->setBuddy(m_view);
    auto* top = new QHBoxLayout;
    top->addWidget(viewLabel);
    top->addWidget(m_view);
    top->addStretch(1);
    rows()->addLayout(top);
    m_scroll->setFrameShape(QFrame::NoFrame);
    m_scroll->setWidgetResizable(true);
    m_scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    rows()->addWidget(m_scroll, 1);
    fillHeight();
    connect(m_view, &QComboBox::currentIndexChanged, this, [this] {
        showRows();
        m_scroll->verticalScrollBar()->setValue(0);
    });
}

void ShortcutsSection::load()
{
    m_staged.load();
    showRows();
}

void ShortcutsSection::apply()
{
    m_staged.apply(StagedPart::Shortcuts);
}

void ShortcutsSection::showDefaults()
{
    m_staged.showDefaults(StagedPart::Shortcuts);
    showRows();
}

SessionType ShortcutsSection::currentType() const
{
    return static_cast<SessionType>(m_view->currentData().toInt());
}

const Command* ShortcutsSection::commandOf(const QString& id) const
{
    for (const Command* command : m_staged.commands(currentType())) {
        if (command->id == id) {
            return command;
        }
    }
    return nullptr;
}

QStringList ShortcutsSection::keys(const QString& id) const
{
    const Command* command = commandOf(id);
    return command == nullptr ? QStringList() : m_staged.state(currentType(), command).shortcuts;
}

QString ShortcutsSection::placeOf(const Command& command) const
{
    QStringList parts;
    for (const char* menu : command.menuPath) {
        parts.append(plain(menu));
    }
    parts.append(commandPlainCaption(command));
    return parts.join(QStringLiteral(" > "));
}

void ShortcutsSection::setKeys(const Command& command, const QStringList& keys)
{
    StagedCommands::State state = m_staged.state(currentType(), &command);
    state.shortcuts = keys;
    // A command of all views changes in all of them.
    m_staged.setState(currentType(), &command, state);
}

void ShortcutsSection::addKey(const QString& id)
{
    const Command* command = commandOf(id);
    if (command == nullptr) {
        return;
    }
    CatchKeyDialog catching(commandPlainCaption(*command), this);
    catching.setObjectName(QStringLiteral("catch-a-key"));
    if (catching.exec() == QDialog::Accepted && !catching.key().isEmpty()) {
        giveKey(id, catching.key());
    }
}

void ShortcutsSection::giveKey(const QString& id, const QString& key)
{
    const Command* command = commandOf(id);
    if (command == nullptr || key.isEmpty()) {
        return;
    }
    QStringList now = keys(id);
    if (now.contains(key, Qt::CaseInsensitive) || !mayTake(*command, key)) {
        return;
    }
    now.append(key);
    setKeys(*command, now);
    showRows();
}

void ShortcutsSection::removeKey(const QString& id, const QString& key)
{
    const Command* command = commandOf(id);
    if (command == nullptr) {
        return;
    }
    QStringList now = keys(id);
    now.removeIf([&key](const QString& each) { return each.compare(key, Qt::CaseInsensitive) == 0; });
    setKeys(*command, now);
    showRows();
}

bool ShortcutsSection::mayTake(const Command& command, const QString& key)
{
    // A command of all views takes it in all of them.
    const QList<SessionType> types = command.sessionTypes.isEmpty() ? allSessionTypes()
                                                                    : QList<SessionType>{currentType()};
    bool asked = false;
    for (const SessionType type : types) {
        const Command* holder = m_staged.commandWithShortcut(type, key, &command);
        if (holder == nullptr) {
            continue;
        }
        if (!asked && !m_reassign(key, *holder, command)) {
            return false;
        }
        asked = true;
        StagedCommands::State state = m_staged.state(type, holder);
        state.shortcuts.removeIf([&key](const QString& each) { return each.compare(key, Qt::CaseInsensitive) == 0; });
        m_staged.setState(type, holder, state);
    }
    return true;
}

void ShortcutsSection::showRows()
{
    // Built again whole: the place in the list is kept.
    const int scrolled = m_scroll->verticalScrollBar()->value();
    QList<const Command*> commands = m_staged.commands(currentType());
    commands.removeIf([](const Command* command) { return !canHaveKey(*command); });
    std::ranges::stable_sort(commands, [](const Command* one, const Command* other) {
        if (menuIndex(*one) != menuIndex(*other)) {
            return menuIndex(*one) < menuIndex(*other);
        }
        if (subheadingOf(*one).isEmpty() != subheadingOf(*other).isEmpty()) {
            return subheadingOf(*one).isEmpty(); // the items of the menu itself before its submenus
        }
        return one->menuPosition < other->menuPosition;
    });

    auto* page = new QWidget;
    auto* grid = new QGridLayout(page);
    grid->setContentsMargins(0, 0, scaledSize(4), 0);
    grid->setHorizontalSpacing(scaledSize(6));
    grid->setVerticalSpacing(scaledSize(2));
    // The words take all the spare room, so each key stands right beside its x and +.
    grid->setColumnStretch(0, 1);
    const int indent = scaledSize(16);
    QFont bold = font();
    bold.setBold(true);
    const QColor grey = palette().color(QPalette::PlaceholderText);

    int row = 0;
    std::optional<QString> heading;
    QString subheading;
    for (const Command* command : std::as_const(commands)) {
        if (heading != headingOf(*command)) {
            heading = headingOf(*command);
            subheading.clear();
            if (row > 0) {
                grid->setRowMinimumHeight(row++, scaledSize(8));
            }
            // The commands in no menu stand last, on the toolbar only.
            auto* label = new ElidedLabel(heading->isEmpty() ? tr("Toolbar") : *heading);
            label->setFont(bold);
            grid->addWidget(label, row++, 0, 1, 4);
        }
        if (subheading != subheadingOf(*command)) {
            subheading = subheadingOf(*command);
            if (!subheading.isEmpty()) {
                auto* label = new ElidedLabel(subheading);
                label->setFont(bold);
                label->setContentsMargins(indent, 0, 0, 0);
                grid->addWidget(label, row++, 0, 1, 4);
            }
        }
        auto* words = new ElidedLabel(commandPlainCaption(*command));
        words->setObjectName(QStringLiteral("words-") + command->id);
        words->setToolTip(commandText(command->description));
        words->setContentsMargins(subheading.isEmpty() ? indent : 2 * indent, 0, 0, 0);
        grid->addWidget(words, row, 0);
        const QStringList keys = m_staged.state(currentType(), command).shortcuts;
        if (keys.isEmpty()) {
            auto* none = new QLabel(tr("no key"));
            none->setObjectName(QStringLiteral("no-key-") + command->id);
            QPalette greyed = none->palette();
            greyed.setColor(QPalette::WindowText, grey);
            none->setPalette(greyed);
            grid->addWidget(none, row, 1);
        }
        for (qsizetype at = 0; at < keys.size(); ++at) {
            const QString key = keys.at(at);
            auto* shown = new QLabel(shortcutText(key));
            shown->setObjectName(QStringLiteral("key-%1-%2").arg(command->id).arg(at));
            grid->addWidget(shown, row + static_cast<int>(at), 1);
            QToolButton* remove =
                squareButton(QStringLiteral("×"), QStringLiteral("remove-%1-%2").arg(command->id).arg(at));
            connect(remove, &QToolButton::clicked, this, [this, id = command->id, key] { removeKey(id, key); });
            grid->addWidget(remove, row + static_cast<int>(at), 2);
        }
        QToolButton* add = squareButton(QStringLiteral("+"), QStringLiteral("add-") + command->id);
        connect(add, &QToolButton::clicked, this, [this, id = command->id] { addKey(id); });
        grid->addWidget(add, row, 3);
        row += std::max<int>(1, static_cast<int>(keys.size()));
    }
    grid->setRowStretch(row, 1);
    // The x or + pressed is still in its click: the old rows go when it is done.
    if (QWidget* old = m_scroll->takeWidget()) {
        old->setParent(nullptr);
        old->deleteLater();
    }
    m_scroll->setWidget(page);
    m_scroll->verticalScrollBar()->setValue(scrolled);
}

} // namespace chrono_compare
