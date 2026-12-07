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

#include "folders/folder_file_operations.h"

#include "places/archive_types.h"

#include "files/backup_options.h"
#include "folders/folder_contents.h"
#include "folders/folder_view.h"
#include "folders/sync_prompts.h"
#include "folders/synchronize_dialog.h"
#include "foldersync/sync_plan.h"
#include "frame/file_operation_options.h"
#include "operations/attributes_dialog.h"
#include "operations/delete_dialog.h"
#include "operations/folder_target_dialog.h"
#include "operations/new_folder_dialog.h"
#include "operations/operation_runner.h"
#include "operations/rename_dialog.h"
#include "operations/side_operation_dialog.h"
#include "operations/touch_dialog.h"

#include <QCoreApplication>

#include <memory>

// --- Version ------------------------------------------------------------
// folder_file_operations.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Archives as folders
// v0.0.15: Prompts are asked; folders that are not whole are left alone
// v0.0.13: Initial release

namespace chrono_compare {

using namespace folders;
using foldersync::isUsablePath;
using foldersync::SyncPlan;
using foldersync::SyncPreset;
using operations::Action;
using operations::ActionKind;
using operations::OperationItem;
using operations::OperationRequest;
using operations::OperationRunner;
using operations::SelectionSummary;

namespace {

constexpr int mostRecentFolders = 20;
constexpr const char* recentFoldersKey = "file-operations/recent-folders";
constexpr const char* structureKey = "file-operations/folder-structure";
constexpr const char* useTrashKey = "file-operations/use-trash";
constexpr const char* lastTouchKey = "file-operations/last-touch";
constexpr const char* startWithLastTouchKey = "file-operations/start-with-last-touch";

Side otherSide(Side side)
{
    return side == Side::Left ? Side::Right : Side::Left;
}

QString absolutePath(const QString& base, const QByteArray& path)
{
    const QString relative = QString::fromUtf8(path);
    if (relative.isEmpty()) {
        return base;
    }
    return base.endsWith(QLatin1Char('/')) ? base + relative : base + QLatin1Char('/') + relative;
}

// A snapshot only lists its files.
bool isSnapshot(const FileOperationRequest& request, Side side)
{
    return request.baseFolders[index(side)].endsWith(places::snapshotExtension(), Qt::CaseInsensitive);
}

bool isEditable(const FileOperationRequest& request, Side side)
{
    return !isSnapshot(request, side) && !request.baseFolders[index(side)].isEmpty() && !request.settings.sides[index(side)].disableEditing;
}

// The items of a side that may not change are not selected there.
FileOperationRequest onlyEditable(FileOperationRequest request)
{
    QList<FileOperationItem> kept;
    for (FileOperationItem item : std::as_const(request.items)) {
        for (const Side side : {Side::Left, Side::Right}) {
            item.selected[index(side)] = item.selected[index(side)] && isEditable(request, side);
        }
        if (item.selected[index(Side::Left)] || item.selected[index(Side::Right)]) {
            kept.append(item);
        }
    }
    request.items = kept;
    return request;
}

operations::FileOperationSettings settingsFrom(const FileOperationOptions& options)
{
    operations::FileOperationSettings settings;
    settings.confirmCopy = options.confirmCopy;
    settings.confirmMove = options.confirmMove;
    settings.confirmReadOnly = options.confirmReadOnly;
    settings.confirmOverwritingNewer = options.confirmOverwritingNewer;
    settings.confirmReplacingDuringMove = options.confirmReplacingInMove;
    settings.confirmContentCompare = options.confirmContentCompare;
    settings.confirmDelete = options.confirmDelete;
    settings.requireSideInDelete = options.requireSideInDelete;
    settings.confirmMerge = options.confirmMerge;
    settings.includeHiddenByDefault = options.includeHiddenItems;
    settings.synchronize = options.synchronize == SynchronizeConfirmation::YesToAll
                             ? operations::SynchronizeConfirmations::YesToAll
                         : options.synchronize == SynchronizeConfirmation::NoToAll
                             ? operations::SynchronizeConfirmations::NoToAll
                             : operations::SynchronizeConfirmations::Prompt;
    return settings;
}

// Of the items that are selected on one of the sides.
SelectionSummary summaryOf(const FileOperationRequest& request, std::optional<Side> onlySide = std::nullopt)
{
    SelectionSummary summary;
    for (const FileOperationItem& item : request.items) {
        if (onlySide && !item.selected[index(*onlySide)]) {
            continue;
        }
        ++(item.isFolder ? summary.folders : summary.files);
        const QByteArray& path = item.paths[index(onlySide.value_or(item.present[index(Side::Left)] ? Side::Left
                                                                                                  : Side::Right))];
        summary.onlyName = QString::fromUtf8(path).section(QLatin1Char('/'), -1);
    }
    if (summary.files + summary.folders != 1) {
        summary.onlyName.clear();
    }
    return summary;
}

// The paths of all that is shown in a folder, as if it and all in it were open.
void collectShown(const FolderNode& folder, const FileOperationRequest& request, QSet<QString>& paths,
                  QSet<QString>& unreadable)
{
    if (folder.isFolder && folder.scanState != ScanState::Scanned) {
        for (const Side side : {Side::Left, Side::Right}) {
            if (folder.has(side)) {
                unreadable.insert(absolutePath(request.baseFolders[index(side)], folder.pathOnDisk(side)));
            }
        }
        return;
    }
    for (const auto& child : folder.children) {
        if (!isShown(*child, request.settings.view)) {
            continue;
        }
        const bool isRead = !child->isFolder || child->scanState == ScanState::Scanned;
        for (const Side side : {Side::Left, Side::Right}) {
            if (child->has(side) && isRead) {
                paths.insert(absolutePath(request.baseFolders[index(side)], child->pathOnDisk(side)));
            }
        }
        collectShown(*child, request, paths, unreadable);
    }
}

// The archives that are folders now, the line itself included.
void collectOpenedArchives(const FolderNode& node, const FileOperationRequest& request, QSet<QString>& paths)
{
    if (!node.isFolder) {
        return;
    }
    for (const Side side : {Side::Left, Side::Right}) {
        if (node.has(side) && node.entry(side)->isArchive) {
            paths.insert(absolutePath(request.baseFolders[index(side)], node.pathOnDisk(side)));
        }
    }
    for (const auto& child : node.children) {
        collectOpenedArchives(*child, request, paths);
    }
}

// What changed in an archive changed the archive too.
void addFoldersOfArchives(const QString& path, QSet<QString>& folders)
{
    for (qsizetype slash = path.indexOf(QLatin1Char('/'), 1); slash > 0; slash = path.indexOf(QLatin1Char('/'), slash + 1)) {
        const QString prefix = path.first(slash);
        if (places::isArchiveName(prefix.mid(prefix.lastIndexOf(QLatin1Char('/')) + 1))) {
            folders.insert(prefix.first(prefix.lastIndexOf(QLatin1Char('/'))));
        }
    }
}

QString folderOf(const QString& path)
{
    return path.first(std::max<qsizetype>(path.lastIndexOf(QLatin1Char('/')), 0));
}

} // namespace

bool FolderFileOperations::isAvailable(const FileOperationRequest& request) const
{
    const FileOperationSelection& selection = request.selection;
    const bool left = selection.left > 0;
    const bool right = selection.right > 0;
    const bool editLeft = isEditable(request, Side::Left);
    const bool editRight = isEditable(request, Side::Right);
    const bool hasLeft = !request.baseFolders[index(Side::Left)].isEmpty() && !isSnapshot(request, Side::Left);
    const bool hasRight = !request.baseFolders[index(Side::Right)].isEmpty() && !isSnapshot(request, Side::Right);
    switch (request.operation) {
    case FileOperation::CopyToRight:
        return left && editRight && hasLeft;
    case FileOperation::CopyToLeft:
        return right && editLeft && hasRight;
    case FileOperation::CopyToSide:
        return (left && editRight && hasLeft) || (right && editLeft && hasRight);
    case FileOperation::MoveToRight:
        return left && editLeft && editRight;
    case FileOperation::MoveToLeft:
        return right && editLeft && editRight;
    case FileOperation::MoveToSide:
    case FileOperation::Exchange:
        return (left || right) && editLeft && editRight;
    case FileOperation::CopyToFolder:
        return left != right && (left ? hasLeft : hasRight);
    case FileOperation::MoveToFolder:
        return left != right && (left ? editLeft : editRight);
    case FileOperation::Delete:
    case FileOperation::Rename:
    case FileOperation::Attributes:
    case FileOperation::Touch:
        return (left && editLeft) || (right && editRight);
    case FileOperation::NewFolder:
        return (request.newFolderSides[index(Side::Left)] && editLeft)
            || (request.newFolderSides[index(Side::Right)] && editRight);
    case FileOperation::UpdateRight:
    case FileOperation::MirrorToRight:
        return (left || right) && hasLeft && editRight;
    case FileOperation::UpdateLeft:
    case FileOperation::MirrorToLeft:
        return (left || right) && hasRight && editLeft;
    case FileOperation::UpdateBoth:
        return (left || right) && editLeft && editRight;
    }
    return false;
}

void FolderFileOperations::run(const FileOperationRequest& request)
{
    if (!isAvailable(request)) {
        return;
    }
    switch (request.operation) {
    case FileOperation::CopyToRight:
        return copyOrMove(request, false, Side::Right);
    case FileOperation::CopyToLeft:
        return copyOrMove(request, false, Side::Left);
    case FileOperation::CopyToSide:
        return copyOrMove(request, false, std::nullopt);
    case FileOperation::MoveToRight:
        return copyOrMove(request, true, Side::Right);
    case FileOperation::MoveToLeft:
        return copyOrMove(request, true, Side::Left);
    case FileOperation::MoveToSide:
        return copyOrMove(request, true, std::nullopt);
    case FileOperation::Exchange:
        return exchange(request);
    case FileOperation::CopyToFolder:
        return copyOrMoveToFolder(request, false);
    case FileOperation::MoveToFolder:
        return copyOrMoveToFolder(request, true);
    case FileOperation::Delete:
        return deleteItems(onlyEditable(request));
    case FileOperation::Rename:
        return rename(onlyEditable(request));
    case FileOperation::Attributes:
        return changeAttributes(onlyEditable(request));
    case FileOperation::Touch:
        return touch(onlyEditable(request));
    case FileOperation::NewFolder:
        return makeNewFolder(request);
    case FileOperation::UpdateRight:
    case FileOperation::UpdateLeft:
    case FileOperation::UpdateBoth:
    case FileOperation::MirrorToRight:
    case FileOperation::MirrorToLeft:
        return synchronize(request);
    }
}

QList<OperationItem> FolderFileOperations::itemsOf(const FileOperationRequest& request) const
{
    QList<OperationItem> items;
    for (const FileOperationItem& item : request.items) {
        const QByteArray& left = item.paths[index(Side::Left)];
        const QByteArray& right = item.paths[index(Side::Right)];
        if (!isUsablePath(left) || !isUsablePath(right)) {
            request.log(tr("Left alone, because its name is not valid UTF-8: %1")
                            .arg(QString::fromUtf8(item.present[index(Side::Left)] ? left : right)));
            continue;
        }
        OperationItem converted;
        converted.leftPath = absolutePath(request.baseFolders[index(Side::Left)], left);
        converted.rightPath = absolutePath(request.baseFolders[index(Side::Right)], right);
        converted.leftSelected = item.selected[index(Side::Left)];
        converted.rightSelected = item.selected[index(Side::Right)];
        converted.relativePath = QString::fromUtf8(converted.leftSelected ? left : right);
        converted.isOpenFolder = item.isOpen;
        items.append(converted);
    }
    return operations::effectiveSelection(items);
}

OperationRequest FolderFileOperations::newOperation(const FileOperationRequest& request, const QString& title) const
{
    OperationRequest operation;
    operation.title = title;
    operation.settings = settingsFrom(FileOperationOptions::load(*request.options));
    operation.backup = loadBackupSettings(*request.options);
    operation.useTrash = request.options->value(QLatin1String(useTrashKey), true).toBool();
    operation.followLinks = request.settings.handling.followLinks;
    operation.touchAfterUpload = request.settings.handling.touchLocalFilesAfterUpload;
    if (request.settings.handling.archives == ArchiveHandling::AsFolders) {
        operation.isArchiveOpened = [](const QString& path) {
            return places::isArchiveName(path.mid(path.lastIndexOf(QLatin1Char('/')) + 1));
        };
    } else {
        QSet<QString> opened;
        for (const FileOperationItem& item : request.items) {
            if (item.node == nullptr) {
                continue;
            }
            collectOpenedArchives(*item.node, request, opened);
        }
        if (!opened.isEmpty()) {
            operation.isArchiveOpened = [opened](const QString& path) { return opened.contains(path); };
        }
    }
    return operation;
}

// --- Copy, move and exchange ---------------------------------------------------

void FolderFileOperations::copyOrMove(const FileOperationRequest& request, bool moves, std::optional<Side> to)
{
    const FileOperationOptions options = FileOperationOptions::load(*request.options);
    bool includeHidden = options.includeHiddenItems;
    Side target = to.value_or(Side::Right);
    if (!to || (moves ? options.confirmMove : options.confirmCopy)) {
        operations::SideOperationDialog::Setup setup;
        setup.operation = moves ? operations::SideOperation::Move : operations::SideOperation::Copy;
        setup.selection = summaryOf(request, to ? std::optional(otherSide(*to)) : std::nullopt);
        setup.leftFolder = request.baseFolders[index(Side::Left)];
        setup.rightFolder = request.baseFolders[index(Side::Right)];
        setup.toSide = to;
        setup.includeHidden = includeHidden;
        operations::SideOperationDialog dialog(setup, request.view);
        if (dialog.exec() != QDialog::Accepted || !request.view) {
            return;
        }
        target = dialog.targetSide();
        includeHidden = dialog.includeHidden();
    }
    if (!isEditable(request, target) || (moves && !isEditable(request, otherSide(target)))) {
        request.log(tr("Editing is disabled on that side."));
        return;
    }
    const bool toLeft = target == Side::Left;
    OperationRequest operation = newOperation(request, moves ? (toLeft ? tr("Move to Left") : tr("Move to Right"))
                                                             : (toLeft ? tr("Copy to Left") : tr("Copy to Right")));
    operation.actions = operations::actionsToSide(moves ? ActionKind::Move : ActionKind::Copy, itemsOf(request),
                                                  otherSide(target));
    start(request, operation, includeHidden);
}

void FolderFileOperations::exchange(const FileOperationRequest& request)
{
    const FileOperationOptions options = FileOperationOptions::load(*request.options);
    bool includeHidden = options.includeHiddenItems;
    if (options.confirmMove) {
        operations::SideOperationDialog::Setup setup;
        setup.operation = operations::SideOperation::Exchange;
        setup.selection = summaryOf(request);
        setup.leftFolder = request.baseFolders[index(Side::Left)];
        setup.rightFolder = request.baseFolders[index(Side::Right)];
        setup.includeHidden = includeHidden;
        operations::SideOperationDialog dialog(setup, request.view);
        if (dialog.exec() != QDialog::Accepted || !request.view) {
            return;
        }
        includeHidden = dialog.includeHidden();
    }
    OperationRequest operation = newOperation(request, tr("Exchange"));
    operation.actions = operations::exchangeActions(itemsOf(request));
    start(request, operation, includeHidden);
}

void FolderFileOperations::copyOrMoveToFolder(const FileOperationRequest& request, bool moves)
{
    QSettings& settings = *request.options;
    const Side from = request.selection.left > 0 ? Side::Left : Side::Right;
    QStringList recent = settings.value(QLatin1String(recentFoldersKey)).toStringList();
    operations::FolderTargetDialog::Setup setup;
    setup.moves = moves;
    setup.selection = summaryOf(request, from);
    setup.baseFolder = request.baseFolders[index(from)];
    setup.recentFolders = recent;
    const int structure = settings.value(QLatin1String(structureKey), 0).toInt();
    setup.structure = structure >= 0 && structure <= 2 ? operations::FolderStructure(structure)
                                                       : operations::FolderStructure::KeepRelative;
    setup.includeHidden = FileOperationOptions::load(settings).includeHiddenItems;
    operations::FolderTargetDialog dialog(setup, request.view);
    if (dialog.exec() != QDialog::Accepted || !request.view) {
        return;
    }
    recent.removeAll(dialog.folder());
    recent.prepend(dialog.folder());
    settings.setValue(QLatin1String(recentFoldersKey), recent.mid(0, mostRecentFolders));
    settings.setValue(QLatin1String(structureKey), static_cast<int>(dialog.structure()));
    OperationRequest operation = newOperation(request, moves ? tr("Move to Folder") : tr("Copy to Folder"));
    operation.actions = operations::actionsToFolder(moves ? ActionKind::Move : ActionKind::Copy, itemsOf(request),
                                                    from, dialog.folder(), dialog.structure());
    start(request, operation, dialog.includeHidden());
}

// --- Delete --------------------------------------------------------------------

void FolderFileOperations::deleteItems(const FileOperationRequest& request)
{
    const FileOperationOptions options = FileOperationOptions::load(*request.options);
    OperationRequest operation = newOperation(request, tr("Delete"));
    bool includeHidden = options.includeHiddenItems;
    bool left = true;
    bool right = true;
    if (options.confirmDelete) {
        operations::DeleteDialog::Setup setup;
        setup.selection = summaryOf(request);
        for (const FileOperationItem& item : request.items) {
            setup.leftItems += item.selected[index(Side::Left)] ? 1 : 0;
            setup.rightItems += item.selected[index(Side::Right)] ? 1 : 0;
        }
        setup.leftFolder = request.baseFolders[index(Side::Left)];
        setup.rightFolder = request.baseFolders[index(Side::Right)];
        setup.requireSide = options.requireSideInDelete;
        setup.useTrash = operation.useTrash;
        setup.includeHidden = includeHidden;
        operations::DeleteDialog dialog(setup, request.view);
        if (dialog.exec() != QDialog::Accepted || !request.view) {
            return;
        }
        left = dialog.left();
        right = dialog.right();
        includeHidden = dialog.includeHidden();
        operation.useTrash = dialog.useTrash();
        request.options->setValue(QLatin1String(useTrashKey), operation.useTrash);
    }
    operation.actions = operations::deleteActions(itemsOf(request), left, right);
    start(request, operation, includeHidden);
}

// --- Rename, attributes, touch, new folder ---------------------------------------

void FolderFileOperations::rename(const FileOperationRequest& request)
{
    QStringList paths;
    QStringList names;
    for (const FileOperationItem& item : request.items) {
        for (const Side side : {Side::Left, Side::Right}) {
            const QByteArray& path = item.paths[index(side)];
            if (!item.selected[index(side)] || !isUsablePath(path)) {
                continue;
            }
            paths.append(absolutePath(request.baseFolders[index(side)], path));
            const QString name = paths.last().section(QLatin1Char('/'), -1);
            if (!names.contains(name)) {
                names.append(name);
            }
        }
    }
    if (paths.isEmpty()) {
        return;
    }
    operations::RenameDialog dialog(names, request.view);
    if (dialog.exec() != QDialog::Accepted || !request.view) {
        return;
    }
    QHash<QString, QString> newNames;
    for (qsizetype i = 0; i < names.size(); ++i) {
        newNames.insert(names.at(i), dialog.newNames().value(i, names.at(i)));
    }
    QStringList targets;
    for (const QString& path : std::as_const(paths)) {
        targets.append(newNames.value(path.section(QLatin1Char('/'), -1)));
    }
    OperationRequest operation = newOperation(request, tr("Rename"));
    operation.actions = operations::renameActions(paths, targets);
    // What lies deepest first, so that the paths of the others stay true.
    std::stable_sort(operation.actions.begin(), operation.actions.end(), [](const Action& first, const Action& second) {
        return first.source.count(QLatin1Char('/')) > second.source.count(QLatin1Char('/'));
    });
    if (!operation.actions.isEmpty()) {
        startRunning(request, operation);
    }
}

void FolderFileOperations::changeAttributes(const FileOperationRequest& request)
{
    QList<quint32> modes;
    for (const FileOperationItem& item : request.items) {
        for (const Side side : {Side::Left, Side::Right}) {
            if (item.selected[index(side)] && item.node != nullptr && item.node->has(side)) {
                modes.append(item.node->entry(side)->mode);
            }
        }
    }
    operations::AttributesDialog dialog(summaryOf(request), modes, request.view);
    if (dialog.exec() != QDialog::Accepted || !request.view) {
        return;
    }
    OperationRequest operation = newOperation(request, tr("Attributes"));
    operation.actions = operations::permissionActions(itemsOf(request), dialog.permissionsToSet(),
                                                      dialog.permissionsToClear());
    startRunning(request, operation);
}

void FolderFileOperations::touch(const FileOperationRequest& request)
{
    QSettings& settings = *request.options;
    operations::TouchDialog::Setup setup;
    setup.selection = summaryOf(request);
    setup.hasOtherSide = request.selection.anyPair;
    setup.startWithLastTouch = settings.value(QLatin1String(startWithLastTouchKey), false).toBool();
    setup.lastTouch = settings.value(QLatin1String(lastTouchKey)).toDateTime();
    operations::TouchDialog dialog(setup, request.view);
    if (dialog.exec() != QDialog::Accepted || !request.view) {
        return;
    }
    settings.setValue(QLatin1String(startWithLastTouchKey), dialog.startsWithLastTouch());
    const std::optional<QDateTime> time = dialog.time();
    if (time) {
        settings.setValue(QLatin1String(lastTouchKey), *time);
    }
    OperationRequest operation = newOperation(request, tr("Touch"));
    FileOperationRequest touched = request;
    if (!time) {
        touched.items.removeIf([](const FileOperationItem& item) {
            return !item.present[index(Side::Left)] || !item.present[index(Side::Right)];
        });
    }
    operation.actions = operations::touchActions(itemsOf(touched), time);
    startRunning(request, operation);
}

void FolderFileOperations::makeNewFolder(const FileOperationRequest& request)
{
    QStringList parents;
    for (const Side side : {Side::Left, Side::Right}) {
        const QByteArray& parent = request.newFolderParents[index(side)];
        if (request.newFolderSides[index(side)] && isEditable(request, side) && isUsablePath(parent)) {
            parents.append(absolutePath(request.baseFolders[index(side)], parent));
        }
    }
    if (parents.isEmpty()) {
        return;
    }
    operations::NewFolderDialog dialog(parents, request.view);
    if (dialog.exec() != QDialog::Accepted || !request.view) {
        return;
    }
    OperationRequest operation = newOperation(request, tr("New Folder"));
    operation.actions = operations::newFolderActions(dialog.paths());
    startRunning(request, operation);
}

// --- Synchronize -----------------------------------------------------------------

void FolderFileOperations::synchronize(const FileOperationRequest& request)
{
    SyncPreset preset = SyncPreset::UpdateBoth;
    QString title = tr("Update Both");
    switch (request.operation) {
    case FileOperation::UpdateRight:
        preset = SyncPreset::UpdateRight;
        title = tr("Update Right");
        break;
    case FileOperation::UpdateLeft:
        preset = SyncPreset::UpdateLeft;
        title = tr("Update Left");
        break;
    case FileOperation::MirrorToRight:
        preset = SyncPreset::MirrorToRight;
        title = tr("Mirror to Right");
        break;
    case FileOperation::MirrorToLeft:
        preset = SyncPreset::MirrorToLeft;
        title = tr("Mirror to Left");
        break;
    default:
        break;
    }
    QSet<FolderRowKey> keys;
    QSet<FolderRowKey> openFolders;
    for (const FileOperationItem& item : request.items) {
        keys.insert(item.key);
        if (item.isOpen) {
            openFolders.insert(item.key);
        }
    }
    if (!readWhole(request, keys)) {
        return;
    }
    const FileOperationOptions options = FileOperationOptions::load(*request.options);
    const bool includeHidden = options.includeHiddenItems || request.settings.view.suppressFilters;
    SyncPlan::Options plan;
    plan.rules = rulesOf(preset);
    plan.ignoreUnimportant = request.settings.view.ignoreUnimportant;
    plan.leftFolder = request.baseFolders[index(Side::Left)];
    plan.rightFolder = request.baseFolders[index(Side::Right)];
    plan.takesPart = [includeHidden, view = request.settings.view](const FolderNode& node) {
        return includeHidden || isShown(node, view);
    };
    SyncPlan sync(plan);
    const QHash<FolderRowKey, const FolderNode*> nodes = findFolderNodes(*request.comparison, keys);
    const QSet<const FolderNode*> selected(nodes.cbegin(), nodes.cend());
    // An open folder of which something inside is selected too stands for that alone.
    QSet<const FolderNode*> replaced;
    for (const FolderNode* node : selected) {
        for (const FolderNode* above = node->parent; above != nullptr; above = above->parent) {
            if (selected.contains(above) && openFolders.contains(folderNodeKey(*above))) {
                replaced.insert(above);
            }
        }
    }
    QSet<const FolderNode*> taken = selected;
    taken.subtract(replaced);
    for (const FileOperationItem& item : request.items) {
        const FolderNode* node = nodes.value(item.key);
        if (node == nullptr || !taken.contains(node)) {
            continue;
        }
        bool isInsideTaken = false;
        for (const FolderNode* above = node->parent; above != nullptr; above = above->parent) {
            isInsideTaken = isInsideTaken || taken.contains(above);
        }
        if (!isInsideTaken) {
            sync.add(*node);
        }
    }
    SynchronizeDialog dialog(title, sync.totals(), request.view);
    if (dialog.exec() != QDialog::Accepted || !request.view) {
        return;
    }
    const std::optional<QList<Action>> decided =
        askSyncPrompts(sync.prompts(),
                       {options.synchronize, isEditable(request, Side::Left), isEditable(request, Side::Right),
                        request.log},
                       request.view);
    if (!decided || !request.view) {
        return;
    }
    for (const QString& path : sync.leftAlone()) {
        request.log(tr("Left alone, because it could not be compared: %1").arg(path));
    }
    OperationRequest operation = newOperation(request, title);
    operation.actions = sync.actions() + *decided;
    operation.isSynchronization = true;
    startRunning(request, operation);
}

// --- Running ---------------------------------------------------------------------

bool FolderFileOperations::readWhole(const FileOperationRequest& request, const QSet<FolderRowKey>& keys)
{
    if (!request.comparison) {
        return false;
    }
    switch (readFoldersWhole(request.comparison, keys, request.view)) {
    case FoldersRead::Whole:
        return !request.view.isNull();
    case FoldersRead::Stopped:
        request.log(tr("Nothing was done, because the folders were not read to the end."));
        break;
    case FoldersRead::Cancelled:
        break;
    }
    return false;
}

void FolderFileOperations::start(const FileOperationRequest& request, OperationRequest operation, bool includeHidden)
{
    if (!includeHidden && !request.settings.view.suppressFilters) {
        QSet<FolderRowKey> folderKeys;
        for (const FileOperationItem& item : request.items) {
            if (item.isFolder) {
                folderKeys.insert(item.key);
            }
        }
        if (!folderKeys.isEmpty()) {
            if (!readWhole(request, folderKeys)) {
                return;
            }
            auto shown = std::make_shared<QSet<QString>>();
            QSet<QString> unreadable;
            const QHash<FolderRowKey, const FolderNode*> folders = findFolderNodes(*request.comparison, folderKeys);
            for (const FolderNode* folder : folders) {
                collectShown(*folder, request, *shown, unreadable);
            }
            // What is in them is not known, so they are not empty either.
            for (const QString& path : std::as_const(unreadable)) {
                request.log(tr("Left alone, because the folder could not be read: %1").arg(path));
            }
            operation.actions.removeIf([&unreadable](const Action& action) {
                return unreadable.contains(action.source) || unreadable.contains(action.target);
            });
            operation.filter = [shown](const operations::ContainedItem& item) { return shown->contains(item.path); };
        }
    }
    if (!operation.actions.isEmpty() && request.view) {
        startRunning(request, operation);
    }
}

void FolderFileOperations::runSynchronization(const FileOperationRequest& request, const QString& title,
                                              const QList<Action>& actions, bool useTrash)
{
    OperationRequest operation = newOperation(request, title);
    operation.actions = actions;
    operation.useTrash = useTrash;
    operation.isSynchronization = true;
    startRunning(request, operation);
}

// Every question is asked: an output is never changed without the person's word.
void FolderFileOperations::runMerge(const FileOperationRequest& request, const QString& title,
                                    const QList<Action>& actions, const std::shared_ptr<const void>& keptAlive)
{
    OperationRequest operation = newOperation(request, title);
    operation.actions = actions;
    operation.useTrash = true;
    operation.keptAlive = keptAlive;
    startRunning(request, operation);
}

void FolderFileOperations::startRunning(const FileOperationRequest& request, const OperationRequest& operation)
{
    if (operation.actions.isEmpty()) {
        return;
    }
    OperationRunner*& runner = m_runners[request.view];
    if (runner == nullptr) {
        runner = new OperationRunner(request.view);
        connect(request.view, &QObject::destroyed, this, [this](QObject* view) { m_runners.remove(view); });
        connect(runner, &OperationRunner::logged, this,
                [log = request.log](const operations::LogEntry& entry) { log(entry.text); });
        connect(runner, &OperationRunner::finished, this,
                [finished = request.finished](const operations::OperationResult& result) {
                    QSet<QString> folders;
                    for (const operations::ItemResult& item : result.items) {
                        for (const QString& path : {item.source, item.target}) {
                            if (!path.isEmpty()) {
                                folders.insert(folderOf(path));
                                addFoldersOfArchives(path, folders);
                            }
                        }
                    }
                    finished(folders);
                });
    }
    runner->run(operation);
}

bool FolderFileOperations::isRunning(const QWidget* view) const
{
    const OperationRunner* runner = m_runners.value(view);
    return runner != nullptr && runner->isRunning();
}

void FolderFileOperations::cancel(const QWidget* view)
{
    if (OperationRunner* runner = m_runners.value(view)) {
        runner->cancel();
    }
}

} // namespace chrono_compare
