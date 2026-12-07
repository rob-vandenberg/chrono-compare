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

#include "folders/alignment_override_dialog.h"
#include "folders/compare_contents_dialog.h"
#include "folders/folder_command_ids.h"
#include "folders/folder_compare_view.h"

#include "places/archive_passwords.h"
#include "places/archive_types.h"
#include "places/open_externally.h"
#include "folders/folder_contents.h"
#include "folders/folder_context_menu.h"
#include "folders/folder_exclude_dialog.h"
#include "folders/folder_info_dialog.h"
#include "folders/folder_legend.h"
#include "folders/folder_log_panel.h"
#include "folders/folder_session_record.h"
#include "folders/folder_settings_tabs.h"
#include "folders/folder_walker.h"
#include "folders/quick_compare_dialog.h"
#include "formats/file_format_library.h"
#include "frame/command_icon.h"
#include "frame/command.h"
#include "frame/command_settings.h"
#include "frame/frame_services.h"
#include "frame/session_store.h"
#include "frame/session_view_registry.h"
#include "remote/profile_browser.h"
#include "sessions/session_settings_dialog.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDrag>
#include <QFileDialog>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QMenu>
#include <QMimeData>
#include <QSettings>
#include <QUrl>
#include <QtConcurrentRun>

// --- Version ------------------------------------------------------------
// folder_compare_actions.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Archives opened as folders
// v0.0.15: The files with differences one after the other
// v0.0.13: Lines named by hashes
// v0.0.10: Initial release

