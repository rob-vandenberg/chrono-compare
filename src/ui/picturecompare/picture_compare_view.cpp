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

#include "picturecompare/picture_compare_view.h"

#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "picturecompare/picture_controls.h"
#include "picturecompare/picture_metadata_tree.h"
#include "picturecompare/picture_pane.h"
#include "picturecompare/picture_settings_tabs.h"
#include "picturecompare/picture_side_panel.h"
#include "settings/scaled_sizes.h"
#include "textcompare/message_strip.h"
#include "textcompare/text_side_panel.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QScrollArea>
#include <QSettings>
#include <QSplitter>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// picture_compare_view.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

constexpr int metadataWidth = 200;

const SessionViewRegistrar<PictureCompareView> registrar(SessionType::PictureCompare, [](QWidget* parent) {
    return new SessionSettingsTabs(createPictureSettingsTabs(), parent);
});

} // namespace

PictureCompareView::PictureCompareView(FrameServices& services, QWidget* parent)
    : SessionView(SessionType::PictureCompare, services, parent)
    , m_options(PictureViewOptions::load(services.settings()))
{
    buildWidgets();
    connectSession();
    buildCommands();
    applyOptions();
    applyColors();
    rememberPaths();
}

void PictureCompareView::buildWidgets()
{
    m_left = new PictureSidePanel(PictureSide::Left, m_session);
    m_right = new PictureSidePanel(PictureSide::Right, m_session);
    m_leftPane = new PicturePane(PicturePane::Kind::Left, m_session, m_viewport);
    m_rightPane = new PicturePane(PicturePane::Kind::Right, m_session, m_viewport);
    m_differencePane = new PicturePane(PicturePane::Kind::Difference, m_session, m_viewport);
    m_currentPane = m_leftPane;
    m_overlays[0] = new PaneOverlay(m_leftPane->viewport());
    m_overlays[1] = new PaneOverlay(m_rightPane->viewport());
    m_controls = new PictureControls(m_session, m_viewport);
    m_metadata = new PictureMetadataTree;
    m_message = new MessageStrip;
    m_message->hide();
    m_busyPanel = new QFrame;
    m_busyPanel->setFrameShape(QFrame::StyledPanel);
    auto* busy = new QHBoxLayout(m_busyPanel);
    setScaledMargins(busy, {8, 4, 8, 4});
    busy->addWidget(new QLabel(tr("The pictures are being compared...")), 1);
    auto* stop = new QPushButton(tr("Stop"));
    busy->addWidget(stop);
    connect(stop, &QPushButton::clicked, &m_session, &PictureSession::cancelCompare);
    m_busyPanel->hide();

    auto* bars = new QHBoxLayout;
    bars->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(bars, 4);
    bars->addWidget(m_left, 1);
    bars->addWidget(m_right, 1);
    // A window that is low shows the controls by scrolling.
    auto* controls = new QScrollArea;
    controls->setWidget(m_controls);
    controls->setWidgetResizable(true);
    controls->setFrameShape(QFrame::NoFrame);
    controls->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    const auto splitter = [](Qt::Orientation orientation, std::initializer_list<QWidget*> widgets) {
        auto* splitter = new QSplitter(orientation);
        splitter->setChildrenCollapsible(false);
        for (QWidget* widget : widgets) {
            splitter->addWidget(widget);
        }
        return splitter;
    };
    QSplitter* pictures = splitter(Qt::Horizontal, {m_leftPane, m_rightPane});
    QSplitter* lower = splitter(Qt::Horizontal, {controls, m_differencePane});
    pictures->setSizes({500, 500});
    lower->setSizes({400, 600});
    QSplitter* panes = splitter(Qt::Vertical, {pictures, lower});
    panes->setSizes({450, 550});
    QSplitter* all = splitter(Qt::Horizontal, {panes, m_metadata});
    all->setSizes({620, 380});
    setScaledMinimumWidth(m_metadata, metadataWidth);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(bars);
    layout->addWidget(all, 1);
    layout->addWidget(m_busyPanel);
    layout->addWidget(m_message);

    for (const PictureSide side : {PictureSide::Left, PictureSide::Right}) {
        PictureSidePanel& panel = this->panel(side);
        connect(&panel, &PictureSidePanel::pathEntered, this, [this, side](const QString& path) {
            openPath(side, path);
            pane(side).setFocus();
        });
        connect(&panel, &PictureSidePanel::openRequested, this, [this, side] { browse(side); });
        connect(&panel, &PictureSidePanel::openClipboardRequested, this, [this, side] { openClipboard(side); });
        connect(&panel, &PictureSidePanel::formatChosen, this,
                [this, side](const QString& id) { applyFormat(side, id); });
        connect(&pane(side), &PicturePane::pathsDropped, this,
                [this, side](const QStringList& paths) { openPaths(side, paths); });
        connect(m_overlays[size_t(side)], &PaneOverlay::cancelClicked, this, [this, side] { openPath(side, {}); });
    }
    for (PicturePane* pane : {m_leftPane, m_rightPane, m_differencePane}) {
        connectPane(*pane);
    }
    connect(m_metadata, &PictureMetadataTree::focused, this, &PictureCompareView::commandsChanged);
    connect(m_metadata, &QTreeWidget::itemSelectionChanged, this, &PictureCompareView::commandsChanged);
    connect(m_controls, &PictureControls::blendToggled, this, &PictureCompareView::toggleBlend);
    connect(m_controls, &PictureControls::shadedToggled, this, [this](bool isShaded) {
        PictureViewOptions options = m_options;
        options.isShaded = isShaded;
        setOptions(options);
    });
}

