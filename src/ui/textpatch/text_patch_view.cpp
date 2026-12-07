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

#include "textpatch/text_patch_view.h"

#include "files/text_file_reader.h"
#include "formats/file_format_library.h"
#include "frame/frame_services.h"
#include "frame/session_view_registry.h"
#include "home/dropped_urls.h"
#include "settings/exact_font.h"
#include "settings/scaled_sizes.h"
#include "text/find_panel.h"
#include "text/go_to_dialog.h"
#include "text/line_details_view.h"
#include "text/text_pane_link.h"
#include "text/text_pane_status.h"
#include "text/thumbnail_widget.h"
#include "textcompare/details_grid.h"
#include "textcompare/difference_navigation.h"
#include "textcompare/format_choice.h"
#include "textcompare/message_strip.h"
#include "textcompare/text_compare_command_ids.h"
#include "textcompare/text_pane_commands.h"
#include "textcompare/text_side_panel.h"
#include "textdocument/comparison_rows.h"
#include "places/open_externally.h"

#include <QApplication>
#include <QDragEnterEvent>
#include <QFileInfo>
#include <QFontDialog>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMimeData>
#include <QScrollBar>
#include <QSettings>
#include <QSplitter>
#include <QtConcurrent/QtConcurrentRun>

// --- Version ------------------------------------------------------------
// text_patch_view.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Opens files in archives with their application
// v0.1.23: Every size follows the scale
// v0.0.16: Initial release

namespace chrono_compare {

namespace ids = text_command_ids;

namespace {

const SessionViewRegistrar<TextPatchView> registrar(SessionType::TextPatch);

constexpr int hexCellWidth = 3;
constexpr int alignmentCellWidth = 1;

// Every character counts: a patch is what makes the one file of the other.
TextSessionSettings patchSettings()
{
    TextSessionSettings settings;
    settings.leadingWhitespace = true;
    settings.embeddedWhitespace = true;
    settings.trailingWhitespace = true;
    settings.characterCase = true;
    settings.orphanLinesAlwaysImportant = true;
    return settings;
}

TextLines linesOf(const QStringList& texts)
{
    TextLines lines;
    lines.reserve(size_t(texts.size()));
    for (const QString& text : texts) {
        lines.push_back({text, LineEnding::LineFeed});
    }
    return lines;
}

ComparedText comparedLines(const QStringList& texts)
{
    ComparedText text;
    text.lines = texts;
    return text;
}

} // namespace

TextPatchView::TextPatchView(FrameServices& services, QWidget* parent)
    : SessionView(SessionType::TextPatch, services, parent)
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
    , m_overlay(nullptr)
{
    for (Side& side : m_sides) {
        side.document = new TextDocument(this);
        m_rows->addSide(*side.document);
    }
    for (int side = 0; side < 2; ++side) {
        buildSide(side);
    }
    m_findPanel = new FindPanel(*m_finder, {tr("Left"), tr("Right")});
    m_findPanel->setReplaceAllowed(false);
    buildLayout();
    m_overlay = new PaneOverlay(m_splitter);
    connect(m_findPanel, &FindPanel::closed, this, [this] { pane(m_activeSide).setFocus(); });
    connect(&TextViewOptionsNotifier::instance(), &TextViewOptionsNotifier::changed, this,
            &TextPatchView::applyOptions);
    m_announceTimer.setSingleShot(true);
    connect(&m_announceTimer, &QTimer::timeout, this, [this] {
        emit commandsChanged();
        emit statusTextsChanged();
    });
    m_state = TextViewState::load(services.settings());
    applyOptions();
    setAcceptDrops(true);
    setFocusProxy(&pane(0));
}

TextPatchView::~TextPatchView()
{
    for (const Side& side : m_sides) {
        side.document->disconnect(this);
    }
}

void TextPatchView::buildSide(int index)
{
    Side& side = m_sides[size_t(index)];
    side.bookmarks = new LineBookmarks(*side.document, this);
    side.model = new PatchSideModel(*m_rows, index, this);
    side.decorator = new ComparisonDecorator(*m_rows, index == 0 ? CompareSide::Left : CompareSide::Right, this);
    side.decorator->setOptions(
        {.ignoreUnimportant = false, .useOrphanColor = false, .linesAreIndependent = false, .copyButtons = false});
    side.syntax = new GrammarSyntaxSource(*side.document, this);
    side.name = new QLabel;
    side.name->setTextFormat(Qt::PlainText);
    side.name->setMinimumWidth(1);
    side.pane = new TextPane(*side.document, side.model);
    side.pane->setReadOnly(true);
    side.pane->setDecorator(side.decorator);
    side.pane->setSyntaxSource(side.syntax);
    side.pane->setBookmarks(side.bookmarks);
    new TextPaneStatus(*side.pane);
    m_link->add(*side.pane);
    m_finder->addPane(*side.pane);
    auto* column = new QWidget;
    auto* layout = new QVBoxLayout(column);
    layout->setContentsMargins(0, 0, 0, 0);
    setScaledSpacing(layout, 2);
    layout->addWidget(side.name);
    layout->addWidget(side.pane, 1);
    m_splitter->addWidget(column);
    m_splitter->setStretchFactor(index, 1);

    TextPane& details = m_textDetails->addSide(*side.document, side.decorator, {});
    details.setReadOnly(true);
    details.setSyntaxSource(side.syntax);
    for (TextPane* one : {side.pane, &details}) {
        connect(one, &TextPane::activated, this, [this, index] {
            m_activeSide = index;
            setFocusProxy(&pane(index));
            announce();
        });
        connect(one, &TextPane::selectionChanged, this, &TextPatchView::announce);
        connect(one, &TextPane::contextMenuRequested, this, [this](const QPoint& position) {
            static const QList<QStringList> groups{{ids::copy}, {ids::selectAll, ids::selectSection}, {ids::openWith}};
            createContextMenu(this, *this, type(), groups, [this] { announce(); })->popup(position);
        });
    }
    connect(side.pane, &TextPane::caretMoved, this, [this, index] {
        if (index == m_activeSide) {
            updateDetails();
            announce();
        }
    });
    connect(side.pane->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] {
        m_thumbnail->setView(pane(m_activeSide).firstVisibleRow(), pane(m_activeSide).visibleRowCount());
    });
}

