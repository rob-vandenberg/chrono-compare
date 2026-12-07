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

#include "tablecompare/table_compare_view.h"

#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "settings/program_scale.h"
#include "settings/scaled_sizes.h"
#include "tablecompare/table_details.h"
#include "tablecompare/table_find_panel.h"
#include "tablecompare/table_settings_tabs.h"
#include "tablecompare/table_sheet_tabs.h"
#include "tablecompare/table_side_panel.h"
#include "text/thumbnail_widget.h"
#include "textcompare/format_choice.h"
#include "textcompare/message_strip.h"

#include <QKeyEvent>
#include <QLocale>
#include <QSettings>
#include <QSplitter>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// table_compare_view.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Finding waits while other work runs
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

const SessionViewRegistrar<TableCompareView> registrar(SessionType::TableCompare, [](QWidget* parent) {
    return new SessionSettingsTabs(createTableSettingsTabs(), parent);
});

} // namespace

TableCompareView::TableCompareView(FrameServices& services, QWidget* parent)
    : SessionView(SessionType::TableCompare, services, parent)
    , m_display(m_session)
    , m_cursor(m_display)
    , m_editor(m_display, m_cursor)
    , m_finder(m_display, m_cursor, m_editor)
    , m_widths(m_display)
    , m_options(TableViewOptions::load(services.settings()))
{
    buildWidgets();
    connectParts();
    buildCommands();
    applyOptions();
    applyLook();
    rememberPaths();
}

TableCompareView::~TableCompareView()
{
    // What is told while the parts go must not reach this view.
    m_session.disconnect(this);
    m_display.disconnect(this);
    m_cursor.disconnect(this);
    // Before the parts they show.
    for (QWidget* widget :
         std::initializer_list<QWidget*>{m_splitter, m_details, m_sheetTabs, m_findPanel, m_thumbnail}) {
        widget->disconnect(this);
        delete widget;
    }
}

TableGrid& TableCompareView::grid(TableSide side) const
{
    return panel(side).grid();
}

void TableCompareView::buildWidgets()
{
    m_thumbnail = new ThumbnailWidget;
    m_splitter = new QSplitter;
    m_left = new TableSidePanel(TableSide::Left, m_display, m_cursor, m_editor, m_widths);
    m_right = new TableSidePanel(TableSide::Right, m_display, m_cursor, m_editor, m_widths);
    m_splitter->addWidget(m_left);
    m_splitter->addWidget(m_right);
    m_splitter->setChildrenCollapsible(false);
    m_left->grid().linkTo(m_right->grid());
    m_details = new TableDetails(m_display, m_cursor);
    m_sheetTabs = new TableSheetTabs(m_display);
    m_findPanel = new TableFindPanel(m_finder);
    m_message = new MessageStrip;

    auto* panes = new QHBoxLayout;
    panes->setSpacing(0);
    panes->addWidget(m_thumbnail);
    panes->addWidget(m_splitter, 1);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addLayout(panes, 1);
    layout->addWidget(m_details);
    layout->addWidget(m_sheetTabs);
    layout->addWidget(m_message);
    layout->addWidget(m_findPanel);
    setFocusProxy(&m_left->grid());

    for (const TableSide side : {TableSide::Left, TableSide::Right}) {
        TableSidePanel& panel = this->panel(side);
        connect(&panel, &TableSidePanel::pathEntered, this, [this, side](const QString& path) { openPath(side, path); });
        connect(&panel, &TableSidePanel::openClicked, this, [this, side] { browse(side); });
        connect(&panel, &TableSidePanel::openClipboardClicked, this, [this, side] { openClipboard(side); });
        connect(&panel, &TableSidePanel::saveClicked, this, [this, side] { save(side, false, {}); });
        connect(&panel, &TableSidePanel::cancelClicked, &m_session, &TableSession::cancelCompare);
        connect(&panel, &TableSidePanel::filesDropped, this,
                [this, side](const QStringList& paths) { openPaths(side, paths); });
        connect(&panel, &TableSidePanel::formatMenuAboutToShow, this,
                [this, side](QMenu* menu) { fillFormats(side, *menu); });
        connect(&panel, &TableSidePanel::encodingMenuAboutToShow, this, [this, side](QMenu* menu) {
            fillTextEncodingMenu(*menu, m_session.settings().sides[size_t(side)].encoding,
                                 [this, side](const QString& encoding) {
                                     TableSessionSettings settings = m_session.settings();
                                     settings.sides[size_t(side)].encoding = encoding;
                                     askToSave({side}, [this, settings] { applySettings(settings); });
                                 });
        });
        TableGrid& grid = panel.grid();
        connect(&grid, &TableGrid::focused, this, [this, &grid] {
            setFocusProxy(&grid);
            announce();
        });
        connect(&grid, &TableGrid::menuRequested, this, &TableCompareView::showMenu);
        connect(&grid, &TableGrid::rowClicked, this, [this, side](int row) { alignAt(side, row); });
        connect(&grid, &TableGrid::escaped, this, &TableCompareView::cancelAlign);
    }
    connect(&m_left->grid(), &TableGrid::scrolled, this, [this] {
        m_thumbnail->setView(m_left->grid().topRow(), m_left->grid().rowsShown());
    });
    connect(m_thumbnail, &ThumbnailWidget::rowClicked, this, [this](int row) {
        m_cursor.moveTo(row, m_cursor.column());
        m_left->grid().setTopRow(row - m_left->grid().rowsShown() / 2);
    });
    connect(m_findPanel, &TableFindPanel::closed, this, &TableCompareView::focusGrid);
}

