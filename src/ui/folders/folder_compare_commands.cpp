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

#include "folders/folder_command_ids.h"
#include "folders/folder_compare_view.h"
#include "folders/folder_display_filters.h"
#include "folders/folder_filter_presets.h"
#include "folders/folder_log_panel.h"
#include "folders/folder_settings_tabs.h"
#include "foldersync/sync_plan.h"
#include "frame/command_ids.h"
#include "frame/command_icon.h"
#include "frame/frame_services.h"
#include "frame/session_view_registry.h"
#include "settings/scaled_sizes.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QSettings>

// --- Version ------------------------------------------------------------
// folder_compare_commands.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.15: Built upon by Folder Merge
// v0.0.13: Availability from counts alone
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;
namespace ids = folder_command_ids;

void FolderCompareView::add(const QString& id, std::function<void()> run, std::function<bool()> enabled)
{
    m_handlers.insert(id, {[run = std::move(run)](bool) { run(); }, [enabled = std::move(enabled)] {
                               return CommandState{.enabled = !enabled || enabled()};
                           }});
}

void FolderCompareView::addToggle(const QString& id, std::function<void(bool)> run, std::function<bool()> checked)
{
    m_handlers.insert(id, {std::move(run), [checked = std::move(checked)] {
                               return CommandState{.checked = checked()};
                           }});
}

void FolderCompareView::registerCommands()
{
    registerSessionCommands();
    registerActionCommands();
    registerOperationCommands();
    registerEditCommands();
    registerViewCommands();
}

void FolderCompareView::registerSessionCommands()
{
    const auto hasAny = [this] { return baseFolders() != BaseFolders{}; };
    const auto hasBoth = [this] { return !baseFolders().left.isEmpty() && !baseFolders().right.isEmpty(); };
    const auto isBuilt = [](SessionType type) { return SessionViewRegistry::instance().isAvailable(type); };
    add(command_ids::sessionSettings, [this] { editSettings(1); });
    add(ids::swap, [this] {
        std::swap(m_settings.sides[index(Side::Left)], m_settings.sides[index(Side::Right)]);
        setBaseFolders(baseFolders());
    }, hasAny);
    add(ids::back, [this] { goInHistory(-1); }, [this] { return m_history.canGoBack(); });
    add(ids::forward, [this] { goInHistory(1); }, [this] { return m_history.canGoForward(); });
    add(ids::browseLeft, [this] { browse(Side::Left); });
    add(ids::browseRight, [this] { browse(Side::Right); });
    add(ids::upLeft, [this] { goUp(true, false); });
    add(ids::upRight, [this] { goUp(false, true); });
    add(ids::upBoth, [this] { goUp(true, true); });
    add(ids::info, [this] { showInfo(); }, hasAny);
    const auto openBase = [this](SessionType type) {
        openSession(type, baseFolders().left, baseFolders().right, SessionOrigin::New);
    };
    add(ids::mergeBaseFolders, [openBase] { openBase(SessionType::FolderMerge); },
        [isBuilt, hasBoth] { return hasBoth() && isBuilt(SessionType::FolderMerge); });
    add(ids::syncBaseFolders, [openBase] { openBase(SessionType::FolderSync); },
        [isBuilt, hasBoth] { return hasBoth() && isBuilt(SessionType::FolderSync); });
    add(ids::compareParentFolders, [this] {
        openSession(SessionType::FolderCompare, parentFolder(baseFolders().left), parentFolder(baseFolders().right),
                    SessionOrigin::New);
    }, hasAny);
}

