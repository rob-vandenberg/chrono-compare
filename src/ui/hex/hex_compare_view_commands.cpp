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
#include "frame/command_ids.h"
#include "frame/difference_files.h"
#include "frame/frame_services.h"
#include "frame/main_window.h"
#include "frame/session_view_registry.h"
#include "hex/hex_command_ids.h"
#include "hex/hex_compare_view.h"
#include "hex/hex_find_panel.h"
#include "hex/hex_formats.h"
#include "hex/hex_go_to_dialog.h"
#include "hex/hex_info_dialog.h"
#include "hex/hex_layout_dialog.h"
#include "hex/hex_side_panel.h"
#include "hex/hex_values.h"
#include "remote/profile_browser.h"
#include "settings/exact_font.h"
#include "places/open_externally.h"

#include <QMenu>

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_compare_view_commands.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Opens files in archives with their application
// v0.1.23: Every size follows the scale
// v0.0.15: The files with differences one after the other
// v0.0.14: Compare Parent Folders needs both files
// v0.0.11: Initial release

namespace chrono_compare {

namespace ids = hex_command_ids;

void HexCompareView::add(const QString& id, Run run, std::function<CommandState()> state)
{
    m_commands.insert(id, {std::move(run), std::move(state)});
}

std::optional<CommandState> HexCompareView::commandState(const QString& id) const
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
    if (id == ids::copyRightOpenNext
        || id == ids::copyLeftOpenNext) {
        return CommandState{.enabled = false, .visible = parentView() != nullptr};
    }
    return SessionView::commandState(id);
}

bool HexCompareView::runCommand(const QString& id, bool checked)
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

void HexCompareView::buildCommands()
{
    buildSessionCommands();
    buildFileCommands();
    buildEditCommands();
    buildSearchCommands();
    buildViewCommands();
}

void HexCompareView::buildSessionCommands()
{
    const auto hasFiles = [this] {
        const auto isFile = [this](HexSide side) { return !m_session.file(side).path.isEmpty(); };
        return isFile(HexSide::Left) || isFile(HexSide::Right);
    };
    add(ids::swapSides, [this](bool) { m_session.swapSides(); },
        [this] { return CommandState{.enabled = !m_session.isLoading() && !m_session.isSaving()}; });
    add(ids::reload, [this](bool) { reload(); },
        [this, hasFiles] { return CommandState{.enabled = hasFiles() && !m_session.isSaving()}; });
    add(ids::recompare, [this](bool) { m_session.recompare(); },
        [this] { return CommandState{.enabled = m_session.hasBothSides() && !m_session.isLoading()}; });
    add(ids::info, [this](bool) { showInfo(); });
    add(ids::compareUsing, [](bool) {}, [hasFiles] { return CommandState{.enabled = hasFiles()}; });
    add(ids::compareParents, [this](bool) { compareParents(); }, [this] {
        return CommandState{.enabled = !m_session.file(HexSide::Left).path.isEmpty()
                                && !m_session.file(HexSide::Right).path.isEmpty()
                                && SessionViewRegistry::instance().isAvailable(SessionType::FolderCompare)};
    });
}

void HexCompareView::buildFileCommands()
{
    add(ids::openFile, [this](bool) { browse(m_cursor.side()); });
    add(ids::openOnFileSystem, [this](bool) { browse(m_cursor.side()); });
    add(ids::openUsingProfile, [this](bool) {
        ProfileBrowser::ask(ProfileBrowser::Mode::OpenFile, m_session.file(m_cursor.side()).path, this,
                            [this, side = m_cursor.side()](const QString& path) { openPath(side, path); });
    });
    add(ids::openClipboard, [this](bool) { openClipboard(m_cursor.side()); });
    add(ids::openWith, [](bool) {},
        [this] { return CommandState{.enabled = !m_session.file(m_cursor.side()).path.isEmpty()}; });
    add(ids::saveFile, [this](bool) { save(m_cursor.side(), false); }, [this] {
        return CommandState{.enabled = m_session.isModified(m_cursor.side()) && !m_session.isSaving()};
    });
    const auto canSaveAs = [this] {
        return CommandState{.enabled = m_session.fileState(m_cursor.side()) != HexSession::FileState::Loading
                                && m_session.fileState(m_cursor.side()) != HexSession::FileState::Failed
                                && !m_session.isSaving()};
    };
    add(ids::saveFileAs, [this](bool) { save(m_cursor.side(), true); }, canSaveAs);
    add(ids::saveOnFileSystemAs, [this](bool) { save(m_cursor.side(), true); }, canSaveAs);
    add(ids::saveUsingProfileAs, [this](bool) {
        ProfileBrowser::ask(ProfileBrowser::Mode::SaveFile, m_session.file(m_cursor.side()).path, this,
                            [this, side = m_cursor.side()](const QString& path) { saveUsingProfile(side, path); });
    }, canSaveAs);
}

