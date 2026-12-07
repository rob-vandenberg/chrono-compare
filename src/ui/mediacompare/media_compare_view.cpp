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

#include "mediacompare/media_compare_view.h"

#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "mediacompare/media_cover.h"
#include "mediacompare/media_details.h"
#include "mediacompare/media_settings_tabs.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "text/text_view_options.h"
#include "textcompare/message_strip.h"

#include <QApplication>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QScrollBar>
#include <QSplitter>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// media_compare_view.cpp 0.2.33

// --- Version history ----------------------------------------------------
// v0.2.33: The details follow the theme
// v0.2.30: Plays the sound
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

const SessionViewRegistrar<MediaCompareView> registrar(SessionType::MediaCompare, [](QWidget* parent) {
    return new SessionSettingsTabs(createMediaSettingsTabs(), parent);
});

} // namespace

MediaCompareView::MediaCompareView(FrameServices& services, QWidget* parent)
    : SessionView(SessionType::MediaCompare, services, parent)
    , m_options(MediaViewOptions::load(services.settings()))
    , m_splitter(new QSplitter)
    , m_left(new MediaSidePanel(MediaSide::Left, m_session, m_player))
    , m_right(new MediaSidePanel(MediaSide::Right, m_session, m_player))
    , m_message(new MessageStrip)
    , m_busy(new QFrame)
    , m_findPanel(new MediaFindPanel)
    , m_details(new MediaDetails)
{
    buildWidgets();
    connectSide(MediaSide::Left);
    connectSide(MediaSide::Right);
    tree(MediaSide::Left).linkTo(tree(MediaSide::Right));
    tree(MediaSide::Right).linkTo(tree(MediaSide::Left));
    buildSessionCommands();
    buildPlayCommands();
    connectPlayer();
    buildEditCommands();
    buildSearchCommands();
    buildViewCommands();

    connect(&m_session, &MediaSession::rowsChanged, this, &MediaCompareView::showRows);
    connect(&m_session, &MediaSession::compared, this, &MediaCompareView::reportResult);
    connect(&m_session, &MediaSession::changedOnDisk, this, &MediaCompareView::askAboutChange);
    connect(&m_session, &MediaSession::sideChanged, this, [this] {
        emit titleChanged();
        emit commandsChanged();
    });
    connect(&m_session, &MediaSession::statusChanged, this, [this] {
        m_isFirstShown = m_isFirstShown || m_session.isLoading();
        m_busy->setVisible(m_session.isComparingSound() && m_session.progress() > 0);
        emit statusTextsChanged();
        emit commandsChanged();
    });
    connect(m_findPanel, &MediaFindPanel::findRequested, this, &MediaCompareView::find);
    connect(m_findPanel, &MediaFindPanel::closed, this, [this] { tree(m_activeSide).setFocus(); });
    connect(&TextViewOptionsNotifier::instance(), &TextViewOptionsNotifier::changed, this, [this] {
        m_options = MediaViewOptions::load(this->services().settings());
        applyOptions();
    });
    applyOptions();
    rememberPaths();
}

void MediaCompareView::buildWidgets()
{
    m_splitter->addWidget(m_left);
    m_splitter->addWidget(m_right);
    m_splitter->setChildrenCollapsible(false);
    m_busy->setFrameShape(QFrame::StyledPanel);
    auto* stop = new QPushButton(tr("Stop"));
    connect(stop, &QPushButton::clicked, &m_session, &MediaSession::cancelSound);
    auto* busyRow = new QHBoxLayout(m_busy);
    setScaledMargins(busyRow, {8, 4, 8, 4});
    busyRow->addWidget(new QLabel(tr("The sound is being compared...")), 1);
    busyRow->addWidget(stop);
    m_busy->hide();
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(m_splitter, 1);
    layout->addWidget(m_busy);
    layout->addWidget(m_message);
    layout->addWidget(m_findPanel);
    layout->addWidget(m_details);
}