void TableCompareView::connectParts()
{
    connect(&m_session, &TableSession::statusChanged, this, &TableCompareView::announce);
    connect(&m_session, &TableSession::sideChanged, this, [this] {
        emit titleChanged();
        announce();
    });
    connect(&m_session, &TableSession::compared, this, &TableCompareView::onCompared);
    connect(&m_session, &TableSession::recompared, this, [this] {
        m_widths.fit(m_look, false);
        TableSamples::publish(sessionRecord().paths, TableSamples::of(m_session));
        reportResult();
    });
    connect(&m_session, &TableSession::edited, this, [this](TableSide side, int sheet, int row) {
        for (int number = 0; number < m_display.sheetCount(); ++number) {
            const TablePair& place = m_session.comparison()[size_t(number)].place;
            if ((side == TableSide::Left ? place.left : place.right) == sheet) {
                m_display.setSheet(number);
            }
        }
        if (const int shown = m_display.displayRowOf(side, row); shown >= 0) {
            m_cursor.select(side, shown, m_cursor.column(), TableCursor::Selection::Cells);
            focusGrid();
        }
    });
    connect(&m_session, &TableSession::saveFinished, this, &TableCompareView::saved);
    connect(&m_session, &TableSession::changedOnDisk, this, &TableCompareView::askAboutChange);
    connect(&m_display, &TableDisplay::changed, this, [this] {
        updateThumbnail();
        announce();
    });
    connect(&m_display, &TableDisplay::sheetChanged, this, [this] { m_widths.fit(m_look, false); });
    connect(&m_cursor, &TableCursor::changed, this, [this] {
        m_thumbnail->setCurrentRow(m_cursor.row());
        announce();
    });
    connect(&m_editor, &TableEditor::message, m_message, &MessageStrip::showText);
    connect(&m_finder, &TableFinder::found, this, [this] {
        // The find panel keeps the focus, so that the next press finds on.
        if (!m_findPanel->isVisible()) {
            focusGrid();
        }
    });
    connect(&m_finder, &TableFinder::message, this, [this](const QString& text) {
        if (!m_findPanel->isVisible() && !text.isEmpty()) {
            m_message->showText(text);
        }
    });
    connect(&TextViewOptionsNotifier::instance(), &TextViewOptionsNotifier::changed, this, [this] {
        applyOptions();
        applyLook();
    });
    connect(&ProgramScaleNotifier::instance(), &ProgramScaleNotifier::changed, this, &TableCompareView::applyLook);
}

