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

#include "frame/command_icon.h"
#include "frame/difference_files.h"
#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "remote/profile_browser.h"
#include "remote/remote_address.h"
#include "settings/exact_font.h"
#include "text/find_panel.h"
#include "text/go_to_dialog.h"
#include "text/text_pane_settings.h"
#include "textcompare/format_choice.h"
#include "textcompare/text_compare_command_ids.h"
#include "textcompare/text_pane_commands.h"
#include "textdocument/document_operations.h"
#include "places/open_externally.h"

#include <QClipboard>
#include <QFileInfo>
#include <QFontDialog>
#include <QGuiApplication>
#include <QMenu>
#include <QSettings>

// --- Version ------------------------------------------------------------
// text_compare_view_commands.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Opens files in archives with their application
// v0.1.23: The copies of fonts are nothing to choose
// v0.0.16: Commands shared with the other views of text
// v0.0.12: Initial release

// The commands of a Text Compare view.
namespace chrono_compare {

namespace ids = text_command_ids;

namespace {

const QHash<QString, ComparisonRowFilter::Show>& filterCommands()
{
    using Show = ComparisonRowFilter::Show;
    static const QHash<QString, Show> commands{{ids::showAll, Show::All},
                                               {ids::showDifferences, Show::Differences},
                                               {ids::showSame, Show::Same},
                                               {ids::showNone, Show::None}};
    return commands;
}

const QHash<QString, LineEnding>& endingCommands()
{
    static const QHash<QString, LineEnding> commands{{ids::endingsWindows, LineEnding::CarriageReturnLineFeed},
                                                     {ids::endingsUnix, LineEnding::LineFeed},
                                                     {ids::endingsMac, LineEnding::CarriageReturn}};
    return commands;
}

} // namespace

std::optional<CommandState> TextCompareView::editCommandState(const QString& id) const
{
    const TextPane& active = activePane();
    const bool canCopy = m_runner->comparison() != nullptr;
    const bool hasRanges = canCopy && (active.hasSelection() || currentSection().has_value());
    const auto copyState = [&](int from, const QString& caption, const char* icon, bool hasSomething) {
        return CommandState{.enabled = hasSomething && isWritable(1 - from),
                            .caption = caption,
                            .iconName = QString::fromLatin1(icon)};
    };
    const int from = m_activeSide;
    if (id == ids::copyToSide) {
        return copyState(from, from == 0 ? tr("Copy to &Right") : tr("Copy to &Left"),
                         from == 0 ? "command-copy-right" : "command-copy-left", hasRanges);
    }
    if (id == ids::copyToRight || id == ids::copyToLeft) {
        return CommandState{.enabled = hasRanges && isWritable(id == ids::copyToRight ? 1 : 0)};
    }
    if (id == ids::copyLineToSide) {
        return copyState(from, from == 0 ? tr("Copy &Line to Right") : tr("Copy &Line to Left"),
                         from == 0 ? "command-copy-line-right" : "command-copy-line-left", canCopy);
    }
    if (id == ids::copyLineToRight || id == ids::copyLineToLeft) {
        return CommandState{.enabled = canCopy && isWritable(id == ids::copyLineToRight ? 1 : 0)};
    }
    if (id == ids::alignWith) {
        return CommandState{.enabled = canCopy, .checked = m_alignFrom.has_value()};
    }
    if (id == ids::isolate || id == ids::replacement) {
        return CommandState{.enabled = canCopy};
    }
    if (id == ids::compareToClipboard) {
        return CommandState{.enabled = active.hasSelection()};
    }
    if (id == ids::selectSection) {
        return CommandState{.enabled = currentSection().has_value()};
    }
    if (id == ids::trimTrailing || id == ids::spacesToTabs || id == ids::tabsToSpaces) {
        return CommandState{.enabled = isWritable(from)};
    }
    if (const auto ending = endingCommands().constFind(id); ending != endingCommands().constEnd()) {
        return CommandState{.enabled = isWritable(from),
                            .checked = side(from).document().newLineEnding() == *ending};
    }
    if (id == ids::fullEdit) {
        return CommandState{.checked = m_state.fullEdit};
    }
    // The edits are those of the side, also while the details have the focus.
    if (id == ids::nextEdit || id == ids::previousEdit) {
        return CommandState{.enabled = side(from).isModified()};
    }
    // The bookmarks are those of both sides.
    if (id == ids::clearBookmarks || bookmarkNumber(id, ids::goToBookmark) >= 0) {
        return std::nullopt;
    }
    return paneCommandState(active, id);
}

std::optional<CommandState> TextCompareView::viewCommandState(const QString& id) const
{
    if (const auto filter = filterCommands().constFind(id); filter != filterCommands().constEnd()) {
        return CommandState{.checked = m_state.show == *filter};
    }
    if (const auto value = viewSwitchOf(id)) {
        return CommandState{.checked = m_state.**value};
    }
    if (id == ids::showContext) {
        return CommandState{.enabled = m_state.show == ComparisonRowFilter::Show::Differences,
                            .checked = m_state.context};
    }
    if (id == ids::ignoreUnimportant) {
        return CommandState{.checked = m_state.ignoreUnimportant};
    }
    if (id == ids::ignored) {
        const bool isIgnored = isCurrentIgnored();
        return CommandState{.enabled = isIgnored || !currentRanges().isEmpty(), .checked = isIgnored};
    }
    if (id == ids::sideBySide || id == ids::overUnder) {
        return CommandState{.checked = m_state.overUnder == (id == ids::overUnder)};
    }
    if (id == ids::displayFont || id == ids::format) {
        return CommandState{};
    }
    return std::nullopt;
}

std::optional<CommandState> TextCompareView::commandState(const QString& id) const
{
    if (const std::optional<CommandState> state = editCommandState(id)) {
        return state;
    }
    if (const std::optional<CommandState> state = viewCommandState(id)) {
        return state;
    }
    const TextFileSide& active = side(m_activeSide);
    const bool hasComparison = m_runner->comparison() != nullptr;
    const bool hasPaths = !paths().join(QString()).isEmpty();
    const bool isBusy = side(0).state() == TextFileSide::State::Loading
        || side(1).state() == TextFileSide::State::Loading || side(0).isSaving() || side(1).isSaving();
    if (id == ids::swapSides) {
        return CommandState{.enabled = !isBusy};
    }
    if (id == ids::reload) {
        return CommandState{.enabled = hasPaths};
    }
    if (id == ids::recompare || id == ids::compareUsing) {
        return CommandState{.enabled = !isBusy};
    }
    if (id == ids::info) {
        return CommandState{.enabled = hasComparison};
    }
    if (id == ids::mergeFiles) {
        return CommandState{.enabled = hasPaths && SessionViewRegistry::instance().isAvailable(SessionType::TextMerge)};
    }
    if (id == ids::compareParents) {
        return CommandState{.enabled
                            = hasPaths && SessionViewRegistry::instance().isAvailable(SessionType::FolderCompare)};
    }
    if (id == ids::openFile || id == ids::openClipboard || id == ids::openUsingProfile) {
        return CommandState{.enabled = !active.isSaving()};
    }
    if (id == ids::openWith) {
        return CommandState{.enabled = !active.path().isEmpty()};
    }
    if (id == ids::saveFile) {
        return CommandState{.enabled = active.isModified() && !active.isSaving()};
    }
    if (id == ids::saveFileAs || id == ids::saveUsingProfileAs) {
        return CommandState{.enabled = active.state() == TextFileSide::State::Ready && !active.isSaving()};
    }
    if (id == ids::nextDifference || id == ids::previousDifference || id == ids::nextReplacement
        || id == ids::previousReplacement || id == ids::nextSection || id == ids::previousSection) {
        return CommandState{.enabled = hasComparison};
    }
    if (id == ids::nextFiles || id == ids::previousFiles) {
        return CommandState{.enabled = differenceFiles() != nullptr, .visible = parentView() != nullptr};
    }
    if (id == ids::copyRightAndNext || id == ids::copyLeftAndNext) {
        const int to = id == ids::copyRightAndNext ? 1 : 0;
        return CommandState{.enabled = differenceFiles() != nullptr && hasComparison && isWritable(to),
                            .visible = parentView() != nullptr};
    }
    if (id == ids::find || id == ids::replace || id == ids::findNext || id == ids::findPrevious || id == ids::goTo
        || id == ids::clearBookmarks) {
        return CommandState{.enabled = id != ids::replace || !activePane().isReadOnly()};
    }
    if (const int number = bookmarkNumber(id, ids::goToBookmark); number >= 0) {
        return CommandState{.enabled = side(0).bookmarks().line(number) >= 0
                                || side(1).bookmarks().line(number) >= 0};
    }
    return std::nullopt;
}

bool TextCompareView::runSessionCommand(const QString& id)
{
    if (id == ids::swapSides) {
        cancelAlign();
        // The alignments and the ignored lines change places with their sides.
        AlignmentConstraints constraints = m_runner->constraints();
        for (ManualAlignment& alignment : constraints.alignments) {
            std::swap(alignment.left, alignment.right);
        }
        for (IsolatedLines& isolated : constraints.isolated) {
            isolated.side = isolated.side == CompareSide::Left ? CompareSide::Right : CompareSide::Left;
        }
        const QSet<int> left = m_runner->ignoredLines(CompareSide::Left);
        const QSet<int> right = m_runner->ignoredLines(CompareSide::Right);
        m_runner->reset();
        m_runner->forgetMarks();
        m_runner->setConstraints(constraints);
        for (const int line : left) {
            m_runner->setIgnored(CompareSide::Right, line, 1, true);
        }
        for (const int line : right) {
            m_runner->setIgnored(CompareSide::Left, line, 1, true);
        }
        side(0).swapWith(side(1));
        m_opened.paths = paths();
        std::swap(m_settings.sides[0], m_settings.sides[1]);
        if (m_settings.rightFormatSameAsLeft) {
            m_settings.sides[0].formatId = m_settings.sides[1].formatId;
        }
        m_settings.store(m_settingsMap);
        updateEditing();
        compare();
        emit titleChanged();
    } else if (id == ids::reload) {
        reload();
    } else if (id == ids::recompare) {
        // Keeps the edits, not the steps to undo them.
        side(0).document().forgetUndoSteps();
        side(1).document().forgetUndoSteps();
        compare();
    } else if (id == ids::info) {
        showInfo();
    } else if (id == ids::mergeFiles) {
        openOther(SessionType::TextMerge, paths());
    } else if (id == ids::compareParents) {
        QStringList folders;
        for (const QString& path : paths()) {
            folders.append(path.isEmpty() ? QString() : remote::parentOf(remote::absolutePath(path)));
        }
        openOther(SessionType::FolderCompare, folders);
    } else {
        return false;
    }
    return true;
}

void TextCompareView::openOther(SessionType type, const QStringList& paths)
{
    SessionRecord record = services().sessionStore().defaults(type);
    record.paths = paths;
    services().openSession(record, SessionOrigin::New, this);
}

std::function<void(bool)> TextCompareView::savedUnderName(int index)
{
    return [this, index](bool saved) {
        if (saved) {
            setPath(index, side(index).path());
            // The new name can ask for another format.
            applySettings(m_settings);
        }
    };
}

bool TextCompareView::runFileCommand(const QString& id)
{
    if (id == ids::openFile) {
        browse(m_activeSide);
    } else if (id == ids::openUsingProfile) {
        const int index = m_activeSide;
        ProfileBrowser::ask(ProfileBrowser::Mode::OpenFile, side(index).path(), this,
                            [this, index](const QString& path) { openPath(index, path); });
    } else if (id == ids::saveUsingProfileAs) {
        const int index = m_activeSide;
        ProfileBrowser::ask(ProfileBrowser::Mode::SaveFile, side(index).path(), this,
                            [this, index](const QString& path) { side(index).save(this, path, savedUnderName(index)); });
    } else if (id == ids::openClipboard) {
        openClipboard(m_activeSide);
    } else if (id == ids::saveFile) {
        saveSides({m_activeSide}, [](bool) {});
    } else if (id == ids::saveFileAs) {
        side(m_activeSide).saveAs(this, savedUnderName(m_activeSide));
    } else {
        return false;
    }
    return true;
}

bool TextCompareView::runEditCommand(const QString& id, bool checked)
{
    TextPane& active = activePane();
    const int from = m_activeSide;
    TextDocument& document = side(from).document();
    if (id == ids::alignWith) {
        startAlign();
    } else if (id == ids::isolate) {
        isolate();
    } else if (id == ids::replacement) {
        addReplacement();
    } else if (id == ids::copyToSide) {
        copyCurrent(from);
    } else if (id == ids::copyToRight || id == ids::copyToLeft) {
        copyCurrent(id == ids::copyToRight ? 0 : 1);
    } else if (id == ids::copyLineToSide) {
        copyLine(from, pane(from).caretRow());
    } else if (id == ids::copyLineToRight || id == ids::copyLineToLeft) {
        copyLine(id == ids::copyLineToRight ? 0 : 1, pane(from).caretRow());
    } else if (id == ids::selectSection) {
        if (const std::optional<DifferenceSection> section = currentSection()) {
            pane(from).selectRows(m_rows->rowOfSource(section->firstRow), m_rows->rowOfSource(section->lastRow()));
        }
    } else if (id == ids::compareToClipboard) {
        compareToClipboard();
    } else if (id == ids::trimTrailing && isWritable(from)) {
        trimTrailingWhitespace(document);
    } else if (id == ids::spacesToTabs && isWritable(from)) {
        convertLeadingSpacesToTabs(document, active.settings().tabStop);
    } else if (id == ids::tabsToSpaces && isWritable(from)) {
        convertTabsToSpaces(document, active.settings().tabStop);
    } else if (endingCommands().contains(id)) {
        if (isWritable(from)) {
            convertLineEndings(document, endingCommands().value(id));
        }
    } else if (id == ids::fullEdit) {
        m_state.fullEdit = checked;
        storeState();
        updateEditing();
    } else if (id == ids::nextEdit || id == ids::previousEdit || id == ids::clearBookmarks
               || bookmarkNumber(id, ids::toggleBookmark) >= 0 || bookmarkNumber(id, ids::goToBookmark) >= 0) {
        return false; // commands of the side or of both
    } else {
        return runPaneCommand(active, id);
    }
    return true;
}

bool TextCompareView::runSearchCommand(const QString& id)
{
    TextPane& active = pane(m_activeSide);
    if (id == ids::nextSection || id == ids::previousSection) {
        goToSection(id == ids::nextSection);
    } else if (id == ids::nextDifference || id == ids::previousDifference) {
        goToDifference(id == ids::nextDifference, false);
    } else if (id == ids::nextReplacement || id == ids::previousReplacement) {
        goToDifference(id == ids::nextReplacement, true);
    } else if (id == ids::nextFiles || id == ids::previousFiles) {
        goToFiles(id == ids::nextFiles);
    } else if (id == ids::copyRightAndNext || id == ids::copyLeftAndNext) {
        copyFileAndNext(id == ids::copyRightAndNext ? 0 : 1);
    } else if (id == ids::nextEdit) {
        active.goToNextEdit();
    } else if (id == ids::previousEdit) {
        active.goToPreviousEdit();
    } else if (id == ids::find || id == ids::replace) {
        m_findPanel->open(id == ids::replace, m_editingOptions.findCurrentWord);
    } else if (id == ids::findNext || id == ids::findPrevious) {
        if (!m_finder->canFind()) {
            m_findPanel->open(false, m_editingOptions.findCurrentWord);
        } else if (id == ids::findNext) {
            m_finder->findNext();
        } else {
            m_finder->findPrevious();
        }
    } else if (id == ids::goTo) {
        auto* dialog = new GoToDialog(active, this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->open();
    } else if (id == ids::clearBookmarks) {
        side(0).bookmarks().clear();
        side(1).bookmarks().clear();
    } else if (const int number = bookmarkNumber(id, ids::toggleBookmark); number >= 0) {
        active.toggleBookmark(number);
    } else if (const int target = bookmarkNumber(id, ids::goToBookmark); target >= 0) {
        const int on = side(m_activeSide).bookmarks().line(target) >= 0 ? m_activeSide : 1 - m_activeSide;
        if (side(on).bookmarks().line(target) >= 0) {
            pane(on).setFocus();
            pane(on).goToBookmark(target);
        }
    } else {
        return false;
    }
    return true;
}

bool TextCompareView::runViewCommand(const QString& id, bool checked)
{
    if (const auto filter = filterCommands().constFind(id); filter != filterCommands().constEnd()) {
        setFilter(*filter);
        return true;
    }
    if (const auto value = viewSwitchOf(id)) {
        m_state.**value = checked;
        storeState();
        return true;
    }
    if (id == ids::showContext) {
        m_state.context = checked;
        setFilter(m_state.show);
    } else if (id == ids::ignoreUnimportant) {
        m_state.ignoreUnimportant = checked;
        storeState();
        if (m_runner->isCurrent()) {
            onCompared();
        }
    } else if (id == ids::ignored) {
        toggleIgnored(!isCurrentIgnored());
    } else if (id == ids::sideBySide || id == ids::overUnder) {
        m_state.overUnder = id == ids::overUnder;
        storeState();
    } else if (id == ids::displayFont) {
        auto* dialog = new QFontDialog(pane(0).settings().font, this);
        hideExactFonts(*dialog);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(dialog, &QFontDialog::fontSelected, this, [this](const QFont& font) {
            saveEditorFont(services().settings(), font);
            TextViewOptionsNotifier::instance().notify();
        });
        dialog->open();
    } else if (id == ids::format) {
        openFileFormats(this, side(m_activeSide).format().id);
    } else {
        return false;
    }
    return true;
}

bool TextCompareView::runCommand(const QString& id, bool checked)
{
    const bool done = runSessionCommand(id) || runFileCommand(id) || runEditCommand(id, checked)
        || runSearchCommand(id) || runViewCommand(id, checked);
    if (done) {
        announce();
    }
    return done;
}

void TextCompareView::fillCompareUsing(QMenu& menu)
{
    for (const SessionType type : {SessionType::TextCompare, SessionType::TableCompare, SessionType::HexCompare,
                                   SessionType::MediaCompare, SessionType::PictureCompare}) {
        QAction* action = menu.addAction(artIcon(sessionTypeIconName(type)), sessionTypeCaption(type));
        action->setEnabled(SessionViewRegistry::instance().isAvailable(type));
        connect(action, &QAction::triggered, this, [this, type] { openOther(type, paths()); });
    }
}

void TextCompareView::fillOpenWith(QMenu& menu)
{
    const QString path = side(m_activeSide).path();
    QAction* associated = menu.addAction(tr("&Associated Application"));
    associated->setEnabled(!path.isEmpty());
    connect(associated, &QAction::triggered, this, [this, path] { openWithApplication(path, this); });
    menu.addSeparator();
    for (const auto& [type, text] : {std::pair(SessionType::TextEdit, tr("Text &Edit")),
                                     std::pair(SessionType::TextPatch, tr("Text &Patch"))}) {
        QAction* action = menu.addAction(artIcon(sessionTypeIconName(type)), text);
        action->setEnabled(!path.isEmpty() && SessionViewRegistry::instance().isAvailable(type));
        connect(action, &QAction::triggered, this, [this, type = type, path] { openOther(type, {path}); });
    }
}

void TextCompareView::fillCommandMenu(const QString& id, QMenu& menu)
{
    if (id == ids::compareUsing) {
        fillCompareUsing(menu);
    } else if (id == ids::openWith) {
        fillOpenWith(menu);
    } else if (id == ids::format) {
        fillFormatMenu(m_activeSide, menu);
    }
}

} // namespace chrono_compare