void MediaCompareView::connectSide(MediaSide side)
{
    const MediaSidePanel& panel = this->panel(side);
    const MediaTree& items = panel.tree();
    connect(&panel, &MediaSidePanel::pathEntered, this,
            [this, side](const QString& path) { m_session.open(side, path); });
    connect(&panel, &MediaSidePanel::openRequested, this, [this, side] { browse(side); });
    connect(&items, &MediaTree::pathsDropped, this,
            [this, side](const QStringList& paths) { openPaths(side, paths); });
    connect(&items, &MediaTree::menuRequested, this, &MediaCompareView::showMenu);
    connect(&items, &MediaTree::focused, this, [this, side] {
        if (m_activeSide != side) {
            m_activeSide = side;
            // Only one side has selected items.
            tree(otherSide(side)).selectionModel()->clearSelection();
        }
        emit commandsChanged();
    });
    connect(items.selectionModel(), &QItemSelectionModel::selectionChanged, this,
            [this] { emit commandsChanged(); });
    connect(items.selectionModel(), &QItemSelectionModel::currentChanged, this, &MediaCompareView::showCurrent);
}

void MediaCompareView::connectPlayer()
{
    connect(&m_session, &MediaSession::sideChanged, this, [this](MediaSide side) {
        const bool isLoaded = m_session.fileState(side) == MediaSession::FileState::Loaded;
        m_player.setFile(side, isLoaded ? m_session.file(side).path : QString());
    });
    connect(&m_player, &SoundPlayer::stateChanged, this, &MediaCompareView::commandsChanged);
    connect(&m_player, &SoundPlayer::failed, m_message, &MessageStrip::showText);
    connect(&m_player, &SoundPlayer::fileFailed, this, [this](MediaSide side, const QString& reason) {
        m_message->showText((side == MediaSide::Left ? tr("Left file: %1") : tr("Right file: %1")).arg(reason));
    });
}

SessionRecord MediaCompareView::sessionRecord() const
{
    SessionRecord record = SessionView::sessionRecord();
    record.paths = {m_session.file(MediaSide::Left).path, m_session.file(MediaSide::Right).path};
    storeMediaSettings(record, m_session.settings());
    return record;
}

void MediaCompareView::openRecord(const SessionRecord& record)
{
    SessionView::openRecord(record);
    SessionRecord own = record;
    if (own.settings.isEmpty()) {
        own.settings = services().sessionStore().defaults(SessionType::MediaCompare).settings;
    }
    m_session.setSettings(mediaSettingsOf(own));
    m_session.open(record.paths.value(0), record.paths.value(1));
    setFocus();
}

void MediaCompareView::applyRecord(const SessionRecord& record)
{
    SessionView::applyRecord(record);
    m_session.setSettings(mediaSettingsOf(record));
    for (const MediaSide side : {MediaSide::Left, MediaSide::Right}) {
        const QString path = record.paths.value(side == MediaSide::Left ? 0 : 1);
        if (path != m_session.file(side).path) {
            m_session.open(side, path);
        }
    }
}

QList<StatusText> MediaCompareView::statusTexts() const
{
    QString result;
    if (m_session.isLoading()) {
        result = tr("Loading...");
    } else if (m_session.isCompared() && m_session.hasBothSides()) {
        switch (m_session.comparison().kind()) {
        case DifferenceKind::Important:
            result = tr("Important differences");
            break;
        case DifferenceKind::Unimportant:
            result = tr("Unimportant differences");
            break;
        case DifferenceKind::Same:
            result = m_session.isComparingSound()     ? tr("Comparing the sound... %1%").arg(m_session.progress())
                : m_session.soundError().isEmpty() ? tr("Same")
                                                   : tr("Same tags");
            break;
        }
    }
    const double seconds = m_session.loadSeconds();
    const QString loadTime =
        seconds < 0 ? QString() : tr("Load time: %1 seconds").arg(QLocale().toString(seconds, 'f', 2));
    return {{result, 2}, {m_session.soundError(), 2}, {loadTime, 3}};
}

bool MediaCompareView::event(QEvent* event)
{
    // Back from another program, which may have changed the files.
    if (event->type() == QEvent::WindowActivate && isVisible()) {
        m_session.checkDisk();
    }
    return SessionView::event(event);
}

void MediaCompareView::changeEvent(QEvent* event)
{
    SessionView::changeEvent(event);
    if (event->type() == QEvent::PaletteChange && m_details != nullptr) {
        applyOptions();
    }
}

void MediaCompareView::focusInEvent(QFocusEvent* event)
{
    SessionView::focusInEvent(event);
    tree(m_activeSide).setFocus();
}

QString MediaCompareView::messageText() const
{
    return m_message->isHidden() ? QString() : m_message->text();
}

