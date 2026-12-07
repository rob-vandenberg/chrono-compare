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

#include "foldermerge/folder_merge_view.h"

#include "folders/folder_contents.h"
#include "folders/folder_command_ids.h"
#include "folders/folder_log_panel.h"
#include "folders/folder_session_record.h"
#include "foldermerge/merge_command_ids.h"
#include "foldermerge/merge_dialog.h"
#include "foldermerge/merge_filters.h"
#include "foldermerge/merge_legend.h"
#include "foldermerge/merge_session_record.h"
#include "foldermerge/merge_settings_tabs.h"
#include "foldermerge/merge_target_bar.h"
#include "foldermerge/text_file_merge.h"
#include "formats/file_format_library.h"
#include "frame/command_icon.h"
#include "frame/file_operation_options.h"
#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "remote/profile_browser.h"
#include "settings/program_scale.h"

#include <QFileDialog>
#include <QFutureWatcher>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QSettings>
#include <QTemporaryDir>
#include <QtConcurrentRun>

// --- Version ------------------------------------------------------------
// folder_merge_view.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Archives are merged as files
// v0.1.23: Every size follows the scale
// v0.0.15: Initial release

namespace chrono_compare {

using namespace folders;
using foldermerge::AutomaticMerge;
using foldermerge::MergeAction;
using foldermerge::MergePlan;
using foldermerge::MergeTarget;

namespace ids = folder_command_ids;
namespace own = merge_command_ids;

namespace {

constexpr int iconSize = 16;

const SessionViewRegistrar<FolderMergeView> registrar(
    SessionType::FolderMerge, [](QWidget* parent) { return createMergeSettingsTabs(parent); });

const char* iconOf(MergeAction action)
{
    switch (action) {
    case MergeAction::TakeLeft:
        return "merge-take-left";
    case MergeAction::TakeCenter:
        return "merge-take-center";
    case MergeAction::TakeRight:
        return "merge-take-right";
    case MergeAction::Delete:
        return "merge-delete";
    case MergeAction::Automatic:
        return "merge-automatic";
    case MergeAction::Manual:
        return "merge-manual";
    case MergeAction::None:
        break;
    }
    return nullptr;
}

// What was put together, and what could not be.
struct MergedTexts
{
    QList<operations::Action> copies;
    QStringList problems;
};

MergedTexts mergeTexts(const QList<AutomaticMerge>& merges, const std::shared_ptr<const QTemporaryDir>& folder,
                       const QHash<QString, bool>& overrides)
{
    MergedTexts result;
    FileFormatLibrary& library = FileFormatLibrary::instance();
    library.finderWhenLoaded();
    const FileFormatFinder formats(library.allFormats(), overrides);
    for (qsizetype i = 0; i < merges.size(); ++i) {
        const AutomaticMerge& merge = merges.at(i);
        const QString path = folder->filePath(QString::number(i));
        const FileError error =
            foldermerge::mergeTextFiles({merge.left, merge.center, merge.right, path}, formats, [] { return false; });
        if (!error.ok()) {
            result.problems.append(QStringLiteral("%1: %2").arg(merge.copy.relativePath, error.reason));
            continue;
        }
        operations::Action copy = merge.copy;
        copy.source = path;
        result.copies.append(copy);
    }
    return result;
}

} // namespace

FolderMergeView::FolderMergeView(FrameServices& services, QWidget* parent)
    : FolderCompareView(SessionType::FolderMerge, services, parent)
    , m_targetBar(new MergeTargetBar(services.settings()))
{
    m_display->tree().setCenter(33, [this](QPainter& painter, const QRect& area, const FolderRow& row) {
        drawAction(painter, area, row);
    });
    m_display->setPanel(m_targetBar);
    FolderPathBar& center = m_display->centerBar();
    center.setPlaceholder(tr("Enter ancestor here"));
    center.setMayBeEmpty(true);
    connect(&center, &FolderPathBar::pathEntered, this, [this] { pathsEntered(); });
    connect(&center, &FolderPathBar::browseRequested, this, [this] { browseFor(&BaseFolders::center); });
    connect(&center, &FolderPathBar::browseUsingProfileRequested, this,
            [this] { browseUsingProfileFor(&BaseFolders::center); });
    connect(m_targetBar, &MergeTargetBar::browseUsingProfileRequested, this,
            [this] { browseUsingProfileFor(&BaseFolders::output); });
    connect(&center, &FolderPathBar::upRequested, this, [this] { goUpIn({&BaseFolders::center}); });
    connect(m_targetBar, &MergeTargetBar::targetChosen, this,
            [this] { setTarget(m_targetBar->target(), m_targetBar->output()); });
    connect(m_targetBar, &MergeTargetBar::browseRequested, this, [this] { browseFor(&BaseFolders::output); });
    registerMergeCommands();
    registerFolderCommands();
    registerFilterCommands();
    showPanes();
}

// --- The session --------------------------------------------------------------

// An archive that is in several folders, and in the output, is taken from one of them as a whole.
FolderSettings FolderMergeView::comparisonSettings() const
{
    FolderSettings settings = FolderCompareView::comparisonSettings();
    settings.handling.archives = ArchiveHandling::AsFiles;
    return settings;
}

SessionRecord FolderMergeView::sessionRecord() const
{
    SessionRecord record = FolderCompareView::sessionRecord();
    storeMergeSettings(m_merge, record);
    return record;
}

void FolderMergeView::openRecord(const SessionRecord& record)
{
    m_merge = mergeSettingsOf(record);
    showPanes();
    FolderCompareView::openRecord(record);
}

void FolderMergeView::applyRecord(const SessionRecord& record)
{
    m_merge = mergeSettingsOf(record);
    const BaseFolders before = baseFolders();
    FolderCompareView::applyRecord(record);
    showPanes();
    const FolderSettings settings = folderSettingsOf(record);
    BaseFolders folders = baseFolders();
    folders.center = cleanFolder(settings.sides[index(Side::Center)].folder);
    folders.output = cleanFolder(settings.output.folder);
    if (folders.center != before.center) {
        setBaseFolders(folders);
    } else {
        setTarget(m_merge.target, folders.output);
    }
}

QString FolderMergeView::title() const
{
    const SessionRecord record = sessionRecord();
    if (!record.name.isEmpty()) {
        return record.name;
    }
    SessionRecord pair = record;
    pair.paths = record.paths.mid(0, 2);
    return sessionTitle(pair);
}

void FolderMergeView::fillFolderRecord(SessionRecord& record, const QString& left, const QString& right) const
{
    FolderSettings settings = m_settings;
    settings.sides[index(Side::Left)].folder = left;
    settings.sides[index(Side::Right)].folder = right;
    settings.view.statuses = StatusSet::all();
    settings.view.suppressFilters = false;
    storeFolderSettings(settings, record);
}

QList<StatusText> FolderMergeView::statusTexts() const
{
    const auto editing = [this](Side side) {
        const bool isTarget = (side == Side::Left && target() == MergeTarget::Left)
                           || (side == Side::Right && target() == MergeTarget::Right);
        return isTarget ? QString() : tr("Editing disabled");
    };
    QList<StatusText> texts = FolderCompareView::statusTexts();
    if (texts.at(1).text.isEmpty()) {
        texts[1].text = editing(Side::Left);
    }
    texts[4].text = editing(Side::Right);
    return texts;
}

// --- Folders -------------------------------------------------------------------

MergeTarget FolderMergeView::target() const
{
    // Another folder that is one of the two is that one.
    const BaseFolders folders = baseFolders();
    if (m_merge.target == MergeTarget::Other && !folders.output.isEmpty()) {
        if (folders.output == folders.left) {
            return MergeTarget::Left;
        }
        if (folders.output == folders.right) {
            return MergeTarget::Right;
        }
    }
    return m_merge.target;
}

QString FolderMergeView::outputFolder() const
{
    const BaseFolders folders = baseFolders();
    switch (target()) {
    case MergeTarget::Left:
        return folders.left;
    case MergeTarget::Right:
        return folders.right;
    case MergeTarget::Other:
        break;
    }
    return folders.output;
}

void FolderMergeView::setTarget(MergeTarget target, const QString& output)
{
    m_merge.target = target;
    m_settings.output.folder = cleanFolder(output);
    m_targetBar->show(target, m_settings.output.folder);
    m_display->tree().viewport()->update();
    emit commandsChanged();
    emit statusTextsChanged();
}

void FolderMergeView::onBaseFoldersShown()
{
    m_display->centerBar().setPath(baseFolders().center);
    m_targetBar->show(m_merge.target, baseFolders().output);
}

void FolderMergeView::pathsEntered()
{
    m_merge.target = m_targetBar->target();
    setBaseFolders({cleanFolder(m_display->pathBar(Side::Left).path()),
                    cleanFolder(m_display->pathBar(Side::Right).path()), cleanFolder(m_display->centerBar().path()),
                    cleanFolder(m_targetBar->output())});
    m_display->setFocus();
}

QString* FolderMergeView::folderOf(BaseFolders& folders, Side side) const
{
    return side == Side::Left ? &folders.left : (side == Side::Right ? &folders.right : &folders.center);
}

void FolderMergeView::setDroppedFolder(BaseFolders& folders, Side side, const QString& folder) const
{
    *folderOf(folders, side) = folder;
}

void FolderMergeView::browseFor(QString BaseFolders::*folder)
{
    BaseFolders folders = baseFolders();
    const QPointer<FolderMergeView> self(this);
    const QString chosen = QFileDialog::getExistingDirectory(this, tr("Browse for Folder"), folders.*folder);
    if (chosen.isEmpty() || !self) {
        return;
    }
    takeBrowsed(folder, chosen);
}

void FolderMergeView::browseUsingProfileFor(QString BaseFolders::*folder)
{
    ProfileBrowser::ask(ProfileBrowser::Mode::Folder, baseFolders().*folder, this,
                        [this, folder](const QString& chosen) { takeBrowsed(folder, chosen); });
}

void FolderMergeView::takeBrowsed(QString BaseFolders::*folder, const QString& chosen)
{
    BaseFolders folders = baseFolders();
    folders.*folder = cleanFolder(chosen);
    if (folder == &BaseFolders::output) {
        setTarget(MergeTarget::Other, folders.output);
    } else {
        setBaseFolders(folders);
    }
}

void FolderMergeView::goUpIn(const QList<QString BaseFolders::*>& which)
{
    BaseFolders folders = baseFolders();
    for (QString BaseFolders::*const folder : which) {
        folders.*folder = parentFolder(folders.*folder);
    }
    if (folders != baseFolders()) {
        setBaseFolders(folders);
    }
}

void FolderMergeView::showPanes()
{
    m_display->tree().setPanes(m_merge.showCenter ? QList<Side>{Side::Left, Side::Center, Side::Right}
                                                  : QList<Side>{Side::Left, Side::Right},
                               true);
    m_display->panesChanged();
}

// --- Opening --------------------------------------------------------------------

void FolderMergeView::openMergeSession(const BaseFolders& folders, SessionOrigin origin)
{
    SessionRecord record;
    record.type = SessionType::FolderMerge;
    FolderSettings settings = m_settings;
    settings.sides[index(Side::Left)].folder = folders.left;
    settings.sides[index(Side::Right)].folder = folders.right;
    settings.sides[index(Side::Center)].folder = folders.center;
    settings.output.folder = folders.output;
    settings.view.suppressFilters = false;
    storeFolderSettings(settings, record);
    storeMergeSettings(m_merge, record);
    services().openSession(record, origin, this);
}

// A file in its versions goes to a text merge, with its place in the output.
void FolderMergeView::openNode(const FolderNode& node)
{
    const auto pathOf = [this, &node](Side side) {
        return node.has(side) ? absolutePath({&node, side}) : QString();
    };
    const QString output = outputFolder();
    const Side named = node.has(Side::Left) ? Side::Left : (node.has(Side::Right) ? Side::Right : Side::Center);
    const QString relative = node.path(named);
    const QString outputPath = output.isEmpty() ? QString() : output + QLatin1Char('/') + relative;
    if (node.isFolder) {
        openMergeSession({pathOf(Side::Left), pathOf(Side::Right), pathOf(Side::Center), outputPath},
                         SessionOrigin::New);
        return;
    }
    const bool hasMerge = SessionViewRegistry::instance().isAvailable(SessionType::TextMerge);
    const bool isText = node.has(Side::Left) && node.has(Side::Right);
    if (!hasMerge || !isText) {
        // Without it, or with one version, two of them side by side.
        if (isText) {
            showMessage(tr("%1 is not available yet.").arg(sessionTypeCaption(SessionType::TextMerge)));
        }
        openPair(node.has(Side::Left) ? pathOf(Side::Left) : pathOf(Side::Center),
                 node.has(Side::Right) ? pathOf(Side::Right) : (node.has(Side::Left) ? pathOf(Side::Center) : QString()),
                 false);
        return;
    }
    SessionRecord record;
    record.type = SessionType::TextMerge;
    record.paths = {pathOf(Side::Left), pathOf(Side::Right), pathOf(Side::Center), outputPath};
    SessionView* child = services().openSession(record, SessionOrigin::Child, this);
    if (child != nullptr) {
        // What it saved may be in one of the versions.
        followChild(child, pathOf(Side::Left), pathOf(Side::Right));
    }
}

bool FolderMergeView::isDifference(const FolderNode& node) const
{
    const ItemStatus status = node.status[m_settings.view.ignoreUnimportant ? 1 : 0];
    return status != ItemStatus::Unchanged && !(status == ItemStatus::SameChange && m_settings.view.ignoreSameChanges)
        && FolderCompareView::isDifference(node);
}

void FolderMergeView::compareToOutput(const QString& folder)
{
    openSession(SessionType::FolderCompare, folder, outputFolder(), SessionOrigin::New);
}

// One folder for its side, or two or three for all of them.
void FolderMergeView::setSelectionAsBases()
{
    BaseFolders folders = baseFolders();
    const QList<Item> items = selectedItems();
    for (const Item& item : items) {
        if (!item.node->isFolder) {
            return;
        }
        *folderOf(folders, item.side) = absolutePath(item);
    }
    setBaseFolders(folders);
}

// --- Merging ---------------------------------------------------------------------

bool FolderMergeView::canChangeOutput() const
{
    const FileOperationRequests* requests = FileOperationRequests::instance();
    return requests != nullptr && !m_isMerging && !outputFolder().isEmpty() && m_summary.rows > 0;
}

MergePlan FolderMergeView::newPlan() const
{
    const bool includeHidden = m_settings.view.suppressFilters
                            || FileOperationOptions::load(services().settings()).includeHiddenItems;
    MergePlan::Options options;
    options.target = target();
    options.ignoreUnimportant = m_settings.view.ignoreUnimportant;
    options.takesPart = [includeHidden, view = m_settings.view](const FolderNode& node) {
        return includeHidden || isShown(node, view);
    };
    const BaseFolders folders = baseFolders();
    options.baseFolders[index(Side::Left)] = folders.left;
    options.baseFolders[index(Side::Right)] = folders.right;
    options.baseFolders[index(Side::Center)] = folders.center;
    options.output = outputFolder();
    return MergePlan(options);
}

bool FolderMergeView::readSelection(QHash<FolderRowKey, const FolderNode*>& nodes, QHash<FolderRowKey, SideMark>& sides)
{
    QSet<FolderRowKey> keys;
    QSet<FolderRowKey> open;
    for (const FolderRow& row : m_model.rows()) {
        const SideMark selected = m_selection.sidesOf(row);
        if (selected.any()) {
            keys.insert(row.key);
            sides.insert(row.key, selected);
            if (row.isOpen) {
                open.insert(row.key);
            }
        }
    }
    const QPointer<FolderMergeView> self(this);
    const FoldersRead read = readFoldersWhole(&m_comparison, keys, this);
    if (!self) {
        return false;
    }
    if (read == FoldersRead::Stopped) {
        m_log->add(tr("Nothing was done, because the folders were not read to the end."));
    }
    if (read != FoldersRead::Whole) {
        return false;
    }
    if (m_comparison.comparisonsLeft() > 0) {
        m_log->add(tr("Nothing was done, because files are still being compared."));
        showMessage(tr("Files are still being compared."));
        return false;
    }
    const QHash<FolderRowKey, const FolderNode*> found = findFolderNodes(m_comparison, keys);
    const QSet<const FolderNode*> selected(found.cbegin(), found.cend());
    // An open folder of which something inside is selected too stands for that alone.
    QSet<const FolderNode*> replaced;
    for (const FolderNode* node : selected) {
        for (const FolderNode* above = node->parent; above != nullptr; above = above->parent) {
            if (selected.contains(above) && open.contains(folderNodeKey(*above))) {
                replaced.insert(above);
            }
        }
    }
    for (auto each = found.cbegin(); each != found.cend(); ++each) {
        bool isInside = replaced.contains(each.value());
        for (const FolderNode* above = each.value()->parent; above != nullptr; above = above->parent) {
            isInside = isInside || (selected.contains(above) && !replaced.contains(above));
        }
        if (!isInside) {
            nodes.insert(each.key(), each.value());
        }
    }
    return true;
}

bool FolderMergeView::isConfirmed(const QString& title, const MergePlan& plan, bool ask)
{
    // Deleting is always asked.
    if (!ask && plan.totals().deletes == 0 && !plan.totals().doesNothing()) {
        return true;
    }
    const QPointer<FolderMergeView> self(this);
    const BaseFolders folders = baseFolders();
    const MergeTarget where = target();
    MergeDialog dialog(title, plan.totals(), outputFolder(), this);
    if (dialog.exec() != QDialog::Accepted || !self) {
        return false;
    }
    if (folders != baseFolders() || where != target()) {
        showMessage(tr("The folders are other ones by now, so nothing was done."));
        return false;
    }
    return true;
}

void FolderMergeView::tellWhatIsLeft(const MergePlan& plan)
{
    for (const QString& path : plan.conflicts()) {
        m_log->add(tr("Conflict, left to you: %1").arg(path));
    }
    for (const QString& path : plan.leftAlone()) {
        m_log->add(tr("Left alone, because it could not be compared: %1").arg(path));
    }
}

void FolderMergeView::mergeSelection()
{
    summarize();
    QHash<FolderRowKey, const FolderNode*> nodes;
    QHash<FolderRowKey, SideMark> sides;
    if (!canChangeOutput() || !readSelection(nodes, sides)) {
        return;
    }
    MergePlan plan = newPlan();
    for (const FolderNode* node : std::as_const(nodes)) {
        plan.addMerge(*node);
    }
    const FileOperationOptions options = FileOperationOptions::load(services().settings());
    if (isConfirmed(tr("Merge"), plan, options.confirmMerge)) {
        carryOut(tr("Merge"), plan);
    }
}

void FolderMergeView::copySelectionToOutput()
{
    summarize();
    QHash<FolderRowKey, const FolderNode*> nodes;
    QHash<FolderRowKey, SideMark> sides;
    if (!canChangeOutput() || !readSelection(nodes, sides)) {
        return;
    }
    MergePlan plan = newPlan();
    for (auto each = nodes.cbegin(); each != nodes.cend(); ++each) {
        const SideMark selected = sides.value(each.key());
        if (!selected.isSingle()) {
            continue;
        }
        plan.addCopy(*each.value(), selected.left ? Side::Left : (selected.right ? Side::Right : Side::Center));
    }
    const FileOperationOptions options = FileOperationOptions::load(services().settings());
    if (isConfirmed(tr("Copy to Output"), plan, options.confirmCopy)) {
        carryOut(tr("Copy to Output"), plan);
    }
}

// Texts are put together in a temporary folder first; from there they go the way of every other copy.
void FolderMergeView::carryOut(const QString& title, const MergePlan& plan)
{
    tellWhatIsLeft(plan);
    if (plan.automaticMerges().isEmpty()) {
        runActions(title, plan.actions(), nullptr);
        return;
    }
    m_isMerging = true;
    emit commandsChanged();
    auto* watcher = new QFutureWatcher<std::pair<MergedTexts, std::shared_ptr<const QTemporaryDir>>>(this);
    connect(watcher, &QFutureWatcherBase::finished, this,
            [this, watcher, title, actions = plan.actions(), folders = baseFolders(), where = target()] {
                const auto [merged, folder] = watcher->result();
                watcher->deleteLater();
                m_isMerging = false;
                for (const QString& problem : merged.problems) {
                    m_log->add(tr("Not merged, left to you: %1").arg(problem));
                }
                if (folders != baseFolders() || where != target()) {
                    m_log->add(tr("The folders are other ones by now, so nothing was done."));
                    emit commandsChanged();
                    return;
                }
                runActions(title, actions + merged.copies, folder);
            });
    watcher->setFuture(QtConcurrent::run([merges = plan.automaticMerges(), overrides = m_settings.formatOverrides] {
        std::shared_ptr<const QTemporaryDir> folder = std::make_shared<QTemporaryDir>();
        MergedTexts merged = mergeTexts(merges, folder, overrides);
        return std::pair(merged, folder);
    }));
}

void FolderMergeView::runActions(const QString& title, const QList<operations::Action>& actions,
                                 const std::shared_ptr<const void>& keptAlive)
{
    FileOperationRequests* requests = FileOperationRequests::instance();
    if (actions.isEmpty() || requests == nullptr) {
        emit commandsChanged();
        return;
    }
    FileOperationRequest request;
    request.baseFolders = {baseFolders().left, baseFolders().right, baseFolders().center};
    request.settings = m_settings;
    request.comparison = &m_comparison;
    request.view = this;
    request.options = &services().settings();
    answerTo(request);
    requests->runMerge(request, title, actions, keptAlive);
    emit commandsChanged();
}

// --- Commands ----------------------------------------------------------------------

void FolderMergeView::registerMergeCommands()
{
    add(own::merge, [this] { mergeSelection(); }, [this] { return canChangeOutput(); });
    add(own::copyToOutput, [this] { copySelectionToOutput(); }, [this] {
        const int sides = (m_summary.left > 0 ? 1 : 0) + (m_summary.right > 0 ? 1 : 0) + (m_summary.center > 0 ? 1 : 0);
        return canChangeOutput() && sides == 1;
    });
    m_handlers.insert(ids::setAsBase, {[this](bool) { setSelectionAsBases(); }, [this] {
                                           const bool only = m_summary.folders > 0 && m_summary.files == 0;
                                           const bool one = m_summary.left <= 1 && m_summary.right <= 1
                                                         && m_summary.center <= 1 && m_summary.sides > 0;
                                           return CommandState{.enabled = one,
                                                               .visible = only,
                                                               .caption = m_summary.sides > 1
                                                                            ? tr("Set as &Base Folders")
                                                                            : tr("Set as &Base Folder")};
                                       }});
    addToggle(own::ignoreSameChanges,
              [this](bool checked) { changeView([checked](ViewSettings& view) { view.ignoreSameChanges = checked; }); },
              [this] { return m_settings.view.ignoreSameChanges; });
    addToggle(own::centerPane,
              [this](bool checked) {
                  m_merge.showCenter = checked;
                  showPanes();
                  emit commandsChanged();
              },
              [this] { return m_merge.showCenter; });
}

void FolderMergeView::registerFolderCommands()
{
    add(own::browseCenter, [this] { browseFor(&BaseFolders::center); });
    add(own::browseOutput, [this] { browseFor(&BaseFolders::output); });
    add(ids::browseLeft, [this] { browseFor(&BaseFolders::left); });
    add(ids::browseRight, [this] { browseFor(&BaseFolders::right); });
    add(ids::upLeft, [this] { goUpIn({&BaseFolders::left}); });
    add(ids::upRight, [this] { goUpIn({&BaseFolders::right}); });
    add(own::upCenter, [this] { goUpIn({&BaseFolders::center}); }, [this] { return !baseFolders().center.isEmpty(); });
    add(own::upOutput, [this] { goUpIn({&BaseFolders::output}); }, [this] { return !baseFolders().output.isEmpty(); });
    const auto upAll = [this] {
        goUpIn({&BaseFolders::left, &BaseFolders::right, &BaseFolders::center, &BaseFolders::output});
    };
    add(ids::upBoth, upAll);
    const auto hasOutput = [this](QString BaseFolders::*folder) {
        return [this, folder] { return !(baseFolders().*folder).isEmpty() && !outputFolder().isEmpty(); };
    };
    add(own::compareLeft, [this] { compareToOutput(baseFolders().left); }, hasOutput(&BaseFolders::left));
    add(own::compareCenter, [this] { compareToOutput(baseFolders().center); }, hasOutput(&BaseFolders::center));
    add(own::compareRight, [this] { compareToOutput(baseFolders().right); }, hasOutput(&BaseFolders::right));
    add(own::mergeParents, [this] {
        const BaseFolders folders = baseFolders();
        openMergeSession({parentFolder(folders.left), parentFolder(folders.right), parentFolder(folders.center),
                          parentFolder(folders.output)},
                         SessionOrigin::New);
    }, [this] { return baseFolders() != BaseFolders{}; });
}

void FolderMergeView::showMergeFilter(MergeDisplayFilter filter)
{
    changeView([filter](ViewSettings& view) { view.statuses = statusesOf(filter); });
}

bool FolderMergeView::isShowingMerge(MergeDisplayFilter filter) const
{
    return m_settings.view.statuses == statusesOf(filter);
}

void FolderMergeView::registerFilterCommands()
{
    for (const MergeFilterChoice& choice : mergeFilterChoices()) {
        addToggle(choice.commandId(),
                  [this, filter = choice.filter, isOfChanges = choice.isOfChanges()](bool) {
                      if (isOfChanges) {
                          m_lastChanges = filter;
                      }
                      showMergeFilter(filter);
                  },
                  [this, filter = choice.filter] { return isShowingMerge(filter); });
    }
    m_handlers.insert(own::changes, {[this](bool) { showMergeFilter(m_lastChanges); }, [this] {
                                         CommandState state;
                                         for (const MergeFilterChoice& choice : mergeFilterChoices()) {
                                             const bool isShown = choice.isOfChanges() && isShowingMerge(choice.filter);
                                             if (isShown || choice.filter == m_lastChanges) {
                                                 state.caption = commandText(choice.caption);
                                                 state.iconName = QString::fromLatin1(choice.icon);
                                             }
                                             if (isShown) {
                                                 state.checked = true;
                                                 break;
                                             }
                                         }
                                         return state;
                                     }});
}

void FolderMergeView::fillCommandMenu(const QString& id, QMenu& menu)
{
    if (id != own::changes) {
        FolderCompareView::fillCommandMenu(id, menu);
        return;
    }
    for (const MergeFilterChoice& choice : mergeFilterChoices()) {
        if (!choice.isOfChanges()) {
            continue;
        }
        QAction* action = menu.addAction(artIcon(QString::fromLatin1(choice.icon)), commandText(choice.caption));
        action->setCheckable(true);
        action->setChecked(isShowingMerge(choice.filter));
        connect(action, &QAction::triggered, this,
                [this, command = choice.commandId()] { runCommand(command, true); });
    }
}

void FolderMergeView::showInfo()
{
    const FolderNode* root = m_comparison.root();
    if (root == nullptr) {
        return;
    }
    MergePlan::Options options;
    options.target = target();
    options.ignoreUnimportant = m_settings.view.ignoreUnimportant;
    options.takesPart = [](const FolderNode& node) { return !node.isExcluded(); };
    MergePlan plan(options);
    for (const auto& child : root->children) {
        plan.addMerge(*child);
    }
    const FolderStatistics numbers = statistics(*root, m_settings.view);
    QStringList texts;
    const std::pair<QString, Side> sides[]{{tr("Left"), Side::Left}, {tr("Center"), Side::Center},
                                           {tr("Right"), Side::Right}};
    for (const auto& [caption, side] : sides) {
        const SideStatistics& counted = numbers.sides[index(side)];
        texts.append(tr("%1: %2 file(s), %3 folder(s), %4")
                         .arg(caption, QLocale().toString(counted.files), QLocale().toString(counted.folders),
                              shortSizeText(counted.bytes)));
    }
    texts.append(mergeTotalsTexts(plan.totals()));
    QMessageBox box(QMessageBox::Information, tr("Folder Merge Info"), texts.join(QLatin1Char('\n')), QMessageBox::Ok,
                    this);
    box.setTextFormat(Qt::PlainText);
    box.exec();
}

void FolderMergeView::showLegend()
{
    if (!m_legend) {
        m_legend = new MergeLegend(FolderColorScheme::load(services().settings(), palette()), this);
    }
    m_legend->show();
    m_legend->raise();
}

void FolderMergeView::drawAction(QPainter& painter, const QRect& area, const FolderRow& row) const
{
    MergeAction action = mergeActionOf(*row.node, target(), m_settings.view.ignoreUnimportant);
    if (row.node->isFolder && row.node->summary != nullptr) {
        // A folder only shows that a person is needed inside.
        const auto& files = row.node->summary->files[m_settings.view.ignoreUnimportant ? 1 : 0];
        if (files[index(ItemStatus::Conflict)] > 0) {
            action = MergeAction::Manual;
        } else if (row.node->sidesPresent() == 3 || !row.node->hasCenterSide) {
            action = row.node->isOrphan() ? action : MergeAction::None;
        }
    }
    if (const char* icon = iconOf(action)) {
        artIcon(QString::fromLatin1(icon))
            .paint(&painter, area.center().x() - scaledSize(iconSize) / 2, area.center().y() - scaledSize(iconSize) / 2 + 1, scaledSize(iconSize),
                   scaledSize(iconSize));
    }
}

} // namespace chrono_compare
