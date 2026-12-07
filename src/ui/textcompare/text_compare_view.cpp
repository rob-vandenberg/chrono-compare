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

#include "textcompare/text_compare_view.h"

#include "formats/file_format_library.h"
#include "frame/frame_services.h"
#include "frame/session_view_registry.h"
#include "settings/scaled_sizes.h"
#include "text/find_panel.h"
#include "text/line_details_view.h"
#include "text/text_pane_link.h"
#include "text/thumbnail_widget.h"
#include "textcompare/details_grid.h"
#include "textcompare/format_choice.h"
#include "textcompare/message_strip.h"
#include "textcompare/text_settings_tabs.h"
#include "textcompare/text_side_panel.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QScrollBar>
#include <QSettings>
#include <QSplitter>
#include <QVBoxLayout>

// --- Version ------------------------------------------------------------
// text_compare_view.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.12: Initial release

namespace chrono_compare {

namespace {

const SessionViewRegistrar<TextCompareView> registrar(SessionType::TextCompare, createTextSettingsEditor);

constexpr int diskCheckMilliseconds = 3000;
constexpr int quietMilliseconds = 400;
constexpr int hexCellWidth = 3;
constexpr int alignmentCellWidth = 1;
const QString findHistoryKey = QStringLiteral("file-views/find-history");
const QString replaceHistoryKey = QStringLiteral("file-views/replace-history");

} // namespace

TextCompareView::TextCompareView(FrameServices& services, QWidget* parent)
    : SessionView(SessionType::TextCompare, services, parent)
    , m_rows(new AlignedRows(this))
    , m_link(new TextPaneLink(this))
    , m_finder(new TextFinder(this))
    , m_thumbnail(new ThumbnailWidget)
    , m_splitter(new QSplitter)
    , m_textDetails(new LineDetailsView)
    , m_hexDetails(new DetailsGrid(hexCellWidth))
    , m_alignmentDetails(new DetailsGrid(alignmentCellWidth))
    , m_findPanel(nullptr)
    , m_message(new MessageStrip)
{
    for (Side& side : m_sides) {
        side.file = new TextFileSide(services.settings(), this);
        m_rows->addSide(side.file->document());
    }
    m_runner = new TextComparisonRunner(side(0).document(), side(1).document(), this);
    for (int side = 0; side < 2; ++side) {
        buildSide(side);
    }
    m_findPanel = new FindPanel(*m_finder, {tr("Left"), tr("Right")});
    m_findPanel->setHistory(services.settings().value(findHistoryKey).toStringList(),
                            services.settings().value(replaceHistoryKey).toStringList());
    buildLayout();

    connect(m_runner, &TextComparisonRunner::finished, this, &TextCompareView::onCompared);
    connect(m_runner, &TextComparisonRunner::started, this, &TextCompareView::announce);
    connect(m_runner, &TextComparisonRunner::progress, this, [this](int percent) {
        if (m_loadTime.isValid() && m_loadTime.elapsed() > quietMilliseconds && !m_runner->isCurrent()) {
            m_sides[0].panel->overlay().showProgress(tr("Comparing..."), percent);
        }
    });
    connect(m_runner, &TextComparisonRunner::cancelled, this, [this] {
        m_failed = true;
        m_whenCurrent.clear();
        m_sides[0].panel->overlay().showMessage(tr("The comparison was cancelled."));
        updateEditing();
        announce();
    });
    connect(m_findPanel, &FindPanel::closed, this, [this] {
        pane(m_activeSide).setFocus();
        this->services().settings().setValue(findHistoryKey, m_findPanel->findHistory());
        this->services().settings().setValue(replaceHistoryKey, m_findPanel->replaceHistory());
    });
    connect(&TextViewOptionsNotifier::instance(), &TextViewOptionsNotifier::changed, this,
            &TextCompareView::applyOptions);
    connect(&FileFormatLibrary::instance(), &FileFormatLibrary::changed, this, [this] {
        if (m_waitingForFormats) {
            m_waitingForFormats = false;
            loadNow(std::exchange(m_sidesToLoad, {}));
        } else {
            applySettings(m_settings);
        }
    });

    m_diskTimer.setInterval(diskCheckMilliseconds);
    connect(&m_diskTimer, &QTimer::timeout, this, [this] {
        if (isVisible() && isActiveWindow()) {
            side(0).checkDisk();
            side(1).checkDisk();
        }
    });
    m_diskTimer.start();
    // Many things can change in one step; the menus and the status bar are told once.
    m_announceTimer.setSingleShot(true);
    connect(&m_announceTimer, &QTimer::timeout, this, [this] {
        emit commandsChanged();
        emit statusTextsChanged();
    });

    m_state = TextViewState::load(services.settings());
    applyOptions();
    applyState();
    for (int side = 0; side < 2; ++side) {
        showSideState(side);
    }
    updateEditing();
    setFocusProxy(&pane(0));
}

TextCompareView::~TextCompareView()
{
    // What is told while the parts go must not reach this view.
    for (const Side& side : m_sides) {
        side.file->disconnect(this);
        side.file->document().disconnect(this);
    }
    m_runner->disconnect(this);
}

TextPane& TextCompareView::pane(int side) const
{
    return m_sides[size_t(side)].panel->pane();
}

void TextCompareView::buildSide(int index)
{
    Side& side = m_sides[size_t(index)];
    const CompareSide compareSide = index == 0 ? CompareSide::Left : CompareSide::Right;
    side.model = new AlignedSideModel(*m_rows, index, this);
    side.decorator = new ComparisonDecorator(*m_rows, compareSide, this);
    side.syntax = new GrammarSyntaxSource(side.file->document(), this);
    side.panel = new TextSidePanel(*side.file, *side.model);
    side.panel->setHistory(loadFileHistory(services().settings()));
    TextPane& pane = side.panel->pane();
    pane.setDecorator(side.decorator);
    pane.setSyntaxSource(side.syntax);
    pane.viewport()->installEventFilter(this);
    pane.installEventFilter(this);
    m_link->add(pane);
    m_finder->addPane(pane);

    TextPane& details = m_textDetails->addSide(
        side.file->document(), side.decorator,
        {0, index == 0 ? QStringLiteral("gutter-line-right") : QStringLiteral("gutter-line-left"),
         index == 0 ? tr("Copy Line to Right") : tr("Copy Line to Left")});
    details.setSyntaxSource(side.syntax);

    const auto activate = [this, index] {
        if (m_activeSide != index) {
            m_activeSide = index;
            setFocusProxy(&this->pane(index));
            announce();
        }
    };
    for (TextPane* one : {&pane, &details}) {
        connect(one, &TextPane::activated, this, activate);
        connect(one, &TextPane::selectionChanged, this, &TextCompareView::announce);
        connect(one, &TextPane::overwritingChanged, this, &TextCompareView::announce);
        connect(one, &TextPane::contextMenuRequested, this, &TextCompareView::showContextMenu);
    }
    connect(&pane, &TextPane::caretMoved, this, [this, index] {
        if (index == m_activeSide) {
            updateDetails();
            announce();
        }
    });
    connect(&pane, &TextPane::gutterButtonClicked, this, [this, index](int row) {
        // The button copies its own section, whatever is selected elsewhere.
        m_activeSide = index;
        this->pane(index).setCaretRow(row, 0);
        copyCurrent(index);
    });
    connect(&pane, &TextPane::collapsedRowClicked, this, [this](int row) {
        m_filter.expanded.insert(sourceRowOf(row));
        applyRows();
    });
    connect(pane.verticalScrollBar(), &QScrollBar::valueChanged, this, [this, index] {
        if (index == m_activeSide) {
            updateThumbnail();
        }
    });

    connect(side.file, &TextFileSide::loaded, this, [this, index] { onLoaded(index); });
    connect(side.file, &TextFileSide::loadProgress, this, [this, index](int percent) {
        // A file that is read in a moment does not flash a message.
        if (this->side(index).state() == TextFileSide::State::Loading && m_loadTime.isValid()
            && m_loadTime.elapsed() > quietMilliseconds) {
            m_sides[size_t(index)].panel->overlay().showProgress(tr("Loading..."), percent);
        }
    });
    connect(side.file, &TextFileSide::changed, this, [this, index] {
        showSideState(index);
        updateEditing();
        emit titleChanged();
        announce();
    });
    connect(side.file, &TextFileSide::changedOnDisk, this, [this, index](bool deleted) {
        onChangedOnDisk(index, deleted);
    });
    connect(&side.file->document(), &TextDocument::modifiedChanged, this, [this] {
        emit titleChanged();
        announce();
    });
    connect(&side.file->document(), &TextDocument::historyChanged, this, &TextCompareView::announce);

    connect(side.panel, &TextSidePanel::pathEntered, this, [this, index](const QString& path) {
        openPath(index, path);
        this->pane(index).setFocus();
    });
    connect(side.panel, &TextSidePanel::openClicked, this, [this, index] { browse(index); });
    connect(side.panel, &TextSidePanel::openClipboardClicked, this, [this, index] { openClipboard(index); });
    connect(side.panel, &TextSidePanel::saveClicked, this, [this, index] { saveSides({index}, [](bool) {}); });
    connect(side.panel, &TextSidePanel::filesDropped, this,
            [this, index](const QStringList& paths) { dropPaths(index, paths); });
    connect(side.panel, &TextSidePanel::formatMenuAboutToShow, this,
            [this, index](QMenu* menu) { fillFormatMenu(index, *menu); });
    connect(side.panel, &TextSidePanel::encodingMenuAboutToShow, this,
            [this, index](QMenu* menu) { fillEncodingMenu(index, *menu); });
    connect(&side.panel->overlay(), &PaneOverlay::cancelClicked, this, [this] {
        for (const Side& one : m_sides) {
            one.file->cancel();
        }
        m_runner->cancel();
    });
}

void TextCompareView::buildLayout()
{
    for (const Side& side : m_sides) {
        m_splitter->addWidget(side.panel);
        m_splitter->setStretchFactor(m_splitter->count() - 1, 1);
    }
    m_splitter->setChildrenCollapsible(false);
    auto* top = new QHBoxLayout;
    top->setSpacing(0);
    top->addWidget(m_thumbnail);
    top->addWidget(m_splitter, 1);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(layout, 2);
    layout->addLayout(top, 1);
    for (QWidget* widget : std::initializer_list<QWidget*>{m_textDetails, m_hexDetails, m_alignmentDetails,
                                                           m_findPanel, m_message}) {
        layout->addWidget(widget);
    }
    connect(m_thumbnail, &ThumbnailWidget::rowClicked, this, [this](int row) {
        pane(m_activeSide).setCaretRow(row, 0);
        pane(m_activeSide).showRow(row);
    });
    connect(m_textDetails, &LineDetailsView::copyLineClicked, this,
            [this](int side) { copyLine(side, pane(m_activeSide).caretRow()); });
    connect(m_textDetails, &LineDetailsView::rowStepRequested, this, [this](int step) {
        TextPane& main = pane(m_activeSide);
        main.setCaretRow(main.caretRow() + step, main.caret().column);
        main.ensureCaretVisible();
    });
}

TextPaneSettings TextCompareView::paneSettings(int side) const
{
    // Taken from the pane, so that its zoom stays.
    TextPaneSettings settings = pane(side).settings();
    const TextFormatSettings& format = this->side(side).format().text;
    settings.tabStop = std::max(1, format.tabStop);
    settings.insertSpaces = format.insertSpaces;
    settings.autoIndent = m_editingOptions.autoIndent;
    settings.backspaceUnindents = m_editingOptions.backspaceUnindents;
    settings.visibleWhitespace = m_state.visibleWhitespace;
    settings.lineNumbers = m_state.lineNumbers;
    settings.syntaxHighlighting = m_state.syntaxHighlighting;
    settings.wordWrap = m_state.wordWrap;
    return settings;
}

void TextCompareView::applyState()
{
    for (int side = 0; side < 2; ++side) {
        pane(side).setSettings(paneSettings(side));
        m_sides[size_t(side)].panel->setInfoVisible(m_state.fileInfo);
        m_sides[size_t(side)].decorator->setOptions(
            {.ignoreUnimportant = m_state.ignoreUnimportant,
             .useOrphanColor = pane(side).settings().useOrphanColor,
             .linesAreIndependent = this->side(0).format().text.linesAreIndependent
                 || this->side(1).format().text.linesAreIndependent,
             .copyButtons = isWritable(1 - side)});
    }
    m_textDetails->setSettings(paneSettings(0));
    m_splitter->setOrientation(m_state.overUnder ? Qt::Vertical : Qt::Horizontal);
    m_thumbnail->setVisible(m_state.thumbnail);
    m_textDetails->setVisible(m_state.textDetails);
    m_hexDetails->setVisible(m_state.hexDetails);
    m_alignmentDetails->setVisible(m_state.alignmentDetails);
    m_textDetails->setRulerVisible(m_state.ruler);
    updateDetails();
    announce();
}

void TextCompareView::storeState()
{
    m_state.save(services().settings());
    applyState();
}

void TextCompareView::applyOptions()
{
    m_editingOptions = TextEditingOptions::load(services().settings());
    m_nextOptions = NextDifferenceOptions::load(services().settings());
    const QFont font = loadEditorFont(services().settings());
    for (int side = 0; side < 2; ++side) {
        TextPaneSettings settings = paneSettings(side);
        settings.font = font;
        pane(side).setSettings(settings);
    }
    applyColors();
    applyState();
    if (m_runner->isCurrent()) {
        applyRows();
    }
}

void TextCompareView::applyColors()
{
    const TextColors colors = loadTextColors(services().settings(), palette());
    for (int side = 0; side < 2; ++side) {
        pane(side).setColors(colors);
        m_textDetails->pane(side).setColors(colors);
    }
    m_thumbnail->setColors(colors);
    m_hexDetails->setFontAndColors(pane(0).settings().font, colors);
    m_alignmentDetails->setFontAndColors(pane(0).settings().font, colors);
}

void TextCompareView::changeEvent(QEvent* event)
{
    SessionView::changeEvent(event);
    if (event->type() == QEvent::PaletteChange && m_findPanel != nullptr) {
        applyColors();
    } else if (event->type() == QEvent::ActivationChange && isActiveWindow() && isVisible()) {
        side(0).checkDisk();
        side(1).checkDisk();
    }
}

void TextCompareView::showEvent(QShowEvent* event)
{
    SessionView::showEvent(event);
    side(0).checkDisk();
    side(1).checkDisk();
}

bool TextCompareView::isWritable(int side) const
{
    return this->side(side).canBeEdited() && !m_settings.sides[size_t(side)].disableEditing && !m_failed;
}

void TextCompareView::updateEditing()
{
    for (int index = 0; index < 2; ++index) {
        pane(index).setReadOnly(!isWritable(index) || !m_state.fullEdit);
        m_textDetails->pane(index).setReadOnly(!isWritable(index));
    }
    m_findPanel->setReplaceAllowed(!pane(0).isReadOnly() || !pane(1).isReadOnly());
    applyState();
}

void TextCompareView::announce()
{
    m_announceTimer.start(0);
}

void TextCompareView::showMessage(const QString& text)
{
    m_message->showText(text);
}

SessionRecord TextCompareView::sessionRecord() const
{
    SessionRecord record = SessionView::sessionRecord();
    record.paths = paths();
    record.settings = m_settingsMap;
    return record;
}

QString TextCompareView::title() const
{
    const SessionRecord record = sessionRecord();
    if (!record.name.isEmpty() || !record.paths.join(QString()).isEmpty()) {
        return sessionTitle(record);
    }
    const QString left = side(0).caption();
    const QString right = side(1).caption();
    return left.isEmpty() && right.isEmpty() ? sessionTitle(record) : tr("%1 <--> %2").arg(left, right);
}

QList<StatusText> TextCompareView::statusTexts() const
{
    QString sections;
    if (m_runner->isRunning() && !m_runner->comparison()) {
        sections = tr("Comparing...");
    } else if (m_runner->comparison()) {
        sections = tr("%n difference section(s)", nullptr, int(m_sections.size()));
    }
    QString kind;
    const int source = currentSource();
    if (const auto& comparison = m_runner->comparison(); comparison && source >= 0) {
        switch (comparison->rows()[size_t(source)].effectiveKind(m_state.ignoreUnimportant)) {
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
    const QString mode = activePane().isOverwriting() ? tr("Overwrite") : tr("Insert");
    const QString time = m_loadSeconds < 0 ? QString()
                                           : tr("Load time: %1 seconds").arg(QLocale().toString(m_loadSeconds, 'f', 2));
    return {{sections, 2}, {kind, 3}, {mode, 1}, {time, 2}};
}

} // namespace chrono_compare
