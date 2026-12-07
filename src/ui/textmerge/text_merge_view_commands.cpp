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

#include "frame/command_icon.h"
#include "frame/command_registry.h"
#include "frame/difference_files.h"
#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "remote/remote_address.h"
#include "settings/exact_font.h"
#include "text/find_panel.h"
#include "text/go_to_dialog.h"
#include "textcompare/format_choice.h"
#include "textcompare/text_compare_command_ids.h"
#include "textcompare/text_pane_commands.h"
#include "textmerge/text_merge_command_ids.h"
#include "places/open_externally.h"

#include <QFileInfo>
#include <QFontDialog>
#include <QMenu>

// --- Version ------------------------------------------------------------
// text_merge_view_commands.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Opens files in archives with their application
// v0.1.23: The copies of fonts are nothing to choose
// v0.0.17: Initial release

// The commands of a Text Merge view.
namespace chrono_compare {

namespace ids = text_command_ids;
namespace own = merge_command_ids;

namespace {

const QHash<QString, MergeRowFilter::Show>& filterCommands()
{
    using Show = MergeRowFilter::Show;
    static const QHash<QString, Show> commands{
        {ids::showAll, Show::All},
        {own::showChanges, Show::Changes},
        {own::showConflicts, Show::Conflicts},
        {own::showLeftChanges, Show::LeftChanges},
        {own::showRightChanges, Show::RightChanges},
        {own::showMergeable, Show::Mergeable},
        {own::showUnchanged, Show::Unchanged},
        {ids::showNone, Show::None},
    };
    return commands;
}

const QHash<QString, MergeTake>& takeCommands()
{
    static const QHash<QString, MergeTake> commands{
        {own::takeLeft, MergeTake::Left},
        {own::takeCenter, MergeTake::Center},
        {own::takeRight, MergeTake::Right},
        {own::takeLeftRight, MergeTake::LeftThenRight},
        {own::takeRightLeft, MergeTake::RightThenLeft},
    };
    return commands;
}

const QHash<QString, MergeTake>& takeLineCommands()
{
    static const QHash<QString, MergeTake> commands{
        {own::takeLeftLine, MergeTake::Left},
        {own::takeCenterLine, MergeTake::Center},
        {own::takeRightLine, MergeTake::Right},
    };
    return commands;
}

const QHash<QString, bool MergeViewState::*>& stateCommands()
{
    static const QHash<QString, bool MergeViewState::*> commands{
        {ids::showContext, &MergeViewState::context},
        {ids::ignoreUnimportant, &MergeViewState::ignoreUnimportant},
        {own::ignoreSame, &MergeViewState::ignoreSame},
        {own::favorLeft, &MergeViewState::favorLeft},
        {own::favorRight, &MergeViewState::favorRight},
        {own::centerPane, &MergeViewState::centerPane},
    };
    return commands;
}

bool isChangesFilter(MergeRowFilter::Show show)
{
    using Show = MergeRowFilter::Show;
    return show != Show::All && show != Show::Unchanged && show != Show::None;
}

} // namespace

std::optional<CommandState> TextMergeView::sessionCommandState(const QString& id) const
{
    const bool hasPaths = !m_paths[MergeLeft].isEmpty() || !m_paths[MergeRight].isEmpty();
    const bool isBusy = file(0).state() == TextFileSide::State::Loading
        || file(1).state() == TextFileSide::State::Loading || file(2).state() == TextFileSide::State::Loading
        || file(MergeOutputSide).isSaving();
    if (id == ids::swapSides || id == ids::recompare) {
        return CommandState{.enabled = !isBusy};
    }
    if (id == ids::reload) {
        return CommandState{.enabled = hasPaths && !isBusy};
    }
    if (id == ids::info) {
        return CommandState{.enabled = m_output->hasMerge()};
    }
    if (id == own::compareToOutput) {
        return CommandState{.enabled = !m_paths[MergeOutputSide].isEmpty()};
    }
    if (id == own::mergeParents) {
        return CommandState{.enabled = hasPaths
                                && SessionViewRegistry::instance().isAvailable(SessionType::FolderMerge)};
    }
    const bool isOutput = m_activeSide == MergeOutputSide;
    if (id == ids::openFile || id == ids::openClipboard) {
        return CommandState{.enabled = !isOutput && !isBusy};
    }
    if (id == ids::openWith) {
        return CommandState{.enabled = !m_paths[size_t(m_activeSide)].isEmpty()};
    }
    if (id == ids::saveFile || id == ids::saveFileAs) {
        return CommandState{.enabled = isMerged() && !isBusy};
    }
    return std::nullopt;
}

std::optional<CommandState> TextMergeView::editCommandState(const QString& id) const
{
    const bool canTake = isMerged() && file(MergeOutputSide).canBeEdited();
    const bool hasRanges = canTake && !currentRanges().isEmpty();
    const bool isInput = m_activeSide != MergeOutputSide;
    if (const auto take = takeCommands().constFind(id); take != takeCommands().constEnd()) {
        return CommandState{.enabled = hasRanges && (*take != MergeTake::Center || hasCenter())};
    }
    if (const auto take = takeLineCommands().constFind(id); take != takeLineCommands().constEnd()) {
        return CommandState{.enabled = canTake && currentSource() >= 0 && (*take != MergeTake::Center || hasCenter())};
    }
    if (id == own::conflict) {
        return CommandState{.enabled = hasRanges, .checked = isConflictHere()};
    }
    if (id == ids::alignWith) {
        return CommandState{.enabled = isMerged() && isInput, .checked = m_alignFrom.has_value()};
    }
    if (id == ids::isolate) {
        return CommandState{.enabled = isMerged() && isInput};
    }
    if (id == ids::selectSection) {
        return CommandState{.enabled = currentSection().has_value()};
    }
    if (id == ids::compareToClipboard) {
        return CommandState{.enabled = editPane().hasSelection()};
    }
    if (id == ids::fullEdit) {
        return CommandState{.checked = m_state.fullEdit};
    }
    // There is only one text to undo, and to look for edits in.
    if (id == ids::undo || id == ids::redo) {
        return paneCommandState(pane(MergeOutputSide), id);
    }
    if (id == ids::nextEdit || id == ids::previousEdit) {
        return CommandState{.enabled = isMerged()};
    }
    return paneCommandState(editPane(), id);
}

std::optional<CommandState> TextMergeView::viewCommandState(const QString& id) const
{
    if (const auto filter = filterCommands().constFind(id); filter != filterCommands().constEnd()) {
        return CommandState{.checked = m_mergeState.show == *filter};
    }
    if (id == own::diffs) {
        return CommandState{};
    }
    if (const auto value = stateCommands().constFind(id); value != stateCommands().constEnd()) {
        const bool enabled = id == own::centerPane  ? hasCenter()
            : id == ids::showContext ? isChangesFilter(m_mergeState.show)
                                                    : true;
        return CommandState{.enabled = enabled, .checked = m_mergeState.**value};
    }
    if (id == own::detached) {
        return CommandState{.checked = isDetached()};
    }
    if (id == ids::ignored) {
        const bool isIgnored = isIgnoredHere();
        return CommandState{.enabled = isMerged() && (isIgnored || !currentRanges().isEmpty()), .checked = isIgnored};
    }
    if (id == ids::sideBySide || id == ids::overUnder) {
        return CommandState{.checked = m_state.overUnder == (id == ids::overUnder)};
    }
    if (id == ids::displayFont || id == ids::format) {
        return CommandState{};
    }
    if (const auto value = viewSwitchOf(id)) {
        return CommandState{.checked = m_state.**value};
    }
    return std::nullopt;
}

std::optional<CommandState> TextMergeView::commandState(const QString& id) const
{
    if (const std::optional<CommandState> state = sessionCommandState(id)) {
        return state;
    }
    if (const std::optional<CommandState> state = editCommandState(id)) {
        return state;
    }
    if (const std::optional<CommandState> state = viewCommandState(id)) {
        return state;
    }
    if (id == ids::nextFiles || id == ids::previousFiles) {
        return CommandState{.enabled = differenceFiles() != nullptr, .visible = parentView() != nullptr};
    }
    if (id == own::takeLeftFileNext || id == own::takeRightFileNext) {
        return CommandState{.enabled = differenceFiles() != nullptr && isMerged(), .visible = parentView() != nullptr};
    }
    if (id == ids::find || id == ids::findNext || id == ids::findPrevious || id == ids::goTo) {
        return CommandState{};
    }
    if (id == ids::replace) {
        return CommandState{.enabled = !pane(MergeOutputSide).isReadOnly()};
    }
    if (id == own::clearConflictNext) {
        return CommandState{.enabled = isConflictHere()};
    }
    if (id == own::nextConflict || id == own::previousConflict || id == ids::nextSection || id == ids::previousSection
        || id == ids::nextDifference || id == ids::previousDifference || id == own::nextLeftTaken
        || id == own::previousLeftTaken || id == own::nextRightTaken || id == own::previousRightTaken) {
        return CommandState{.enabled = m_output->hasMerge()};
    }
    return std::nullopt;
}

bool TextMergeView::runSessionCommand(const QString& id)
{
    if (id == ids::swapSides) {
        swapSides();
    } else if (id == ids::reload) {
        whenOutputMayGo([this] {
            QList<int> sides;
            for (int input = 0; input < MergeOutputSide; ++input) {
                if (!m_paths[size_t(input)].isEmpty()) {
                    sides.append(input);
                }
            }
            m_newFiles = false;
            load(sides);
        });
    } else if (id == ids::recompare) {
        whenOutputMayGo([this] { startMerge(); });
    } else if (id == ids::info) {
        showInfo();
    } else if (id == own::mergeParents) {
        SessionRecord record = services().sessionStore().defaults(SessionType::FolderMerge);
        record.type = SessionType::FolderMerge;
        record.paths.clear();
        for (const QString& path : recordPaths()) {
            record.paths.append(path.isEmpty() ? QString() : remote::parentOf(remote::absolutePath(path)));
        }
        services().openSession(record, SessionOrigin::New, this);
    } else {
        return false;
    }
    return true;
}

bool TextMergeView::runFileCommand(const QString& id)
{
    const int side = m_activeSide;
    if (id == ids::openFile) {
        if (side != MergeOutputSide) {
            browse(side);
        }
    } else if (id == ids::openClipboard) {
        if (side != MergeOutputSide) {
            const QString text = clipboardText();
            whenOutputMayGo([this, side, text] {
                setPath(side, {});
                m_newFiles = true;
                m_leftRight = {};
                m_centerLeft = {};
                m_centerRight = {};
                m_ignored = {};
                file(side).setText(text, tr("Clipboard"), textFormatFor(m_settings.text, {}, 0));
            });
        }
    } else if (id == ids::saveFile || id == ids::saveFileAs) {
        saveOutput([](bool) {}, id == ids::saveFileAs);
    } else {
        return false;
    }
    return true;
}

bool TextMergeView::runEditCommand(const QString& id, bool checked)
{
    if (const auto take = takeCommands().constFind(id); take != takeCommands().constEnd()) {
        this->take(*take);
    } else if (const auto line = takeLineCommands().constFind(id); line != takeLineCommands().constEnd()) {
        takeLine(*line);
    } else if (id == own::conflict) {
        setConflict(!isConflictHere());
    } else if (id == ids::alignWith) {
        startAlign();
    } else if (id == ids::isolate) {
        isolate();
    } else if (id == ids::selectSection) {
        if (const std::optional<MergeSection> section = currentSection()) {
            pane(m_activeSide).selectRows(m_rows->rowOfSource(section->firstRow), m_rows->rowOfSource(section->lastRow()));
        }
    } else if (id == ids::compareToClipboard) {
        compareToClipboard();
    } else if (id == ids::fullEdit) {
        m_state.fullEdit = checked;
        storeState();
        updateEditing();
    } else if (id == ids::undo || id == ids::redo) {
        return runPaneCommand(pane(MergeOutputSide), id);
    } else if (id == ids::nextEdit || id == ids::previousEdit) {
        goToTaken(MergeSource::Edited, id == ids::nextEdit);
    } else {
        return runPaneCommand(editPane(), id);
    }
    return true;
}

bool TextMergeView::runSearchCommand(const QString& id)
{
    if (id == own::clearConflictNext) {
        setConflict(false);
        goToSection(true, true);
    } else if (id == own::nextConflict || id == own::previousConflict) {
        goToSection(id == own::nextConflict, true);
    } else if (id == ids::nextSection || id == ids::previousSection) {
        goToSection(id == ids::nextSection, false);
    } else if (id == ids::nextDifference || id == ids::previousDifference) {
        goToDifference(id == ids::nextDifference);
    } else if (id == ids::nextFiles || id == ids::previousFiles) {
        goToFiles(id == ids::nextFiles);
    } else if (id == own::takeLeftFileNext || id == own::takeRightFileNext) {
        takeFileAndNext(id == own::takeLeftFileNext ? MergeTake::Left : MergeTake::Right);
    } else if (id == own::nextLeftTaken || id == own::previousLeftTaken) {
        goToTaken(MergeSource::Left, id == own::nextLeftTaken);
    } else if (id == own::nextRightTaken || id == own::previousRightTaken) {
        goToTaken(MergeSource::Right, id == own::nextRightTaken);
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
        auto* dialog = new GoToDialog(pane(m_activeSide), this);
        dialog->setAttribute(Qt::WA_DeleteOnClose);
        dialog->open();
    } else {
        return false;
    }
    return true;
}

bool TextMergeView::runViewCommand(const QString& id, bool checked)
{
    const int source = currentSource();
    if (const auto filter = filterCommands().constFind(id); filter != filterCommands().constEnd()) {
        m_mergeState.show = *filter;
        m_look.filter.expanded.clear();
        storeState();
        applyRows();
    } else if (id == own::diffs) {
        return runViewCommand(isChangesFilter(m_mergeState.show) ? ids::showAll : own::showChanges, true);
    } else if (const auto value = stateCommands().constFind(id); value != stateCommands().constEnd()) {
        m_mergeState.**value = checked;
        storeState();
        applyRows();
    } else if (id == own::detached) {
        setDetached(checked);
        return true;
    } else if (id == ids::ignored) {
        toggleIgnored(!isIgnoredHere());
        return true;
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
        return true;
    } else if (id == ids::format) {
        openFileFormats(this, file(m_activeSide).format().id);
        return true;
    } else if (const auto toggled = viewSwitchOf(id)) {
        m_state.**toggled = checked;
        storeState();
    } else {
        return false;
    }
    if (source >= 0) {
        goToSource(source);
    }
    return true;
}

bool TextMergeView::runCommand(const QString& id, bool checked)
{
    const bool done = runSessionCommand(id) || runFileCommand(id) || runEditCommand(id, checked)
        || runSearchCommand(id) || runViewCommand(id, checked);
    if (done) {
        announce();
    }
    return done;
}

void TextMergeView::fillCommandMenu(const QString& id, QMenu& menu)
{
    if (id == own::compareToOutput) {
        const QString output = m_paths[MergeOutputSide];
        for (const auto& [side, text] : {std::pair(int(MergeLeft), tr("&Left Side")),
                                         std::pair(int(MergeCenter), tr("&Center Side")),
                                         std::pair(int(MergeRight), tr("&Right Side"))}) {
            QAction* action = menu.addAction(text);
            const QString path = m_paths[size_t(side)];
            action->setEnabled(!path.isEmpty() && !output.isEmpty());
            connect(action, &QAction::triggered, this, [this, path, output] {
                SessionRecord record = services().sessionStore().defaults(SessionType::TextCompare);
                record.type = SessionType::TextCompare;
                record.paths = {path, output};
                services().openSession(record, SessionOrigin::New, this);
            });
        }
    } else if (id == ids::openWith) {
        const QString path = m_paths[size_t(m_activeSide)];
        QAction* associated = menu.addAction(tr("&Associated Application"));
        connect(associated, &QAction::triggered, this,
                [this, path] { openWithApplication(path, this); });
        menu.addSeparator();
        for (const auto& [type, text] : {std::pair(SessionType::TextEdit, tr("Text &Edit")),
                                         std::pair(SessionType::TextPatch, tr("Text &Patch"))}) {
            QAction* action = menu.addAction(artIcon(sessionTypeIconName(type)), text);
            action->setEnabled(!path.isEmpty() && SessionViewRegistry::instance().isAvailable(type));
            connect(action, &QAction::triggered, this, [this, type = type, path] {
                SessionRecord record;
                record.type = type;
                record.paths = {path};
                services().openSession(record, SessionOrigin::New, this);
            });
        }
    } else if (id == own::diffs) {
        for (const QString& filter : {own::showChanges, own::showConflicts, own::showLeftChanges,
                                      own::showRightChanges, own::showMergeable}) {
            const Command* command = CommandRegistry::instance().find(type(), filter);
            QAction* action = menu.addAction(artIcon(command->iconName), commandText(command->caption));
            action->setCheckable(true);
            action->setChecked(m_mergeState.show == filterCommands().value(filter));
            connect(action, &QAction::triggered, this, [this, filter] { runCommand(filter, true); });
        }
    } else if (id == ids::format) {
        fillTextFormatMenu(menu, m_settings.text.formatId(0), m_paths[MergeLeft], this, file(m_activeSide).format().id,
                           [this](const QString& format) {
                               TextMergeSettings settings = m_settings;
                               settings.text.sides[0].formatId = format;
                               QVariantMap map = m_settingsMap;
                               settings.store(map);
                               applySettings(map, recordPaths());
                           });
    }
}

} // namespace chrono_compare