void HexCompareView::buildEditCommands()
{
    add(ids::undo, [this](bool) { m_session.undo(); },
        [this] { return CommandState{.enabled = m_session.canUndo() && m_session.isCompared()}; });
    add(ids::redo, [this](bool) { m_session.redo(); },
        [this] { return CommandState{.enabled = m_session.canRedo() && m_session.isCompared()}; });
    const auto canCopyFrom = [this](HexSide from) {
        return m_session.hasBothSides() && m_session.canEdit(otherSide(from));
    };
    add(ids::copyToRight, [this](bool) { m_editor.copyToOtherSide(HexSide::Left); },
        [canCopyFrom] { return CommandState{.enabled = canCopyFrom(HexSide::Left)}; });
    add(ids::copyToLeft, [this](bool) { m_editor.copyToOtherSide(HexSide::Right); },
        [canCopyFrom] { return CommandState{.enabled = canCopyFrom(HexSide::Right)}; });
    add(ids::copyToOtherSide, [this](bool) { m_editor.copyToOtherSide(m_cursor.side()); }, [this, canCopyFrom] {
        const bool toRight = m_cursor.side() == HexSide::Left;
        return CommandState{.enabled = canCopyFrom(m_cursor.side()),
                            .caption = toRight ? tr("Copy to Ri&ght") : tr("Copy to &Left"),
                            .iconName = toRight ? QStringLiteral("hex-copy-right") : QStringLiteral("hex-copy-left")};
    });
    add(ids::cut, [this](bool) { m_editor.cut(); },
        [this] { return CommandState{.enabled = m_editor.canCopy() && m_editor.canEdit()}; });
    add(ids::copy, [this](bool) { m_editor.copy(); }, [this] { return CommandState{.enabled = m_editor.canCopy()}; });
    add(ids::paste, [this](bool) { m_editor.paste(); }, [this] { return CommandState{.enabled = m_editor.canEdit()}; });
    add(ids::remove, [this](bool) { m_editor.removeForward(); },
        [this] { return CommandState{.enabled = m_editor.canCopy() && m_editor.canEdit()}; });
    add(ids::selectAll, [this](bool) { m_cursor.selectAll(); });
}

void HexCompareView::buildSearchCommands()
{
    const auto hasDifferences = [this] {
        return CommandState{.enabled = m_session.isCompared() && m_session.hasBothSides()
                                && m_session.alignment().hasDifferences()};
    };
    add(ids::nextDifference, [this](bool) { goToDifference(true); }, hasDifferences);
    add(ids::previousDifference, [this](bool) { goToDifference(false); }, hasDifferences);
    add(ids::find, [this](bool) { m_findPanel->open(false); });
    add(ids::replace, [this](bool) { m_findPanel->open(true); }, [this] {
        return CommandState{.enabled = m_session.canEdit(HexSide::Left) || m_session.canEdit(HexSide::Right)};
    });
    const auto findAgain = [this](bool forward) {
        if (m_finder.hasRequest()) {
            m_finder.find(forward);
        } else {
            m_findPanel->open(false);
        }
    };
    add(ids::findNext, [findAgain](bool) { findAgain(true); });
    add(ids::findPrevious, [findAgain](bool) { findAgain(false); });
    add(ids::goTo, [this](bool) { goTo(); });
}