void PictureCompareView::connectPane(PicturePane& pane)
{
    connect(&pane, &PicturePane::hovered, this, &PictureCompareView::showPlace);
    connect(&pane, &PicturePane::menuRequested, this, &PictureCompareView::showPaneMenu);
    connect(&pane, &PicturePane::offsetDragged, &m_session, &PictureSession::setOffset);
    connect(&pane, &PicturePane::nudged, this, [this](const QPoint& by) { m_session.setOffset(m_session.offset() + by); });
    connect(&pane, &PicturePane::focused, this, [this, shown = &pane] {
        m_currentPane = shown;
        if (shown->kind() != PicturePane::Kind::Difference) {
            m_currentSide = shown->kind() == PicturePane::Kind::Left ? PictureSide::Left : PictureSide::Right;
        }
        emit commandsChanged();
    });
}

void PictureCompareView::connectSession()
{
    connect(&m_session, &PictureSession::statusChanged, this, [this] {
        m_busyPanel->setVisible(m_session.isSlow() && m_session.isComparing());
        showOverlays();
        emit statusTextsChanged();
        emit commandsChanged();
    });
    connect(&m_session, &PictureSession::sideChanged, this, [this] {
        m_metadata->setRows(m_session.metadata());
        showOverlays();
        emit titleChanged();
        emit commandsChanged();
    });
    connect(&m_session, &PictureSession::picturesChanged, this, [this] {
        m_viewport.setCanvas(m_session.canvas());
        m_fullScreenViewport.setCanvas(m_session.canvas());
    });
    connect(&m_session, &PictureSession::settingsChanged, this, [this] {
        m_metadata->setVisible(m_session.settings().compareMetadata);
        emit commandsChanged();
    });
    connect(&m_session, &PictureSession::compared, this, [this] {
        rememberPaths();
        reportResult();
    });
    connect(&m_session, &PictureSession::changedOnDisk, this, &PictureCompareView::askAboutChange);
    connect(&m_viewport, &PictureViewport::changed, this, &PictureCompareView::commandsChanged);
    connect(&PictureColorsNotifier::instance(), &PictureColorsNotifier::changed, this,
            &PictureCompareView::applyColors);
}

SessionRecord PictureCompareView::sessionRecord() const
{
    SessionRecord record = SessionView::sessionRecord();
    record.paths = {m_session.file(PictureSide::Left).path, m_session.file(PictureSide::Right).path};
    storePictureSettings(record, m_session.settings());
    return record;
}

void PictureCompareView::openRecord(const SessionRecord& record)
{
    SessionView::openRecord(record);
    SessionRecord own = record;
    if (own.settings.isEmpty()) {
        own.settings = services().sessionStore().defaults(SessionType::PictureCompare).settings;
    }
    m_session.setSettings(pictureSettingsOf(own));
    m_session.open(record.paths.value(0), record.paths.value(1));
    setFocus();
}

void PictureCompareView::applyRecord(const SessionRecord& record)
{
    SessionView::applyRecord(record);
    m_session.setSettings(pictureSettingsOf(record));
    for (const PictureSide side : {PictureSide::Left, PictureSide::Right}) {
        const QString path = record.paths.value(side == PictureSide::Left ? 0 : 1);
        if (path != m_session.file(side).path) {
            openPath(side, path);
        }
    }
}