void TextPatchView::buildLayout()
{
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
    connect(m_textDetails, &LineDetailsView::rowStepRequested, this, [this](int step) {
        TextPane& main = pane(m_activeSide);
        main.setCaretRow(main.caretRow() + step, main.caret().column);
        main.ensureCaretVisible();
    });
}

void TextPatchView::applyOptions()
{
    m_editingOptions = TextEditingOptions::load(services().settings());
    m_nextOptions = NextDifferenceOptions::load(services().settings());
    for (const Side& side : m_sides) {
        TextPaneSettings settings = side.pane->settings();
        settings.font = loadEditorFont(services().settings());
        side.pane->setSettings(settings);
    }
    applyColors();
    applyState();
}

void TextPatchView::applyColors()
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

void TextPatchView::applyState()
{
    for (const Side& side : m_sides) {
        TextPaneSettings settings = side.pane->settings();
        settings.visibleWhitespace = m_state.visibleWhitespace;
        settings.lineNumbers = m_state.lineNumbers;
        settings.syntaxHighlighting = m_state.syntaxHighlighting;
        settings.wordWrap = m_state.wordWrap;
        side.pane->setSettings(settings);
    }
    m_textDetails->setSettings(pane(0).settings());
    m_splitter->setOrientation(m_state.overUnder ? Qt::Vertical : Qt::Horizontal);
    m_thumbnail->setVisible(m_state.thumbnail);
    m_textDetails->setVisible(m_state.textDetails);
    m_hexDetails->setVisible(m_state.hexDetails);
    m_alignmentDetails->setVisible(m_state.alignmentDetails);
    m_textDetails->setRulerVisible(m_state.ruler);
    updateDetails();
    announce();
}