namespace chrono_compare {

using namespace folders;

// --- Opening ----------------------------------------------------------------

void FolderCompareView::activate(const FolderNode* node)
{
    if (!node->isFolder) {
        if (!openArchive(*node)) {
            openNode(*node);
        }
        return;
    }
    const int row = m_model.rowOf(node);
    m_model.setOpen(node, row < 0 || !m_model.row(row).isOpen);
}

// A line of archives becomes a folder; false: it is something else.
bool FolderCompareView::openArchive(const FolderNode& node)
{
    if (!FolderComparison::canOpenArchive(node)) {
        return false;
    }
    places::passwords::forgetRefusals();
    m_comparison.openArchive(&node);
    m_model.setOpen(&node, true);
    return true;
}

QList<FolderCompareView::Item> FolderCompareView::selectedItems() const
{
    QList<Item> items;
    for (const SelectedRow& row : m_selection.rows()) {
        if (row.sides.left) {
            items.append({row.node, Side::Left});
        }
        if (row.sides.center) {
            items.append({row.node, Side::Center});
        }
        if (row.sides.right) {
            items.append({row.node, Side::Right});
        }
    }
    return items;
}

// Two selected items, whether or not they are across from each other; one, and what is across from it.
bool FolderCompareView::selectedPair(Item& first, Item& second) const
{
    QList<Item> items = selectedItems();
    if (items.size() == 1) {
        const Side other = items.first().side == Side::Left ? Side::Right : Side::Left;
        if (!items.first().node->has(other)) {
            return false;
        }
        items.append({items.first().node, other});
    }
    if (items.size() != 2 || items.at(0).node->isFolder != items.at(1).node->isFolder) {
        return false;
    }
    first = items.at(0);
    second = items.at(1);
    if (first.side == Side::Right && second.side == Side::Left) {
        std::swap(first, second);
    }
    return true;
}

QString FolderCompareView::absolutePath(const Item& item) const
{
    const QString base = m_settings.sides[index(item.side)].folder;
    const QString path = item.node->path(item.side);
    return base == QLatin1String("/") ? base + path : base + QLatin1Char('/') + path;
}

ContentFile FolderCompareView::contentFile(const Item& item) const
{
    return {m_sources[index(item.side)], item.node->pathOnDisk(item.side), *item.node->entry(item.side)};
}

void FolderCompareView::openSelection()
{
    const QList<SelectedRow> rows = m_selection.rows();
    Item first;
    Item second;
    if (rows.size() == 2 && rows.at(0).count() + rows.at(1).count() == 2 && selectedPair(first, second)) {
        comparePair(first, second);
        return;
    }
    bool allFolders = !rows.isEmpty();
    for (const SelectedRow& row : rows) {
        allFolders = allFolders && row.node->isFolder;
    }
    if (allFolders) {
        const int at = m_model.rowOf(rows.first().node);
        const bool open = at >= 0 && !m_model.row(at).isOpen;
        for (const SelectedRow& row : rows) {
            m_model.setOpen(row.node, open);
        }
        return;
    }
    for (const SelectedRow& row : rows) {
        if (!row.node->isFolder && !openArchive(*row.node)) {
            openNode(*row.node);
        }
    }
}

void FolderCompareView::openNode(const FolderNode& node)
{
    const QString left = node.has(Side::Left) ? absolutePath({&node, Side::Left}) : QString();
    const QString right = node.has(Side::Right) ? absolutePath({&node, Side::Right}) : QString();
    openPair(left, right, node.isFolder);
}

namespace {

// The view of the first format that fits, when the session enables or disables formats for itself.
std::optional<SessionType> sessionTypeByFormats(const QString& left, const QString& right,
                                                const QHash<QString, bool>& overrides)
{
    if (overrides.isEmpty()) {
        return std::nullopt;
    }
    FileFormatLibrary::instance().finderWhenLoaded();
    const FileFormatFinder finder(FileFormatLibrary::instance().allFormats(), overrides);
    const FileFormatFinder::Pair formats = finder.findForPair(left, right);
    if (!formats.left) {
        return std::nullopt;
    }
    switch (formats.left->kind) {
    case FileFormatKind::Table:
        return SessionType::TableCompare;
    case FileFormatKind::Hex:
        return SessionType::HexCompare;
    case FileFormatKind::Picture:
        return SessionType::PictureCompare;
    case FileFormatKind::Media:
        return SessionType::MediaCompare;
    case FileFormatKind::Text:
        return SessionType::TextCompare;
    case FileFormatKind::External:
        break;
    }
    return std::nullopt;
}

} // namespace

void FolderCompareView::openPair(const QString& left, const QString& right, bool areFolders)
{
    if (areFolders) {
        openSession(SessionType::FolderCompare, left, right, SessionOrigin::Child);
        return;
    }
    withSessionType(left, right, [this, left, right](SessionType type) {
        openSession(type, left, right, SessionOrigin::Child);
    });
}

void FolderCompareView::withSessionType(const QString& left, const QString& right,
                                        const std::function<void(SessionType)>& then)
{
    // Which view fits may depend on what is in the files, and only the disk knows.
    const FileSessionTypeChooser chooser = services().fileSessionTypeChooser();
    QStringList paths{left, right};
    paths.removeAll(QString());
    auto* watcher = new QFutureWatcher<SessionType>(this);
    connect(watcher, &QFutureWatcher<SessionType>::finished, this, [watcher, then] {
        const SessionType type = watcher->result();
        watcher->deleteLater();
        then(type);
    });
    watcher->setFuture(QtConcurrent::run([chooser, paths, left, right, overrides = m_settings.formatOverrides] {
        if (const std::optional<SessionType> type = sessionTypeByFormats(left, right, overrides)) {
            return *type;
        }
        return chooser ? chooser(paths) : SessionType::TextCompare;
    }));
}

// --- The files with differences, one pair after the other --------------------------

const FolderNode* FolderCompareView::nextDifferenceFiles(const SessionView& child, bool forward,
                                                         bool onlyThisFolder) const
{
    const FolderNode* root = m_comparison.root();
    const QStringList paths = child.sessionRecord().paths;
    const FolderNode* from = nullptr;
    for (const Side side : {Side::Left, Side::Right}) {
        const QString path = pathInside(side, paths.value(static_cast<qsizetype>(index(side))));
        if (from == nullptr && !path.isEmpty()) {
            from = findFolderNode(m_comparison, side, path);
        }
    }
    if (root == nullptr || from == nullptr) {
        return nullptr;
    }
    const std::size_t layer = m_settings.view.ignoreUnimportant ? 1 : 0;
    const ViewSettings view = m_comparison.settings().view;
    const FolderWalker walker(view, [](const FolderNode& folder) { return !folder.children.empty(); },
                              [layer](const FolderNode& node) {
                                  const ItemStatus status = node.status[layer];
                                  return !node.isFolder && node.has(Side::Left) && node.has(Side::Right)
                                      && (status == ItemStatus::LeftNewer || status == ItemStatus::RightNewer
                                          || status == ItemStatus::Different);
                              });
    const FolderNode* found = forward ? walker.next(*from) : walker.previous(*from, *root);
    // Deeper folders come in between; the rest of this one is after them.
    while (found != nullptr && onlyThisFolder && found->parent != from->parent) {
        found = forward ? walker.next(*found) : walker.previous(*found, *root);
    }
    return found;
}

bool FolderCompareView::hasDifferenceFiles(const SessionView& child, bool forward, bool onlyThisFolder) const
{
    return nextDifferenceFiles(child, forward, onlyThisFolder) != nullptr;
}

void FolderCompareView::openDifferenceFiles(SessionView& child, bool forward, bool onlyThisFolder)
{
    const FolderNode* node = nextDifferenceFiles(child, forward, onlyThisFolder);
    if (node == nullptr) {
        return;
    }
    const QString left = absolutePath({node, Side::Left});
    const QString right = absolutePath({node, Side::Right});
    const QPointer<SessionView> asking(&child);
    const auto open = [this, left, right, asking] {
        withSessionType(left, right, [this, left, right, asking](SessionType type) {
            if (!asking) {
                return;
            }
            if (!SessionViewRegistry::instance().isAvailable(type)) {
                showMessage(tr("%1 is not available yet.").arg(sessionTypeCaption(type)));
                return;
            }
            SessionRecord record;
            record.type = type;
            record.paths = {left, right};
            if (SessionView* next = services().openSession(record, SessionOrigin::NextChild, asking)) {
                followChild(next, left, right);
            }
            if (const FolderNode* shown = findFolderNode(m_comparison, Side::Left, pathInside(Side::Left, left))) {
                goTo(shown);
            }
        });
    };
    switch (child.queryClose()) {
    case CloseAnswer::Close:
        open();
        break;
    case CloseAnswer::Later:
        connect(&child, &SessionView::closeDecided, this, [open](bool close) {
            if (close) {
                open();
            }
        }, Qt::SingleShotConnection);
        break;
    case CloseAnswer::Stay:
        break;
    }
}

void FolderCompareView::openSession(SessionType type, const QString& left, const QString& right, SessionOrigin origin)
{
    if (!SessionViewRegistry::instance().isAvailable(type)) {
        showMessage(tr("%1 is not available yet.").arg(sessionTypeCaption(type)));
        return;
    }
    // A file session gets its settings from what is remembered for its files, or the defaults, when it is opened.
    const bool isFolderSession = type == SessionType::FolderMerge || type == SessionType::FolderSync;
    SessionRecord record = isFolderSession ? services().sessionStore().defaults(type) : SessionRecord();
    record.type = type;
    if (type == SessionType::FolderCompare) {
        fillFolderRecord(record, left, right);
    } else if (type == SessionType::TextEdit || type == SessionType::TextPatch) {
        record.paths = {left.isEmpty() ? right : left};
    } else {
        record.paths = {left, right};
    }
    SessionView* child = services().openSession(record, origin, this);
    if (child != nullptr && origin == SessionOrigin::Child && type != SessionType::FolderCompare && !isFolderSession) {
        followChild(child, left, right);
    }
}

// The same rules, on other folders.
void FolderCompareView::fillFolderRecord(SessionRecord& record, const QString& left, const QString& right) const
{
    FolderSettings settings = m_settings;
    settings.sides[index(Side::Left)].folder = left;
    settings.sides[index(Side::Right)].folder = right;
    settings.view.suppressFilters = false;
    storeFolderSettings(settings, record);
}

// Where editing is disabled here, it is in what is opened from here.
SessionRecord FolderCompareView::childRecord(const SessionRecord& child) const
{
    SessionRecord record = child;
    for (const Side side : {Side::Left, Side::Right}) {
        if (m_settings.sides[index(side)].disableEditing) {
            const QString key = side == Side::Left ? QStringLiteral("left") : QStringLiteral("right");
            QVariantMap settings = record.settings.value(key).toMap();
            settings.insert(QStringLiteral("disable-editing"), true);
            record.settings.insert(key, settings);
        }
    }
    return record;
}

// Takes over what a file session finds out; once it is closed, its files may be others.
void FolderCompareView::followChild(SessionView* child, const QString& left, const QString& right)
{
    if (!left.isEmpty() && !right.isEmpty()) {
        connect(child, &SessionView::filesCompared, this,
                [this, left, right](FilesCompared result) { takeResult(left, right, result); });
    }
    connect(child, &QObject::destroyed, this, [this, left, right] {
        QSet<QString> folders;
        for (const QString& path : {left, right}) {
            if (!path.isEmpty()) {
                folders.insert(path.first(std::max<qsizetype>(path.lastIndexOf(QLatin1Char('/')), 0)));
            }
        }
        refreshFolders(folders);
    });
}

// Relative to the base folder; empty when it lies elsewhere.
QString FolderCompareView::pathInside(Side side, const QString& path) const
{
    const QString base = m_settings.sides[index(side)].folder;
    const QString inside = base.endsWith(QLatin1Char('/')) ? base : base + QLatin1Char('/');
    return !base.isEmpty() && path.startsWith(inside) ? path.mid(inside.size()) : QString();
}

void FolderCompareView::takeResult(const QString& left, const QString& right, FilesCompared result)
{
    const QString leftPath = pathInside(Side::Left, left);
    const QString rightPath = pathInside(Side::Right, right);
    if (leftPath.isEmpty() || rightPath.isEmpty()) {
        return;
    }
    const FolderNode* node = findFolderNode(m_comparison, Side::Left, leftPath);
    // Files that are not across from each other say nothing about a line.
    if (node != nullptr && node->has(Side::Right) && node->path(Side::Right) == rightPath) {
        m_comparison.setContentResult(node, Pair::LeftRight,
                                      result == FilesCompared::Same          ? ContentResult::RulesSame
                                      : result == FilesCompared::Different ? ContentResult::Important
                                                                           : ContentResult::Unimportant);
    }
}

void FolderCompareView::fillOpenWith(QMenu& menu)
{
    connect(menu.addAction(tr("&Associated Application")), &QAction::triggered, this,
            &FolderCompareView::openWithApplication);
    menu.addSeparator();
    const bool forFolders = m_summary.folders > 0;
    const QList<SessionType> types =
        forFolders ? QList<SessionType>{SessionType::FolderCompare, SessionType::FolderMerge, SessionType::FolderSync}
                   : QList<SessionType>{SessionType::TextCompare, SessionType::TextMerge, SessionType::TableCompare,
                                        SessionType::HexCompare, SessionType::MediaCompare,
                                        SessionType::PictureCompare, SessionType::TextEdit, SessionType::TextPatch};
    for (const SessionType type : types) {
        QAction* action = menu.addAction(artIcon(sessionTypeIconName(type)), sessionTypeCaption(type));
        action->setEnabled(SessionViewRegistry::instance().isAvailable(type));
        connect(action, &QAction::triggered, this, [this, type] { openWithType(type); });
    }
}

void FolderCompareView::openWithType(SessionType type)
{
    Item first;
    Item second;
    if (selectedPair(first, second)) {
        openSession(type, absolutePath(first), absolutePath(second), SessionOrigin::Child);
        return;
    }
    for (const Item& item : selectedItems()) {
        const QString path = absolutePath(item);
        openSession(type, item.side == Side::Left ? path : QString(), item.side == Side::Right ? path : QString(),
                    SessionOrigin::Child);
    }
}

void FolderCompareView::openWithApplication()
{
    for (const Item& item : selectedItems()) {
        const QString path = absolutePath(item);
        chrono_compare::openWithApplication(path, this,
                                            [this, path] { m_log->add(tr("No application opened %1").arg(path)); });
    }
}

void FolderCompareView::openFoldersInNewView()
{
    Item first;
    Item second;
    if (selectedPair(first, second)) {
        openPair(absolutePath(first), absolutePath(second), true);
        return;
    }
    for (const SelectedRow& row : m_selection.rows()) {
        if (row.node->isFolder) {
            openNode(*row.node);
        }
    }
}

void FolderCompareView::setSelectionAsBase(bool onOtherSide)
{
    const QList<Item> items = selectedItems();
    BaseFolders folders = baseFolders();
    for (const Item& item : items) {
        if (!item.node->isFolder) {
            return;
        }
        const bool left = (item.side == Side::Left) != onOtherSide;
        (left ? folders.left : folders.right) = absolutePath(item);
    }
    setBaseFolders(folders);
}

// --- Pairs ------------------------------------------------------------------

void FolderCompareView::comparePair(const Item& first, const Item& second)
{
    if (first.node->isFolder != second.node->isFolder) {
        showMessage(tr("A file cannot be compared with a folder."));
        return;
    }
    const bool reversed = first.side == Side::Right && second.side != Side::Right;
    openPair(absolutePath(reversed ? second : first), absolutePath(reversed ? first : second), first.node->isFolder);
}

void FolderCompareView::quickCompare()
{
    Item first;
    Item second;
    if (!selectedPair(first, second) || first.node->isFolder) {
        return;
    }
    QuickCompareDialog dialog(contentFile(first), absolutePath(first), contentFile(second), absolutePath(second),
                              m_settings.comparison.contentMethod, m_rules, this);
    dialog.exec();
}

// The first item is named, not held: until the second is clicked, the folders may be read again.
void FolderCompareView::compareTo()
{
    const QList<Item> items = selectedItems();
    if (items.size() != 1) {
        return;
    }
    const QString path = absolutePath(items.first());
    const bool isFolder = items.first().node->isFolder;
    const bool isLeft = items.first().side == Side::Left;
    showMessage(tr("Click the item to compare to."));
    m_whenPicked = [this, path, isFolder, isLeft](Item second) {
        showMessage({});
        if (second.node->isFolder != isFolder) {
            showMessage(tr("A file cannot be compared with a folder."));
            return;
        }
        const QString other = absolutePath(second);
        const bool reversed = !isLeft && second.side == Side::Left;
        openPair(reversed ? other : path, reversed ? path : other, isFolder);
    };
    m_display->tree().startPicking();
}

void FolderCompareView::alignWith()
{
    Item first;
    Item second;
    const QList<Item> items = selectedItems();
    if (items.size() == 2 && selectedPair(first, second)) {
        align(first, second);
        return;
    }
    if (items.size() != 1) {
        return;
    }
    const FolderRowKey key = folderNodeKey(*items.first().node);
    const Side side = items.first().side;
    showMessage(tr("Click the item to align with."));
    m_whenPicked = [this, key, side](Item picked) {
        showMessage({});
        if (const int row = m_model.rowOfKey(key); row >= 0) {
            align({m_model.row(row).node, side}, picked);
        }
    };
    m_display->tree().startPicking();
}

void FolderCompareView::align(const Item& first, const Item& second)
{
    if (first.side == second.side || first.node->isFolder != second.node->isFolder
        || first.node->parent != second.node->parent) {
        showMessage(tr("Only items on both sides, in folders that are side by side, can be aligned."));
        return;
    }
    const Item& left = first.side == Side::Left ? first : second;
    const Item& right = first.side == Side::Left ? second : first;
    FolderSettings settings = m_settings;
    settings.alignmentOverrides.append(AlignmentOverride::between(
        left.node->entry(Side::Left)->name, right.node->entry(Side::Right)->name, left.node->parent->path(Side::Left)));
    applySettings(settings);
}

// --- What is done to the selection --------------------------------------------

void FolderCompareView::compareContents()
{
    CompareContentsDialog dialog(m_settings.comparison.contentMethod, this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    m_comparesContents = true;
    // A comparison only answers later, so the lines stay while this runs.
    for (const SelectedRow& row : m_selection.rows()) {
        m_comparison.compareContents(row.node, dialog.method());
    }
}

void FolderCompareView::exclude()
{
    FolderSettings settings = m_settings;
    QStringList files;
    for (const SelectedRow& row : m_selection.rows()) {
        const QString path = row.node->path(row.sides.left ? Side::Left : Side::Right);
        if (row.node->isFolder) {
            settings.nameFilter.excludeFolders.append(exactFolderMask(path));
        } else {
            files.append(path);
        }
    }
    if (!files.isEmpty()) {
        FolderExcludeDialog dialog(files, this);
        if (dialog.exec() != QDialog::Accepted) {
            return;
        }
        settings.nameFilter.excludeFiles.append(dialog.masks());
    }
    applySettings(settings);
}

void FolderCompareView::copyFilenames()
{
    QStringList paths;
    for (const Item& item : selectedItems()) {
        paths.append(absolutePath(item));
    }
    QApplication::clipboard()->setText(paths.join(QLatin1Char('\n')));
}

void FolderCompareView::setIgnored(bool ignored)
{
    for (const SelectedRow& row : m_selection.rows()) {
        m_comparison.setIgnored(row.node, ignored);
    }
}

void FolderCompareView::refreshSelection()
{
    QSet<const FolderNode*> folders;
    for (const SelectedRow& row : m_selection.rows()) {
        folders.insert(row.node->isFolder ? row.node : row.node->parent);
    }
    for (const FolderNode* folder : std::as_const(folders)) {
        m_comparison.refresh(folder);
    }
}

// Also what is known of the contents is forgotten; the folders that are open stay open.
void FolderCompareView::fullRefresh()
{
    m_comparesContents = m_settings.comparison.compareContents;
    m_comparison.start(m_sources[index(Side::Left)], m_sources[index(Side::Right)], m_sources[index(Side::Center)],
                       comparisonSettings());
}

void FolderCompareView::selectStatuses(ItemStatus left, ItemStatus right, bool onLeft, bool onRight)
{
    const std::size_t layer = m_settings.view.ignoreUnimportant ? 1 : 0;
    m_selection.selectWhere([=](const FolderNode& node) {
        const ItemStatus status = node.status[layer];
        return SideMark{!node.isFolder && onLeft && status == left, !node.isFolder && onRight && status == right};
    });
}

// --- Searching ----------------------------------------------------------------

void FolderCompareView::goTo(const FolderNode* node)
{
    m_model.reveal(node);
    const int row = m_model.rowOf(node);
    m_selection.select(row, SideMark::all());
    m_display->tree().scrollToRow(row);
}

bool FolderCompareView::isDifference(const FolderNode& node) const
{
    const ItemStatus status = node.status[m_settings.view.ignoreUnimportant ? 1 : 0];
    return status != ItemStatus::Same && status != ItemStatus::Unknown && status != ItemStatus::Error
        && (!node.isFolder || node.isOrphan());
}

void FolderCompareView::goToDifference(bool forward)
{
    const FolderNode* root = m_comparison.root();
    if (root == nullptr) {
        return;
    }
    const FolderWalker walker(m_settings.view, [this](const FolderNode& folder) {
        return !folder.isOrphan() && folder.scanState == ScanState::Scanned;
    }, [this](const FolderNode& node) { return isDifference(node); });
    const FolderNode* current = m_selection.currentNode();
    const FolderNode& from = current == nullptr ? *root : *current;
    const FolderNode* found = forward ? walker.next(from) : walker.previous(from, *root);
    if (found == nullptr && services().settings().value(QStringLiteral("next-difference/wrap-around"), false).toBool()) {
        found = forward ? walker.next(*root) : walker.previous(*root, *root);
    }
    if (found != nullptr) {
        goTo(found);
    } else if (services().settings().value(QStringLiteral("next-difference/show-message"), true).toBool()) {
        QApplication::beep();
        showMessage(forward ? tr("No more differences") : tr("No earlier differences"));
    }
}

void FolderCompareView::findFilename()
{
    FindFilenameDialog dialog(m_search, this);
    if (dialog.exec() == QDialog::Accepted) {
        m_search = dialog.search();
        findAgain(!m_search.up);
    }
}

void FolderCompareView::findAgain(bool forward)
{
    const FolderNode* root = m_comparison.root();
    if (root == nullptr) {
        return;
    }
    if (m_search.text.isEmpty()) {
        findFilename();
        return;
    }
    const QRegularExpression expression = m_search.expression();
    const FolderWalker walker(m_settings.view, [](const FolderNode& folder) { return !folder.children.empty(); },
                              [&](const FolderNode& node) { return m_search.matches(node, expression); });
    const FolderNode* current = m_selection.currentNode();
    const FolderNode& from = current == nullptr ? *root : *current;
    const FolderNode* found = forward ? walker.next(from) : walker.previous(from, *root);
    if (found == nullptr && m_search.wrap) {
        found = forward ? walker.next(*root) : walker.previous(*root, *root);
    }
    if (found != nullptr) {
        goTo(found);
    } else {
        QApplication::beep();
        showMessage(tr("\"%1\" was not found").arg(m_search.text));
    }
}

// --- Base folders ---------------------------------------------------------------

void FolderCompareView::browse(Side side)
{
    const QString now = m_settings.sides[index(side)].folder;
    const QString folder = QFileDialog::getExistingDirectory(this, tr("Browse for Folder"), now);
    if (!folder.isEmpty()) {
        BaseFolders folders = baseFolders();
        (side == Side::Left ? folders.left : folders.right) = cleanFolder(folder);
        setBaseFolders(folders);
    }
}

void FolderCompareView::browseUsingProfile(Side side)
{
    const QString now = m_settings.sides[index(side)].folder;
    ProfileBrowser::ask(ProfileBrowser::Mode::Folder, now, this, [this, side](const QString& folder) {
        BaseFolders folders = baseFolders();
        (side == Side::Left ? folders.left : folders.right) = folder;
        setBaseFolders(folders);
    });
}

void FolderCompareView::goUp(bool left, bool right)
{
    BaseFolders folders = baseFolders();
    if (left) {
        folders.left = parentFolder(folders.left);
    }
    if (right) {
        folders.right = parentFolder(folders.right);
    }
    if (folders != baseFolders()) {
        setBaseFolders(folders);
    }
}

void FolderCompareView::goInHistory(qsizetype steps)
{
    if (steps < 0 ? m_history.canGoBack() : m_history.canGoForward()) {
        setBaseFolders(m_history.go(steps));
    }
}

void FolderCompareView::showHistoryMenu(const QPoint& position, bool back)
{
    QMenu menu(this);
    const QList<BaseFolders> entries = back ? m_history.earlier() : m_history.later();
    for (qsizetype step = 0; step < entries.size(); ++step) {
        QString text = QStringLiteral("%1 <--> %2").arg(entries.at(step).left, entries.at(step).right);
        text.replace(QLatin1Char('&'), QLatin1String("&&"));
        connect(menu.addAction(text), &QAction::triggered, this,
                [this, steps = back ? -step - 1 : step + 1] { goInHistory(steps); });
    }
    if (!menu.isEmpty()) {
        menu.exec(position);
    }
}

void FolderCompareView::dragSelection(Side from)
{
    // Selected on one side alone, as they are dragged.
    m_selection.limitTo(from);
    QList<QUrl> urls;
    for (const Item& item : selectedItems()) {
        urls.append(QUrl::fromLocalFile(absolutePath(item)));
    }
    if (urls.isEmpty()) {
        return;
    }
    auto* data = new QMimeData;
    data->setUrls(urls);
    data->setData(QLatin1String(FolderDisplay::itemsFormat), from == Side::Left ? "left" : "right");
    auto* drag = new QDrag(&m_display->tree());
    drag->setMimeData(data);
    drag->exec(Qt::CopyAction | Qt::MoveAction, Qt::CopyAction);
}

void FolderCompareView::dropItems(Side target, bool move)
{
    const FileOperation operation = target == Side::Left
                                      ? (move ? FileOperation::MoveToLeft : FileOperation::CopyToLeft)
                                      : (move ? FileOperation::MoveToRight : FileOperation::CopyToRight);
    // Not inside the drop: a dialog may follow, and the drag must be over.
    QTimer::singleShot(0, this, [this, operation] { runOperation(operation); });
}

void FolderCompareView::setDroppedFolder(BaseFolders& folders, Side side, const QString& folder) const
{
    (side == Side::Left ? folders.left : folders.right) = folder;
}

// A dropped file stands for the folder it lies in, an archive for itself.
void FolderCompareView::dropPaths(const QStringList& paths, Side side)
{
    auto* watcher = new QFutureWatcher<QStringList>(this);
    connect(watcher, &QFutureWatcher<QStringList>::finished, this, [this, watcher, side] {
        const QStringList folders = watcher->result();
        watcher->deleteLater();
        if (folders.isEmpty()) {
            return;
        }
        BaseFolders now = baseFolders();
        if (folders.size() >= 2) {
            now.left = folders.at(0);
            now.right = folders.at(1);
        } else {
            setDroppedFolder(now, side, folders.first());
        }
        setBaseFolders(now);
    });
    watcher->setFuture(QtConcurrent::run([paths] {
        QStringList folders;
        for (const QString& path : paths) {
            const QFileInfo info(path);
            const bool isFolder = info.isDir() || places::isArchiveName(info.fileName());
            folders.append(cleanFolder(isFolder ? path : info.absolutePath()));
        }
        return folders;
    }));
}

// --- Settings and windows ---------------------------------------------------------

void FolderCompareView::editSettings(int firstTab)
{
    // Opened, not executed: a view that closes takes its settings with it.
    delete m_settingsDialog;
    auto* dialog = new SessionSettingsDialog(*this, this);
    m_settingsDialog = dialog;
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->showTab(firstTab);
    // Presets may have been added.
    connect(dialog, &QDialog::finished, this, &FolderCompareView::fillFilterEdit);
    dialog->open();
}

void FolderCompareView::showInfo()
{
    if (const FolderNode* root = m_comparison.root()) {
        FolderInfoDialog dialog(statistics(*root, m_settings.view), baseFolders().left, baseFolders().right, this);
        dialog.exec();
    }
}

void FolderCompareView::showLegend()
{
    if (!m_legend) {
        m_legend = new FolderLegend(FolderColorScheme::load(services().settings(), palette()), this);
    }
    m_legend->show();
    m_legend->raise();
}

void FolderCompareView::showContextMenu(const QPoint& position)
{
    // The menu is about what is selected at this moment.
    summarize();
    QMenu menu(this);
    fillMenuFromCommands(menu, menus::actions, type(), *this, services().commandSettings(), folder_command_ids::open);
    menu.exec(position);
}

void FolderCompareView::showColumnsMenu(const QPoint& position)
{
    QMenu menu(this);
    for (const Column column : allFolderColumns()) {
        if (column == Column::Name) {
            continue;
        }
        QAction* action = menu.addAction(folderColumnCaption(column));
        action->setCheckable(true);
        action->setChecked(m_display->tree().columns().isShown(column));
        connect(action, &QAction::triggered, this, [this, column](bool checked) { setColumnShown(column, checked); });
    }
    menu.exec(position);
}

void FolderCompareView::sortBy(Column column, Side side)
{
    changeView([column, side](ViewSettings& view) {
        const bool again = view.sort.column == column && view.sort.side == side;
        view.sort = {column, side, again && !view.sort.descending};
    });
}

} // namespace chrono_compare