QList<StatusText> PictureCompareView::statusTexts() const
{
    QString result;
    if (m_session.isLoading()) {
        result = tr("Loading...");
    } else if (!m_session.compareError().isEmpty()) {
        result = m_session.compareError();
    } else if (const auto found = m_session.result()) {
        result = *found == PictureSession::Result::Same       ? tr("Same")
            : *found == PictureSession::Result::Unimportant ? tr("Unimportant differences")
                                                            : tr("Important differences");
    } else if (m_session.isComparing() && m_session.hasBothSides()) {
        result = tr("Comparing...");
    }
    const double seconds = m_session.loadSeconds();
    const QString loadTime =
        seconds < 0 ? QString() : tr("Load time: %1 seconds").arg(QLocale().toString(seconds, 'f', 1));
    return {{result, 3}, {QString(), 4}, {loadTime, 4}};
}

bool PictureCompareView::event(QEvent* event)
{
    // Back from another program, which may have changed the files.
    if (event->type() == QEvent::WindowActivate && isVisible()) {
        m_session.checkDisk();
    }
    return SessionView::event(event);
}

void PictureCompareView::focusInEvent(QFocusEvent* event)
{
    SessionView::focusInEvent(event);
    m_currentPane->setFocus();
}

QString PictureCompareView::paneMessage(PictureSide side) const
{
    const PictureFile& file = m_session.file(side);
    return m_session.fileState(side) == PictureSession::FileState::Failed ? file.error.reason : QString();
}

// A side without a picture says why.
void PictureCompareView::showOverlays()
{
    for (const PictureSide side : {PictureSide::Left, PictureSide::Right}) {
        PaneOverlay* overlay = m_overlays[size_t(side)];
        switch (m_session.fileState(side)) {
        case PictureSession::FileState::Failed:
            overlay->showMessage(paneMessage(side));
            break;
        case PictureSession::FileState::Loading:
            if (m_session.isSlow()) {
                overlay->showProgress(tr("Loading..."), 0);
                break;
            }
            [[fallthrough]];
        default:
            overlay->hide();
        }
    }
}

void PictureCompareView::showPlace(std::optional<QPoint> place)
{
    m_controls->showPlace(place);
    m_leftPane->setMark(place);
    m_rightPane->setMark(place);
}

// Display -------------------------------------------------------------------

void PictureCompareView::setOptions(const PictureViewOptions& options)
{
    m_options = options;
    m_options.save(services().settings());
    applyOptions();
    emit commandsChanged();
}

void PictureCompareView::applyOptions()
{
    m_left->setInfoVisible(m_options.showFileInfo);
    m_right->setInfoVisible(m_options.showFileInfo);
    m_metadata->setOptions(m_options);
    m_session.setShaded(m_options.isShaded);
}

void PictureCompareView::applyColors()
{
    const PictureColors colors = PictureColors::load(services().settings());
    for (PicturePane* pane : {m_leftPane, m_rightPane, m_differencePane, m_fullScreen.data()}) {
        if (pane != nullptr) {
            pane->setColors(colors);
        }
    }
    m_controls->setColors(colors);
    m_session.setColors(colors.differenceColors());
}

void PictureCompareView::showFullScreen()
{
    if (m_fullScreen) {
        return;
    }
    m_fullScreenViewport.setCanvas(m_session.canvas());
    m_fullScreenViewport.fit();
    m_fullScreen = new PicturePane(m_currentPane->kind(), m_session, m_fullScreenViewport, this);
    m_fullScreen->setWindowFlags(Qt::Window);
    m_fullScreen->setAttribute(Qt::WA_DeleteOnClose);
    m_fullScreen->setFrameShape(QFrame::NoFrame);
    m_fullScreen->setWindowTitle(windowCaption());
    m_fullScreen->setColors(PictureColors::load(services().settings()));
    connect(m_fullScreen, &PicturePane::offsetDragged, &m_session, &PictureSession::setOffset);
    connect(m_fullScreen, &PicturePane::nudged, this,
            [this](const QPoint& by) { m_session.setOffset(m_session.offset() + by); });
    connect(m_fullScreen, &PicturePane::escaped, m_fullScreen, &QWidget::close);
    m_fullScreen->showFullScreen();
    m_fullScreen->setFocus();
}

} // namespace chrono_compare
