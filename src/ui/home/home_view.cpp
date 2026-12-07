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

#include "home/home_view.h"

#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "home/dropped_urls.h"
#include "home/home_command_ids.h"
#include "home/session_management_panel.h"
#include "home/session_summary.h"
#include "home/session_tree.h"
#include "home/session_type_buttons.h"
#include "settings/program_scale.h"

#include <QDragEnterEvent>
#include <QFutureWatcher>
#include <QSettings>
#include <QSplitter>
#include <QVBoxLayout>
#include <QtConcurrentRun>

// --- Version ------------------------------------------------------------
// home_view.cpp 0.2.37

// --- Version history ----------------------------------------------------
// v0.2.37: The sessions never narrower than 212 pixels at 100%
// v0.1.23: Every size follows the scale
// v0.0.5: Initial release

namespace chrono_compare {

namespace {

constexpr const char* pinnedKey = "home/session-management-shown";
constexpr const char* maximizedKey = "home/session-management-maximized";
// The narrowest the sessions get, at 100% (the owner, 29 November 2026).
constexpr int narrowestSessions = 212;

const SessionViewRegistrar<HomeView> registrar(SessionType::Home);

} // namespace

HomeView::HomeView(FrameServices& services, QWidget* parent)
    : SessionView(SessionType::Home, services, parent)
    , m_tree(new SessionTree(services.sessionStore()))
    , m_summary(new SessionSummary)
    , m_management(new SessionManagementPanel(services.sessionStore()))
    , m_buttons(new SessionTypeButtons(services.settings()))
{
    setAcceptDrops(true);
    auto* right = new QWidget;
    auto* rightLayout = new QVBoxLayout(right);
    rightLayout->addWidget(m_summary);
    rightLayout->addWidget(m_management, 1);
    rightLayout->addWidget(m_buttons, 1);
    right->setAutoFillBackground(true);
    right->setBackgroundRole(QPalette::Base);
    auto* splitter = new QSplitter;
    splitter->addWidget(m_tree);
    splitter->addWidget(right);
    splitter->setStretchFactor(1, 1);
    splitter->setChildrenCollapsible(false);
    splitter->setSizes({scaledSize(250), scaledSize(850)});
    whenScaled(m_tree, [tree = m_tree] { tree->setMinimumWidth(scaledSize(narrowestSessions)); });
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(splitter);
    setFocusProxy(m_tree);

    connect(m_tree, &SessionTree::currentChanged, this, &HomeView::showCurrentSession);
    connect(m_tree, &SessionTree::openRequested, this, &HomeView::start);
    connect(m_tree, &SessionTree::editRequested, this, &HomeView::editCurrent);
    connect(m_summary, &SessionSummary::openRequested, this, [this] {
        if (const auto record = m_tree->currentRecord()) {
            start(*record);
        }
    });
    connect(m_summary, &SessionSummary::editRequested, this, &HomeView::editCurrent);
    connect(m_management, &SessionManagementPanel::pinToggled, this, &HomeView::setPinned);
    connect(m_management, &SessionManagementPanel::closeRequested, this, [this] {
        setPinned(false);
        showManagement(false);
    });
    connect(m_buttons, &SessionTypeButtons::startRequested, this, [this](SessionType type) { startType(type, {}); });
    connect(m_buttons, &SessionTypeButtons::pathsDropped, this, &HomeView::startType);

    m_managementShown = services.settings().value(QLatin1String(pinnedKey), false).toBool();
    m_maximized = services.settings().value(QLatin1String(maximizedKey), true).toBool();
    m_management->setPinned(m_managementShown);
    arrangePanels();
    showCurrentSession();
}

QString HomeView::title() const
{
    return sessionTypeCaption(SessionType::Home);
}

QList<StatusText> HomeView::statusTexts() const
{
    if (m_message.isEmpty()) {
        return {};
    }
    return {StatusText{m_message, 1}};
}

void HomeView::showMessage(const QString& message)
{
    m_message = message;
    emit statusTextsChanged();
}

std::optional<CommandState> HomeView::commandState(const QString& id) const
{
    if (id == home_command_ids::showManagement) {
        return CommandState{.checked = m_managementShown};
    }
    if (id == home_command_ids::maximizeManagement) {
        return CommandState{.checked = m_maximized};
    }
    return std::nullopt;
}

bool HomeView::runCommand(const QString& id, bool checked)
{
    if (id == home_command_ids::showManagement) {
        setPinned(checked);
        showManagement(checked);
    } else if (id == home_command_ids::maximizeManagement) {
        setMaximized(checked);
    } else {
        return false;
    }
    return true;
}

void HomeView::start(const SessionRecord& record)
{
    if (!SessionViewRegistry::instance().isAvailable(record.type)) {
        showMessage(tr("%1 is not available yet.").arg(sessionTypeCaption(record.type)));
        return;
    }
    services().openSession(record, SessionOrigin::Home, this);
}

void HomeView::startType(SessionType type, const QStringList& paths)
{
    SessionRecord record = services().sessionStore().defaults(type);
    record.paths = paths;
    start(record);
}

// Which session fits depends on what the paths are, and only the disk knows.
void HomeView::startFitting(const QStringList& paths)
{
    auto* watcher = new QFutureWatcher<SessionRecord>(this);
    connect(watcher, &QFutureWatcher<SessionRecord>::finished, this, [this, watcher] {
        const SessionRecord record = watcher->result();
        watcher->deleteLater();
        startType(record.type, record.paths);
    });
    watcher->setFuture(QtConcurrent::run(sessionForPaths, paths, services().fileSessionTypeChooser()));
}

void HomeView::showCurrentSession()
{
    const std::optional<SessionRecord> record = m_tree->currentRecord();
    m_summary->show(record);
    m_management->show(record);
}

void HomeView::showManagement(bool shown)
{
    m_managementShown = shown;
    arrangePanels();
    emit commandsChanged();
}

void HomeView::editCurrent()
{
    showManagement(true);
}

void HomeView::setPinned(bool pinned)
{
    services().settings().setValue(QLatin1String(pinnedKey), pinned);
    m_management->setPinned(pinned);
}

void HomeView::setMaximized(bool maximized)
{
    m_maximized = maximized;
    services().settings().setValue(QLatin1String(maximizedKey), maximized);
    arrangePanels();
}

void HomeView::arrangePanels()
{
    m_management->setVisible(m_managementShown);
    m_buttons->setVisible(!m_managementShown || !m_maximized);
}

void HomeView::dragEnterEvent(QDragEnterEvent* event)
{
    if (!localPaths(event->mimeData()).isEmpty()) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
    }
}

void HomeView::dropEvent(QDropEvent* event)
{
    event->setDropAction(Qt::CopyAction);
    event->accept();
    startFitting(localPaths(event->mimeData()));
}

} // namespace chrono_compare
