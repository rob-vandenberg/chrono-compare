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
#include "frame/frame_services.h"
#include "frame/session_view_registry.h"
#include "remote/profile_browser.h"
#include "settings/exact_font.h"
#include "tablecompare/table_command_ids.h"
#include "tablecompare/table_compare_view.h"
#include "tablecompare/table_dialogs.h"
#include "tablecompare/table_find_panel.h"
#include "tablecompare/table_side_panel.h"
#include "textcompare/format_choice.h"
#include "textcompare/message_strip.h"
#include "places/open_externally.h"

#include <QApplication>
#include <QMenu>

// --- Version ------------------------------------------------------------
// table_compare_view_commands.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Find waits while find, replace or sort works
// v0.2.32: Remote services
// v0.2.31: Opens files in archives with their application
// v0.2.27: Initial release

namespace chrono_compare {

namespace ids = table_command_ids;
namespace text = text_command_ids;

void TableCompareView::add(const QString& id, Run run, std::function<CommandState()> state)
{
    m_commands.insert(id, {std::move(run), std::move(state)});
}

std::optional<CommandState> TableCompareView::commandState(const QString& id) const
{
    const auto found = m_commands.constFind(id);
    if (found != m_commands.constEnd()) {
        return found->state ? found->state() : CommandState{};
    }
    return SessionView::commandState(id);
}

bool TableCompareView::runCommand(const QString& id, bool checked)
{
    const auto found = m_commands.constFind(id);
    if (found == m_commands.constEnd()) {
        return SessionView::runCommand(id, checked);
    }
    // What is being typed belongs to the cell it was typed in.
    if (id != ids::modify) {
        for (const TableSide side : {TableSide::Left, TableSide::Right}) {
            grid(side).commitEdit();
        }
    }
    const Run run = found->run;
    run(checked);
    return true;
}

void TableCompareView::buildCommands()
{
    buildSessionCommands();
    buildFileCommands();
    buildEditCommands();
    buildSearchCommands();
    buildViewCommands();
}

void TableCompareView::buildSessionCommands()
{
    const auto paths = [this] { return sessionRecord().paths; };
    const auto hasFiles = [paths] { return !paths().join(QString()).isEmpty(); };
    add(text::swapSides,
        [this](bool) {
            cancelAlign();
            m_session.swapSides();
        },
        [this] { return CommandState{.enabled = !m_session.isLoading() && !m_session.isSaving()}; });
    add(text::reload, [this](bool) { reload(); },
        [this, hasFiles] { return CommandState{.enabled = hasFiles() && !m_session.isSaving()}; });
    add(text::recompare, [this](bool) { m_session.recompare(); },
        [this] { return CommandState{.enabled = m_session.hasBothSides() && !m_session.isLoading()}; });
    add(text::info,
        [this](bool) {
            auto* dialog = new TableInfoDialog(m_display, this);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            dialog->open();
        },
        [this] { return CommandState{.enabled = m_session.isCompared()}; });
    add(text::compareUsing, [](bool) {}, [hasFiles] { return CommandState{.enabled = hasFiles()}; });
    add(text::compareParents,
        [this, paths](bool) {
            QStringList folders;
            for (const QString& path : paths()) {
                // Written out: the file system is not asked.
                const qsizetype slash = path.lastIndexOf(QLatin1Char('/'));
                folders.append(path.first(slash <= 0 ? slash + 1 : slash));
            }
            openOther(SessionType::FolderCompare, folders);
        },
        [paths] {
            return CommandState{.enabled = !paths().value(0).isEmpty() && !paths().value(1).isEmpty()
                                    && SessionViewRegistry::instance().isAvailable(SessionType::FolderCompare)};
        });
}

void TableCompareView::buildFileCommands()
{
    const auto canOpen = [this] { return CommandState{.enabled = !m_session.side(m_cursor.side()).isSaving}; };
    add(text::openFile, [this](bool) { browse(m_cursor.side()); }, canOpen);
    add(ids::openOnFileSystem, [this](bool) { browse(m_cursor.side()); }, canOpen);
    add(ids::openUsingProfile, [this](bool) {
        ProfileBrowser::ask(ProfileBrowser::Mode::OpenFile, m_session.side(m_cursor.side()).path, this,
                            [this, side = m_cursor.side()](const QString& path) { openPath(side, path); });
    }, canOpen);
    add(text::openClipboard, [this](bool) { openClipboard(m_cursor.side()); }, canOpen);
    add(text::openWith, [](bool) {},
        [this] { return CommandState{.enabled = !m_session.side(m_cursor.side()).path.isEmpty()}; });
    add(text::saveFile, [this](bool) { save(m_cursor.side(), false, {}); }, [this] {
        return CommandState{.enabled = m_session.isModified(m_cursor.side())
                                && !m_session.side(m_cursor.side()).isSaving};
    });
    const auto canSaveAs = [this] {
        const TableSession::Side& own = m_session.side(m_cursor.side());
        return CommandState{.enabled = own.state == TableSession::FileState::Loaded && own.content.canBeSaved
                                && !own.isSaving};
    };
    add(text::saveFileAs, [this](bool) { save(m_cursor.side(), true, {}); }, canSaveAs);
    add(ids::saveOnFileSystemAs, [this](bool) { save(m_cursor.side(), true, {}); }, canSaveAs);
    add(ids::saveUsingProfileAs, [this](bool) {
        ProfileBrowser::ask(ProfileBrowser::Mode::SaveFile, m_session.side(m_cursor.side()).path, this,
                            [this, side = m_cursor.side()](const QString& path) { saveUsingProfile(side, path); });
    }, canSaveAs);
}

void TableCompareView::buildEditCommands()
{
    add(text::undo, [this](bool) { m_session.undo(); }, [this] { return CommandState{.enabled = m_session.canUndo()}; });
    add(text::redo, [this](bool) { m_session.redo(); }, [this] { return CommandState{.enabled = m_session.canRedo()}; });
    add(text::alignWith, [this](bool) { startAlign(); }, [this] {
        return CommandState{.enabled = m_session.isCurrent() && m_session.hasBothSides() && m_cursor.isValid()
                                && m_cursor.fileRow() >= 0,
                            .checked = m_alignFrom.has_value()};
    });
    const auto copyRows = [this](TableSide from) {
        m_editor.copyRows(from);
        afterCopy();
    };
    const auto copyCells = [this](TableSide from) {
        m_editor.copyCells(from);
        afterCopy();
    };
    const auto canCopy = [this](TableSide from) {
        return [this, from] { return CommandState{.enabled = m_editor.canCopyFrom(from)}; };
    };
    add(text::copyToRight, [copyRows](bool) { copyRows(TableSide::Left); }, canCopy(TableSide::Left));
    add(text::copyToLeft, [copyRows](bool) { copyRows(TableSide::Right); }, canCopy(TableSide::Right));
    add(text::copyToSide, [this, copyRows](bool) { copyRows(m_cursor.side()); }, [this] {
        const bool toRight = m_cursor.side() == TableSide::Left;
        return CommandState{.enabled = m_editor.canCopyFrom(m_cursor.side()),
                            .caption = toRight ? tr("Copy to &Right") : tr("Copy to &Left"),
                            .iconName = toRight ? QStringLiteral("command-copy-right")
                                                : QStringLiteral("command-copy-left")};
    });
    add(ids::copyCellToRight, [copyCells](bool) { copyCells(TableSide::Left); }, canCopy(TableSide::Left));
    add(ids::copyCellToLeft, [copyCells](bool) { copyCells(TableSide::Right); }, canCopy(TableSide::Right));
    add(ids::copyCellToSide, [this, copyCells](bool) { copyCells(m_cursor.side()); }, [this] {
        const bool toRight = m_cursor.side() == TableSide::Left;
        return CommandState{.enabled = m_editor.canCopyFrom(m_cursor.side()),
                            .caption = toRight ? tr("Copy Cell to R&ight") : tr("Copy Cell to L&eft"),
                            .iconName = toRight ? QStringLiteral("command-copy-line-right")
                                                : QStringLiteral("command-copy-line-left")};
    });
    const auto canModify = [this] { return CommandState{.enabled = m_editor.canModify()}; };
    const auto canEdit = [this] { return CommandState{.enabled = m_editor.canEdit()}; };
    const auto canChangeColumns = [this] { return CommandState{.enabled = m_editor.canChangeColumns()}; };
    add(text::cut, [this](bool) { m_editor.cut(); },
        [this] { return CommandState{.enabled = m_editor.canEdit() && m_cursor.isValid()}; });
    add(text::copy, [this](bool) { m_editor.copy(); }, [this] { return CommandState{.enabled = m_cursor.isValid()}; });
    add(text::paste, [this](bool) { m_editor.paste(); }, canModify);
    add(text::deleteSelection, [this](bool) { m_editor.clearCells(); },
        [this] { return CommandState{.enabled = m_editor.canEdit() && m_cursor.isValid()}; });
    add(ids::deleteRow, [this](bool) { m_editor.deleteRows(); },
        [this] { return CommandState{.enabled = m_editor.canEdit() && m_cursor.isValid()}; });
    add(ids::deleteColumn, [this](bool) { m_editor.deleteColumns(); }, canChangeColumns);
    add(ids::insertRowBefore, [this](bool) { m_editor.insertRow(false); }, canEdit);
    add(ids::insertRowAfter, [this](bool) { m_editor.insertRow(true); }, canEdit);
    add(ids::insertColumnBefore, [this](bool) { m_editor.insertColumn(false); }, canChangeColumns);
    add(ids::insertColumnAfter, [this](bool) { m_editor.insertColumn(true); }, canChangeColumns);
    add(ids::modify, [this](bool) { grid(m_cursor.side()).toggleEdit(); }, canModify);
    add(ids::sort,
        [this](bool) {
            auto* dialog = new TableSortDialog(m_display, m_cursor, this);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            connect(dialog, &QDialog::accepted, this, [this, dialog] { m_editor.sort(dialog->order()); });
            dialog->open();
        },
        [this] { return CommandState{.enabled = m_editor.canEdit() && m_cursor.isValid()}; });
    add(text::selectAll,
        [this](bool) {
            focusGrid();
            m_cursor.selectAll();
        },
        [this] { return CommandState{.enabled = m_cursor.isValid()}; });
}

void TableCompareView::buildSearchCommands()
{
    const auto hasComparison = [this] {
        return CommandState{.enabled = m_session.isCompared() && m_session.hasBothSides()};
    };
    add(ids::nextCell, [this](bool) { goToCell(true); }, hasComparison);
    add(ids::previousCell, [this](bool) { goToCell(false); }, hasComparison);
    add(ids::nextRow, [this](bool) { goToRow(true); }, hasComparison);
    add(ids::previousRow, [this](bool) { goToRow(false); }, hasComparison);
    const auto hasSheets = [this] {
        return CommandState{.enabled = m_session.isCompared() && m_session.hasBothSides()
                                && m_display.sheetCount() > 1};
    };
    add(ids::nextSheet, [this](bool) { goToSheet(true); }, hasSheets);
    add(ids::previousSheet, [this](bool) { goToSheet(false); }, hasSheets);
    const auto inFolder = [this] {
        return CommandState{.enabled = differenceFiles() != nullptr, .visible = parentView() != nullptr};
    };
    add(text::nextFiles, [this](bool) { goToFiles(true); }, inFolder);
    add(text::previousFiles, [this](bool) { goToFiles(false); }, inFolder);
    const auto canCopyFile = [this](TableSide from) {
        return [this, from] {
            return CommandState{.enabled = differenceFiles() != nullptr && m_session.hasBothSides()
                                    && m_session.canEdit(otherSide(from)),
                                .visible = parentView() != nullptr};
        };
    };
    add(text::copyRightAndNext, [this](bool) { copyFileAndNext(TableSide::Left); }, canCopyFile(TableSide::Left));
    add(text::copyLeftAndNext, [this](bool) { copyFileAndNext(TableSide::Right); }, canCopyFile(TableSide::Right));
    const auto isEdited = [this] { return CommandState{.enabled = m_session.isModified(m_cursor.side())}; };
    add(text::nextEdit, [this](bool) { goToEdit(true); }, isEdited);
    add(text::previousEdit, [this](bool) { goToEdit(false); }, isEdited);
    const auto suggested = [this] {
        return TextEditingOptions::load(services().settings()).findCurrentWord ? m_cursor.text() : QString();
    };
    const auto canFind = [this] { return CommandState{.enabled = !m_session.isWorking()}; };
    add(text::find, [this, suggested](bool) { m_findPanel->open(false, suggested()); }, canFind);
    add(text::replace, [this, suggested](bool) { m_findPanel->open(true, suggested()); }, [this] {
        return CommandState{.enabled = m_session.canEdit(TableSide::Left) || m_session.canEdit(TableSide::Right)};
    });
    const auto findAgain = [this, suggested](bool forward) {
        if (m_finder.canFind()) {
            m_finder.find(forward);
        } else {
            m_findPanel->open(false, suggested());
        }
    };
    add(text::findNext, [findAgain](bool) { findAgain(true); }, canFind);
    add(text::findPrevious, [findAgain](bool) { findAgain(false); }, canFind);
    add(text::goTo,
        [this](bool) {
            auto* dialog = new TableGoToDialog(m_display, m_cursor, this);
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            connect(dialog, &QDialog::accepted, this, &TableCompareView::focusGrid);
            dialog->open();
        },
        [this] { return CommandState{.enabled = m_cursor.isValid()}; });
}

void TableCompareView::buildViewCommands()
{
    const auto addFilter = [this](const QString& id, TableDisplay::Show show) {
        add(id,
            [this, show](bool) {
                m_options.filter.show = show;
                storeOptions();
            },
            [this, show] { return CommandState{.checked = m_options.filter.show == show}; });
    };
    addFilter(text::showAll, TableDisplay::Show::All);
    addFilter(text::showDifferences, TableDisplay::Show::Differences);
    addFilter(text::showSame, TableDisplay::Show::Same);
    addFilter(text::showNone, TableDisplay::Show::None);
    const auto addSwitch = [this](const QString& id, bool* value, bool changesLook = false) {
        add(id,
            [this, value, changesLook](bool) {
                *value = !*value;
                storeOptions();
                if (changesLook) {
                    applyLook();
                }
            },
            [value] { return CommandState{.checked = *value}; });
    };
    addSwitch(text::ignoreUnimportant, &m_options.filter.ignoreUnimportant);
    addSwitch(ids::hideSameColumns, &m_options.filter.hideSameColumns);
    addSwitch(text::visibleWhitespace, &m_options.visibleWhitespace, true);
    addSwitch(ids::rowNumbers, &m_options.rowNumbers);
    addSwitch(text::thumbnail, &m_options.thumbnail);
    addSwitch(text::textDetails, &m_options.details);
    addSwitch(text::fileInfo, &m_options.fileInfo);
    add(ids::resizeColumns, [this](bool) { m_widths.fit(m_look, true); },
        [this] { return CommandState{.enabled = m_display.columnCount() > 0}; });
    const auto addLayout = [this](const QString& id, bool overUnder) {
        add(id,
            [this, overUnder](bool) {
                m_options.overUnder = overUnder;
                storeOptions();
            },
            [this, overUnder] { return CommandState{.checked = m_options.overUnder == overUnder}; });
    };
    addLayout(text::sideBySide, false);
    addLayout(text::overUnder, true);
    add(text::displayFont, [this](bool) {
        if (const std::optional<QFont> font = chooseFont(this, loadEditorFont(services().settings()), tr("Display Font"))) {
            m_zoom = 0;
            saveEditorFont(services().settings(), *font);
            TextViewOptionsNotifier::instance().notify();
        }
    });
    const auto addZoom = [this](const QString& id, int step) {
        add(id, [this, step](bool) {
            m_zoom = step == 0 ? 0 : std::clamp(m_zoom + step, -20, 60);
            applyLook();
        });
    };
    addZoom(text::increaseFont, 1);
    addZoom(text::decreaseFont, -1);
    addZoom(text::resetFont, 0);
    // The button itself opens what its menu starts with.
    add(text::format, [this](bool) { openFileFormats(this, m_session.side(m_cursor.side()).format.id); });
}

void TableCompareView::fillCommandMenu(const QString& id, QMenu& menu)
{
    if (id == text::format) {
        fillFormats(std::nullopt, menu);
    } else if (id == text::compareUsing) {
        for (const SessionType type : {SessionType::TextCompare, SessionType::TableCompare, SessionType::HexCompare,
                                       SessionType::MediaCompare, SessionType::PictureCompare}) {
            QAction* action = menu.addAction(artIcon(sessionTypeIconName(type)), sessionTypeCaption(type));
            action->setEnabled(SessionViewRegistry::instance().isAvailable(type));
            connect(action, &QAction::triggered, this, [this, type] { openOther(type, sessionRecord().paths); });
        }
    } else if (id == text::openWith) {
        const QString path = m_session.side(m_cursor.side()).path;
        QAction* associated = menu.addAction(tr("&Associated Application"));
        associated->setEnabled(!path.isEmpty());
        connect(associated, &QAction::triggered, this,
                [this, path] { openWithApplication(path, this); });
        menu.addSeparator();
        QAction* edit = menu.addAction(artIcon(sessionTypeIconName(SessionType::TextEdit)), tr("Text &Edit"));
        edit->setEnabled(!path.isEmpty() && SessionViewRegistry::instance().isAvailable(SessionType::TextEdit));
        connect(edit, &QAction::triggered, this, [this, path] { openOther(SessionType::TextEdit, {path}); });
    } else {
        SessionView::fillCommandMenu(id, menu);
    }
}

// Moving around -------------------------------------------------------------

void TableCompareView::noMoreDifferences()
{
    if (m_nextOptions.showMessage) {
        m_message->showText(tr("No more differences were found."));
        QApplication::beep();
    }
}

void TableCompareView::goToRow(bool forward)
{
    const int rows = m_display.rowCount();
    for (int step = 1; step <= rows; ++step) {
        int row = m_cursor.row() + (forward ? step : -step);
        if (row < 0 || row >= rows) {
            if (!m_nextOptions.wrapAround) {
                break;
            }
            row = (row + rows) % rows;
        }
        if (m_display.rowKind(row) != DifferenceKind::Same) {
            m_cursor.moveTo(row, m_cursor.column());
            focusGrid();
            return;
        }
    }
    noMoreDifferences();
}

void TableCompareView::goToCell(bool forward)
{
    const int rows = m_display.rowCount();
    const int columns = m_display.columnCount();
    int row = m_cursor.row();
    int column = m_cursor.column();
    bool wrapped = false;
    const int startRow = row;
    const int startColumn = column;
    while (rows > 0 && columns > 0) {
        column += forward ? 1 : -1;
        if (column < 0 || column >= columns) {
            // Rows without a difference are passed over as a whole.
            do {
                row += forward ? 1 : -1;
                if (row < 0 || row >= rows) {
                    if (!m_nextOptions.wrapAround || wrapped) {
                        noMoreDifferences();
                        return;
                    }
                    wrapped = true;
                    row = forward ? 0 : rows - 1;
                }
            } while (m_display.rowKind(row) == DifferenceKind::Same && !(wrapped && row == startRow));
            column = forward ? 0 : columns - 1;
        }
        if (m_display.rowKind(row) != DifferenceKind::Same && m_display.cellKind(row, column) != DifferenceKind::Same) {
            m_cursor.moveTo(row, column);
            focusGrid();
            return;
        }
        if (wrapped && row == startRow && column == startColumn) {
            break;
        }
    }
    noMoreDifferences();
}

void TableCompareView::goToSheet(bool forward)
{
    const int sheets = m_display.sheetCount();
    for (int step = 1; step < sheets; ++step) {
        int sheet = m_display.sheet() + (forward ? step : -step);
        if (sheet < 0 || sheet >= sheets) {
            if (!m_nextOptions.wrapAround) {
                break;
            }
            sheet = (sheet + sheets) % sheets;
        }
        if (m_display.shown(m_session.comparison()[size_t(sheet)].kind()) != DifferenceKind::Same) {
            m_display.setSheet(sheet);
            focusGrid();
            return;
        }
    }
    noMoreDifferences();
}

void TableCompareView::goToEdit(bool forward)
{
    const TableSheet* sheet = m_session.sheet(m_cursor.side(), m_display.sheet());
    for (int row = m_cursor.row() + (forward ? 1 : -1); sheet != nullptr && row >= 0 && row < m_display.rowCount();
         row += forward ? 1 : -1) {
        const int fileRow = m_display.fileRow(m_cursor.side(), row);
        if (fileRow >= 0 && sheet->rows[size_t(fileRow)].edited) {
            m_cursor.moveTo(row, m_cursor.column());
            focusGrid();
            return;
        }
    }
    QApplication::beep();
    m_message->showText(tr("No more edits were found."));
}

void TableCompareView::afterCopy()
{
    if (m_nextOptions.goToNextAfterCopy) {
        goToRow(true);
    }
}

void TableCompareView::startAlign()
{
    if (m_alignFrom) {
        cancelAlign();
        return;
    }
    m_alignFrom = AlignFrom{m_cursor.side(), m_cursor.fileRow()};
    grid(otherSide(m_cursor.side())).viewport()->setCursor(Qt::CrossCursor);
    m_message->showLasting(m_cursor.side() == TableSide::Left
                               ? tr("Click the row on the right side to align with. Press Escape to cancel.")
                               : tr("Click the row on the left side to align with. Press Escape to cancel."));
    announce();
}

void TableCompareView::cancelAlign()
{
    if (m_alignFrom) {
        m_alignFrom.reset();
        grid(TableSide::Left).viewport()->unsetCursor();
        grid(TableSide::Right).viewport()->unsetCursor();
        m_message->hide();
        announce();
    }
}

void TableCompareView::alignAt(TableSide side, int row)
{
    const int fileRow = m_display.fileRow(side, row);
    if (!m_alignFrom || m_alignFrom->side == side || fileRow < 0) {
        return;
    }
    const AlignFrom from = *m_alignFrom;
    cancelAlign();
    m_session.align(m_display.sheet(), side == TableSide::Left ? fileRow : from.fileRow,
                    side == TableSide::Left ? from.fileRow : fileRow);
}

void TableCompareView::showMenu(const QPoint& position)
{
    QMenu menu(this);
    const auto addItem = [&](const QString& id, const QString& caption, const QString& icon = {}) {
        const CommandState state = commandState(id).value_or(CommandState{.enabled = false});
        QAction* action = menu.addAction(artIcon(state.iconName.isEmpty() ? icon : state.iconName),
                                         state.caption.isEmpty() ? caption : state.caption);
        action->setEnabled(state.enabled);
        connect(action, &QAction::triggered, this, [this, id] { runCommand(id, false); });
        return action;
    };
    addItem(text::alignWith, tr("Ali&gn With..."), QStringLiteral("command-align-with"));
    addItem(text::copyToSide, {});
    addItem(ids::copyCellToSide, {});
    menu.addSeparator();
    addItem(text::cut, tr("Cu&t"), QStringLiteral("command-cut"));
    addItem(text::copy, tr("&Copy"), QStringLiteral("command-copy"));
    addItem(text::paste, tr("&Paste"), QStringLiteral("command-paste"));
    addItem(text::deleteSelection, tr("&Delete"), QStringLiteral("command-delete"));
    menu.addSeparator();
    addItem(ids::deleteRow, tr("Delete Ro&w"));
    addItem(ids::deleteColumn, tr("Delete Col&umn"));
    addItem(ids::insertRowBefore, tr("Insert Row &Before"));
    addItem(ids::insertRowAfter, tr("Insert Row A&fter"));
    addItem(ids::insertColumnBefore, tr("Insert Column B&efore"));
    addItem(ids::insertColumnAfter, tr("Insert Column Af&ter"));
    menu.addSeparator();
    addItem(ids::modify, tr("&Modify"));
    addItem(ids::sort, tr("&Sort..."));
    menu.addSeparator();
    addItem(text::openFile, tr("&Open File..."), QStringLiteral("command-open-file"));
    addItem(text::openClipboard, tr("Open C&lipboard"));
    QMenu* openWith = menu.addMenu(tr("Open Wit&h"));
    fillCommandMenu(text::openWith, *openWith);
    addItem(text::saveFile, tr("&Save File"), QStringLiteral("command-save-file"));
    addItem(text::saveFileAs, tr("Save File &As..."));
    menu.exec(position);
}

} // namespace chrono_compare