void TextPatchView::changeEvent(QEvent* event)
{
    SessionView::changeEvent(event);
    if (event->type() == QEvent::PaletteChange && m_findPanel != nullptr) {
        applyColors();
    }
}

void TextPatchView::dragEnterEvent(QDragEnterEvent* event)
{
    if (localPaths(event->mimeData()).size() == 1) {
        event->acceptProposedAction();
    }
}

void TextPatchView::dropEvent(QDropEvent* event)
{
    if (const QStringList paths = localPaths(event->mimeData()); paths.size() == 1) {
        event->acceptProposedAction();
        openPath(paths.first());
    }
}

void TextPatchView::announce()
{
    m_announceTimer.start(0);
}

SessionRecord TextPatchView::sessionRecord() const
{
    SessionRecord record = SessionView::sessionRecord();
    record.paths = m_path.isEmpty() ? QStringList() : QStringList{m_path};
    return record;
}

void TextPatchView::openRecord(const SessionRecord& record)
{
    m_path = record.paths.value(0);
    SessionView::openRecord(record);
    load();
}

QString TextPatchView::title() const
{
    return m_path.isEmpty() ? SessionView::title() : QFileInfo(m_path).fileName();
}

QList<StatusText> TextPatchView::statusTexts() const
{
    QString sections = m_comparison ? tr("%n difference section(s)", nullptr, int(m_sections.size())) : QString();
    if (m_files.size() > 1) {
        sections = tr("%1 - file %2 of %3").arg(sections).arg(m_current + 1).arg(m_files.size());
    }
    QString kind;
    if (const int source = currentSource(); source >= 0) {
        kind = m_comparison->rows()[size_t(source)].kind == DifferenceKind::Same ? tr("Same")
                                                                                 : tr("Important Difference");
    }
    const QString time = m_loadSeconds < 0 ? QString()
                                           : tr("Load time: %1 seconds").arg(QLocale().toString(m_loadSeconds, 'f', 2));
    return {{sections, 2}, {kind, 3}, {time, 3}};
}

void TextPatchView::load()
{
    const int job = ++m_jobs;
    m_files.clear();
    m_current = -1;
    m_comparison.reset();
    if (m_path.isEmpty()) {
        m_overlay->showMessage(tr("Drop a patch file here."));
        return;
    }
    m_loadTime.start();
    auto* watcher = new QFutureWatcher<LoadedPatch>(this);
    connect(watcher, &QFutureWatcher<LoadedPatch>::finished, this, [this, watcher, job] {
        const LoadedPatch loaded = watcher->result();
        watcher->deleteLater();
        if (job != m_jobs) {
            return;
        }
        m_files = loaded.files;
        if (!loaded.error.ok()) {
            m_overlay->showMessage(tr("This file could not be read:\n%1\n\n%2").arg(m_path, loaded.error.reason));
        } else if (m_files.isEmpty()) {
            m_overlay->showMessage(tr("This file holds no patch that can be shown:\n%1").arg(m_path));
        } else {
            m_overlay->hide();
            showFile(0);
        }
        announce();
    });
    watcher->setFuture(QtConcurrent::run([path = m_path]() -> LoadedPatch {
        FileResult<TextFile> read = readTextFile(path, {});
        if (!read.ok()) {
            return {read.error, {}};
        }
        QStringList lines;
        for (const TextLine& line : read.value->lines) {
            lines.append(line.text);
        }
        return {{}, parsePatch(lines)};
    }));
}

void TextPatchView::openPath(const QString& path)
{
    m_path = path;
    load();
    emit titleChanged();
}

