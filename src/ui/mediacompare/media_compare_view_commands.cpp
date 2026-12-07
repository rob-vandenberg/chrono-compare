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

#include "frame/command_icon.h"
#include "frame/difference_files.h"
#include "frame/frame_services.h"
#include "frame/session_view_registry.h"
#include "mediacompare/media_command_ids.h"
#include "mediacompare/media_compare_view.h"
#include "mediacompare/media_info_dialog.h"
#include "remote/profile_browser.h"
#include "settings/exact_font.h"
#include "places/open_externally.h"

#include <QApplication>
#include <QClipboard>
#include <QMenu>

#include <algorithm>

// --- Version ------------------------------------------------------------
// media_compare_view_commands.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Opens files in archives with their application
// v0.2.30: Play and Play Both
// v0.2.25: Initial release

namespace chrono_compare {

namespace ids = media_command_ids;

void MediaCompareView::add(const QString& id, Run run, std::function<CommandState()> state)
{
    m_commands.insert(id, {std::move(run), std::move(state)});
}

std::optional<CommandState> MediaCompareView::commandState(const QString& id) const
{
    const auto found = m_commands.constFind(id);
    if (found != m_commands.constEnd()) {
        return found->state ? found->state() : CommandState{};
    }
    // Those of a child session are carried out by its parent.
    if (id == ids::nextDifferenceFiles || id == ids::previousDifferenceFiles) {
        return CommandState{.enabled = dynamic_cast<DifferenceFiles*>(parentView()) != nullptr,
                            .visible = parentView() != nullptr};
    }
    if (id == ids::copyRightOpenNext || id == ids::copyLeftOpenNext) {
        return CommandState{.enabled = false, .visible = parentView() != nullptr};
    }
    return SessionView::commandState(id);
}

bool MediaCompareView::runCommand(const QString& id, bool checked)
{
    if (id == ids::nextDifferenceFiles || id == ids::previousDifferenceFiles) {
        goToFiles(id == ids::nextDifferenceFiles);
        return true;
    }
    const auto found = m_commands.constFind(id);
    if (found == m_commands.constEnd()) {
        return SessionView::runCommand(id, checked);
    }
    found->run(checked);
    return true;
}

void MediaCompareView::buildSessionCommands()
{
    const auto isFile = [this](MediaSide side) { return !m_session.file(side).path.isEmpty(); };
    const auto hasFiles = [isFile] { return isFile(MediaSide::Left) || isFile(MediaSide::Right); };
    add(ids::swapSides, [this](bool) { m_session.swapSides(); },
        [this] { return CommandState{.enabled = !m_session.isLoading()}; });
    add(ids::reload, [this](bool) { m_session.reload(); },
        [hasFiles] { return CommandState{.enabled = hasFiles()}; });
    add(ids::recompare, [this](bool) { m_session.recompare(); },
        [this] { return CommandState{.enabled = m_session.hasBothSides()}; });
    add(ids::info, [this](bool) { showInfo(); });
    add(ids::compareUsing, [](bool) {}, [hasFiles] { return CommandState{.enabled = hasFiles()}; });
    add(ids::compareParents, [this](bool) { compareParents(); }, [isFile] {
        return CommandState{.enabled = isFile(MediaSide::Left) && isFile(MediaSide::Right)
                                && SessionViewRegistry::instance().isAvailable(SessionType::FolderCompare)};
    });
    add(ids::openFile, [this](bool) { browse(m_activeSide); });
    add(ids::openOnFileSystem, [this](bool) { browse(m_activeSide); });
    add(ids::openUsingProfile, [this](bool) {
        ProfileBrowser::ask(ProfileBrowser::Mode::OpenFile, m_session.file(m_activeSide).path, this,
                            [this, side = m_activeSide](const QString& path) { m_session.open(side, path); });
    });
    add(ids::openWith, [](bool) {}, [this, isFile] { return CommandState{.enabled = isFile(m_activeSide)}; });
}

void MediaCompareView::buildPlayCommands()
{
    add(ids::play,
        [this](bool) {
            if (m_player.state(m_activeSide) == SoundPlayer::State::Playing) {
                m_player.pause(m_activeSide);
            } else {
                m_player.play(m_activeSide);
            }
        },
        [this] { return CommandState{.enabled = m_player.hasFile(m_activeSide)}; });
    add(ids::playBoth,
        [this](bool) {
            if (m_player.isPlayingBoth()) {
                m_player.pauseBoth();
            } else {
                m_player.playBoth();
            }
        },
        [this] {
            return CommandState{.enabled = m_player.hasFile(MediaSide::Left) && m_player.hasFile(MediaSide::Right)};
        });
}

void MediaCompareView::buildEditCommands()
{
    add(ids::copy, [this](bool) { copySelection(); },
        [this] { return CommandState{.enabled = !tree(m_activeSide).selectedPlaces().isEmpty()}; });
    add(ids::selectAll, [this](bool) {
        tree(m_activeSide).setFocus();
        tree(m_activeSide).selectAll();
    });
}

void MediaCompareView::buildSearchCommands()
{
    const auto state = [this] { return CommandState{.enabled = hasDifferences()}; };
    add(ids::nextDifference, [this](bool) { goToDifference(true); }, state);
    add(ids::previousDifference, [this](bool) { goToDifference(false); }, state);
    add(ids::find, [this](bool) { m_findPanel->open(); });
    const auto findAgain = [this](bool forward) {
        if (m_findPanel->request().text.isEmpty()) {
            m_findPanel->open();
        } else {
            find(forward);
        }
    };
    add(ids::findNext, [findAgain](bool) { findAgain(true); });
    add(ids::findPrevious, [findAgain](bool) { findAgain(false); });
}

void MediaCompareView::addOption(const QString& id, bool MediaViewOptions::*option)
{
    add(id,
        [this, option](bool) {
            MediaViewOptions options = m_options;
            options.*option = !(options.*option);
            setOptions(options);
        },
        [this, option] { return CommandState{.checked = m_options.*option}; });
}

void MediaCompareView::buildViewCommands()
{
    const auto addFilter = [this](const QString& id, MediaFilter filter) {
        add(id,
            [this, filter](bool) {
                m_filter = filter;
                showRows();
            },
            [this, filter] { return CommandState{.checked = m_filter == filter}; });
    };
    addFilter(ids::showAll, MediaFilter::All);
    addFilter(ids::showDifferences, MediaFilter::Differences);
    addFilter(ids::showSame, MediaFilter::Same);
    addFilter(ids::showNone, MediaFilter::None);
    addOption(ids::ignoreUnimportant, &MediaViewOptions::ignoreUnimportant);
    addOption(ids::visibleWhitespace, &MediaViewOptions::visibleWhitespace);
    addOption(ids::textDetails, &MediaViewOptions::showDetails);
    addOption(ids::fileInfo, &MediaViewOptions::showFileInfo);
    add(ids::itemIsImportant, [this](bool) { markImportant(!isCurrentImportant()); },
        [this] { return CommandState{.enabled = currentPlace() >= 0, .checked = isCurrentImportant()}; });
    const auto addLayout = [this](const QString& id, bool sideBySide) {
        add(id,
            [this, sideBySide](bool) {
                MediaViewOptions options = m_options;
                options.sideBySide = sideBySide;
                setOptions(options);
            },
            [this, sideBySide] { return CommandState{.checked = m_options.sideBySide == sideBySide}; });
    };
    addLayout(ids::sideBySide, true);
    addLayout(ids::overUnder, false);
    add(ids::displayFont, [this](bool) { chooseFont(); });
    add(ids::increaseFont, [this](bool) { changeFontSize(1); });
    add(ids::decreaseFont, [this](bool) { changeFontSize(-1); });
    add(ids::resetFont, [this](bool) { changeFontSize(0); });
}

void MediaCompareView::changeFontSize(int change)
{
    MediaViewOptions options = m_options;
    options.fontSize = change == 0
        ? 0
        : std::clamp(options.font().pointSize() + change, smallestMediaFont, largestMediaFont);
    setOptions(options);
}

void MediaCompareView::chooseFont()
{
    if (const std::optional<QFont> font = chrono_compare::chooseFont(this, m_options.font(), tr("Display Font"))) {
        MediaViewOptions options = m_options;
        options.setFont(*font);
        setOptions(options);
    }
}

void MediaCompareView::copySelection()
{
    const QString text = tree(m_activeSide).selectedText();
    if (!text.isEmpty()) {
        QApplication::clipboard()->setText(text);
    }
}

void MediaCompareView::showInfo()
{
    auto* dialog = new MediaInfoDialog(m_session, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}

void MediaCompareView::fillCommandMenu(const QString& id, QMenu& menu)
{
    if (id == ids::compareUsing) {
        for (const SessionType type : {SessionType::TextCompare, SessionType::TableCompare, SessionType::HexCompare,
                                       SessionType::MediaCompare, SessionType::PictureCompare}) {
            QAction* action = menu.addAction(artIcon(sessionTypeIconName(type)), sessionTypeCaption(type));
            action->setEnabled(SessionViewRegistry::instance().isAvailable(type));
            connect(action, &QAction::triggered, this, [this, type] { compareUsing(type); });
        }
    } else if (id == ids::openWith) {
        const QString path = m_session.file(m_activeSide).path;
        connect(menu.addAction(tr("&Associated Application")), &QAction::triggered, this,
                [this, path] { openWithApplication(path, this); });
    } else {
        SessionView::fillCommandMenu(id, menu);
    }
}

void MediaCompareView::showMenu(const QPoint& position)
{
    QMenu menu(this);
    const auto addItem = [&](const QString& id, const QString& text, const QString& icon, bool isToggle = false) {
        const CommandState state = commandState(id).value_or(CommandState{.enabled = false});
        QAction* action = menu.addAction(artIcon(icon), text);
        action->setEnabled(state.enabled);
        action->setCheckable(isToggle);
        action->setChecked(isToggle && state.checked);
        connect(action, &QAction::triggered, this, [this, id] { runCommand(id, false); });
    };
    addItem(ids::copy, tr("&Copy"), QStringLiteral("command-copy"));
    addItem(ids::selectAll, tr("Select &All"), {});
    menu.addSeparator();
    addItem(ids::itemIsImportant, tr("&Item Is Important"), {}, true);
    menu.exec(position);
}

} // namespace chrono_compare
