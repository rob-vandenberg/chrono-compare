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

#include "textmerge/text_merge_view.h"

#include "formats/file_format_library.h"
#include "frame/frame_services.h"
#include "frame/session_view_registry.h"
#include "settings/scaled_sizes.h"
#include "text/find_panel.h"
#include "text/grammar_syntax_source.h"
#include "text/line_details_view.h"
#include "text/syntax_refresher.h"
#include "text/text_pane_link.h"
#include "text/thumbnail_widget.h"
#include "textcompare/details_grid.h"
#include "textcompare/format_choice.h"
#include "textcompare/message_strip.h"
#include "textcompare/text_compare_command_ids.h"
#include "textcompare/text_pane_commands.h"
#include "textcompare/text_side_panel.h"
#include "textmerge/text_merge_command_ids.h"
#include "textmerge/text_merge_settings_tabs.h"

#include <QFileInfo>
#include <QHBoxLayout>
#include <QMenu>
#include <QScrollBar>
#include <QSettings>
#include <QSplitter>

// --- Version ------------------------------------------------------------
// text_merge_view.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.17: Initial release

namespace chrono_compare {

namespace {

const SessionViewRegistrar<TextMergeView> registrar(SessionType::TextMerge, createTextMergeSettingsEditor);

constexpr int diskCheckMilliseconds = 3000;
constexpr int quietMilliseconds = 400;
constexpr int hexCellWidth = 3;
const QString group = QStringLiteral("text-merge/");
const QString findHistoryKey = QStringLiteral("file-views/find-history");
const QString replaceHistoryKey = QStringLiteral("file-views/replace-history");

struct StateSwitch
{
    const char* key;
    bool MergeViewState::* value;
};

constexpr std::array<StateSwitch, 6> stateSwitches{{
    {"context", &MergeViewState::context},
    {"ignore-unimportant", &MergeViewState::ignoreUnimportant},
    {"ignore-same-changes", &MergeViewState::ignoreSame},
    {"favor-left", &MergeViewState::favorLeft},
    {"favor-right", &MergeViewState::favorRight},
    {"center-pane", &MergeViewState::centerPane},
}};

} // namespace

MergeViewState MergeViewState::load(const QSettings& settings)
{
    MergeViewState state;
    for (const StateSwitch& item : stateSwitches) {
        state.*item.value = settings.value(group + QLatin1String(item.key), state.*item.value).toBool();
    }
    state.show = static_cast<MergeRowFilter::Show>(
        std::clamp(settings.value(group + QLatin1String("show"), 0).toInt(), 0, int(MergeRowFilter::Show::None)));
    return state;
}

void MergeViewState::save(QSettings& settings) const
{
    for (const StateSwitch& item : stateSwitches) {
        settings.setValue(group + QLatin1String(item.key), this->*item.value);
    }
    settings.setValue(group + QLatin1String("show"), int(show));
}

MergeOutputModel::MergeOutputModel(AlignedRows& rows, MergeOutput& output, QObject* parent)
    : AlignedSideModel(rows, MergeOutputSide, parent)
    , m_aligned(rows)
    , m_output(output)
{
}

void MergeOutputModel::prepareInsertionAt(int row)
{
    AlignedSideModel::prepareInsertionAt(row);
    if (row >= 0 && size_t(row) < m_aligned.rows().size()) {
        m_output.prepareInsertionAt(m_aligned.rows()[size_t(row)].source);
    }
}

TextMergeView::TextMergeView(FrameServices& services, QWidget* parent)
    : SessionView(SessionType::TextMerge, services, parent)
    , m_rows(new AlignedRows(this))
    , m_link(new TextPaneLink(this))
    , m_finder(new TextFinder(this))
    , m_inputSplitter(new QSplitter)
    , m_splitter(new QSplitter(Qt::Vertical))
    , m_textDetails(new LineDetailsView)
    , m_hexDetails(new DetailsGrid(hexCellWidth))
    , m_message(new MessageStrip)
{
    for (Side& side : m_sides) {
        side.file = new TextFileSide(services.settings(), this);
        m_rows->addSide(side.file->document());
    }
    m_output = new MergeOutput(file(MergeOutputSide).document(), this);
    for (int side = 0; side < mergeSideCount; ++side) {
        buildSide(side);
    }
    m_findPanel = new FindPanel(*m_finder, {tr("Left"), tr("Center"), tr("Right"), tr("Output")});
    m_findPanel->setHistory(services.settings().value(findHistoryKey).toStringList(),
                            services.settings().value(replaceHistoryKey).toStringList());
    buildLayout();

    connect(m_output, &MergeOutput::changed, this, [this] {
        applyRows();
        announce();
        emit titleChanged();
    });
    connect(m_findPanel, &FindPanel::closed, this, [this] {
        pane(m_activeSide).setFocus();
        this->services().settings().setValue(findHistoryKey, m_findPanel->findHistory());
        this->services().settings().setValue(replaceHistoryKey, m_findPanel->replaceHistory());
    });
    connect(&TextViewOptionsNotifier::instance(), &TextViewOptionsNotifier::changed, this, &TextMergeView::applyOptions);
    connect(&FileFormatLibrary::instance(), &FileFormatLibrary::changed, this, [this] {
        if (std::exchange(m_waitingForFormats, false)) {
            loadNow(std::exchange(m_sidesToLoad, {}));
        }
    });
    m_diskTimer.setInterval(diskCheckMilliseconds);
    connect(&m_diskTimer, &QTimer::timeout, this, [this] {
        if (isVisible() && isActiveWindow() && !file(MergeOutputSide).isSaving()) {
            for (int side = 0; side < MergeOutputSide; ++side) {
                file(side).checkDisk();
            }
        }
    });
    m_diskTimer.start();
    m_announceTimer.setSingleShot(true);
    connect(&m_announceTimer, &QTimer::timeout, this, [this] {
        emit commandsChanged();
        emit statusTextsChanged();
    });
    m_state = TextViewState::load(services.settings());
    m_mergeState = MergeViewState::load(services.settings());
    applyOptions();
    showTarget();
    updateEditing();
    setFocusProxy(&pane(MergeOutputSide));
}

TextMergeView::~TextMergeView()
{
    stopMerge();
    for (const Side& side : m_sides) {
        side.file->disconnect(this);
        side.file->document().disconnect(this);
    }
    m_output->disconnect(this);
    // It may stand in a window of its own.
    delete m_outputPanel;
}

TextPane& TextMergeView::pane(int side) const
{
    return side == MergeOutputSide ? m_outputPanel->pane() : m_sides[size_t(side)].panel->pane();
}

bool TextMergeView::hasCenter() const
{
    return file(MergeCenter).state() == TextFileSide::State::Ready;
}

void TextMergeView::buildSide(int index)
{
    Side& side = m_sides[size_t(index)];
    side.model = index == MergeOutputSide ? new MergeOutputModel(*m_rows, *m_output, this)
                                          : new AlignedSideModel(*m_rows, index, this);
    side.decorator = new MergeDecorator(*m_rows, *m_output, m_look, MergeSide(index), this);
    side.syntax = new GrammarSyntaxSource(side.file->document(), this);
    if (index == MergeOutputSide) {
        buildOutput();
    } else {
        buildInput(index);
    }
    TextPane& pane = this->pane(index);
    pane.setDecorator(side.decorator);
    pane.setSyntaxSource(side.syntax);
    pane.installEventFilter(this);
    pane.viewport()->installEventFilter(this);
    m_link->add(pane);
    m_finder->addPane(pane);
    TextPane& details = m_textDetails->addSide(side.file->document(), side.decorator, {});
    details.setSyntaxSource(side.syntax);
    details.setReadOnly(index != MergeOutputSide);
    for (TextPane* one : {&pane, &details}) {
        connect(one, &TextPane::activated, this, [this, index] {
            m_activeSide = index;
            m_lastInput = index == MergeOutputSide ? m_lastInput : index;
            setFocusProxy(&this->pane(index));
            announce();
        });
        connect(one, &TextPane::selectionChanged, this, &TextMergeView::announce);
        connect(one, &TextPane::overwritingChanged, this, &TextMergeView::announce);
        connect(one, &TextPane::contextMenuRequested, this, [this](const QPoint& position) {
            namespace ids = text_command_ids;
            namespace own = merge_command_ids;
            static const QList<QStringList> groups{
                {ids::alignWith, ids::isolate, own::conflict, own::takeLeft, own::takeCenter, own::takeRight,
                 own::takeLeftRight, own::takeRightLeft, own::takeLeftLine, own::takeCenterLine, own::takeRightLine},
                {ids::cut, ids::copy, ids::paste, ids::deleteSelection},
                {ids::selectSection, ids::compareToClipboard},
                {ids::fullEdit},
                {ids::ignored},
                {ids::openFile, ids::openClipboard, ids::openWith, ids::saveFile, ids::saveFileAs},
            };
            createContextMenu(this, *this, type(), groups, [this] { announce(); })->popup(position);
        });
    }
    connect(&pane, &TextPane::caretMoved, this, [this, index] {
        if (index == m_activeSide) {
            updateDetails();
            announce();
        }
    });
    connect(&pane, &TextPane::gutterButtonClicked, this, [this, index](int row, int id) {
        m_activeSide = index;
        this->pane(index).setCaretRow(row, 0);
        switch (id) {
        case MergeDecorator::Conflict:
            setConflict(!isConflictHere());
            break;
        case MergeDecorator::TakeLeft:
            take(MergeTake::Left);
            break;
        case MergeDecorator::TakeCenter:
            take(MergeTake::Center);
            break;
        default:
            take(MergeTake::Right);
            break;
        }
    });
    connect(&pane, &TextPane::collapsedRowClicked, this, [this](int row) {
        m_look.filter.expanded.insert(sourceRowOf(row));
        applyRows();
    });
    connect(pane.verticalScrollBar(), &QScrollBar::valueChanged, this, [this, index] {
        if (index == m_activeSide) {
            updateThumbnail();
        }
    });
    connect(side.file, &TextFileSide::changed, this, [this] {
        updateEditing();
        emit titleChanged();
        announce();
    });
}

void TextMergeView::buildInput(int index)
{
    Side& side = m_sides[size_t(index)];
    side.panel = new TextSidePanel(*side.file, *side.model);
    side.panel->setHistory(loadFileHistory(services().settings()));
    side.panel->setSaveVisible(false);
    if (index == MergeCenter) {
        side.panel->setPlaceholder(tr("Enter the ancestor here"));
    }
    connect(side.file, &TextFileSide::loaded, this, [this, index] {
        showInputState(index);
        onLoaded();
    });
    connect(side.file, &TextFileSide::loadProgress, this, [this, index](int percent) {
        if (file(index).state() == TextFileSide::State::Loading && m_loadTime.isValid()
            && m_loadTime.elapsed() > quietMilliseconds) {
            m_sides[size_t(index)].panel->overlay().showProgress(tr("Loading..."), percent);
        }
    });
    connect(side.file, &TextFileSide::changedOnDisk, this, [this, index](bool deleted) {
        onChangedOnDisk(index, deleted);
    });
    connect(side.panel, &TextSidePanel::pathEntered, this, [this, index](const QString& path) { openPath(index, path); });
    connect(side.panel, &TextSidePanel::openClicked, this, [this, index] { browse(index); });
    connect(side.panel, &TextSidePanel::openClipboardClicked, this, [this, index] {
        m_activeSide = index;
        runFileCommand(text_command_ids::openClipboard);
    });
    connect(side.panel, &TextSidePanel::filesDropped, this,
            [this, index](const QStringList& paths) { openPath(index, paths.first()); });
    connect(side.panel, &TextSidePanel::formatMenuAboutToShow, this, [this, index](QMenu* menu) {
        fillTextFormatMenu(*menu, m_settings.text.formatId(0), m_paths[size_t(index)], this, file(index).format().id,
                           [this](const QString& id) {
                               TextMergeSettings settings = m_settings;
                               settings.text.sides[0].formatId = id;
                               QVariantMap map = m_settingsMap;
                               settings.store(map);
                               applySettings(map, recordPaths());
                           });
    });
    connect(side.panel, &TextSidePanel::encodingMenuAboutToShow, this, [this, index](QMenu* menu) {
        fillTextEncodingMenu(*menu, m_settings.encoding(index), [this, index](const QString& encoding) {
            TextMergeSettings settings = m_settings;
            (index == MergeCenter ? settings.centerEncoding
                                  : settings.text.sides[index == MergeLeft ? 0 : 1].encoding)
                = encoding;
            QVariantMap map = m_settingsMap;
            settings.store(map);
            applySettings(map, recordPaths());
        });
    });
    connect(&side.panel->overlay(), &PaneOverlay::cancelClicked, this, [this] {
        for (int input = 0; input < MergeOutputSide; ++input) {
            file(input).cancel();
        }
        stopMerge();
    });
}

void TextMergeView::buildOutput()
{
    Side& side = m_sides[MergeOutputSide];
    m_outputPanel = new MergeOutputPanel(*side.file, *side.model);
    m_outputPanel->setHistory(loadFileHistory(services().settings()));
    m_outputSyntax = new SyntaxRefresher(side.file->document(), *side.syntax, this);
    connect(m_outputPanel, &MergeOutputPanel::targetChosen, this, &TextMergeView::chooseTarget);
    connect(m_outputPanel, &MergeOutputPanel::saveClicked, this, [this] { saveOutput([](bool) {}); });
    connect(m_outputPanel, &MergeOutputPanel::detachClicked, this, [this] { setDetached(!isDetached()); });
    connect(m_outputPanel, &MergeOutputPanel::closed, this, [this] { setDetached(false); });
    connect(&m_outputPanel->thumbnail(), &ThumbnailWidget::rowClicked, this, [this](int row) {
        pane(m_activeSide).setCaretRow(row, 0);
        pane(m_activeSide).showRow(row);
    });
    connect(&side.file->document(), &TextDocument::modifiedChanged, this, [this] {
        emit titleChanged();
        announce();
    });
    connect(&side.file->document(), &TextDocument::historyChanged, this, &TextMergeView::announce);
}

void TextMergeView::buildLayout()
{
    auto* bars = new QHBoxLayout;
    setScaledSpacing(bars, 4);
    for (int input = 0; input < MergeOutputSide; ++input) {
        bars->addWidget(m_sides[size_t(input)].panel->takeBars(), 1);
        m_inputSplitter->addWidget(m_sides[size_t(input)].panel);
        m_inputSplitter->setStretchFactor(input, 1);
    }
    m_inputSplitter->setChildrenCollapsible(false);
    auto* top = new QWidget;
    auto* topLayout = new QVBoxLayout(top);
    topLayout->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(topLayout, 2);
    topLayout->addLayout(bars);
    topLayout->addWidget(m_inputSplitter, 1);
    topLayout->addWidget(m_textDetails);
    topLayout->addWidget(m_hexDetails);
    m_splitter->addWidget(top);
    m_splitter->addWidget(m_outputPanel);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setStretchFactor(0, 1);
    m_splitter->setStretchFactor(1, 1);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(layout, 2);
    layout->addWidget(m_splitter, 1);
    layout->addWidget(m_findPanel);
    layout->addWidget(m_message);
    connect(m_textDetails, &LineDetailsView::rowStepRequested, this, [this](int step) {
        TextPane& main = pane(m_activeSide);
        main.setCaretRow(main.caretRow() + step, main.caret().column);
        main.ensureCaretVisible();
    });
}

void TextMergeView::setDetached(bool detached)
{
    if (detached == isDetached()) {
        return;
    }
    if (detached) {
        const QSize size = m_outputPanel->size();
        m_outputPanel->setParent(this, Qt::Window);
        m_outputPanel->setTitle(tr("Output - %1").arg(title()));
        m_outputPanel->resize(size);
        m_outputPanel->show();
    } else {
        m_outputPanel->setParent(nullptr, Qt::Widget);
        m_splitter->addWidget(m_outputPanel);
        m_outputPanel->show();
    }
    announce();
}

void TextMergeView::applyState()
{
    for (int side = 0; side < mergeSideCount; ++side) {
        TextPaneSettings settings = pane(side).settings();
        const TextFormatSettings& format = file(side).format().text;
        settings.tabStop = std::max(1, format.tabStop);
        settings.insertSpaces = format.insertSpaces;
        settings.autoIndent = m_editingOptions.autoIndent;
        settings.backspaceUnindents = m_editingOptions.backspaceUnindents;
        settings.visibleWhitespace = m_state.visibleWhitespace;
        settings.lineNumbers = m_state.lineNumbers;
        settings.syntaxHighlighting = m_state.syntaxHighlighting;
        settings.wordWrap = m_state.wordWrap;
        pane(side).setSettings(settings);
    }
    for (int input = 0; input < MergeOutputSide; ++input) {
        m_sides[size_t(input)].panel->setInfoVisible(m_state.fileInfo);
    }
    const bool centerShown = hasCenter() && m_mergeState.centerPane;
    m_sides[MergeCenter].panel->setVisible(centerShown);
    m_textDetails->setSettings(pane(MergeOutputSide).settings());
    m_textDetails->pane(MergeCenter).setVisible(centerShown);
    m_inputSplitter->setOrientation(m_state.overUnder ? Qt::Vertical : Qt::Horizontal);
    m_outputPanel->thumbnail().setVisible(m_state.thumbnail);
    m_textDetails->setVisible(m_state.textDetails);
    m_hexDetails->setVisible(m_state.hexDetails);
    m_textDetails->setRulerVisible(m_state.ruler);
    m_look.favorLeft = m_mergeState.favorLeft;
    m_look.favorRight = m_mergeState.favorRight;
    for (const Side& side : m_sides) {
        side.decorator->update();
    }
    updateDetails();
    announce();
}

void TextMergeView::storeState()
{
    // What is only Text Compare's, and what another view switched, stays.
    TextViewState state = TextViewState::load(services().settings());
    for (bool TextViewState::* value :
         {&TextViewState::visibleWhitespace, &TextViewState::lineNumbers, &TextViewState::syntaxHighlighting,
          &TextViewState::wordWrap, &TextViewState::overUnder, &TextViewState::thumbnail, &TextViewState::textDetails,
          &TextViewState::hexDetails, &TextViewState::ruler, &TextViewState::fileInfo, &TextViewState::fullEdit}) {
        state.*value = m_state.*value;
    }
    state.save(services().settings());
    m_mergeState.save(services().settings());
    applyState();
}

void TextMergeView::applyOptions()
{
    m_editingOptions = TextEditingOptions::load(services().settings());
    m_nextOptions = NextDifferenceOptions::load(services().settings());
    const QFont font = loadEditorFont(services().settings());
    for (int side = 0; side < mergeSideCount; ++side) {
        TextPaneSettings settings = pane(side).settings();
        settings.font = font;
        pane(side).setSettings(settings);
    }
    applyColors();
    applyState();
    applyRows();
}

void TextMergeView::applyColors()
{
    const TextColors colors = loadTextColors(services().settings(), palette());
    for (int side = 0; side < mergeSideCount; ++side) {
        pane(side).setColors(colors);
        m_textDetails->pane(side).setColors(colors);
    }
    m_outputPanel->thumbnail().setColors(colors);
    m_hexDetails->setFontAndColors(pane(MergeOutputSide).settings().font, colors);
}

void TextMergeView::updateEditing()
{
    const bool writable = isMerged() && file(MergeOutputSide).canBeEdited();
    for (int input = 0; input < MergeOutputSide; ++input) {
        pane(input).setReadOnly(true);
    }
    pane(MergeOutputSide).setReadOnly(!writable || !m_state.fullEdit);
    m_textDetails->pane(MergeOutputSide).setReadOnly(!writable);
    m_findPanel->setReplaceAllowed(!pane(MergeOutputSide).isReadOnly());
    m_outputPanel->setSaveEnabled(writable);
    applyState();
}

void TextMergeView::changeEvent(QEvent* event)
{
    SessionView::changeEvent(event);
    if (event->type() == QEvent::PaletteChange && m_findPanel != nullptr) {
        applyColors();
    }
}

void TextMergeView::showEvent(QShowEvent* event)
{
    SessionView::showEvent(event);
    for (int side = 0; side < MergeOutputSide; ++side) {
        file(side).checkDisk();
    }
}

void TextMergeView::announce()
{
    m_announceTimer.start(0);
}

QString TextMergeView::title() const
{
    SessionRecord record = SessionView::sessionRecord();
    record.paths = {m_paths[MergeLeft], m_paths[MergeRight]};
    return sessionTitle(record);
}

QList<StatusText> TextMergeView::statusTexts() const
{
    QString conflicts;
    if (m_running) {
        conflicts = tr("Merging...");
    } else if (m_output->hasMerge()) {
        conflicts = tr("%n conflict section(s)", nullptr, conflictSections());
    }
    QString kind;
    if (const std::optional<MergeSection> section = currentSection()) {
        switch (section->state) {
        case MergeState::Unchanged:
            kind = tr("Unchanged");
            break;
        case MergeState::SameChange:
            kind = tr("Same Change");
            break;
        case MergeState::LeftChange:
            kind = tr("Left Change");
            break;
        case MergeState::RightChange:
            kind = tr("Right Change");
            break;
        case MergeState::DifferentChange:
            kind = tr("Different Change");
            break;
        case MergeState::Conflict:
            kind = tr("Conflict");
            break;
        }
    }
    const QString mode = pane(MergeOutputSide).isOverwriting() ? tr("Overwrite") : tr("Insert");
    const QString time = m_loadSeconds < 0 ? QString()
                                           : tr("Load time: %1 seconds").arg(QLocale().toString(m_loadSeconds, 'f', 2));
    return {{conflicts, 2}, {kind, 3}, {mode, 1}, {time, 2}};
}

} // namespace chrono_compare