void FolderCompareView::registerActionCommands()
{
    const auto hasSelection = [this] { return m_summary.rows > 0; };
    const auto onlyFolders = [this] { return m_summary.folders > 0 && m_summary.files == 0; };
    const auto visibleForFolders = [onlyFolders] {
        return CommandState{.enabled = onlyFolders(), .visible = onlyFolders()};
    };
    const auto visibleForFiles = [this](bool enabled) {
        return CommandState{.enabled = m_summary.files > 0 && m_summary.folders == 0 && enabled,
                            .visible = m_summary.folders == 0};
    };
    const auto isPair = [this] {
        return m_summary.sides == 2 || (m_summary.sides == 1 && m_summary.anyPair);
    };
    m_handlers.insert(ids::open, {[this](bool) { openSelection(); }, [this, onlyFolders] {
                                      QString caption;
                                      if (onlyFolders()) {
                                          caption = m_summary.firstIsOpen ? tr("Cl&ose Folder") : tr("&Open Folder");
                                      }
                                      return CommandState{.enabled = m_summary.rows > 0, .caption = caption};
                                  }});
    m_handlers.insert(ids::openSubfolders, {[this](bool) {
                                                for (const SelectedRow& row : m_selection.rows()) {
                                                    if (row.node->isFolder) {
                                                        m_model.openSubfolders(row.node);
                                                    }
                                                }
                                            },
                                            visibleForFolders});
    m_handlers.insert(ids::closeSubfolders, {[this](bool) {
                                                 for (const SelectedRow& row : m_selection.rows()) {
                                                     if (row.node->isFolder) {
                                                         m_model.closeSubfolders(row.node);
                                                     }
                                                 }
                                             },
                                             visibleForFolders});
    m_handlers.insert(ids::setAsBase, {[this](bool) { setSelectionAsBase(false); }, [this, onlyFolders] {
                                           const bool isTwo = m_summary.left == 1 && m_summary.right == 1;
                                           return CommandState{.enabled = m_summary.sides == 1 || isTwo,
                                                               .visible = onlyFolders(),
                                                               .caption = isTwo ? tr("Set as &Base Folders")
                                                                                : tr("Set as &Base Folder")};
                                       }});
    m_handlers.insert(ids::setAsBaseOnOtherSide,
                      {[this](bool) { setSelectionAsBase(true); }, [this, onlyFolders] {
                           return CommandState{.visible = onlyFolders() && m_summary.sides == 1};
                       }});
    m_handlers.insert(ids::openInNewView, {[this](bool) { openFoldersInNewView(); }, visibleForFolders});
    m_handlers.insert(ids::openWith, {[](bool) {}, [hasSelection] { return CommandState{.enabled = hasSelection()}; }});
    m_handlers.insert(ids::quickCompare, {[this](bool) { quickCompare(); },
                                          [visibleForFiles, isPair] { return visibleForFiles(isPair()); }});
    m_handlers.insert(ids::compareTo, {[this](bool) { compareTo(); }, [this] {
                                           return CommandState{.enabled = m_summary.sides == 1,
                                                               .visible = m_summary.folders == 0};
                                       }});
    m_handlers.insert(ids::alignWith, {[this](bool) { alignWith(); }, [this] {
                                           const bool isTwo = m_summary.left == 1 && m_summary.right == 1
                                                           && m_summary.rows == 2;
                                           return CommandState{.enabled = m_summary.sides == 1 || isTwo,
                                                               .visible = m_summary.folders == 0 || isTwo,
                                                               .caption = isTwo ? tr("Align") : tr("Align &With...")};
                                       }});
    add(ids::compareContents, [this] { compareContents(); },
        [this] { return m_summary.anyPair || m_summary.folders > 0; });
    m_handlers.insert(ids::exclude, {[this](bool) { exclude(); }, [this, onlyFolders] {
                                         return CommandState{.enabled = m_summary.rows > 0,
                                                             .caption = onlyFolders() ? tr("E&xclude") : QString()};
                                     }});
    add(ids::copyFilename, [this] { copyFilenames(); }, hasSelection);
    m_handlers.insert(ids::ignored, {[this](bool checked) { setIgnored(checked); }, [this] {
                                         return CommandState{.enabled = m_summary.rows > 0,
                                                             .checked = m_summary.allIgnored};
                                     }});
    add(ids::refreshSelection, [this] { refreshSelection(); }, hasSelection);
}

// --- The file operations, carried out elsewhere -----------------------------

QList<FileOperationItem> FolderCompareView::operationItems() const
{
    QList<FileOperationItem> items;
    for (const FolderRow& row : const_cast<FolderRowModel&>(m_model).rows()) {
        const SideMark sides = m_selection.sidesOf(row);
        if (!sides.any()) {
            continue;
        }
        FileOperationItem item;
        item.node = row.node;
        item.key = row.key;
        item.isOpen = row.isOpen;
        item.isFolder = row.node->isFolder;
        for (const Side side : {Side::Left, Side::Right}) {
            item.selected[index(side)] = sides.has(side);
            item.present[index(side)] = row.node->has(side);
            item.paths[index(side)] = foldersync::pathOnSide(*row.node, side);
        }
        items.append(item);
    }
    return items;
}