void TextPatchView::showFile(int index)
{
    if (index < 0 || index >= m_files.size()) {
        return;
    }
    m_current = index;
    const PatchFile file = m_files.at(index);
    struct Shown
    {
        PatchSides sides;
        std::shared_ptr<const TextCompareRules> rules;
        AnalyzedText left;
        AnalyzedText right;
        std::shared_ptr<const TextComparison> comparison;
    };
    const int job = ++m_jobs;
    auto* watcher = new QFutureWatcher<Shown>(this);
    connect(watcher, &QFutureWatcher<Shown>::finished, this, [this, watcher, job] {
        const Shown shown = watcher->result();
        watcher->deleteLater();
        if (job == m_jobs) {
            showComparison(shown.sides, *shown.rules, shown.left, shown.right, shown.comparison);
        }
    });
    const QString name = file.newName.isEmpty() || file.newName == QLatin1String("/dev/null") ? file.oldName
                                                                                             : file.newName;
    const FileFormat format = textFormatFor({}, {name}, 0);
    watcher->setFuture(QtConcurrent::run([file, format]() -> Shown {
        Shown shown{patchSides(file), std::make_shared<const TextCompareRules>(patchSettings(), format, format), {}, {},
                    nullptr};
        shown.left = *shown.rules->analyze(comparedLines(shown.sides.left), CompareSide::Left, {});
        shown.right = *shown.rules->analyze(comparedLines(shown.sides.right), CompareSide::Right, {});
        TextCompareSettings settings = shown.rules->settings();
        for (const auto& [left, right] : std::as_const(shown.sides.sameLines)) {
            settings.constraints.alignments.append({left, right});
        }
        shown.comparison = std::make_shared<const TextComparison>(
            *TextComparison::compare(shown.left.text, shown.right.text, settings));
        return shown;
    }));
}

void TextPatchView::showComparison(const PatchSides& sides, const TextCompareRules& rules, const AnalyzedText& left,
                                   const AnalyzedText& right, std::shared_ptr<const TextComparison> comparison)
{
    m_comparison = std::move(comparison);
    m_visited.reset();
    m_sections = differenceSections(*m_comparison);
    const std::array<const AnalyzedText*, 2> analyzed{&left, &right};
    for (int index = 0; index < 2; ++index) {
        Side& side = m_sides[size_t(index)];
        side.model->setNumbers(index == 0 ? sides.leftNumbers : sides.rightNumbers);
        side.bookmarks->clear();
        side.document->setLines(linesOf(index == 0 ? sides.left : sides.right));
        side.name->setText(index == 0 ? m_files.at(m_current).oldName : m_files.at(m_current).newName);
        side.decorator->setComparison(m_comparison);
        const auto& classifier = rules.classifier(index == 0 ? CompareSide::Left : CompareSide::Right);
        side.syntax->setStates(classifier->isEmpty() ? nullptr : classifier, analyzed[size_t(index)]->states);
    }
    // What the patch leaves out between its pieces is shown as hidden lines.
    std::vector<AlignedRow> rows;
    qsizetype gap = 0;
    for (const AlignedRow& row : comparisonRows(*m_comparison, {}, *m_sides[0].document, *m_sides[1].document)) {
        while (gap < sides.gaps.size()
               && (row.lines[0] >= sides.gaps.at(gap).left || row.lines[1] >= sides.gaps.at(gap).right)
               && row.source >= 0) {
            if (sides.gaps.at(gap).hidden > 0) {
                AlignedRow hidden;
                hidden.hidden = sides.gaps.at(gap).hidden;
                rows.push_back(hidden);
            }
            ++gap;
        }
        rows.push_back(row);
    }
    m_rows->setRows(rows, false);
    m_thumbnail->setLines(thumbnailOfRows(*m_comparison, m_rows->rows()));
    // On the first line, not on hidden ones.
    const int firstRow = !m_rows->rows().empty() && m_rows->rows().front().hidden > 0 ? 1 : 0;
    for (const Side& side : m_sides) {
        side.pane->setCaretRow(firstRow, 0);
        side.pane->showRow(0);
    }
    if (m_loadTime.isValid()) {
        m_loadSeconds = double(m_loadTime.elapsed()) / 1000;
        m_loadTime.invalidate();
    }
    if (m_nextOptions.goToFirstWhenLoaded && !m_sections.isEmpty()) {
        goToSource(m_sections.first().firstRow, 0);
    }
    updateDetails();
    announce();
}

