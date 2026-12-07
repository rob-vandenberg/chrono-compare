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

#include "hex/hex_compare_view.h"

#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "hex/hex_find_panel.h"
#include "hex/hex_settings_tabs.h"
#include "hex/hex_side_panel.h"
#include "hex/hex_thumbnail.h"
#include "settings/scaled_sizes.h"
#include "text/text_view_options.h"

#include <QApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSettings>
#include <QSplitter>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// hex_compare_view.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.15: Tells its result
// v0.0.14: Joined to the session settings; next difference options; a notice in the status bar
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

const SessionViewRegistrar<HexCompareView> registrar(SessionType::HexCompare, [](QWidget* parent) {
    return new SessionSettingsTabs(createHexSettingsTabs(), parent);
});

QFrame* messageFrame(QLabel* label)
{
    auto* frame = new QFrame;
    frame->setFrameShape(QFrame::StyledPanel);
    auto* layout = new QHBoxLayout(frame);
    setScaledMargins(layout, {8, 4, 8, 4});
    layout->addWidget(label, 1);
    frame->hide();
    return frame;
}

} // namespace

HexCompareView::HexCompareView(FrameServices& services, QWidget* parent)
    : SessionView(SessionType::HexCompare, services, parent)
    , m_cursor(m_session)
    , m_editor(m_session, m_cursor)
    , m_finder(m_session, m_cursor)
    , m_options(HexViewOptions::load(services.settings()))
{
    buildWidgets();
    connectSession();
    buildCommands();
    applyOptions();
    rememberPaths();
}

void HexCompareView::buildWidgets()
{
    m_thumbnail = new HexThumbnail(m_session, m_cursor);
    m_splitter = new QSplitter;
    m_left = new HexSidePanel(HexSide::Left, m_session, m_cursor, m_editor);
    m_right = new HexSidePanel(HexSide::Right, m_session, m_cursor, m_editor);
    m_splitter->addWidget(m_left);
    m_splitter->addWidget(m_right);
    m_splitter->setChildrenCollapsible(false);
    m_findPanel = new HexFindPanel(m_finder);
    m_message = new QLabel;
    m_messagePanel = messageFrame(m_message);
    m_busyPanel = messageFrame(new QLabel(tr("The files are being compared...")));
    auto* stop = new QPushButton(tr("Stop"));
    m_busyPanel->layout()->addWidget(stop);
    connect(stop, &QPushButton::clicked, &m_session, &HexSession::cancelCompare);

    auto* panes = new QHBoxLayout;
    panes->setSpacing(0);
    panes->addWidget(m_thumbnail);
    panes->addWidget(m_splitter, 1);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(panes, 1);
    layout->addWidget(m_busyPanel);
    layout->addWidget(m_messagePanel);
    layout->addWidget(m_findPanel);

    for (const HexSide side : {HexSide::Left, HexSide::Right}) {
        HexSidePanel& panel = this->panel(side);
        connect(&panel, &HexSidePanel::pathEntered, this, [this, side](const QString& path) { openPath(side, path); });
        connect(&panel, &HexSidePanel::openRequested, this, [this, side] { browse(side); });
        connect(&panel, &HexSidePanel::saveRequested, this, [this, side] { save(side, false); });
        connect(&panel, &HexSidePanel::formatChosen, this, [this, side](const QString& id) { applyFormat(side, id); });
        connect(panel.pane(), &HexPane::resized, this, &HexCompareView::updateRowLength);
        connect(panel.pane(), &HexPane::focused, this, &HexCompareView::commandsChanged);
        connect(panel.pane(), &HexPane::menuRequested, this, &HexCompareView::showEditMenu);
        connect(panel.pane(), &HexPane::pathsDropped, this,
                [this, side](const QStringList& paths) { openPaths(side, paths); });
    }
    connect(m_findPanel, &HexFindPanel::closed, this, [this] { panel(m_cursor.side()).pane()->setFocus(); });
}

void HexCompareView::connectSession()
{
    connect(&m_session, &HexSession::statusChanged, this, [this] {
        m_busyPanel->setVisible(m_session.isComparing() && m_session.progress() > 0);
        m_findPanel->setReplaceAllowed(m_session.canEdit(HexSide::Left) || m_session.canEdit(HexSide::Right));
        emit statusTextsChanged();
        emit commandsChanged();
    });
    connect(&m_session, &HexSession::sideChanged, this, [this] {
        emit titleChanged();
        emit commandsChanged();
    });
    connect(&m_session, &HexSession::alignmentChanged, this, [this] {
        updateRowLength();
        emit commandsChanged();
    });
    connect(&m_session, &HexSession::compared, this, [this] {
        if (m_rowAfterReload >= 0) {
            m_cursor.setTopRow(std::exchange(m_rowAfterReload, -1));
        }
        rememberPaths();
        reportResult();
    });
    connect(&m_session, &HexSession::saveFinished, this, &HexCompareView::saved);
    connect(&m_session, &HexSession::changedOnDisk, this, &HexCompareView::askAboutChange);
    connect(&m_cursor, &HexCursor::changed, this, [this] {
        m_messagePanel->hide();
        if (!std::exchange(m_notice, {}).isEmpty()) {
            emit statusTextsChanged();
        }
        emit commandsChanged();
    });
    connect(&m_cursor, &HexCursor::modeChanged, this, &HexCompareView::statusTextsChanged);
    connect(&m_editor, &HexEditor::notice, this, [this](const QString& text) {
        m_notice = text;
        emit statusTextsChanged();
    });
    connect(&m_editor, &HexEditor::message, this, &HexCompareView::showMessage);
    connect(&m_finder, &HexFinder::found, this, [this] {
        // The find panel keeps the focus, so that the next press finds on.
        if (!m_findPanel->isVisible()) {
            panel(m_cursor.side()).pane()->setFocus();
        }
    });
    connect(&m_finder, &HexFinder::message, this, [this](const QString& text) {
        if (!m_findPanel->isVisible()) {
            showMessage(text);
        }
    });
}