FileOperationRequest FolderCompareView::operationRequest(FileOperation operation) const
{
    FileOperationRequest request;
    request.operation = operation;
    request.baseFolders = {baseFolders().left, baseFolders().right, QString()};
    request.settings = m_settings;
    request.selection = {m_summary.files, m_summary.folders, m_summary.left, m_summary.right, m_summary.anyPair};
    request.comparison = const_cast<FolderComparison*>(&m_comparison);
    request.view = const_cast<FolderCompareView*>(this);
    request.options = &services().settings();
    if (operation == FileOperation::NewFolder) {
        const SideMark sides = m_selection.currentSides();
        request.newFolderSides = {sides.left && !baseFolders().left.isEmpty(),
                                  sides.right && !baseFolders().right.isEmpty(), false};
        // In the folder the current line lies in, or in the folder itself when it is open.
        if (const int row = m_selection.currentRow(); row >= 0) {
            const FolderRow& current = const_cast<FolderRowModel&>(m_model).row(row);
            const FolderNode* parent = current.isOpen ? current.node : current.node->parent;
            for (const Side side : {Side::Left, Side::Right}) {
                request.newFolderParents[index(side)] = foldersync::pathOnSide(*parent, side);
            }
        }
    }
    return request;
}

bool FolderCompareView::operationIsAvailable(FileOperation operation) const
{
    const FileOperationRequests* requests = FileOperationRequests::instance();
    if (requests == nullptr || !hasFileOperations() || baseFolders() == BaseFolders{}) {
        return false;
    }
    return requests->isAvailable(operationRequest(operation));
}

void FolderCompareView::runOperation(FileOperation operation)
{
    // Counted now, so that it is about what is selected at this moment.
    summarize();
    if (!operationIsAvailable(operation)) {
        return;
    }
    FileOperationRequest request = operationRequest(operation);
    request.items = operationItems();
    answerTo(request);
    FileOperationRequests::instance()->run(request);
}

// What the request tells comes to this view, as long as it is there.
void FolderCompareView::answerTo(FileOperationRequest& request)
{
    const QPointer<FolderCompareView> self(this);
    request.log = [self](const QString& text) {
        if (self) {
            self->m_log->add(text);
        }
    };
    request.finished = [self](const QSet<QString>& folders) {
        if (self) {
            self->onOperationFinished(folders);
        }
    };
}

void FolderCompareView::addOperation(const QString& id, FileOperation operation)
{
    add(id, [this, operation] { runOperation(operation); },
        [this, operation] { return operationIsAvailable(operation); });
}

void FolderCompareView::addDynamicOperation(const QString& id, FileOperation toRight, FileOperation toLeft,
                                            FileOperation toSide, const QString& verb, const QString& icon)
{
    const auto chosen = [this, toRight, toLeft, toSide] {
        if (m_summary.left > 0 && m_summary.right > 0) {
            return toSide;
        }
        return m_summary.right > 0 ? toLeft : toRight;
    };
    m_handlers.insert(id, {[this, chosen](bool) {
                               summarize();
                               runOperation(chosen());
                           },
                           [this, chosen, verb, icon, toRight, toLeft] {
                               CommandState state;
                               const FileOperation operation = chosen();
                               state.enabled = operationIsAvailable(operation);
                               // The key is that of the command for that side.
                               if (operation == toRight) {
                                   state.caption = tr("%1 to Right...").arg(verb);
                                   state.iconName = icon + QStringLiteral("-right");
                               } else if (operation == toLeft) {
                                   state.caption = tr("%1 to Left...").arg(verb);
                                   state.iconName = icon + QStringLiteral("-left");
                               } else {
                                   state.caption = tr("%1 to Side...").arg(verb);
                                   state.iconName = icon + QStringLiteral("-both");
                               }
                               if (toRight == FileOperation::CopyToRight && operation == toRight) {
                                   state.caption += QStringLiteral("\tCtrl+R");
                               } else if (toRight == FileOperation::CopyToRight && operation == toLeft) {
                                   state.caption += QStringLiteral("\tCtrl+L");
                               }
                               return state;
                           }});
}

