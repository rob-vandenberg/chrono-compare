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

#include "frame/main_window.h"

#include "frame/command_bars.h"
#include "frame/command_icon.h"
#include "frame/session_tab_bar.h"
#include "frame/session_view_registry.h"
#include "frame/window_manager.h"
#include "version.h"

#include <QCloseEvent>
#include <QDragEnterEvent>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// main_window.cpp 0.4.40

// --- Version history ----------------------------------------------------
// v0.4.40: A declined close tells the manager, for the restart after an update
// v0.0.9: A view is cleared; changed sessions are asked about
// v0.0.5: Initial release

namespace chrono_compare {

MainWindow::MainWindow(WindowManager& manager)
    : m_manager(manager)
    , m_tabBar(new SessionTabBar)
    , m_stack(new QStackedWidget)
    , m_commandBars(new CommandBars(*this, *this, CommandRegistry::instance(), manager.commandSettings()))
{
    setAttribute(Qt::WA_DeleteOnClose);
    setAcceptDrops(true);
    auto* central = new QWidget;
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_tabBar);
    layout->addWidget(m_stack);
    setCentralWidget(central);
    statusBar()->setSizeGripEnabled(true);
    statusBar()->hide();

    connect(m_tabBar, &QTabBar::currentChanged, this, &MainWindow::showCurrent);
    connect(m_tabBar, &QTabBar::tabCloseRequested, this, [this](int index) { closeView(viewAt(index)); });
    connect(m_tabBar, &SessionTabBar::contextMenuRequested, this, &MainWindow::showTabMenu);
    connect(m_tabBar, &SessionTabBar::tabDroppedOn, this, [this](int index, MainWindow* window) {
        if (SessionView* view = viewAt(index)) {
            m_manager.moveView(view, window);
        }
    });
    connect(&manager.commandSettings(), &CommandSettings::changed, this, [this] {
        if (const SessionView* view = currentView()) {
            m_commandBars->build(view->type());
        }
    });
}

MainWindow::~MainWindow()
{
    // Views end while the window they report to is still whole.
    m_tabBar->disconnect(this);
    for (SessionView* view : views()) {
        view->disconnect(this);
    }
}

SessionView* MainWindow::viewAt(int index) const
{
    return qobject_cast<SessionView*>(m_tabBar->tabData(index).value<QObject*>());
}

int MainWindow::indexOf(const SessionView* view) const
{
    for (int index = 0; index < m_tabBar->count(); ++index) {
        if (viewAt(index) == view) {
            return index;
        }
    }
    return -1;
}

SessionView* MainWindow::currentView() const
{
    return viewAt(m_tabBar->currentIndex());
}

QList<SessionView*> MainWindow::views() const
{
    QList<SessionView*> views;
    for (int index = 0; index < m_tabBar->count(); ++index) {
        views.append(viewAt(index));
    }
    return views;
}

void MainWindow::insertView(int index, SessionView* view)
{
    m_stack->addWidget(view);
    connect(view, &SessionView::titleChanged, this, &MainWindow::updateTitles);
    connect(view, &SessionView::statusTextsChanged, this, &MainWindow::updateStatusBar);
    connect(view, &SessionView::commandsChanged, this, [this, view] {
        if (view == currentView()) {
            m_commandBars->updateStates();
        }
        updateTitles();
    });
    connect(view, &SessionView::closeRequested, this, [this, view] { closeView(view); });
    connect(view, &SessionView::closeDecided, this, [this, view](bool close) { onCloseDecided(view, close); });

    // The tab knows its view before it becomes the current one.
    const bool blocked = m_tabBar->blockSignals(true);
    m_tabBar->insertTab(index, artIcon(sessionTypeIconName(view->type())), QString());
    m_tabBar->setTabData(index, QVariant::fromValue<QObject*>(view));
    m_tabBar->setCurrentIndex(index);
    m_tabBar->blockSignals(blocked);
    updateTabBarVisibility();
    showCurrent();
}

