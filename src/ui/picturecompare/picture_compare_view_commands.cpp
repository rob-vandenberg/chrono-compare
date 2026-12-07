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

#include "formats/file_format_library.h"
#include "frame/command_icon.h"
#include "frame/command_ids.h"
#include "frame/difference_files.h"
#include "frame/frame_services.h"
#include "frame/main_window.h"
#include "frame/session_view_registry.h"
#include "picturecompare/picture_command_ids.h"
#include "picturecompare/picture_compare_view.h"
#include "picturecompare/picture_info_dialog.h"
#include "picturecompare/picture_metadata_tree.h"
#include "picturecompare/picture_pane.h"
#include "remote/profile_browser.h"
#include "settings/exact_font.h"
#include "places/open_externally.h"

#include <QApplication>
#include <QClipboard>
#include <QMenu>

#include <algorithm>

// --- Version ------------------------------------------------------------
// picture_compare_view_commands.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Opens files in archives with their application
// v0.2.26: Initial release

namespace chrono_compare {

namespace ids = picture_command_ids;

void PictureCompareView::add(const QString& id, Run run, std::function<CommandState()> state)
{
    m_commands.insert(id, {std::move(run), std::move(state)});
}

std::optional<CommandState> PictureCompareView::commandState(const QString& id) const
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

bool PictureCompareView::runCommand(const QString& id, bool checked)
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

void PictureCompareView::buildCommands()
{
    buildSessionCommands();
    buildFileCommands();
    buildModeCommands();
    buildDisplayCommands();
}

void PictureCompareView::buildSessionCommands()
{
    const auto isFile = [this](PictureSide side) { return !m_session.file(side).path.isEmpty(); };
    const auto hasFiles = [isFile] { return isFile(PictureSide::Left) || isFile(PictureSide::Right); };
    add(ids::swapSides, [this](bool) { m_session.swapSides(); },
        [this] { return CommandState{.enabled = !m_session.isLoading()}; });
    add(ids::reload, [this](bool) { m_session.reload(); }, [hasFiles] { return CommandState{.enabled = hasFiles()}; });
    add(ids::recompare, [this](bool) { m_session.recompare(); },
        [this] { return CommandState{.enabled = m_session.hasBothSides() && !m_session.isLoading()}; });
    add(ids::info, [this](bool) { showInfo(); });
    add(ids::compareUsing, [](bool) {}, [hasFiles] { return CommandState{.enabled = hasFiles()}; });
    add(ids::compareParents, [this](bool) { compareParents(); }, [isFile] {
        return CommandState{.enabled = isFile(PictureSide::Left) && isFile(PictureSide::Right)
                                && SessionViewRegistry::instance().isAvailable(SessionType::FolderCompare)};
    });
}

void PictureCompareView::buildFileCommands()
{
    add(ids::openFile, [this](bool) { browse(currentSide()); });
    add(ids::openOnFileSystem, [this](bool) { browse(currentSide()); });
    add(ids::openUsingProfile, [this](bool) {
        ProfileBrowser::ask(ProfileBrowser::Mode::OpenFile, m_session.file(currentSide()).path, this,
                            [this, side = currentSide()](const QString& path) { openPath(side, path); });
    });
    add(ids::openClipboard, [this](bool) { openClipboard(currentSide()); });
    add(ids::openWith, [](bool) {},
        [this] { return CommandState{.enabled = !m_session.file(currentSide()).path.isEmpty()}; });
    add(ids::copy, [this](bool) { copySelection(); }, [this] {
        return CommandState{.enabled = m_metadata->hasFocus() ? !m_metadata->selectedItems().isEmpty()
                                                              : !m_session.canvas().isEmpty()};
    });
}

void PictureCompareView::change(const std::function<void(PictureSettings&)>& edit)
{
    PictureSettings settings = m_session.settings();
    edit(settings);
    m_session.setSettings(settings);
}

void PictureCompareView::addSetting(const QString& id, bool PictureSettings::*setting)
{
    add(id, [this, setting](bool) { change([setting](PictureSettings& to) { to.*setting = !(to.*setting); }); },
        [this, setting] { return CommandState{.checked = m_session.settings().*setting}; });
}

void PictureCompareView::addOption(const QString& id, bool PictureViewOptions::*option)
{
    add(id,
        [this, option](bool) {
            PictureViewOptions options = m_options;
            options.*option = !(options.*option);
            setOptions(options);
        },
        [this, option] { return CommandState{.checked = m_options.*option}; });
}

void PictureCompareView::turn(void (PictureTurn::*how)())
{
    PictureTurn turn = m_session.turn(currentSide());
    (turn.*how)();
    m_session.setTurn(currentSide(), turn);
}

void PictureCompareView::toggleBlend()
{
    change([](PictureSettings& settings) { settings.blendPercent = settings.blendPercent >= 50 ? 0 : 100; });
}

void PictureCompareView::buildModeCommands()
{
    const auto addMode = [this](const QString& id, PictureMode mode) {
        add(id, [this, mode](bool) { change([mode](PictureSettings& settings) { settings.mode = mode; }); },
            [this, mode] { return CommandState{.checked = m_session.settings().mode == mode}; });
    };
    addMode(ids::toleranceMode, PictureMode::Tolerance);
    addMode(ids::rangeMode, PictureMode::Range);
    addMode(ids::blendMode, PictureMode::Blend);
    addSetting(ids::ignoreUnimportant, &PictureSettings::ignoreUnimportant);
    addSetting(ids::autoScale, &PictureSettings::autoScale);
    addSetting(ids::compareMetadata, &PictureSettings::compareMetadata);
    const auto addTurn = [this](const QString& id, void (PictureTurn::*how)()) {
        add(id, [this, how](bool) { turn(how); }, [this] {
            return CommandState{.enabled = m_session.hasPicture(currentSide()) && !m_session.isLoading()};
        });
    };
    addTurn(ids::rotateRight, &PictureTurn::rotateRight);
    addTurn(ids::rotateLeft, &PictureTurn::rotateLeft);
    addTurn(ids::flipHorizontally, &PictureTurn::flipHorizontally);
    addTurn(ids::flipVertically, &PictureTurn::flipVertically);
    add(ids::resetOffset, [this](bool) { m_session.setOffset({}); },
        [this] { return CommandState{.enabled = !m_session.offset().isNull()}; });
    add(ids::blendToggle, [this](bool) { toggleBlend(); },
        [this] { return CommandState{.enabled = m_session.settings().mode == PictureMode::Blend}; });
}

void PictureCompareView::buildDisplayCommands()
{
    addOption(ids::visibleWhitespace, &PictureViewOptions::visibleWhitespace);
    addOption(ids::fileInfo, &PictureViewOptions::showFileInfo);
    add(ids::displayFont, [this](bool) { chooseFont(); });
    const auto addFontSize = [this](const QString& id, int change) {
        add(id, [this, change](bool) {
            PictureViewOptions options = m_options;
            options.fontSize = change == 0 ? 0 : std::clamp(options.font().pointSize() + change, 5, 48);
            setOptions(options);
        });
    };
    addFontSize(ids::increaseFont, 1);
    addFontSize(ids::decreaseFont, -1);
    addFontSize(ids::resetFont, 0);
    const auto hasPictures = [this] { return CommandState{.enabled = !m_session.canvas().isEmpty()}; };
    add(ids::fullScreen, [this](bool) { showFullScreen(); }, hasPictures);
    add(ids::zoomIn, [this](bool) { m_viewport.zoomIn(); }, hasPictures);
    add(ids::zoomOut, [this](bool) { m_viewport.zoomOut(); }, hasPictures);
    add(ids::actualSize, [this](bool) { m_viewport.setZoom(1); }, hasPictures);
    add(ids::fitToWindow, [this](bool) { m_viewport.fit(); },
        [this] { return CommandState{.checked = m_viewport.isFitting()}; });
    // The button itself opens what its menu starts with.
    add(ids::format, [this](bool) {
        if (auto* window = qobject_cast<MainWindow*>(this->window())) {
            window->runCommand(command_ids::fileFormats, false);
        }
    });
}

void PictureCompareView::chooseFont()
{
    if (const std::optional<QFont> font =
            chrono_compare::chooseFont(this, m_options.font(), tr("Display Font"), false)) {
        PictureViewOptions options = m_options;
        options.fontFamily = font->family();
        options.fontSize = std::clamp(font->pointSize(), 5, 48);
        setOptions(options);
    }
}

void PictureCompareView::showInfo()
{
    auto* dialog = new PictureInfoDialog(m_session, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}

// The rows of the metadata, or the picture of the picked pane.
void PictureCompareView::copySelection()
{
    if (m_metadata->hasFocus()) {
        QApplication::clipboard()->setText(m_metadata->selectedText());
        return;
    }
    const PictureLevels& levels = m_currentPane->kind() == PicturePane::Kind::Difference ? m_session.differenceLevels()
                                                                                         : m_session.levels(currentSide());
    if (!levels.isEmpty()) {
        QApplication::clipboard()->setImage(levels.images.front());
    }
}

void PictureCompareView::fillCommandMenu(const QString& id, QMenu& menu)
{
    if (id == ids::format) {
        fillFormats(menu);
    } else if (id == ids::compareUsing) {
        for (const SessionType type : {SessionType::TextCompare, SessionType::TableCompare, SessionType::HexCompare,
                                       SessionType::MediaCompare, SessionType::PictureCompare}) {
            QAction* action = menu.addAction(artIcon(sessionTypeIconName(type)), sessionTypeCaption(type));
            action->setEnabled(SessionViewRegistry::instance().isAvailable(type));
            connect(action, &QAction::triggered, this, [this, type] { compareUsing(type); });
        }
    } else if (id == ids::openWith) {
        const QString path = m_session.file(currentSide()).path;
        connect(menu.addAction(tr("&Associated Application")), &QAction::triggered, this,
                [this, path] { openWithApplication(path, this); });
        menu.addSeparator();
        QAction* text = menu.addAction(artIcon(QStringLiteral("session-text-edit")), tr("&Text Edit"));
        text->setEnabled(SessionViewRegistry::instance().isAvailable(SessionType::TextEdit));
        connect(text, &QAction::triggered, this, [this, path] {
            SessionRecord record;
            record.type = SessionType::TextEdit;
            record.paths = {path};
            services().openSession(record, SessionOrigin::New, this);
        });
    } else {
        SessionView::fillCommandMenu(id, menu);
    }
}

void PictureCompareView::fillFormats(QMenu& menu)
{
    connect(menu.addAction(tr("&Edit...")), &QAction::triggered, this, [this] { runCommand(ids::format, false); });
    menu.addSeparator();
    const PictureSettings& settings = m_session.settings();
    const FileFormatList formats = FileFormatLibrary::instance().formats();
    const std::optional<FileFormat> detected =
        FileFormatFinder(formats).find(m_session.file(PictureSide::Left).path, FileFormatKind::Picture);
    const auto addFormat = [&](const QString& text, const QString& id) {
        QAction* action = menu.addAction(text);
        action->setCheckable(true);
        action->setChecked(settings.sameFormat && settings.leftFormat == id);
        connect(action, &QAction::triggered, this, [this, id] { applyFormat(std::nullopt, id); });
    };
    addFormat(detected ? tr("Detected (%1)").arg(detected->name) : tr("Detected"), {});
    for (const FileFormat& format : formats) {
        if (format.kind == FileFormatKind::Picture && format.enabled) {
            addFormat(format.name, format.id);
        }
    }
}

void PictureCompareView::showPaneMenu(const QPoint& position)
{
    QMenu menu(this);
    const auto addItem = [&](const QString& id, const QString& text, const QString& icon) {
        const CommandState state = commandState(id).value_or(CommandState{.enabled = false});
        QAction* action = menu.addAction(artIcon(icon), text);
        action->setEnabled(state.enabled);
        connect(action, &QAction::triggered, this, [this, id] { runCommand(id, false); });
    };
    addItem(ids::copy, tr("&Copy"), QStringLiteral("hex-copy"));
    menu.addSeparator();
    addItem(ids::rotateRight, tr("Rotate &Clockwise"), QStringLiteral("picture-rotate-right"));
    addItem(ids::rotateLeft, tr("Rotate C&ounterclockwise"), QStringLiteral("picture-rotate-left"));
    addItem(ids::flipHorizontally, tr("Flip &Horizontally"), QStringLiteral("picture-flip-horizontal"));
    addItem(ids::flipVertically, tr("Flip &Vertically"), QStringLiteral("picture-flip-vertical"));
    addItem(ids::resetOffset, tr("Reset &Difference Offset"), {});
    menu.addSeparator();
    addItem(ids::zoomIn, tr("Zoom &In"), QStringLiteral("picture-zoom-in"));
    addItem(ids::zoomOut, tr("Zoom &Out"), QStringLiteral("picture-zoom-out"));
    addItem(ids::actualSize, tr("&Actual Size"), QStringLiteral("picture-zoom-actual"));
    addItem(ids::fitToWindow, tr("&Fit to Window"), QStringLiteral("picture-zoom-fit"));
    menu.addSeparator();
    addItem(ids::fullScreen, tr("Fu&ll Screen"), QStringLiteral("picture-full-screen"));
    menu.exec(position);
}

} // namespace chrono_compare