void FolderCompareView::registerOperationCommands()
{
    using Operation = FileOperation;
    addOperation(ids::copyToRight, Operation::CopyToRight);
    addOperation(ids::copyToLeft, Operation::CopyToLeft);
    addOperation(ids::copyToSide, Operation::CopyToSide);
    addDynamicOperation(ids::copyToOtherSide, Operation::CopyToRight, Operation::CopyToLeft, Operation::CopyToSide,
                        tr("Cop&y"), QStringLiteral("folder-copy"));
    addOperation(ids::moveToRight, Operation::MoveToRight);
    addOperation(ids::moveToLeft, Operation::MoveToLeft);
    addOperation(ids::moveToSide, Operation::MoveToSide);
    addDynamicOperation(ids::moveToOtherSide, Operation::MoveToRight, Operation::MoveToLeft, Operation::MoveToSide,
                        tr("&Move"), QStringLiteral("folder-move"));
    addOperation(ids::exchange, Operation::Exchange);
    addOperation(ids::copyToFolder, Operation::CopyToFolder);
    addOperation(ids::moveToFolder, Operation::MoveToFolder);
    addOperation(ids::deleteItems, Operation::Delete);
    addOperation(ids::rename, Operation::Rename);
    addOperation(ids::attributes, Operation::Attributes);
    addOperation(ids::touch, Operation::Touch);
    addOperation(ids::newFolder, Operation::NewFolder);
    addOperation(ids::updateRight, Operation::UpdateRight);
    addOperation(ids::updateLeft, Operation::UpdateLeft);
    addOperation(ids::updateBoth, Operation::UpdateBoth);
    addOperation(ids::mirrorToRight, Operation::MirrorToRight);
    addOperation(ids::mirrorToLeft, Operation::MirrorToLeft);
}

void FolderCompareView::registerEditCommands()
{
    add(ids::expandAll, [this] { m_model.expandAll(); });
    add(ids::collapseAll, [this] { m_model.collapseAll(); });
    add(ids::selectAll, [this] {
        m_selection.selectWhere([](const FolderNode&) { return SideMark::all(); });
    });
    add(ids::selectAllFiles, [this] {
        m_selection.selectWhere([](const FolderNode& node) { return node.isFolder ? SideMark{} : SideMark::all(); });
    });
    const auto newer = [this](bool left, bool right) {
        selectStatuses(ItemStatus::LeftNewer, ItemStatus::RightNewer, left, right);
    };
    add(ids::selectNewerLeft, [newer] { newer(true, false); });
    add(ids::selectNewerRight, [newer] { newer(false, true); });
    add(ids::selectNewerBoth, [newer] { newer(true, true); });
    const auto orphans = [this](bool left, bool right) {
        selectStatuses(ItemStatus::LeftOrphan, ItemStatus::RightOrphan, left, right);
    };
    add(ids::selectOrphansLeft, [orphans] { orphans(true, false); });
    add(ids::selectOrphansRight, [orphans] { orphans(false, true); });
    add(ids::selectOrphansBoth, [orphans] { orphans(true, true); });
    add(ids::invertSelection, [this] { m_selection.invert(); });
    add(ids::refresh, [this] { m_comparison.refreshAll(); });
    add(ids::fullRefresh, [this] { fullRefresh(); });
    add(ids::stop, [this] { m_comparison.stop(); },
        [this] { return m_comparison.isScanning() || m_comparison.comparisonsLeft() > 0; });
    add(ids::nextDifference, [this] { goToDifference(true); });
    add(ids::previousDifference, [this] { goToDifference(false); });
    add(ids::findFilename, [this] { findFilename(); });
    add(ids::findNextFilename, [this] { findAgain(true); });
    add(ids::findPreviousFilename, [this] { findAgain(false); });
}

void FolderCompareView::changeView(const std::function<void(ViewSettings&)>& change)
{
    FolderSettings settings = m_settings;
    change(settings.view);
    applySettings(settings);
}

bool FolderCompareView::isShowing(DisplayFilter filter) const
{
    return m_settings.view.statuses == statusesOf(filter);
}

void FolderCompareView::showFilter(DisplayFilter filter)
{
    if (filter != DisplayFilter::All && filter != DisplayFilter::Same && filter != DisplayFilter::None) {
        m_lastDifferenceFilter = filter;
    }
    changeView([filter](ViewSettings& view) { view.statuses = statusesOf(filter); });
}