SessionRecord HexCompareView::sessionRecord() const
{
    SessionRecord record = SessionView::sessionRecord();
    record.paths = {m_session.file(HexSide::Left).path, m_session.file(HexSide::Right).path};
    storeHexSettings(record, m_session.settings());
    return record;
}

void HexCompareView::openRecord(const SessionRecord& record)
{
    SessionView::openRecord(record);
    SessionRecord own = record;
    if (own.settings.isEmpty()) {
        own.settings = services().sessionStore().defaults(SessionType::HexCompare).settings;
    }
    m_session.setSettings(hexSettingsOf(own));
    m_session.open(record.paths.value(0), record.paths.value(1));
    setFocus();
}

void HexCompareView::applyRecord(const SessionRecord& record)
{
    SessionView::applyRecord(record);
    m_session.setSettings(hexSettingsOf(record));
    for (const HexSide side : {HexSide::Left, HexSide::Right}) {
        const QString path = record.paths.value(side == HexSide::Left ? 0 : 1);
        if (path != m_session.file(side).path) {
            openPath(side, path);
        }
    }
}

QList<StatusText> HexCompareView::statusTexts() const
{
    QString result;
    if (m_session.isLoading()) {
        result = tr("Loading...");
    } else if (m_session.isComparing()) {
        result = tr("Comparing... %1%").arg(m_session.progress());
    } else if (!m_session.compareError().isEmpty()) {
        result = m_session.compareError();
    } else if (m_session.isCompared() && m_session.hasBothSides()) {
        result = m_session.alignment().hasDifferences() ? tr("Binary differences") : tr("Binary same");
    }
    const double seconds = m_session.loadSeconds();
    const QString loadTime =
        seconds < 0 ? QString() : tr("Load time: %1 seconds").arg(QLocale().toString(seconds, 'f', 2));
    return {{result, 2},
            {m_cursor.isInserting() ? tr("Insert") : tr("Overwrite"), 1},
            {m_notice.isEmpty() ? loadTime : m_notice, 4}};
}

bool HexCompareView::event(QEvent* event)
{
    // Back from another program, which may have changed the files.
    if (event->type() == QEvent::WindowActivate && isVisible()) {
        m_session.checkDisk();
    }
    return SessionView::event(event);
}

void HexCompareView::focusInEvent(QFocusEvent* event)
{
    SessionView::focusInEvent(event);
    panel(m_cursor.side()).pane()->setFocus();
}

QString HexCompareView::messageText() const
{
    return m_messagePanel->isHidden() ? QString() : m_message->text();
}

void HexCompareView::showMessage(const QString& text)
{
    m_message->setText(text);
    m_messagePanel->setVisible(!text.isEmpty());
}

void HexCompareView::goToDifference(bool forward)
{
    const HexAlignment& alignment = m_session.alignment();
    const NextDifferenceOptions options = NextDifferenceOptions::load(services().settings());
    HexAlignment::Run run = forward ? alignment.nextRun(m_cursor.cell()) : alignment.previousRun(m_cursor.cell());
    if (run.isEmpty() && options.wrapAround) {
        const HexAlignment::Run first = alignment.runAt(0);
        run = !forward ? alignment.previousRun(alignment.cellCount()) : first.isEmpty() ? alignment.nextRun(0) : first;
    }
    if (run.isEmpty()) {
        if (options.showMessage) {
            showMessage(tr("No more differences were found."));
            QApplication::beep();
        }
        return;
    }
    m_cursor.setPosition(m_session.visible().fromCell(run.start));
    panel(m_cursor.side()).pane()->setFocus();
}

// Display -------------------------------------------------------------------

void HexCompareView::setOptions(const HexViewOptions& options)
{
    m_options = options;
    m_options.save(services().settings());
    applyOptions();
    emit commandsChanged();
}

void HexCompareView::applyOptions()
{
    m_splitter->setOrientation(m_options.sideBySide ? Qt::Horizontal : Qt::Vertical);
    m_thumbnail->setVisible(m_options.showThumbnail);
    m_left->setOptions(m_options);
    m_right->setOptions(m_options);
    updateRowLength();
}

// Both panes have the same rows, so the narrower one decides.
void HexCompareView::updateRowLength()
{
    m_cursor.setRowLength(std::min(m_left->pane()->fittingRowLength(), m_right->pane()->fittingRowLength()));
}

} // namespace chrono_compare