void MainWindow::addView(SessionView* view)
{
    const bool nextToActive = m_manager.tabOptions().openNextToActiveTab && m_tabBar->count() > 0;
    insertView(nextToActive ? m_tabBar->currentIndex() + 1 : m_tabBar->count(), view);
}

void MainWindow::replaceView(SessionView* previous, SessionView* view)
{
    const int index = indexOf(previous);
    if (index < 0) {
        addView(view);
        return;
    }
    insertView(index, view);
    removeFromTabs(previous);
    previous->hide();
    previous->deleteLater();
}

void MainWindow::removeFromTabs(SessionView* view)
{
    view->disconnect(this);
    m_clearedViews.remove(view);
    m_stack->removeWidget(view);
    m_tabBar->removeTab(indexOf(view));
    updateTabBarVisibility();
}

void MainWindow::takeView(SessionView* view)
{
    removeFromTabs(view);
    if (m_tabBar->count() == 0) {
        close();
    }
}

void MainWindow::setCurrentView(SessionView* view)
{
    m_tabBar->setCurrentIndex(indexOf(view));
}

CloseAnswer MainWindow::queryClose(SessionView* view, const std::function<void()>& resume)
{
    if (m_clearedViews.contains(view)) {
        return CloseAnswer::Close;
    }
    if (view->isModified()) {
        // The person sees what is asked about.
        setCurrentView(view);
    }
    const CloseAnswer answer = view->queryClose();
    if (answer == CloseAnswer::Close) {
        if (!m_manager.mayClose(view)) {
            return CloseAnswer::Stay;
        }
        m_clearedViews.insert(view);
    } else if (answer == CloseAnswer::Later) {
        m_resumeClose = resume;
    }
    return answer;
}

void MainWindow::onCloseDecided(SessionView* view, bool close)
{
    const std::function<void()> resume = std::exchange(m_resumeClose, nullptr);
    if (!close || !resume || !m_manager.mayClose(view)) {
        m_manager.forgetCloseAnswers();
        return;
    }
    m_clearedViews.insert(view);
    resume();
}

CloseAnswer MainWindow::queryCloseAll(const std::function<void()>& resume)
{
    for (SessionView* view : views()) {
        if (const CloseAnswer answer = queryClose(view, resume); answer != CloseAnswer::Close) {
            return answer;
        }
    }
    return CloseAnswer::Close;
}

void MainWindow::forgetCloseAnswers()
{
    m_clearedViews.clear();
    m_closeConfirmed = false;
    m_resumeClose = nullptr;
}

void MainWindow::closeView(SessionView* view)
{
    if (view == nullptr || indexOf(view) < 0) {
        return;
    }
    const CloseAnswer answer = queryClose(view, [this, view] { closeView(view); });
    if (answer != CloseAnswer::Close) {
        if (answer == CloseAnswer::Stay) {
            forgetCloseAnswers();
        }
        return;
    }
    m_manager.keepAutoSaved(*view);
    const TabOptions& options = m_manager.tabOptions();
    const bool windowCloses = options.closingLastTabClosesWindow || options.hideTabBarIfSingleTab;
    if (m_tabBar->count() == 1 && windowCloses) {
        m_manager.windowEmptying(this);
    }
    removeFromTabs(view);
    view->hide();
    view->deleteLater();
    if (m_tabBar->count() > 0) {
        return;
    }
    if (windowCloses) {
        close();
    } else {
        m_manager.openHome(this);
    }
}