void FolderCompareView::registerViewCommands()
{
    for (const FolderDisplayFilter& filter : folderDisplayFilters()) {
        addToggle(filter.commandId(), [this, which = filter.filter](bool) { showFilter(which); },
                  [this, which = filter.filter] { return isShowing(which); });
    }
    m_handlers.insert(ids::differences, {[this](bool) { showFilter(lastDifferenceFilter()); }, [this] {
                                             CommandState state;
                                             DisplayFilter shown = lastDifferenceFilter();
                                             for (const FolderDisplayFilter& filter : folderDisplayFilters()) {
                                                 const bool isOwn = filter.filter != DisplayFilter::All
                                                                 && filter.filter != DisplayFilter::Same
                                                                 && filter.filter != DisplayFilter::None;
                                                 if (isOwn && isShowing(filter.filter)) {
                                                     state.checked = true;
                                                     shown = filter.filter;
                                                 }
                                             }
                                             for (const FolderDisplayFilter& filter : folderDisplayFilters()) {
                                                 if (filter.filter == shown) {
                                                     state.caption = commandText(filter.caption);
                                                     state.iconName = QString::fromLatin1(filter.icon);
                                                 }
                                             }
                                             return state;
                                         }});
    for (const FolderStatusToggle& toggle : folderStatusToggles()) {
        addToggle(toggle.commandId(),
                  [this, toggle](bool checked) {
                      changeView([&](ViewSettings& view) {
                          for (std::size_t i = 0; i < itemStatusCount; ++i) {
                              const auto status = static_cast<ItemStatus>(i);
                              if (toggle.statuses.contains(status)) {
                                  checked ? view.statuses.insert(status) : view.statuses.remove(status);
                              }
                          }
                          // With every toggle on, all is shown.
                          bool all = true;
                          for (const FolderStatusToggle& each : folderStatusToggles()) {
                              for (std::size_t i = 0; i < itemStatusCount; ++i) {
                                  const auto status = static_cast<ItemStatus>(i);
                                  all = all && (!each.statuses.contains(status) || view.statuses.contains(status));
                              }
                          }
                          if (all) {
                              view.statuses = StatusSet::all();
                          }
                      });
                  },
                  [this, toggle] {
                      for (std::size_t i = 0; i < itemStatusCount; ++i) {
                          const auto status = static_cast<ItemStatus>(i);
                          const bool counts = status != ItemStatus::Unknown && status != ItemStatus::Error;
                          if (counts && toggle.statuses.contains(status)) {
                              return m_settings.view.statuses.contains(status);
                          }
                      }
                      return false;
                  });
    }
    for (const FolderStructureChoice& choice : folderStructureChoices()) {
        addToggle(choice.commandId(),
                  [this, structure = choice.structure](bool) {
                      changeView([structure](ViewSettings& view) { view.structure = structure; });
                  },
                  [this, structure = choice.structure] { return m_settings.view.structure == structure; });
    }
    m_handlers.insert(ids::structureMenu, {[this](bool) {
                                               // The button changes between the two that are used most.
                                               changeView([](ViewSettings& view) {
                                                   view.structure = view.structure == FolderStructure::AlwaysShowFolders
                                                                      ? FolderStructure::FilesAndStructure
                                                                      : FolderStructure::AlwaysShowFolders;
                                               });
                                           },
                                           [this] {
                                               CommandState state{.checked = true};
                                               for (const FolderStructureChoice& choice : folderStructureChoices()) {
                                                   if (choice.structure == m_settings.view.structure) {
                                                       state.checked =
                                                           choice.structure != FolderStructure::AlwaysShowFolders;
                                                       state.caption = commandText(choice.caption);
                                                       state.iconName = QString::fromLatin1(choice.icon);
                                                   }
                                               }
                                               return state;
                                           }});
    addToggle(ids::ignoreUnimportant,
              [this](bool checked) { changeView([checked](ViewSettings& view) { view.ignoreUnimportant = checked; }); },
              [this] { return m_settings.view.ignoreUnimportant; });
    addToggle(ids::suppressFilters,
              [this](bool checked) { changeView([checked](ViewSettings& view) { view.suppressFilters = checked; }); },
              [this] { return m_settings.view.suppressFilters; });
    add(ids::filters, [this] { editSettings(folderNameFiltersTabIndex); });
    for (const Column column : allFolderColumns()) {
        if (column != Column::Name) {
            addToggle(ids::column.arg(static_cast<int>(column)),
                      [this, column](bool checked) { setColumnShown(column, checked); },
                      [this, column] { return m_display->tree().columns().isShown(column); });
        }
    }
    add(ids::legend, [this] { showLegend(); });
    addToggle(ids::log,
              [this](bool checked) {
                  m_log->setVisible(checked);
                  services().settings().setValue(QStringLiteral("folder-view/log-shown"), checked);
                  emit commandsChanged();
              },
              [this] { return !m_log->isHidden(); });
}

