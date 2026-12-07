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

#include "tablecompare/table_session.h"

#include "tablecompare/table_formats.h"
#include "tablecompare/text_table_source.h"

#include <QSet>

#include <algorithm>

// --- Version ------------------------------------------------------------
// table_session.cpp 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Work on another thread stops editing, and names the contents it was worked out from
// v0.2.27: Initial release

namespace chrono_compare {

namespace {

constexpr int maximumJobs = 16;
constexpr int progressMilliseconds = 200;
// Typing in several cells one after the other is compared once.
constexpr int recompareMilliseconds = 150;

} // namespace

TableSession::TableSession(QObject* parent)
    : QObject(parent)
    , m_comparer({}, {})
    , m_jobs(maximumJobs)
{
    m_progressTimer.setInterval(progressMilliseconds);
    connect(&m_progressTimer, &QTimer::timeout, this, &TableSession::statusChanged);
    m_recompare.setSingleShot(true);
    m_recompare.setInterval(recompareMilliseconds);
    connect(&m_recompare, &QTimer::timeout, this, [this] { startCompare(false); });
}

TableSession::~TableSession()
{
    stopLoad(TableSide::Left);
    stopLoad(TableSide::Right);
}

void TableSession::setSettings(const TableSessionSettings& settings)
{
    const TableSessionSettings old = std::exchange(m_settings, settings);
    bool isLoadingNow = false;
    for (const TableSide side : {TableSide::Left, TableSide::Right}) {
        const size_t index = size_t(side);
        const bool isReadOtherwise = old.formatId(int(index)) != settings.formatId(int(index))
            || old.sides[index].encoding != settings.sides[index].encoding;
        if (isReadOtherwise && !isModified(side) && at(side).state != FileState::Empty) {
            reload(side);
            isLoadingNow = true;
        }
        emit sideChanged(side);
    }
    if (!isLoadingNow && m_isCompared) {
        m_alignments.clear();
        startCompare(false);
    }
    emit statusChanged();
}

bool TableSession::hasBothSides() const
{
    return m_sides[0].state == FileState::Loaded && m_sides[1].state == FileState::Loaded;
}

bool TableSession::isLoading() const
{
    return m_sides[0].state == FileState::Loading || m_sides[1].state == FileState::Loading;
}

bool TableSession::canEdit(TableSide side) const
{
    const Side& own = m_sides[size_t(side)];
    return own.state == FileState::Loaded && own.content.canBeSaved && !isDisabled(side) && !isLoading()
        && m_isCompared && !m_isWorking;
}

void TableSession::setWorking(bool working)
{
    if (m_isWorking != working) {
        m_isWorking = working;
        emit statusChanged();
    }
}

TableSession::ContentStamp TableSession::contentStamp() const
{
    ContentStamp stamp;
    for (const size_t index : {size_t(0), size_t(1)}) {
        stamp.openings[index] = m_sides[index].opening;
        stamp.states[index] = m_sides[index].document.state();
    }
    return stamp;
}

const TableSheet* TableSession::sheet(TableSide side, int number) const
{
    if (number < 0 || number >= int(m_comparison.size())) {
        return nullptr;
    }
    const TablePair& place = m_comparison[size_t(number)].place;
    const int own = side == TableSide::Left ? place.left : place.right;
    return own < 0 || own >= document(side).sheetCount() ? nullptr : &document(side).sheet(own);
}

QString TableSession::cell(TableSide side, int number, int fileRow, int column) const
{
    const TableSheet* own = sheet(side, number);
    if (own == nullptr || fileRow < 0 || fileRow >= int(own->rows.size()) || column < 0) {
        return {};
    }
    return own->cells(fileRow).value(column);
}

DifferenceKind TableSession::cellKind(int number, const TableComparedRow& row, int column) const
{
    if (!hasBothSides() || row.kind == DifferenceKind::Same || row.isOrphan()) {
        return row.kind;
    }
    const TableComparedColumn& compared = m_comparison[size_t(number)].columns[size_t(column)];
    return m_comparer.compare(cell(TableSide::Left, number, row.left, compared.place.left),
                              cell(TableSide::Right, number, row.right, compared.place.right), compared.handling);
}

// Loading -------------------------------------------------------------------

void TableSession::open(TableSide side, const QString& path)
{
    startLoad(side, path);
}

void TableSession::open(const QString& leftPath, const QString& rightPath)
{
    // The format of one side can follow from the path of the other.
    at(TableSide::Left).path = leftPath;
    at(TableSide::Right).path = rightPath;
    startLoad(TableSide::Left, leftPath);
    startLoad(TableSide::Right, rightPath);
}

void TableSession::stopLoad(TableSide side)
{
    work(side).loadStop.request_stop();
    m_jobs.cancel(work(side).loadJob);
    work(side).loadJob = 0;
}

void TableSession::forgetEdits(TableSide side)
{
    std::erase(m_undoOrder, side);
    std::erase(m_redoOrder, side);
}

void TableSession::startLoad(TableSide side, const QString& path)
{
    if (!isLoading()) {
        m_loadTimer.start();
    }
    stopLoad(side);
    m_jobs.cancel(m_compareJob);
    m_recompare.stop();
    m_isComparing = false;
    m_isCompared = false;
    m_compareError.clear();
    m_alignments.clear();
    m_comparison.clear();
    forgetEdits(side);
    Side& own = at(side);
    own = Side();
    own.opening = ++m_lastOpening;
    own.path = path;
    Work& running = work(side);
    running.reported.reset();
    running.loadStop = {};
    if (path.isEmpty()) {
        own.content.canBeSaved = false;
        emit comparisonChanged();
        emit sideChanged(side);
        startCompare(true);
        return;
    }
    own.state = FileState::Loading;
    running.loadProgress = std::make_shared<std::atomic_int>(0);
    m_progress = running.loadProgress;
    m_progressTimer.start();
    const QStringList paths{at(TableSide::Left).path, at(TableSide::Right).path};
    const QString encoding = m_settings.sides[size_t(side)].encoding;
    running.loadJob = m_jobs.start([this, side, path, paths, encoding, settings = m_settings,
                                    progress = running.loadProgress, stop = running.loadStop.get_token()](
                                       const folders::JobToken&) -> std::function<void()> {
        const TableReadRequest request{path, tableFormatFor(settings, paths, int(side)), encoding};
        auto content = std::make_shared<TableContent>(
            tableSourceFor(request).read(request, stop, [&progress](qint64 done, qint64 total) {
                progress->store(total > 0 ? int(100 * done / total) : 0);
            }));
        return [this, side, format = request.format, content] { loaded(side, format, std::move(*content)); };
    });
    emit comparisonChanged();
    emit sideChanged(side);
    emit statusChanged();
}

void TableSession::openText(TableSide side, const QString& text, const QString& caption)
{
    startLoad(side, {});
    Side& own = at(side);
    own.caption = caption;
    own.text = text;
    own.state = FileState::Loading;
    const QStringList paths{at(TableSide::Left).path, at(TableSide::Right).path};
    work(side).loadJob = m_jobs.start([this, side, text, paths, settings = m_settings](const folders::JobToken&)
                                          -> std::function<void()> {
        const FileFormat format = tableFormatFor(settings, paths, int(side));
        auto content = std::make_shared<TableContent>(tableContentOfText(text, format));
        return [this, side, format, content] { loaded(side, format, std::move(*content)); };
    });
    emit sideChanged(side);
    emit statusChanged();
}

void TableSession::loaded(TableSide side, const FileFormat& format, TableContent content)
{
    Side& own = at(side);
    work(side).loadJob = 0;
    own.format = format;
    own.reader = TableValueReader(format.table);
    own.state = content.error.ok() ? FileState::Loaded : FileState::Failed;
    own.document.reset(std::exchange(content.sheets, {}));
    own.content = std::move(content);
    if (!isLoading()) {
        adoptSyntax(TableSide::Left);
        adoptSyntax(TableSide::Right);
    }
    emit sideChanged(side);
    startCompare(true);
}

// A file without rows is written as the other one is.
void TableSession::adoptSyntax(TableSide side)
{
    Side& own = at(side);
    const Side& other = at(otherSide(side));
    if (own.state != FileState::Loaded || other.state != FileState::Loaded || !other.content.canBeSaved
        || own.document.sheetCount() != 1 || other.document.sheetCount() != 1
        || !own.document.sheet(0).rows.empty()) {
        return;
    }
    TableSheet sheet;
    sheet.syntax = other.document.sheet(0).syntax;
    sheet.headerRows = other.document.sheet(0).headerRows;
    own.document.reset({sheet});
    own.content.newLineEnding = other.content.newLineEnding;
    if (!own.content.exists && m_settings.sides[size_t(side)].encoding.isEmpty()) {
        own.content.encoding = other.content.encoding;
        own.content.encodingWhenRead = other.content.encodingWhenRead;
    }
}

void TableSession::reload()
{
    reload(TableSide::Left);
    reload(TableSide::Right);
}

void TableSession::reload(TableSide side)
{
    const Side& own = at(side);
    if (!own.caption.isEmpty()) {
        openText(side, QString(own.text), QString(own.caption));
    } else {
        startLoad(side, QString(own.path));
    }
}

void TableSession::cancelLoad()
{
    for (const TableSide side : {TableSide::Left, TableSide::Right}) {
        if (at(side).state == FileState::Loading) {
            stopLoad(side);
            at(side).state = FileState::Failed;
            at(side).content.error = makeFileError(FileErrorKind::Cancelled, at(side).path);
            emit sideChanged(side);
        }
    }
    startCompare(true);
}

void TableSession::swapSides()
{
    if (isLoading() || isSaving()) {
        return;
    }
    std::swap(m_sides[0], m_sides[1]);
    std::swap(m_work[0], m_work[1]);
    std::swap(m_settings.sides[0].disableEditing, m_settings.sides[1].disableEditing);
    std::swap(m_settings.sides[0].encoding, m_settings.sides[1].encoding);
    if (!m_settings.rightFormatSameAsLeft) {
        std::swap(m_settings.sides[0].formatId, m_settings.sides[1].formatId);
    }
    const auto swapPairs = [](QList<TablePair>& pairs) {
        for (TablePair& pair : pairs) {
            std::swap(pair.left, pair.right);
        }
    };
    const auto swapNames = [](TableNameAlignment& alignment) {
        if (alignment == TableNameAlignment::ByLeftName) {
            alignment = TableNameAlignment::ByRightName;
        } else if (alignment == TableNameAlignment::ByRightName) {
            alignment = TableNameAlignment::ByLeftName;
        }
    };
    swapPairs(m_settings.customSheets);
    swapNames(m_settings.sheetAlignment);
    // The handling of a column goes along with it.
    for (int number = 0; number < int(m_comparison.size()); ++number) {
        if (!m_settings.sheets.contains(number)) {
            continue;
        }
        TableSheetSettings& sheet = m_settings.sheets[number];
        QMap<QString, TableColumnHandling> columns;
        for (const TableComparedColumn& column : m_comparison[size_t(number)].columns) {
            if (const auto own = sheet.columns.constFind(tableColumnKey(column.place)); own != sheet.columns.constEnd()) {
                columns.insert(tableColumnKey({column.place.right, column.place.left}), *own);
            }
        }
        sheet.columns = columns;
        swapPairs(sheet.customColumns);
        swapNames(sheet.columnAlignment);
    }
    for (std::vector<TableSide>* order : {&m_undoOrder, &m_redoOrder}) {
        std::ranges::transform(*order, order->begin(), otherSide);
    }
    for (QList<ManualAlignment>& sheet : m_alignments) {
        for (ManualAlignment& alignment : sheet) {
            std::swap(alignment.left, alignment.right);
        }
    }
    m_comparison.clear();
    emit comparisonChanged();
    emit sideChanged(TableSide::Left);
    emit sideChanged(TableSide::Right);
    startCompare(false);
}

// Comparing -----------------------------------------------------------------

void TableSession::recompare()
{
    if (isLoading()) {
        return;
    }
    at(TableSide::Left).document.forgetHistory();
    at(TableSide::Right).document.forgetHistory();
    m_undoOrder.clear();
    m_redoOrder.clear();
    startCompare(false);
}

void TableSession::startCompare(bool isFirst)
{
    m_jobs.cancel(m_compareJob);
    m_compareJob = 0;
    m_recompare.stop();
    m_compareError.clear();
    // What a stopped first comparison would have told is still to be told.
    isFirst = isFirst || (m_isComparing && m_isFirstCompare) || !m_isCompared;
    m_isComparing = false;
    if (isLoading()) {
        emit statusChanged();
        return;
    }
    m_comparer = TableCellComparer(at(TableSide::Left).reader, at(TableSide::Right).reader);
    TableCompareRequest request;
    request.left = document(TableSide::Left).snapshot();
    request.right = document(TableSide::Right).snapshot();
    request.leftReader = at(TableSide::Left).reader;
    request.rightReader = at(TableSide::Right).reader;
    request.settings = m_settings;
    request.alignments = m_alignments;
    request.isAlone = !hasBothSides();
    m_isComparing = true;
    m_isFirstCompare = isFirst;
    m_progress = std::make_shared<std::atomic_int>(0);
    m_progressTimer.start();
    m_compareJob = m_jobs.start([this, request, isFirst, progress = m_progress](
                                    const folders::JobToken& token) -> std::function<void()> {
        CompareControl control;
        control.isCancelled = [&token] { return token.isCancelled(); };
        control.progress = [&progress](int percent) { progress->store(percent); };
        std::optional<TableComparison> comparison = compareTables(request, control);
        if (!comparison) {
            return [] {};
        }
        auto result = std::make_shared<TableComparison>(std::move(*comparison));
        return [this, result, isFirst] { compareDone(std::move(*result), isFirst); };
    });
    emit statusChanged();
}

void TableSession::compareDone(TableComparison comparison, bool isFirst)
{
    m_compareJob = 0;
    m_progressTimer.stop();
    m_isComparing = false;
    m_isCompared = true;
    m_comparison = std::move(comparison);
    if (isFirst && m_loadTimer.isValid()) {
        m_loadSeconds = double(m_loadTimer.elapsed()) / 1000;
    }
    emit comparisonChanged();
    emit sideChanged(TableSide::Left);
    emit sideChanged(TableSide::Right);
    emit statusChanged();
    if (isFirst) {
        emit compared();
    } else {
        emit recompared();
    }
}

void TableSession::cancelCompare()
{
    if (isLoading()) {
        cancelLoad();
        return;
    }
    if (!m_isComparing) {
        return;
    }
    m_jobs.cancel(m_compareJob);
    m_compareJob = 0;
    m_progressTimer.stop();
    m_isComparing = false;
    m_compareError = tr("The comparison was stopped.");
    emit statusChanged();
}

void TableSession::align(int number, int leftRow, int rightRow)
{
    m_alignments[number].append({leftRow, rightRow});
    startCompare(false);
}

// Editing -------------------------------------------------------------------

void TableSession::edit(TableSide side, const TableEdit& edit, const QHash<int, int>& partners)
{
    if (edit.empty() || !canEdit(side)) {
        return;
    }
    TableEdit marked = edit;
    for (TableSplice& splice : marked) {
        for (TableRow& row : splice.inserted) {
            row.edited = true;
        }
    }
    at(side).document.apply(marked);
    m_undoOrder.push_back(side);
    m_redoOrder.clear();
    follow(side, marked, partners);
}

void TableSession::undo()
{
    if (!canUndo()) {
        return;
    }
    const TableSide side = m_undoOrder.back();
    m_undoOrder.pop_back();
    m_redoOrder.push_back(side);
    const TableEdit edit = at(side).document.undo();
    follow(side, edit, {});
    emit edited(side, edit.front().sheet, edit.front().first);
}

void TableSession::redo()
{
    if (!canRedo()) {
        return;
    }
    const TableSide side = m_redoOrder.back();
    m_redoOrder.pop_back();
    m_undoOrder.push_back(side);
    const TableEdit edit = at(side).document.redo();
    follow(side, edit, {});
    emit edited(side, edit.front().sheet, edit.front().first);
}

// What is shown follows the edit at once; the comparison of everything comes after it.
void TableSession::follow(TableSide side, const TableEdit& edit, const QHash<int, int>& partners)
{
    const bool isLeft = side == TableSide::Left;
    for (int number = 0; number < int(m_comparison.size()); ++number) {
        TableSheetComparison& compared = m_comparison[size_t(number)];
        const int own = isLeft ? compared.place.left : compared.place.right;
        if (own < 0) {
            continue;
        }
        followTableEdit(compared.rows, isLeft, own, edit, partners);
        QSet<int> changed;
        int shift = 0;
        for (const TableSplice& splice : edit) {
            if (splice.sheet == own) {
                for (int row = 0; row < int(splice.inserted.size()); ++row) {
                    changed.insert(splice.first + shift + row);
                }
                shift += int(splice.inserted.size()) - splice.removed;
            }
        }
        const TableSheet* left = sheet(TableSide::Left, number);
        const TableSheet* right = sheet(TableSide::Right, number);
        for (TableComparedRow& row : compared.rows) {
            if (row.isOrphan()) {
                row.kind = hasBothSides() ? DifferenceKind::Important : DifferenceKind::Same;
            } else if (changed.contains(isLeft ? row.left : row.right)) {
                row.kind = compareTableRows(*left, *right, row.left, row.right, compared.columns, m_comparer);
            }
        }
        compared.statistics = tableStatistics(compared.rows);
        if (QList<ManualAlignment>& manual = m_alignments[number]; !manual.isEmpty()) {
            std::vector<TableComparedRow> rows;
            for (const ManualAlignment& alignment : std::as_const(manual)) {
                rows.push_back({alignment.left, alignment.right});
            }
            followTableEdit(rows, isLeft, own, edit);
            manual.clear();
            for (const TableComparedRow& row : rows) {
                if (!row.isOrphan()) {
                    manual.append({row.left, row.right});
                }
            }
        }
    }
    m_jobs.cancel(m_compareJob);
    m_compareJob = 0;
    m_isComparing = false;
    m_progressTimer.stop();
    m_recompare.start();
    emit comparisonChanged();
    emit sideChanged(side);
    emit statusChanged();
}

// The disk ------------------------------------------------------------------

void TableSession::save(TableSide side, const SaveOptions& options)
{
    Side& own = at(side);
    if (own.isSaving) {
        work(side).saveNext = options;
        return;
    }
    TextSaveOptions saving;
    saving.encoding = options.asUtf8 ? TextEncoding{} : own.content.encoding;
    saving.encodingWhenRead = own.content.encodingWhenRead;
    saving.textAfterEnd = own.content.textAfterEnd;
    saving.replaceUnrepresentable = options.replaceUnrepresentable;
    saving.replaceReadOnly = options.replaceReadOnly;
    saving.backup = options.backup;
    if (options.path == own.path && !options.mayReplaceChanged) {
        saving.expected = own.content.stamp;
    }
    own.isSaving = true;
    emit sideChanged(side);
    emit statusChanged();
    const TableReadRequest request{options.path, own.format, saving.encoding.name};
    m_jobs.start([this, side, request, saving, content = own.content, sheets = own.document.snapshot(),
                  state = own.document.state(), opening = own.opening](const folders::JobToken&) -> std::function<void()> {
        const TextSaveResult result =
            tableSourceFor(request).save(request.path, request, content, sheets, saving, {});
        return [this, side, result, state, opening, path = request.path, encoding = saving.encoding] {
            Side& target = at(side);
            if (target.opening != opening) {
                // Another file was opened there meanwhile.
                emit saveFinished(side, path, result);
                return;
            }
            target.isSaving = false;
            if (result.ok()) {
                target.document.setSaved(state);
                target.path = path;
                target.caption.clear();
                target.content.stamp = result.stamp;
                target.content.exists = true;
                target.content.encoding = encoding;
            }
            emit sideChanged(side);
            emit statusChanged();
            emit comparisonChanged();
            // A save asked for meanwhile, when it has something left to save.
            const std::optional<SaveOptions> next = std::exchange(work(side).saveNext, std::nullopt);
            if (result.ok() && next && (target.document.state() != state || next->path != path)) {
                save(side, *next);
                return;
            }
            emit saveFinished(side, path, result);
        };
    });
}

void TableSession::checkDisk()
{
    for (const TableSide side : {TableSide::Left, TableSide::Right}) {
        const Side& own = at(side);
        if (own.state != FileState::Loaded || own.path.isEmpty() || own.isSaving || work(side).isChecking) {
            continue;
        }
        work(side).isChecking = true;
        m_jobs.start([this, side, path = own.path,
                      known = own.content.stamp](const folders::JobToken&) -> std::function<void()> {
            const std::optional<FileStamp> now = fileStamp(path);
            return [this, side, path, known, now] {
                Side& target = at(side);
                Work& running = work(side);
                running.isChecking = false;
                // Only once for each change, and not when the side shows something else by now.
                if (now && *now != known && target.path == path && target.content.stamp == known && !target.isSaving
                    && target.state == FileState::Loaded && running.reported != *now) {
                    running.reported = *now;
                    emit changedOnDisk(side, !now->exists);
                }
            };
        });
    }
}

} // namespace chrono_compare