void TableCompareView::announce()
{
    m_findPanel->setReplaceAllowed(m_session.canEdit(TableSide::Left) || m_session.canEdit(TableSide::Right));
    m_findPanel->setFindAllowed(!m_session.isWorking());
    emit statusTextsChanged();
    emit commandsChanged();
}

void TableCompareView::onCompared()
{
    m_widths.fit(m_look, false);
    if (m_rowAfterReload >= 0) {
        m_left->grid().setTopRow(std::exchange(m_rowAfterReload, -1));
    } else {
        m_cursor.select(m_cursor.side(), 0, 0, TableCursor::Selection::Cells);
        if (m_nextOptions.goToFirstWhenLoaded && m_session.hasBothSides() && m_display.rowCount() > 0
            && m_display.rowKind(0) == DifferenceKind::Same) {
            goToRow(true);
        }
    }
    TableSamples::publish(sessionRecord().paths, TableSamples::of(m_session));
    rememberPaths();
    reportResult();
}

SessionRecord TableCompareView::sessionRecord() const
{
    SessionRecord record = SessionView::sessionRecord();
    record.paths = {m_session.side(TableSide::Left).path, m_session.side(TableSide::Right).path};
    record.settings = m_settingsMap;
    m_session.settings().store(record.settings);
    return record;
}

void TableCompareView::openRecord(const SessionRecord& record)
{
    SessionView::openRecord(record);
    m_settingsMap = record.settings;
    if (m_settingsMap.isEmpty()) {
        m_settingsMap = services().sessionStore().defaults(SessionType::TableCompare).settings;
    }
    m_widths.clear();
    m_session.setSettings(TableSessionSettings::fromMap(m_settingsMap));
    m_session.open(record.paths.value(0), record.paths.value(1));
}

void TableCompareView::applyRecord(const SessionRecord& record)
{
    SessionView::applyRecord(record);
    m_settingsMap = record.settings;
    applySettings(TableSessionSettings::fromMap(record.settings));
    for (const TableSide side : {TableSide::Left, TableSide::Right}) {
        const QString path = record.paths.value(qsizetype(side));
        if (path != m_session.side(side).path) {
            openPath(side, path);
        }
    }
}

void TableCompareView::applySettings(const TableSessionSettings& settings)
{
    QList<TableSide> readOtherwise;
    for (const TableSide side : {TableSide::Left, TableSide::Right}) {
        const TableSessionSettings& old = m_session.settings();
        if (old.formatId(int(side)) != settings.formatId(int(side))
            || old.sides[size_t(side)].encoding != settings.sides[size_t(side)].encoding) {
            readOtherwise.append(side);
        }
    }
    askToSave(readOtherwise, [this, settings, readOtherwise] {
        // Those that were not read again by the session itself: their edits were given up.
        QList<TableSide> edited;
        for (const TableSide side : readOtherwise) {
            if (m_session.isModified(side)) {
                edited.append(side);
            }
        }
        m_session.setSettings(settings);
        for (const TableSide side : std::as_const(edited)) {
            m_session.reload(side);
        }
        announce();
    });
}