void HexCompareView::buildViewCommands()
{
    const auto addFilter = [this](const QString& id, HexFilter filter) {
        add(id, [this, filter](bool) { m_session.setFilter(filter); },
            [this, filter] { return CommandState{.checked = m_session.filter() == filter}; });
    };
    addFilter(ids::showAll, HexFilter::All);
    addFilter(ids::showDifferences, HexFilter::Differences);
    addFilter(ids::showSame, HexFilter::Same);
    const auto setCorner = [this](bool) {
        HexViewOptions options = m_options;
        options.corner = 0;
        setOptions(options);
    };
    add(ids::byteAddress, setCorner, [this] {
        return CommandState{.caption = tr("Byte Address = %1").arg(hexAddress(m_cursor.offset()))};
    });
    add(ids::littleEndian, [](bool) {});
    add(ids::bigEndian, [](bool) {});
    const auto addOption = [this](const QString& id, bool HexViewOptions::*option) {
        add(id,
            [this, option](bool) {
                HexViewOptions options = m_options;
                options.*option = !(options.*option);
                setOptions(options);
            },
            [this, option] { return CommandState{.checked = m_options.*option}; });
    };
    addOption(ids::byteAddresses, &HexViewOptions::showAddresses);
    addOption(ids::thumbnail, &HexViewOptions::showThumbnail);
    addOption(ids::fileInfo, &HexViewOptions::showFileInfo);
    const auto addLayout = [this](const QString& id, bool sideBySide) {
        add(id,
            [this, sideBySide](bool) {
                HexViewOptions options = m_options;
                options.sideBySide = sideBySide;
                setOptions(options);
            },
            [this, sideBySide] { return CommandState{.checked = m_options.sideBySide == sideBySide}; });
    };
    addLayout(ids::sideBySide, true);
    addLayout(ids::overUnder, false);
    add(ids::layout, [this](bool) {
        HexLayoutDialog dialog(m_options, this);
        if (dialog.exec() == QDialog::Accepted) {
            HexViewOptions options = m_options;
            dialog.store(options);
            setOptions(options);
        }
    });
    add(ids::displayFont, [this](bool) { chooseFont(); });
    const auto addFontSize = [this](const QString& id, int change) {
        add(id, [this, change](bool) {
            HexViewOptions options = m_options;
            options.fontSize = change == 0 ? HexViewOptions().fontSize : std::clamp(options.fontSize + change, 5, 48);
            setOptions(options);
        });
    };
    addFontSize(ids::increaseFont, 1);
    addFontSize(ids::decreaseFont, -1);
    addFontSize(ids::resetFont, 0);
    // The button itself opens what its menu starts with.
    add(ids::format, [this](bool) {
        if (auto* window = qobject_cast<MainWindow*>(this->window())) {
            window->runCommand(command_ids::fileFormats, false);
        }
    });
}

void HexCompareView::chooseFont()
{
    const std::optional<QFont> font =
        chrono_compare::chooseFont(this, m_options.font(), tr("Display Font"), true);
    if (font) {
        HexViewOptions options = m_options;
        options.fontFamily = font->family();
        options.fontSize = std::clamp(font->pointSize(), 5, 48);
        setOptions(options);
    }
}

void HexCompareView::goTo()
{
    HexGoToDialog dialog(m_cursor.offset(), this);
    if (dialog.exec() == QDialog::Accepted) {
        m_cursor.setOffset(m_cursor.side(), dialog.offset());
        panel(m_cursor.side()).pane()->setFocus();
    }
}