void TextPatchView::updateDetails()
{
    const TextPane& active = pane(m_activeSide);
    const int row = active.caretRow();
    QList<int> lines{-1, -1};
    QList<LineDifference> differences;
    if (row >= 0 && size_t(row) < m_rows->rows().size() && m_rows->rows()[size_t(row)].hidden == 0) {
        lines = {m_rows->rows()[size_t(row)].lines[0], m_rows->rows()[size_t(row)].lines[1]};
        if (const int source = currentSource(); source >= 0) {
            differences = m_comparison->differences(source);
        }
    }
    m_thumbnail->setView(active.firstVisibleRow(), active.visibleRowCount());
    m_thumbnail->setCurrentRow(row);
    if (m_state.textDetails) {
        m_textDetails->showRow(row, lines);
    }
    const auto textOf = [this, &lines](int index) {
        const TextDocument& document = *m_sides[size_t(index)].document;
        return lines.at(index) >= 0 && lines.at(index) < document.lineCount() ? document.line(lines.at(index))
                                                                             : QString();
    };
    if (m_state.hexDetails) {
        m_hexDetails->setCells(hexCells(textOf(0), QStringLiteral("UTF-8"), differences, true),
                               hexCells(textOf(1), QStringLiteral("UTF-8"), differences, false));
    }
    if (m_state.alignmentDetails) {
        const auto [left, right] = alignmentCells(textOf(0), textOf(1), differences);
        m_alignmentDetails->setCells(left, right);
    }
}

int TextPatchView::currentSource() const
{
    const int row = pane(m_activeSide).caretRow();
    if (!m_comparison || row < 0 || size_t(row) >= m_rows->rows().size()) {
        return -1;
    }
    const int source = m_rows->rows()[size_t(row)].source;
    return size_t(source) < m_comparison->rows().size() ? source : -1;
}

void TextPatchView::goToSource(int source, int column)
{
    const int row = m_rows->rowOfSource(source);
    TextPane& active = pane(m_activeSide);
    active.setCaretRow(row, column);
    active.showRow(row);
    active.ensureCaretVisible();
}

void TextPatchView::noMore(bool forward)
{
    if (m_nextOptions.showMessage) {
        QApplication::beep();
        m_message->showText(forward ? tr("There are no more differences after this.")
                                    : tr("There are no more differences before this."));
    }
}

void TextPatchView::goToSection(bool forward)
{
    // On a line of hidden lines: from the piece behind it.
    const int source = currentSource();
    const int index = forward ? nextSection(m_sections, source, m_nextOptions.wrapAround)
                              : previousSection(m_sections, std::max(0, source), m_nextOptions.wrapAround);
    if (index < 0) {
        noMore(forward);
    } else {
        goToSource(m_sections.at(index).firstRow, 0);
    }
}

void TextPatchView::goToDifference(bool forward)
{
    if (!m_comparison) {
        return;
    }
    const bool left = m_activeSide == 0;
    const DifferencePosition from = differenceSearchStart(*m_comparison, currentSource(),
                                                          pane(m_activeSide).caret().column, left, forward, m_visited);
    const std::optional<DifferencePosition> found = forward
        ? nextDifference(*m_comparison, from, false, m_nextOptions.wrapAround)
        : previousDifference(*m_comparison, from, false, m_nextOptions.wrapAround);
    if (!found) {
        noMore(forward);
        return;
    }
    m_visited = found;
    const LineDifference difference = m_comparison->differences(found->row).value(found->difference);
    goToSource(found->row, left ? difference.leftStart : difference.rightStart);
}