void MainWindow::clearView(SessionView* view)
{
    if (view == nullptr || indexOf(view) < 0) {
        return;
    }
    const CloseAnswer answer = queryClose(view, [this, view] { clearView(view); });
    if (answer == CloseAnswer::Stay) {
        forgetCloseAnswers();
    }
    if (answer != CloseAnswer::Close) {
        return;
    }
    SessionView* empty = SessionViewRegistry::instance().createView(view->type(), m_manager, nullptr);
    if (empty == nullptr) {
        return;
    }
    m_manager.keepAutoSaved(*view);
    replaceView(view, empty);
    empty->openRecord(m_manager.sessionStore().defaults(empty->type()));
    empty->markUnchanged();
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (!m_closeConfirmed && m_tabBar->count() > 1 && m_manager.tabOptions().warnWhenClosingMultipleTabs
        && QMessageBox::question(this, tr("Close Window"), tr("Close all %n tabs of this window?", nullptr,
                                                              m_tabBar->count()))
               != QMessageBox::Yes) {
        m_manager.forgetCloseAnswers();
        event->ignore();
        return;
    }
    m_closeConfirmed = true;
    const CloseAnswer answer = queryCloseAll([this] { close(); });
    if (answer != CloseAnswer::Close) {
        if (answer == CloseAnswer::Stay) {
            m_manager.forgetCloseAnswers();
        }
        event->ignore();
        return;
    }
    for (const SessionView* view : views()) {
        m_manager.keepAutoSaved(*view);
    }
    m_manager.windowClosed(this);
    event->accept();
}

void MainWindow::showCurrent()
{
    SessionView* view = currentView();
    if (view == nullptr) {
        return;
    }
    m_stack->setCurrentWidget(view);
    m_commandBars->build(view->type());
    updateTitles();
    updateStatusBar();
    view->setFocus();
}

void MainWindow::updateTitles()
{
    for (int index = 0; index < m_tabBar->count(); ++index) {
        const SessionView* view = viewAt(index);
        // A lone & would mark a letter.
        QString text = view->title().replace(QLatin1Char('&'), QLatin1String("&&"));
        m_tabBar->setTabText(index, view->isModified() ? text + QStringLiteral(" *") : text);
        m_tabBar->setTabToolTip(index, view->windowCaption());
    }
    if (const SessionView* view = currentView()) {
        setWindowTitle(tr("%1 - Chrono Compare %2").arg(view->windowCaption(), programVersion()));
    }
}

void MainWindow::updateStatusBar()
{
    const SessionView* view = currentView();
    const QList<StatusText> texts = view == nullptr ? QList<StatusText>() : view->statusTexts();
    if (texts.size() != m_statusLabels.size()) {
        for (QLabel* label : std::as_const(m_statusLabels)) {
            statusBar()->removeWidget(label);
            label->deleteLater();
        }
        m_statusLabels.clear();
        for (const StatusText& text : texts) {
            auto* label = new QLabel;
            statusBar()->addWidget(label, text.stretch);
            m_statusLabels.append(label);
        }
    }
    for (qsizetype index = 0; index < texts.size(); ++index) {
        m_statusLabels.at(index)->setText(texts.at(index).text);
    }
    statusBar()->setVisible(!texts.isEmpty());
}

void MainWindow::updateTabBarVisibility()
{
    m_tabBar->setVisible(m_tabBar->count() > 1 || !m_manager.tabOptions().hideTabBarIfSingleTab);
}

void MainWindow::applyTabOptions()
{
    updateTabBarVisibility();
}

void MainWindow::showTabMenu(int index, const QPoint& position)
{
    SessionView* view = viewAt(index);
    QMenu menu(this);
    connect(menu.addAction(artIcon(QStringLiteral("command-new-tab")), tr("&New Tab")), &QAction::triggered, this,
            [this] { m_manager.openHome(this); });
    connect(menu.addAction(artIcon(QStringLiteral("command-close-tab")), tr("&Close Tab")), &QAction::triggered, this,
            [this, view] { closeView(view); });
    menu.addSeparator();
    QAction* move = menu.addAction(tr("&Move Tab to New Window"));
    move->setEnabled(m_tabBar->count() > 1);
    connect(move, &QAction::triggered, this, [this, view] { m_manager.moveView(view, nullptr); });
    menu.exec(position);
}

void MainWindow::dragEnterEvent(QDragEnterEvent* event)
{
    const auto* source = qobject_cast<SessionTabBar*>(event->source());
    if (source != nullptr && source != m_tabBar) {
        event->acceptProposedAction();
    }
}

void MainWindow::dropEvent(QDropEvent* event)
{
    if (auto* source = qobject_cast<SessionTabBar*>(event->source())) {
        source->setDropTarget(this);
        event->acceptProposedAction();
    }
}

} // namespace chrono_compare