void HexCompareView::showInfo()
{
    auto* dialog = new HexInfoDialog(m_session, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->open();
}

void HexCompareView::fillCommandMenu(const QString& id, QMenu& menu)
{
    if (id == ids::littleEndian || id == ids::bigEndian) {
        fillValues(menu, id == ids::littleEndian);
    } else if (id == ids::format) {
        fillFormats(menu);
    } else if (id == ids::compareUsing) {
        for (const SessionType type : {SessionType::TextCompare, SessionType::TableCompare, SessionType::HexCompare,
                                       SessionType::MediaCompare, SessionType::PictureCompare}) {
            QAction* action = menu.addAction(artIcon(sessionTypeIconName(type)), sessionTypeCaption(type));
            action->setEnabled(SessionViewRegistry::instance().isAvailable(type));
            connect(action, &QAction::triggered, this, [this, type] { compareUsing(type); });
        }
    } else if (id == ids::openWith) {
        const QString path = m_session.file(m_cursor.side()).path;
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

void HexCompareView::fillValues(QMenu& menu, bool littleEndian)
{
    const HexContent& content = m_session.content(m_cursor.side());
    const qint64 offset = m_cursor.offset();
    QByteArray bytes(std::clamp<qint64>(content.size() - offset, 0, longestHexValue), Qt::Uninitialized);
    if (!content.tryRead(offset, bytes.data(), bytes.size())) {
        bytes.clear();
    }
    const QString captions[] = {tr("1 Byte = %1"), tr("2 Bytes = %1"), tr("4 Bytes = %1"), tr("Floating Single = %1"),
                                tr("Floating Double = %1")};
    for (int value = 0; value < 5; ++value) {
        const int corner = 1 + value + (littleEndian ? 0 : 5);
        QAction* action = menu.addAction(captions[value].arg(hexValueText(HexValue(value), bytes, littleEndian)));
        action->setCheckable(true);
        action->setChecked(m_options.corner == corner);
        connect(action, &QAction::triggered, this, [this, corner] {
            HexViewOptions options = m_options;
            options.corner = corner;
            setOptions(options);
        });
    }
}

void HexCompareView::fillFormats(QMenu& menu)
{
    connect(menu.addAction(tr("&Edit...")), &QAction::triggered, this, [this] { runCommand(ids::format, false); });
    menu.addSeparator();
    const HexSettings& settings = m_session.settings();
    const std::optional<FileFormat> detected =
        FileFormatFinder(hexFileFormats()).find(m_session.file(HexSide::Left).path, FileFormatKind::Hex);
    const auto addFormat = [&](const QString& text, const QString& id) {
        QAction* action = menu.addAction(text);
        action->setCheckable(true);
        action->setChecked(settings.sameFormat && settings.leftFormat == id);
        connect(action, &QAction::triggered, this, [this, id] { applyFormat(std::nullopt, id); });
    };
    addFormat(detected ? tr("Detected (%1)").arg(detected->name) : tr("Detected"), {});
    for (const FileFormat& format : hexFileFormats()) {
        if (format.kind == FileFormatKind::Hex && format.enabled) {
            addFormat(format.name, format.id);
        }
    }
}

void HexCompareView::showEditMenu(const QPoint& position)
{
    QMenu menu(this);
    const auto addItem = [&](const QString& id, const QString& text, const QString& icon) {
        const CommandState state = commandState(id).value_or(CommandState{.enabled = false});
        QAction* action = menu.addAction(artIcon(icon), state.caption.isEmpty() ? text : state.caption);
        action->setEnabled(state.enabled);
        connect(action, &QAction::triggered, this, [this, id] { runCommand(id, false); });
    };
    addItem(ids::copyToOtherSide, {}, m_cursor.side() == HexSide::Left ? QStringLiteral("hex-copy-right")
                                                                      : QStringLiteral("hex-copy-left"));
    menu.addSeparator();
    addItem(ids::cut, tr("Cu&t"), QStringLiteral("hex-cut"));
    addItem(ids::copy, tr("&Copy"), QStringLiteral("hex-copy"));
    addItem(ids::paste, tr("&Paste"), QStringLiteral("hex-paste"));
    addItem(ids::remove, tr("&Delete"), QStringLiteral("hex-delete"));
    menu.addSeparator();
    addItem(ids::selectAll, tr("Select &All"), {});
    menu.exec(position);
}

} // namespace chrono_compare