std::optional<CommandState> TextPatchView::commandState(const QString& id) const
{
    if (const std::optional<CommandState> state = paneCommandState(pane(m_activeSide), id)) {
        return state;
    }
    if (id == ids::openWith) {
        return CommandState{.enabled = !m_path.isEmpty()};
    }
    if (id == ids::selectSection) {
        return CommandState{.enabled = sectionAt(m_sections, currentSource()) >= 0};
    }
    if (id == ids::nextSection || id == ids::previousSection || id == ids::nextDifference
        || id == ids::previousDifference || id == ids::find || id == ids::findNext || id == ids::findPrevious
        || id == ids::goTo) {
        return CommandState{.enabled = m_comparison != nullptr};
    }
    if (id == ids::nextFiles) {
        return CommandState{.enabled = m_current + 1 < m_files.size()};
    }
    if (id == ids::previousFiles) {
        return CommandState{.enabled = m_current > 0};
    }
    if (id == ids::sideBySide || id == ids::overUnder) {
        return CommandState{.checked = m_state.overUnder == (id == ids::overUnder)};
    }
    if (id == ids::displayFont) {
        return CommandState{};
    }
    if (const auto value = viewSwitchOf(id)) {
        return CommandState{.checked = m_state.**value};
    }
    return std::nullopt;
}

bool TextPatchView::runSearchCommand(const QString& id)
{
    if (id == ids::nextSection || id == ids::previousSection) {
        goToSection(id == ids::nextSection);
    } else if (id == ids::nextDifference || id == ids::previousDifference) {
        goToDifference(id == ids::nextDifference);
    } else if (id == ids::nextFiles || id == ids::previousFiles) {
        showFile(m_current + (id == ids::nextFiles ? 1 : -1));
    } else if (id == ids::find) {
        m_findPanel->open(false, m_editingOptions.findCurrentWord);
    } else if (id == ids::findNext || id == ids::findPrevious) {
        if (!m_finder->canFind()) {
            m_findPanel->open(false, m_editingOptions.findCurrentWord);
        } else if (id == ids::findNext) {
            m_finder->findNext();
        } else {
            m_finder->findPrevious();
        }
    } else if (id == ids::goTo) {
        auto* dialog = new GoToDialog(pane(m_activeSide), this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->open();
    } else if (id == ids::selectSection) {
        if (const int index = sectionAt(m_sections, currentSource()); index >= 0) {
            pane(m_activeSide)
                .selectRows(m_rows->rowOfSource(m_sections.at(index).firstRow),
                            m_rows->rowOfSource(m_sections.at(index).lastRow()));
        }
    } else {
        return false;
    }
    return true;
}

bool TextPatchView::runViewCommand(const QString& id, bool checked)
{
    // What another view of text switched in the meantime stays.
    TextViewState state = TextViewState::load(services().settings());
    if (id == ids::sideBySide || id == ids::overUnder) {
        state.overUnder = m_state.overUnder = id == ids::overUnder;
    } else if (const auto value = viewSwitchOf(id)) {
        state.**value = m_state.**value = checked;
    } else if (id == ids::displayFont) {
        auto* dialog = new QFontDialog(pane(0).settings().font, this);
        hideExactFonts(*dialog);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &QFontDialog::fontSelected, this, [this](const QFont& font) {
            saveEditorFont(services().settings(), font);
            TextViewOptionsNotifier::instance().notify();
        });
        dialog->open();
        return true;
    } else {
        return false;
    }
    state.save(services().settings());
    applyState();
    return true;
}

bool TextPatchView::runCommand(const QString& id, bool checked)
{
    const bool done
        = runPaneCommand(pane(m_activeSide), id) || runSearchCommand(id) || runViewCommand(id, checked);
    if (done) {
        announce();
    }
    return done;
}

void TextPatchView::fillCommandMenu(const QString& id, QMenu& menu)
{
    if (id != ids::openWith) {
        return;
    }
    QAction* associated = menu.addAction(tr("&Associated Application"));
    connect(associated, &QAction::triggered, this,
            [this, path = m_path] { openWithApplication(path, this); });
    menu.addSeparator();
    QAction* edit = menu.addAction(tr("Text &Edit"));
    edit->setEnabled(SessionViewRegistry::instance().isAvailable(SessionType::TextEdit));
    connect(edit, &QAction::triggered, this, [this] {
        SessionRecord record;
        record.type = SessionType::TextEdit;
        record.paths = {m_path};
        services().openSession(record, SessionOrigin::New, this);
    });
}

} // namespace chrono_compare