QList<StatusText> TableCompareView::statusTexts() const
{
    QString rows;
    if (m_session.isLoading()) {
        rows = tr("Loading...");
    } else if (m_session.isComparing() && !m_session.isCompared()) {
        rows = tr("Comparing... %1%").arg(m_session.progress());
    } else if (!m_session.compareError().isEmpty()) {
        rows = m_session.compareError();
    } else if (const TableSheetComparison* compared = m_display.compared();
               compared != nullptr && m_session.hasBothSides()) {
        rows = tr("%n difference row(s)", nullptr,
                  compared->statistics.differenceRows(m_options.filter.ignoreUnimportant));
    }
    QString kind;
    if (m_cursor.isValid() && m_session.hasBothSides()) {
        switch (m_display.cellKind(m_cursor.row(), m_cursor.column())) {
        case DifferenceKind::Same:
            kind = tr("Same");
            break;
        case DifferenceKind::Unimportant:
            kind = tr("Unimportant Difference");
            break;
        case DifferenceKind::Important:
            kind = tr("Important Difference");
            break;
        }
    }
    const double seconds = m_session.loadSeconds();
    const QString time =
        seconds < 0 ? QString() : tr("Load time: %1 seconds").arg(QLocale().toString(seconds, 'f', 2));
    return {{rows, 2}, {kind, 3}, {time, 2}};
}

QString TableCompareView::messageText() const
{
    return m_message->isHidden() ? QString() : m_message->text();
}

void TableCompareView::changeEvent(QEvent* event)
{
    SessionView::changeEvent(event);
    if (event->type() == QEvent::PaletteChange) {
        applyLook();
    } else if (event->type() == QEvent::ActivationChange && isActiveWindow() && isVisible()) {
        m_session.checkDisk();
    }
}

void TableCompareView::keyPressEvent(QKeyEvent* event)
{
    if (event->key() == Qt::Key_Escape && m_alignFrom) {
        cancelAlign();
    } else {
        SessionView::keyPressEvent(event);
    }
}

void TableCompareView::focusGrid()
{
    grid(m_cursor.side()).setFocus();
}

// Display -------------------------------------------------------------------

void TableCompareView::storeOptions()
{
    m_options.save(services().settings());
    applyOptions();
    announce();
}

void TableCompareView::applyOptions()
{
    m_nextOptions = NextDifferenceOptions::load(services().settings());
    m_display.setFilter(m_options.filter);
    m_splitter->setOrientation(m_options.overUnder ? Qt::Vertical : Qt::Horizontal);
    m_thumbnail->setVisible(m_options.thumbnail);
    m_details->setVisible(m_options.details);
    for (const TableSide side : {TableSide::Left, TableSide::Right}) {
        panel(side).setInfoVisible(m_options.fileInfo);
        grid(side).setRowNumbers(m_options.rowNumbers);
    }
}

void TableCompareView::applyLook()
{
    QFont font = loadEditorFont(services().settings());
    font.setPointSizeF(std::clamp(font.pointSizeF() + m_zoom, 5.0, 72.0));
    const TextColors colors = loadTextColors(services().settings(), palette());
    m_look = TableLook(font, colors);
    m_look.setVisibleWhitespace(m_options.visibleWhitespace);
    for (const TableSide side : {TableSide::Left, TableSide::Right}) {
        grid(side).setLook(m_look);
    }
    m_details->setLook(m_look);
    m_sheetTabs->setLook(m_look);
    m_thumbnail->setColors(colors);
}

void TableCompareView::updateThumbnail()
{
    QList<ThumbnailRow> rows;
    const bool compares = m_session.hasBothSides();
    rows.reserve(m_display.rowCount());
    for (int i = 0; i < m_display.rowCount(); ++i) {
        const TableComparedRow& compared = m_display.row(i);
        ThumbnailRow row{{}, compared.left >= 0, compared.right >= 0};
        if (compares && m_display.rowKind(i) != DifferenceKind::Same) {
            row.element = compared.isOrphan()                       ? TextElement::Orphan
                : m_display.rowKind(i) == DifferenceKind::Important ? TextElement::ImportantDifference
                                                                    : TextElement::UnimportantDifference;
        }
        rows.append(row);
    }
    m_thumbnail->setRows(rows);
    m_thumbnail->setView(m_left->grid().topRow(), m_left->grid().rowsShown());
    m_thumbnail->setCurrentRow(m_cursor.row());
}

} // namespace chrono_compare