// The items -----------------------------------------------------------------

int MediaCompareView::currentPlace() const
{
    return m_left->tree().rows().placeOf(m_left->tree().currentIndex());
}

void MediaCompareView::showRows()
{
    // The same item stays the current one as long as the files are the same.
    const int place = currentPlace();
    const QString key = place < 0 ? QString() : tree(MediaSide::Left).rows().shown(place).field().key;
    const int scrolled = tree(MediaSide::Left).verticalScrollBar()->value();
    const bool isFirst = std::exchange(m_isFirstShown, false);
    for (const MediaSide side : {MediaSide::Left, MediaSide::Right}) {
        tree(side).setGapsShown(m_session.hasBothSides());
        tree(side).rows().setRows(m_session.comparison().rows, m_filter, m_options.ignoreUnimportant);
    }
    const MediaRowModel& rows = tree(MediaSide::Left).rows();
    if (!isFirst && !key.isEmpty()) {
        // One of several with the same name is looked for at its own place first.
        int found = place < rows.shownCount() && rows.shown(place).field().key == key ? place : -1;
        for (int i = 0; i < rows.shownCount() && found < 0; ++i) {
            found = rows.shown(i).field().key == key ? i : -1;
        }
        goToPlace(m_activeSide, found);
    } else {
        tree(m_activeSide).setCurrentIndex(rows.index(0, 0));
    }
    if (!isFirst) {
        tree(MediaSide::Left).verticalScrollBar()->setValue(scrolled);
    }
    showCurrent();
    if (isFirst) {
        rememberPaths();
        if (NextDifferenceOptions::load(services().settings()).goToFirstWhenLoaded && hasDifferences()) {
            tree(m_activeSide).setCurrentIndex({});
            goToDifference(true);
        }
    }
    emit commandsChanged();
}

void MediaCompareView::showCurrent()
{
    const MediaRowModel& rows = tree(MediaSide::Left).rows();
    const QModelIndex index = tree(MediaSide::Left).currentIndex();
    const MediaRow* row = rows.rowAt(index);
    m_details->showItem(row, rows.kindAt(index), rows.differencesAt(index));
    showCovers(row);
    emit commandsChanged();
}

// The picture of the current item, else the first one.
void MediaCompareView::showCovers(const MediaRow* current)
{
    const QList<MediaRow>& rows = m_session.comparison().rows;
    const MediaRow* shown = nullptr;
    for (const MediaRow& row : rows) {
        if (row.field().isPicture && shown == nullptr) {
            shown = &row;
        }
    }
    if (current != nullptr && current->field().isPicture) {
        shown = current;
    }
    QColor frame;
    if (shown != nullptr) {
        const DifferenceKind kind = shown->effectiveKind(m_options.ignoreUnimportant);
        frame = kind == DifferenceKind::Same    ? QColor()
            : kind == DifferenceKind::Important ? m_colors.importantText
                                                : m_colors.unimportantText;
    }
    for (const MediaSide side : {MediaSide::Left, MediaSide::Right}) {
        MediaCover& cover = panel(side).cover();
        cover.setVisible(shown != nullptr);
        cover.show(shown == nullptr ? std::nullopt : shown->field(side), frame);
    }
}

void MediaCompareView::goToPlace(MediaSide side, int place)
{
    const QModelIndex index = tree(side).rows().indexOfShown(place);
    if (index.isValid()) {
        tree(otherSide(side)).selectionModel()->clearSelection();
        tree(side).setCurrentIndex(index);
        tree(side).scrollTo(index);
        showCurrent();
    }
}

bool MediaCompareView::hasDifferences() const
{
    const MediaRowModel& rows = tree(MediaSide::Left).rows();
    for (int i = 0; i < rows.shownCount(); ++i) {
        if (rows.shown(i).effectiveKind(m_options.ignoreUnimportant) != DifferenceKind::Same) {
            return true;
        }
    }
    return false;
}

