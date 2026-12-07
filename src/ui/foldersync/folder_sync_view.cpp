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

#include "foldersync/folder_sync_view.h"

#include "folders/folder_command_ids.h"
#include "folders/folder_info_dialog.h"
#include "folders/folder_log_panel.h"
#include "folders/folder_session_record.h"
#include "folders/folder_walker.h"
#include "folders/sync_prompts.h"
#include "folders/synchronize_dialog.h"
#include "foldersync/sync_command_ids.h"
#include "foldersync/sync_legend.h"
#include "foldersync/sync_panel.h"
#include "foldersync/sync_session_record.h"
#include "foldersync/sync_settings_tabs.h"
#include "foldersync/sync_texts.h"
#include "frame/command_icon.h"
#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "settings/program_scale.h"

#include <QApplication>
#include <QPainter>
#include <QSettings>
#include <QToolButton>

// --- Version ------------------------------------------------------------
// folder_sync_view.cpp 0.1.23

// --- Version history ----------------------------------------------------
// v0.1.23: Every size follows the scale
// v0.0.15: Prompts are asked; what is confirmed is done
// v0.0.13: Initial release

namespace chrono_compare {

using namespace folders;
using foldersync::SyncAction;
using foldersync::SyncMarks;
using foldersync::SyncPlan;
using foldersync::SyncPreset;
namespace ids = folder_command_ids;
namespace own = sync_command_ids;

namespace {

constexpr int centerWidth = 99;
constexpr int iconSize = 16;
constexpr int planMilliseconds = 100;

const SessionViewRegistrar<FolderSyncView> registrar(
    SessionType::FolderSync, [](QWidget* parent) { return createSyncSettingsTabs(parent); });

struct ActionIcons
{
    const char* left = nullptr;
    const char* right = nullptr;
};

ActionIcons iconsOf(SyncAction action)
{
    switch (action) {
    case SyncAction::CopyToRight:
        return {"sync-copy-right", nullptr};
    case SyncAction::CopyToLeft:
        return {nullptr, "sync-copy-left"};
    case SyncAction::MoveToRight:
        return {"sync-move-right", nullptr};
    case SyncAction::MoveToLeft:
        return {nullptr, "sync-move-left"};
    case SyncAction::DeleteLeft:
        return {"sync-delete", nullptr};
    case SyncAction::DeleteRight:
        return {nullptr, "sync-delete"};
    case SyncAction::DeleteBoth:
        return {"sync-delete", "sync-delete"};
    case SyncAction::Prompt:
        return {"sync-prompt", "sync-prompt"};
    case SyncAction::LeaveAlone:
        break;
    }
    return {};
}

ActionIcons iconsOf(const SyncMarks& marks)
{
    ActionIcons icons;
    if (marks.copyToRight) {
        icons.left = marks.deleteLeft ? "sync-folder-copy-delete-right" : "sync-folder-copy-right";
    } else if (marks.deleteLeft) {
        icons.left = "sync-folder-delete";
    }
    if (marks.copyToLeft) {
        icons.right = marks.deleteRight ? "sync-folder-copy-delete-left" : "sync-folder-copy-left";
    } else if (marks.deleteRight) {
        icons.right = "sync-folder-delete";
    }
    return icons;
}

} // namespace

FolderSyncView::FolderSyncView(FrameServices& services, QWidget* parent)
    : FolderCompareView(SessionType::FolderSync, services, parent)
    , m_panel(new SyncPanel(services.settings()))
{
    m_display->tree().setCenter(centerWidth, [this](QPainter& painter, const QRect& area, const FolderRow& row) {
        drawActions(painter, area, row);
    });
    m_display->setPanel(m_panel);
    auto* swap = new QToolButton;
    swap->setIcon(artIcon(QStringLiteral("folder-swap")));
    swap->setToolTip(tr("Swap Sides"));
    swap->setAutoRaise(true);
    connect(swap, &QToolButton::clicked, this, [this] { runCommand(ids::swap, false); });
    m_display->setBetweenPaths(swap);
    for (const Side side : {Side::Left, Side::Right}) {
        FolderPathBar& bar = m_display->pathBar(side);
        bar.showBrowseOnly();
        connect(&bar, &FolderPathBar::pathEdited, this, &FolderSyncView::updatePending);
    }
    connect(m_panel, &SyncPanel::edited, this, &FolderSyncView::updatePending);
    connect(m_panel, &SyncPanel::accepted, this, &FolderSyncView::acceptEdits);
    connect(m_panel, &SyncPanel::cancelled, this, &FolderSyncView::cancelEdits);
    connect(m_panel, &SyncPanel::syncRequested, this, &FolderSyncView::syncNow);
    connect(m_panel, &SyncPanel::rulesRequested, this, [this] { editSettings(syncComparisonTabIndex); });
    connect(m_panel, &SyncPanel::filtersRequested, this, [this] { editSettings(syncNameFiltersTabIndex); });
    m_planTimer.setSingleShot(true);
    m_planTimer.setInterval(planMilliseconds);
    connect(&m_planTimer, &QTimer::timeout, this, &FolderSyncView::showPlan);
    for (const auto signal : {&FolderComparison::childrenAboutToChange, &FolderComparison::childrenChanged,
                              &FolderComparison::nodeChanged}) {
        connect(&m_comparison, signal, this, &FolderSyncView::invalidatePlan);
    }
    connect(&m_comparison, &FolderComparison::aboutToReset, this, [this] {
        // What was chosen for other folders, or with the sides swapped, means nothing here.
        if (m_choicesFor != baseFolders()) {
            m_choices.clear();
            m_choicesFor = baseFolders();
        }
        invalidatePlan();
    });
    connect(&m_comparison, &FolderComparison::scanningChanged, this, &FolderSyncView::invalidatePlan);
    connect(&m_comparison, &FolderComparison::comparisonsLeftChanged, this, &FolderSyncView::invalidatePlan);
    registerSyncCommands();
}

// --- The session --------------------------------------------------------------

SessionRecord FolderSyncView::sessionRecord() const
{
    SessionRecord record = FolderCompareView::sessionRecord();
    storeSyncSettings(m_sync, record);
    return record;
}

void FolderSyncView::openRecord(const SessionRecord& record)
{
    const SessionRecord whole = withSyncDefaults(record);
    m_sync = syncSettingsOf(whole);
    m_choices.clear();
    FolderCompareView::openRecord(whole);
    showSyncSettings();
}

void FolderSyncView::applyRecord(const SessionRecord& record)
{
    m_sync = syncSettingsOf(record);
    FolderCompareView::applyRecord(record);
    forgetHiddenChoices();
    showSyncSettings();
    emit titleChanged();
}

QString FolderSyncView::title() const
{
    const SessionRecord record = sessionRecord();
    if (!record.name.isEmpty() || baseFolders() == BaseFolders{}) {
        return FolderCompareView::title();
    }
    return QStringLiteral("%1: %2").arg(SyncTexts::titlePrefix(presetOf(m_sync.rules)), sessionTitle(record));
}

// Only what something may happen to is shown; all of it is always read.
FolderSettings FolderSyncView::comparisonSettings() const
{
    FolderSettings settings = m_settings;
    settings.handling.scanInBackground = true;
    settings.handling.scanTopLevelOrphans = true;
    settings.view.structure =
        m_sync.syncEmptyFolders ? FolderStructure::FilesAndStructure : FolderStructure::OnlyFiles;
    StatusSet shown{ItemStatus::Unknown, ItemStatus::Error};
    for (const ItemStatus status : {ItemStatus::LeftNewer, ItemStatus::RightNewer, ItemStatus::LeftOrphan,
                                    ItemStatus::RightOrphan, ItemStatus::Different, ItemStatus::Same}) {
        if (m_sync.rules.actionFor(status) != SyncAction::LeaveAlone) {
            shown.insert(status);
        }
    }
    settings.view.statuses = shown;
    return settings;
}

int FolderSyncView::otherFiltersTab() const
{
    return syncOtherFiltersTabIndex;
}

// --- Edits that wait to be accepted ---------------------------------------------

void FolderSyncView::showSyncSettings()
{
    m_panel->showSettings(m_sync.rules, m_settings.nameFilter.toText());
    invalidatePlan();
    updatePending();
}

void FolderSyncView::updatePending()
{
    m_isPending = m_panel->isEdited() || m_display->pathBar(Side::Left).isEdited()
               || m_display->pathBar(Side::Right).isEdited();
    m_panel->setPending(m_isPending);
    m_panel->setSyncEnabled(canSync());
}

void FolderSyncView::pathsEntered()
{
    acceptEdits();
}

void FolderSyncView::acceptEdits()
{
    const BaseFolders folders{cleanFolder(m_display->pathBar(Side::Left).path()),
                              cleanFolder(m_display->pathBar(Side::Right).path())};
    if (const SyncPreset preset = m_panel->preset(); preset != SyncPreset::Custom) {
        m_sync.rules = foldersync::rulesOf(preset);
    }
    const QString filters = m_panel->filters();
    if (filters != m_settings.nameFilter.toText()) {
        applyFilterText(filters);
    }
    if (folders != baseFolders()) {
        m_choices.clear();
        setBaseFolders(folders);
    } else {
        applySettings(m_settings);
    }
    forgetHiddenChoices();
    showSyncSettings();
    emit titleChanged();
    m_display->setFocus();
}

void FolderSyncView::cancelEdits()
{
    m_display->pathBar(Side::Left).setPath(baseFolders().left);
    m_display->pathBar(Side::Right).setPath(baseFolders().right);
    showSyncSettings();
}

// --- What is going to happen ----------------------------------------------------

std::size_t FolderSyncView::layer() const
{
    return m_settings.view.ignoreUnimportant ? 1 : 0;
}

void FolderSyncView::invalidatePlan()
{
    m_plan.reset();
    if (!m_planTimer.isActive()) {
        m_planTimer.start();
    }
}

const SyncPlan& FolderSyncView::plan() const
{
    if (!m_plan) {
        SyncPlan::Options options;
        options.rules = m_sync.rules;
        options.syncEmptyFolders = m_sync.syncEmptyFolders;
        options.ignoreUnimportant = m_settings.view.ignoreUnimportant;
        options.takesPart = [](const FolderNode& node) { return !node.isExcluded(); };
        if (!m_choices.isEmpty()) {
            options.chosen = [this](const FolderNode& node) -> std::optional<SyncAction> {
                const auto choice = m_choices.constFind(folderNodeKey(node));
                if (choice == m_choices.constEnd() || choice->status != statusOf(node)) {
                    return std::nullopt;
                }
                return choice->action;
            };
        }
        options.leftFolder = baseFolders().left;
        options.rightFolder = baseFolders().right;
        m_plan = std::make_unique<SyncPlan>(options);
        if (const FolderNode* root = m_comparison.root()) {
            m_plan->addContents(*root);
        }
    }
    return *m_plan;
}

void FolderSyncView::showPlan()
{
    const bool hasBoth = !baseFolders().left.isEmpty() && !baseFolders().right.isEmpty();
    QStringList texts;
    if (hasBoth && m_comparison.isScanning()) {
        texts.append(tr("Reading the folders..."));
    } else if (hasBoth && m_comparison.comparisonsLeft() > 0) {
        texts.append(tr("Comparing the files..."));
    }
    if (hasBoth && m_comparison.root() != nullptr && m_comparison.root()->scanState == ScanState::Scanned) {
        texts.append(syncTotalsTexts(plan().totals()));
        if (texts.isEmpty()) {
            texts.append(tr("There is nothing to synchronize."));
        }
    }
    m_panel->showTotals(texts);
    m_panel->setSyncEnabled(canSync());
    m_display->tree().viewport()->update();
    onSummarized();
    emit commandsChanged();
}

bool FolderSyncView::canSync() const
{
    const FolderNode* root = m_comparison.root();
    const FileOperationRequests* requests = FileOperationRequests::instance();
    if (requests == nullptr || root == nullptr || m_isPending || requests->isRunning(this)
        || baseFolders().left.isEmpty() || baseFolders().right.isEmpty()) {
        return false;
    }
    if (root->scanState != ScanState::Scanned || root->summary->pending > 0 || root->summary->unscannedOrphans > 0
        || m_comparison.isScanning() || m_comparison.comparisonsLeft() > 0) {
        return false;
    }
    const foldersync::SyncTotals& totals = plan().totals();
    const bool changesLeft = totals.copiesToLeft + totals.foldersToLeft + totals.deletesLeft
                               + totals.foldersDeletedLeft
                           > 0;
    const bool changesRight = totals.copiesToRight + totals.foldersToRight + totals.deletesRight
                                + totals.foldersDeletedRight
                            > 0;
    return !totals.isEmpty() && !(changesLeft && m_settings.sides[index(Side::Left)].disableEditing)
        && !(changesRight && m_settings.sides[index(Side::Right)].disableEditing);
}

void FolderSyncView::syncNow()
{
    if (!canSync()) {
        return;
    }
    const QString name = SyncTexts::preset(presetOf(m_sync.rules));
    // What is confirmed is what is done, whatever the lines become meanwhile; a file that is another by then is refused.
    const SyncPlan confirmed = plan();
    const BaseFolders folders = baseFolders();
    SynchronizeDialog dialog(tr("Sync Now - %1").arg(name), confirmed.totals(), this);
    const QPointer<FolderSyncView> self(this);
    if (dialog.exec() != QDialog::Accepted || !self) {
        return;
    }
    const std::optional<QList<operations::Action>> decided = askSyncPrompts(
        confirmed.prompts(),
        {FileOperationOptions::load(services().settings()).synchronize,
         !m_settings.sides[index(Side::Left)].disableEditing, !m_settings.sides[index(Side::Right)].disableEditing,
         [self](const QString& text) {
             if (self) {
                 self->m_log->add(text);
             }
         }},
        this);
    if (!decided || !self) {
        return;
    }
    const FileOperationRequests* requests = FileOperationRequests::instance();
    if (folders != baseFolders() || requests == nullptr || requests->isRunning(this)) {
        showMessage(tr("The folders are other ones by now, so nothing was done."));
        return;
    }
    for (const QString& path : confirmed.leftAlone()) {
        m_log->add(tr("Left alone, because it could not be compared: %1").arg(path));
    }
    const QList<operations::Action> actions = confirmed.actions() + *decided;
    if (actions.isEmpty()) {
        return;
    }
    FileOperationRequest request;
    request.baseFolders = {baseFolders().left, baseFolders().right, QString()};
    request.settings = m_settings;
    request.comparison = &m_comparison;
    request.view = this;
    request.options = &services().settings();
    answerTo(request);
    FileOperationRequests::instance()->runSynchronization(request, tr("Sync: %1").arg(name), actions,
                                                          m_sync.useTrash);
    m_panel->setSyncEnabled(false);
    emit commandsChanged();
}

void FolderSyncView::onOperationFinished(const QSet<QString>& changedFolders)
{
    FolderCompareView::onOperationFinished(changedFolders);
    invalidatePlan();
}

// --- What the person chooses ------------------------------------------------------

SyncAction FolderSyncView::effectiveAction(const FolderNode& node) const
{
    return plan().actionOf(&node);
}

void FolderSyncView::chooseFor(const FolderNode& node, SyncAction action)
{
    const bool isPlain = !node.isFolder || node.isOrphan();
    const ItemStatus status = statusOf(node);
    if (isPlain && !node.isExcluded() && status != ItemStatus::Unknown && status != ItemStatus::Error
        && foldersync::possibleActions(status).contains(action)) {
        if (action == m_sync.rules.actionFor(status)) {
            m_choices.remove(folderNodeKey(node));
        } else {
            m_choices.insert(folderNodeKey(node), {action, status});
        }
    }
    for (const auto& child : node.children) {
        if (isShown(*child, m_comparison.settings().view)) {
            chooseFor(*child, action);
        }
    }
}

void FolderSyncView::choose(SyncAction action)
{
    for (const SelectedRow& row : m_selection.rows()) {
        chooseFor(*row.node, action);
    }
    invalidatePlan();
    showPlan();
}

// What is not shown any more is not acted on by a choice nobody sees.
void FolderSyncView::forgetHiddenChoices()
{
    if (m_settings.view.suppressFilters) {
        return;
    }
    const StatusSet shown = comparisonSettings().view.statuses;
    m_choices.removeIf([&shown](const std::pair<const FolderRowKey&, Choice&>& each) {
        return !shown.contains(each.second.status);
    });
    invalidatePlan();
}

void FolderSyncView::onSummarized()
{
    m_possible.clear();
    m_chosen.clear();
    for (const FolderRow& row : m_model.rows()) {
        if (!m_selection.sidesOf(row).any()) {
            continue;
        }
        const FolderNode& node = *row.node;
        m_chosen.insert(effectiveAction(node));
        if (node.isFolder && !node.isOrphan()) {
            for (const SyncAction action : {SyncAction::LeaveAlone, SyncAction::CopyToRight, SyncAction::CopyToLeft,
                                            SyncAction::DeleteLeft, SyncAction::DeleteRight}) {
                m_possible.insert(action);
            }
        } else if (const ItemStatus status = statusOf(node);
                   status != ItemStatus::Unknown && status != ItemStatus::Error && !node.isExcluded()) {
            for (const SyncAction action : foldersync::possibleActions(status)) {
                m_possible.insert(action);
            }
        }
    }
}

// --- Commands ----------------------------------------------------------------------

void FolderSyncView::addChoice(const QString& id, SyncAction action)
{
    m_handlers.insert(id, {[this, action](bool) { choose(action); }, [this, action] {
                               return CommandState{.enabled = m_possible.contains(action),
                                                   .checked = m_chosen.size() == 1 && m_chosen.contains(action)};
                           }});
}

void FolderSyncView::registerSyncCommands()
{
    addChoice(own::leaveAlone, SyncAction::LeaveAlone);
    addChoice(own::copyRightToLeft, SyncAction::CopyToLeft);
    addChoice(own::copyLeftToRight, SyncAction::CopyToRight);
    addChoice(own::deleteLeft, SyncAction::DeleteLeft);
    addChoice(own::deleteRight, SyncAction::DeleteRight);
    add(own::runSync, [this] { syncNow(); }, [this] { return canSync(); });
    add(own::compareBaseFolders, [this] {
        openSession(SessionType::FolderCompare, baseFolders().left, baseFolders().right, SessionOrigin::New);
    }, [this] { return baseFolders() != BaseFolders{}; });
    add(own::nextConflict, [this] { goToConflict(true); });
    add(own::previousConflict, [this] { goToConflict(false); });
    addToggle(ids::suppressFilters,
              [this](bool checked) {
                  changeView([checked](ViewSettings& view) { view.suppressFilters = checked; });
                  forgetHiddenChoices();
              },
              [this] { return m_settings.view.suppressFilters; });
    addToggle(ids::ignoreUnimportant,
              [this](bool checked) {
                  changeView([checked](ViewSettings& view) { view.ignoreUnimportant = checked; });
                  invalidatePlan();
              },
              [this] { return m_settings.view.ignoreUnimportant; });
}

void FolderSyncView::goToConflict(bool forward)
{
    const FolderNode* root = m_comparison.root();
    if (root == nullptr) {
        return;
    }
    const SyncPlan& now = plan();
    const FolderWalker walker(
        m_comparison.settings().view, [](const FolderNode& folder) { return !folder.children.empty(); },
        [&now](const FolderNode& node) { return now.actionOf(&node) == SyncAction::Prompt; });
    const FolderNode* current = m_selection.currentNode();
    const FolderNode& from = current == nullptr ? *root : *current;
    const FolderNode* found = forward ? walker.next(from) : walker.previous(from, *root);
    if (found != nullptr) {
        goTo(found);
    } else if (services().settings().value(QStringLiteral("next-difference/show-message"), true).toBool()) {
        QApplication::beep();
        showMessage(forward ? tr("No more conflicts") : tr("No earlier conflicts"));
    }
}

void FolderSyncView::showInfo()
{
    if (const FolderNode* root = m_comparison.root()) {
        FolderInfoDialog dialog(statistics(*root, m_comparison.settings().view), baseFolders().left,
                                baseFolders().right, this);
        dialog.setWindowTitle(tr("Folder Sync Info"));
        QStringList texts = syncTotalsTexts(plan().totals());
        if (texts.isEmpty()) {
            texts.append(tr("There is nothing to synchronize."));
        }
        dialog.addNotes(texts);
        dialog.exec();
    }
}

void FolderSyncView::showLegend()
{
    if (!m_legend) {
        m_legend = new SyncLegend(this);
    }
    m_legend->show();
    m_legend->raise();
}

void FolderSyncView::drawActions(QPainter& painter, const QRect& area, const FolderRow& row) const
{
    const int column = area.width() / 3;
    const QRect left(area.left(), area.top(), column, area.height());
    const QRect right(area.right() - column + 1, area.top(), column, area.height());
    ActionIcons icons = iconsOf(plan().actionOf(row.node));
    if (row.node->isFolder && icons.left == nullptr && icons.right == nullptr) {
        icons = iconsOf(plan().marksOf(row.node));
    }
    const auto draw = [&painter](const char* icon, const QRect& cell) {
        if (icon != nullptr) {
            const QRect place(cell.center().x() - scaledSize(iconSize) / 2, cell.center().y() - scaledSize(iconSize) / 2 + 1, scaledSize(iconSize),
                              scaledSize(iconSize));
            artIcon(QString::fromLatin1(icon)).paint(&painter, place);
        }
    };
    draw(icons.left, left);
    draw(icons.right, right);
    painter.setPen(palette().color(QPalette::Mid));
    painter.drawLine(left.right(), area.top(), left.right(), area.bottom());
    painter.drawLine(right.left(), area.top(), right.left(), area.bottom());
}

} // namespace chrono_compare
