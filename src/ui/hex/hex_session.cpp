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

#include "hex/hex_session.h"

#include "hex/hex_comparison.h"
#include "hex/hex_formats.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// hex_session.cpp 0.0.14

// --- Version history ----------------------------------------------------
// v0.0.14: A side that is no file is reloaded too
// v0.0.11: Initial release

namespace chrono_compare {

namespace {

constexpr int maximumJobs = 64;
constexpr qint64 megabyte = 1024 * 1024;
// Files together up to this size are compared as a whole after an edit, larger ones around it.
constexpr qint64 smallEnough = 4 * megabyte;
constexpr qint64 cellsAround = 64 * 1024;
constexpr qint64 fetchBlock = 64 * 1024;

} // namespace

HexSession::HexSession(QObject* parent)
    : QObject(parent)
    , m_jobs(maximumJobs)
{
    m_progressTimer.setInterval(200);
    connect(&m_progressTimer, &QTimer::timeout, this, &HexSession::statusChanged);
}

HexSession::~HexSession()
{
    cancelLoad(HexSide::Left);
    cancelLoad(HexSide::Right);
}

void HexSession::setSettings(const HexSettings& settings)
{
    const HexSettings old = std::exchange(m_settings, settings);
    const bool formatsChanged = old.leftFormat != settings.leftFormat || old.rightFormat != settings.rightFormat
        || old.sameFormat != settings.sameFormat || old.memoryLimit != settings.memoryLimit;
    for (const HexSide side : {HexSide::Left, HexSide::Right}) {
        if (formatsChanged && !isModified(side) && !at(side).file.path.isEmpty()) {
            startLoad(side, at(side).file.path);
        }
        emit sideChanged(side);
    }
    if (old.alignment != settings.alignment && !isLoading()) {
        startCompare();
    }
    emit statusChanged();
}

bool HexSession::hasBytes(HexSide side) const
{
    const Side& own = at(side);
    return own.state == FileState::Loaded || (own.state == FileState::Empty && own.document.content().size() > 0);
}

bool HexSession::canEdit(HexSide side) const
{
    const Side& own = at(side);
    const bool disabled = side == HexSide::Left ? m_settings.leftEditingDisabled : m_settings.rightEditingDisabled;
    return !disabled && own.state != FileState::Loading && own.state != FileState::Failed && !isLoading()
        && m_phase == Phase::Compared && (!own.file.format || canSaveConverted(*own.file.format));
}

bool HexSession::isLoading() const
{
    return fileState(HexSide::Left) == FileState::Loading || fileState(HexSide::Right) == FileState::Loading;
}

// Loading -------------------------------------------------------------------

void HexSession::open(HexSide side, const QString& path)
{
    startLoad(side, path);
}

void HexSession::open(const QString& leftPath, const QString& rightPath)
{
    at(HexSide::Left).file = {.path = leftPath};
    at(HexSide::Right).file = {.path = rightPath};
    startLoad(HexSide::Left, leftPath);
    startLoad(HexSide::Right, rightPath);
}

void HexSession::cancelLoad(HexSide side)
{
    at(side).loadStop.request_stop();
    m_jobs.cancel(at(side).loadJob);
}

void HexSession::forgetEdits(HexSide side)
{
    std::erase(m_undoOrder, side);
    std::erase(m_redoOrder, side);
}

void HexSession::startLoad(HexSide side, const QString& path)
{
    if (!isLoading()) {
        m_loadTimer.start();
    }
    cancelLoad(side);
    m_jobs.cancel(m_compareJob);
    m_phase = Phase::Nothing;
    m_compareError.clear();
    Side& own = at(side);
    own.state = FileState::Loading;
    own.file = {.path = path};
    own.document.reset({});
    own.reported = {};
    own.loadStop = {};
    forgetEdits(side);
    HexLoadRequest request;
    request.path = path;
    request.formatPath = at(otherSide(side)).file.path;
    request.formatId =
        side == HexSide::Left || m_settings.sameFormat ? m_settings.leftFormat : m_settings.rightFormat;
    request.formats = hexFileFormats();
    request.memoryLimit = m_settings.memoryLimit * megabyte;
    own.loadJob = m_jobs.start(
        [this, side, request, stop = own.loadStop.get_token()](const folders::JobToken&) -> std::function<void()> {
            const HexFile file = loadHexFile(request, stop);
            return [this, side, file] { loaded(side, file); };
        });
    cellsChanged();
    emit sideChanged(side);
    emit statusChanged();
}

void HexSession::openBytes(HexSide side, const QByteArray& bytes)
{
    cancelLoad(side);
    if (!isLoading()) {
        m_loadTimer.start();
    }
    HexFile file;
    file.content = HexContent(piecesOf(bytes));
    forgetEdits(side);
    loaded(side, file);
}

void HexSession::loaded(HexSide side, const HexFile& file)
{
    Side& own = at(side);
    m_phase = Phase::Nothing;
    own.file = file;
    own.document.reset(file.content);
    own.state = !file.error.ok() ? FileState::Failed
        : file.path.isEmpty() && file.content.size() == 0 ? FileState::Empty
                                                          : FileState::Loaded;
    emit sideChanged(side);
    startCompare();
}

void HexSession::reload()
{
    reload(HexSide::Left);
    reload(HexSide::Right);
}

void HexSession::reload(HexSide side)
{
    const HexFile opened = file(side);
    if (!opened.path.isEmpty()) {
        startLoad(side, opened.path);
        return;
    }
    cancelLoad(side);
    forgetEdits(side);
    loaded(side, opened);
}

void HexSession::swapSides()
{
    if (isLoading() || isSaving()) {
        return;
    }
    std::swap(m_sides[0], m_sides[1]);
    std::swap(m_settings.leftEditingDisabled, m_settings.rightEditingDisabled);
    if (!m_settings.sameFormat) {
        std::swap(m_settings.leftFormat, m_settings.rightFormat);
    }
    for (std::vector<HexSide>* order : {&m_undoOrder, &m_redoOrder}) {
        std::ranges::transform(*order, order->begin(), otherSide);
    }
    m_alignment.swapSides();
    m_fetching.clear();
    if (isComparing()) {
        startCompare();
    } else if (m_cleanFront >= 0) {
        refine();
    }
    cellsChanged();
    emit sideChanged(HexSide::Left);
    emit sideChanged(HexSide::Right);
    emit statusChanged();
}

// Comparing -----------------------------------------------------------------

void HexSession::recompare()
{
    if (isLoading()) {
        return;
    }
    at(HexSide::Left).document.forgetHistory();
    at(HexSide::Right).document.forgetHistory();
    m_undoOrder.clear();
    m_redoOrder.clear();
    startCompare();
}

void HexSession::startCompare()
{
    m_jobs.cancel(m_compareJob);
    m_compareJob = 0;
    m_cleanFront = -1;
    m_lengthChange = 0;
    m_compareError.clear();
    const HexContent left = content(HexSide::Left);
    const HexContent right = content(HexSide::Right);
    const bool first = !isCompared();
    if (first) {
        m_alignment = HexAlignment::uncompared(left.size(), right.size());
    }
    if (isLoading()) {
        cellsChanged();
        emit statusChanged();
        return;
    }
    m_isFirstCompare = first;
    if (!hasBothSides()) {
        ByteComparison alone;
        alone.ranges = HexAlignment::uncompared(left.size(), right.size()).ranges();
        compareDone(alone);
        return;
    }
    m_phase = Phase::Comparing;
    m_progress = std::make_shared<std::atomic_int>(0);
    m_progressTimer.start();
    m_compareJob = m_jobs.start([this, left, right, alignment = m_settings.alignment,
                                 progress = m_progress](const folders::JobToken& token) -> std::function<void()> {
        CompareControl control;
        control.isCancelled = [&token] { return token.isCancelled(); };
        control.progress = [progress](int percent) { progress->store(percent); };
        const ByteComparison result =
            compareHexContents(left, right, {0, left.size(), 0, right.size()}, alignment, control);
        return [this, result] { compareDone(result); };
    });
    cellsChanged();
    emit statusChanged();
}

void HexSession::compareDone(const ByteComparison& result)
{
    m_compareJob = 0;
    m_progressTimer.stop();
    m_loadSeconds = m_loadTimer.isValid() && m_isFirstCompare ? double(m_loadTimer.elapsed()) / 1000 : m_loadSeconds;
    if (result.outcome == ByteComparisonOutcome::Finished) {
        m_phase = Phase::Compared;
        m_alignment = HexAlignment(result.ranges);
    } else {
        m_phase = Phase::Nothing;
        m_compareError = tr("The files could not be read while they were compared.");
    }
    cellsChanged();
    emit sideChanged(HexSide::Left);
    emit sideChanged(HexSide::Right);
    emit statusChanged();
    if (m_isFirstCompare && m_phase == Phase::Compared) {
        emit compared();
    }
}

void HexSession::cancelCompare()
{
    if (!isComparing()) {
        return;
    }
    m_jobs.cancel(m_compareJob);
    m_compareJob = 0;
    m_progressTimer.stop();
    m_phase = Phase::Nothing;
    m_compareError = tr("The comparison was stopped.");
    emit sideChanged(HexSide::Left);
    emit sideChanged(HexSide::Right);
    emit statusChanged();
}

void HexSession::setFilter(HexFilter filter)
{
    if (m_filter != filter) {
        m_filter = filter;
        cellsChanged();
        emit statusChanged();
    }
}

void HexSession::cellsChanged()
{
    // Without a comparison there are no differences to choose by.
    const bool filtered = isCompared() && hasBothSides();
    m_visible = HexVisibleCells(m_alignment, filtered ? m_filter : HexFilter::All);
    emit alignmentChanged();
}

// Editing -------------------------------------------------------------------

void HexSession::edit(HexSide side, const HexSpans& spans, bool amend)
{
    if (spans.empty() || !canEdit(side)) {
        return;
    }
    Side& own = at(side);
    const size_t before = own.document.undoCount();
    if (amend && !m_undoOrder.empty() && m_undoOrder.back() == side) {
        own.document.amend(spans);
    } else {
        own.document.apply(spans);
    }
    if (own.document.undoCount() > before) {
        m_undoOrder.push_back(side);
    }
    m_redoOrder.clear();
    followEdit(side, spans);
}

void HexSession::undo()
{
    if (m_undoOrder.empty() || !isCompared()) {
        return;
    }
    const HexSide side = m_undoOrder.back();
    m_undoOrder.pop_back();
    m_redoOrder.push_back(side);
    const HexSpans spans = at(side).document.undo();
    followEdit(side, spans);
    if (!spans.empty()) {
        emit edited(side, spans.front().offset);
    }
}

void HexSession::redo()
{
    if (m_redoOrder.empty() || !isCompared()) {
        return;
    }
    const HexSide side = m_redoOrder.back();
    m_redoOrder.pop_back();
    m_undoOrder.push_back(side);
    const HexSpans spans = at(side).document.redo();
    followEdit(side, spans);
    if (!spans.empty()) {
        emit edited(side, spans.front().offset);
    }
}

void HexSession::followEdit(HexSide side, const HexSpans& spans)
{
    if (spans.empty()) {
        return;
    }
    markEdited(side, spans);
    m_alignment.applyEdit(side, spans);
    refine();
    cellsChanged();
    emit sideChanged(side);
    emit statusChanged();
}

// The cells at both ends keep their number from the end they are at, whatever is edited between them.
void HexSession::markEdited(HexSide side, const HexSpans& spans)
{
    const qint64 start = spans.front().offset;
    const qint64 end = spans.back().offset + spans.back().removed;
    const qint64 front = start == 0 ? 0 : m_alignment.cellOf(side, start - 1) + 1;
    const qint64 back = m_alignment.cellCount() - m_alignment.cellOf(side, end);
    const bool isFirst = m_cleanFront < 0;
    m_cleanFront = isFirst ? front : std::min(m_cleanFront, front);
    m_cleanBack = isFirst ? back : std::min(m_cleanBack, back);
    for (const HexSpan& span : spans) {
        m_lengthChange += piecesLength(span.inserted) - span.removed;
    }
}

void HexSession::refine()
{
    m_jobs.cancel(m_compareJob);
    m_compareJob = 0;
    if (!hasBothSides()) {
        m_cleanFront = -1;
        m_lengthChange = 0;
        return;
    }
    const HexContent left = content(HexSide::Left);
    const HexContent right = content(HexSide::Right);
    const qint64 cells = m_alignment.cellCount();
    const bool whole = left.size() + right.size() <= smallEnough
        || (m_settings.alignment == ByteAlignment::None && m_lengthChange != 0);
    const qint64 first = whole ? 0 : std::max<qint64>(0, m_cleanFront - cellsAround);
    const qint64 last = whole ? cells : std::min(cells, cells - m_cleanBack + cellsAround);
    const HexWindow window{m_alignment.offsetAt(HexSide::Left, first), m_alignment.offsetAt(HexSide::Left, last),
                           m_alignment.offsetAt(HexSide::Right, first), m_alignment.offsetAt(HexSide::Right, last)};
    m_compareJob = m_jobs.start([this, left, right, window, first, last, alignment = m_settings.alignment](
                                    const folders::JobToken& token) -> std::function<void()> {
        CompareControl control;
        control.isCancelled = [&token] { return token.isCancelled(); };
        const ByteComparison result = compareHexContents(left, right, window, alignment, control);
        return [this, result, first, last] {
            m_compareJob = 0;
            m_cleanFront = -1;
            m_lengthChange = 0;
            if (result.outcome != ByteComparisonOutcome::Finished) {
                m_phase = Phase::Nothing;
                m_compareError = tr("The files could not be read while they were compared.");
            } else {
                m_alignment.replaceCells(first, last, result.ranges);
            }
            cellsChanged();
            emit statusChanged();
        };
    });
}

// The disk ------------------------------------------------------------------

void HexSession::save(HexSide side, const SaveOptions& options)
{
    Side& own = at(side);
    if (own.isSaving) {
        own.saveNext = options;
        return;
    }
    HexSaveRequest request;
    request.path = options.path;
    request.content = own.document.content();
    request.format = own.file.format;
    if (options.path == own.file.path && !options.mayReplaceChanged && own.state == FileState::Loaded) {
        request.expected = own.file.stamp;
    }
    request.replaceReadOnly = options.replaceReadOnly;
    request.backup = options.backup;
    request.memoryLimit = m_settings.memoryLimit * megabyte;
    own.isSaving = true;
    emit statusChanged();
    m_jobs.start([this, side, request, state = own.document.state()](
                     const folders::JobToken&) -> std::function<void()> {
        const HexSaved saved = saveHexFile(request);
        return [this, side, saved, state, path = request.path] {
            Side& target = at(side);
            target.isSaving = false;
            if (saved.error.ok()) {
                target.document.setSaved(state);
                target.file.path = path;
                target.file.stamp = saved.stamp;
                target.state = FileState::Loaded;
                // Bytes edited meanwhile are not those of the file.
                if (saved.content && target.document.state() == state) {
                    target.document.rebase(*saved.content);
                }
            }
            emit sideChanged(side);
            emit statusChanged();
            emit alignmentChanged();
            // A save asked for meanwhile, when it has something left to save.
            const std::optional<SaveOptions> next = std::exchange(target.saveNext, std::nullopt);
            if (saved.error.ok() && next && (target.document.state() != state || next->path != path)) {
                save(side, *next);
                return;
            }
            emit saveFinished(side, path, saved.error);
        };
    });
}

void HexSession::checkDisk()
{
    for (const HexSide side : {HexSide::Left, HexSide::Right}) {
        const Side& own = at(side);
        if (own.state != FileState::Loaded || own.file.path.isEmpty() || own.isSaving) {
            continue;
        }
        m_jobs.start([this, side, path = own.file.path,
                      known = own.file.stamp](const folders::JobToken&) -> std::function<void()> {
            const std::optional<FileStamp> now = fileStamp(path);
            return [this, side, path, known, now] {
                Side& target = at(side);
                // Only once for each change, and not when the side shows something else by now.
                if (now && now->exists && *now != known && target.file.path == path && target.file.stamp == known
                    && !target.isSaving && target.state == FileState::Loaded && target.reported != *now) {
                    target.reported = *now;
                    emit changedOnDisk(side);
                }
            };
        });
    }
}

void HexSession::fetch(HexSide side, qint64 offset, qint64 length)
{
    const std::pair<int, qint64> key(int(side), offset / fetchBlock);
    if (m_fetching.contains(key)) {
        return;
    }
    m_fetching.insert(key);
    m_jobs.start([this, key, offset, length,
                  bytes = content(side)](const folders::JobToken&) -> std::function<void()> {
        bytes.fetch(offset, length);
        return [this, key] {
            m_fetching.remove(key);
            emit bytesFetched();
        };
    });
}

} // namespace chrono_compare