void FolderCompareView::setColumnShown(Column column, bool shown)
{
    FolderColumns columns = m_display->tree().columns();
    columns.setShown(column, shown);
    m_display->tree().setColumns(columns);
    m_display->header().update();
    columns.save(services().settings());
    emit commandsChanged();
}

std::optional<CommandState> FolderCompareView::commandState(const QString& id) const
{
    const auto handler = m_handlers.constFind(id);
    return handler == m_handlers.constEnd() ? std::nullopt : std::optional(handler->state());
}

bool FolderCompareView::runCommand(const QString& id, bool checked)
{
    const auto handler = m_handlers.constFind(id);
    if (handler == m_handlers.constEnd()) {
        return false;
    }
    m_message.clear();
    // A copy, because a command may end in another loop of events.
    const std::function<void(bool)> run = handler->run;
    run(checked);
    return true;
}

void FolderCompareView::fillCommandMenu(const QString& id, QMenu& menu)
{
    const auto addChoice = [this, &menu](const QString& command, const char* caption, const char* icon) {
        QAction* action = menu.addAction(artIcon(QString::fromLatin1(icon)), commandText(caption));
        action->setCheckable(true);
        action->setChecked(commandState(command).value_or(CommandState{}).checked);
        connect(action, &QAction::triggered, this, [this, command] { runCommand(command, true); });
    };
    if (id == ids::openWith) {
        fillOpenWith(menu);
    } else if (id == ids::differences) {
        for (const FolderDisplayFilter& filter : folderDisplayFilters()) {
            if (filter.filter != DisplayFilter::All && filter.filter != DisplayFilter::Same
                && filter.filter != DisplayFilter::None) {
                addChoice(filter.commandId(), filter.caption, filter.icon);
            }
        }
    } else if (id == ids::structureMenu) {
        for (const FolderStructureChoice& choice : folderStructureChoices()) {
            addChoice(choice.commandId(), choice.caption, choice.icon);
        }
    }
}

QWidget* FolderCompareView::createToolbarWidget(const QString& id, QWidget* parent)
{
    if (id != ids::filterEdit) {
        return nullptr;
    }
    auto* widget = new QWidget(parent);
    auto* label = new QLabel(tr("Filters:"));
    auto* edit = new QComboBox;
    edit->setEditable(true);
    edit->setInsertPolicy(QComboBox::NoInsert);
    edit->setCompleter(nullptr);
    setScaledMinimumWidth(edit, 110);
    edit->setToolTip(tr("File types, separated by semicolons; a minus sign (-) in front of one excludes it"));
    auto* layout = new QHBoxLayout(widget);
    setScaledMargins(layout, {4, 0, 4, 0});
    setScaledSpacing(layout, 4);
    layout->addWidget(label);
    layout->addWidget(edit, 1);
    setScaledMaximumWidth(widget, 310);
    widget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    m_filterEdit = edit;
    fillFilterEdit();
    connect(edit->lineEdit(), &QLineEdit::returnPressed, this, [this, edit] { applyFilterText(edit->currentText()); });
    connect(edit, &QComboBox::activated, this, [this, edit](int row) {
        const QString mask = edit->itemData(row).toString();
        applyFilterText(mask.isEmpty() ? edit->currentText() : mask);
    });
    return widget;
}

void FolderCompareView::fillFilterEdit()
{
    if (!m_filterEdit) {
        return;
    }
    const QSignalBlocker blocker(m_filterEdit);
    m_filterEdit->clear();
    m_filterEdit->addItem(QStringLiteral("*.*"), QStringLiteral("*.*"));
    for (const FolderFilterPreset& preset : folderFilterPresets(services().settings())) {
        m_filterEdit->addItem(preset.name, preset.mask);
    }
    m_filterEdit->setEditText(m_settings.nameFilter.toText());
    m_filterEdit->lineEdit()->setCursorPosition(0);
}

void FolderCompareView::applyFilterText(const QString& text)
{
    FolderSettings settings = m_settings;
    settings.nameFilter = NameFilterLists::fromText(text);
    const NameFilterLists standard = FolderSettings().nameFilter;
    if (settings.nameFilter.includeFiles.isEmpty()) {
        settings.nameFilter.includeFiles = standard.includeFiles;
    }
    if (settings.nameFilter.includeFolders.isEmpty()) {
        settings.nameFilter.includeFolders = standard.includeFolders;
    }
    applySettings(settings);
    m_display->setFocus();
}

} // namespace chrono_compare