void MediaCompareView::goToDifference(bool forward)
{
    const MediaRowModel& rows = tree(MediaSide::Left).rows();
    const NextDifferenceOptions options = NextDifferenceOptions::load(services().settings());
    const int count = rows.shownCount();
    const auto nextFrom = [&](int place) {
        while (place >= 0 && place < count
               && rows.shown(place).effectiveKind(m_options.ignoreUnimportant) == DifferenceKind::Same) {
            place += forward ? 1 : -1;
        }
        return place >= 0 && place < count ? place : -1;
    };
    // A group stands before its first item.
    const QModelIndex current = tree(MediaSide::Left).currentIndex();
    int start = currentPlace();
    if (start >= 0) {
        start += forward ? 1 : -1;
    } else {
        const int firstOfGroup =
            current.isValid() && current.row() > 0 ? rows.rowCount(rows.index(0, 0)) : 0;
        start = forward ? firstOfGroup : firstOfGroup - 1;
    }
    int place = nextFrom(start);
    if (place < 0 && options.wrapAround) {
        place = nextFrom(forward ? 0 : count - 1);
    }
    if (place >= 0) {
        goToPlace(m_activeSide, place);
        tree(m_activeSide).setFocus();
    } else if (options.showMessage) {
        m_message->showText(tr("No more differences were found."));
        QApplication::beep();
    }
}

void MediaCompareView::find(bool forward)
{
    const MediaFindRequest request = m_findPanel->request();
    const MediaRowModel& rows = tree(MediaSide::Left).rows();
    // The left and the right item of each row, one after the other.
    const int count = 2 * rows.shownCount();
    const auto matches = [&](int step) {
        const MediaSide side = step % 2 == 0 ? MediaSide::Left : MediaSide::Right;
        const std::optional<MediaField>& field = rows.shown(step / 2).field(side);
        const Qt::CaseSensitivity sensitivity = request.matchCase ? Qt::CaseSensitive : Qt::CaseInsensitive;
        return (side == MediaSide::Left ? request.left : request.right) && field
            && (field->caption.contains(request.text, sensitivity)
                || field->value.contains(request.text, sensitivity));
    };
    const int place = currentPlace();
    const int start = place < 0 ? (forward ? -1 : count) : 2 * place + (m_activeSide == MediaSide::Right ? 1 : 0);
    for (int i = 1; i <= count; ++i) {
        int step = forward ? start + i : start - i;
        const bool isBeyond = step < 0 || step >= count;
        if (isBeyond && !request.wrap) {
            break;
        }
        step = (step + count) % count;
        if (matches(step)) {
            m_activeSide = step % 2 == 0 ? MediaSide::Left : MediaSide::Right;
            goToPlace(m_activeSide, step / 2);
            // The find panel keeps the focus, so that the next press finds on.
            if (!m_findPanel->isVisible()) {
                tree(m_activeSide).setFocus();
            }
            return;
        }
    }
    const QString text = tr("\"%1\" was not found.").arg(request.text);
    if (m_findPanel->isVisible()) {
        m_findPanel->showMessage(text);
    } else {
        m_message->showText(text);
    }
}

bool MediaCompareView::isCurrentImportant() const
{
    const int place = currentPlace();
    return place >= 0
        && m_session.settings().isImportant(tree(MediaSide::Left).rows().shown(place).field().key);
}

void MediaCompareView::markImportant(bool important)
{
    MediaSettings settings = m_session.settings();
    const MediaTree& items = tree(m_activeSide);
    QList<int> places = items.selectedPlaces();
    if (places.isEmpty()) {
        places.append(currentPlace());
    }
    for (const int place : std::as_const(places)) {
        if (place >= 0) {
            settings.setImportant(items.rows().shown(place).field().key, important);
        }
    }
    m_session.setSettings(settings);
}

// Display -------------------------------------------------------------------

void MediaCompareView::setOptions(const MediaViewOptions& options)
{
    m_options = options;
    m_options.save(services().settings());
    applyOptions();
    emit commandsChanged();
}

void MediaCompareView::applyOptions()
{
    m_colors = MediaColors::load(services().settings(), palette());
    m_splitter->setOrientation(m_options.sideBySide ? Qt::Horizontal : Qt::Vertical);
    m_left->setOptions(m_options, m_colors);
    m_right->setOptions(m_options, m_colors);
    m_details->setVisible(m_options.showDetails);
    m_details->setColors(m_colors, loadEditorFont(services().settings()), palette());
    if (tree(MediaSide::Left).rows().ignoresUnimportant() != m_options.ignoreUnimportant) {
        showRows();
    } else {
        showCurrent();
    }
}

} // namespace chrono_compare
