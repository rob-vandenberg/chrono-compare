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

#include "picturecompare/picture_session.h"

#include "formats/file_format_library.h"

#include <algorithm>

// --- Version ------------------------------------------------------------
// picture_session.cpp 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

namespace {

constexpr int maximumJobs = 16;
constexpr int slowMilliseconds = 700;

} // namespace

PictureSession::PictureSession(QObject* parent)
    : QObject(parent)
    , m_jobs(maximumJobs)
{
    m_slowTimer.setSingleShot(true);
    m_slowTimer.setInterval(slowMilliseconds);
    connect(&m_slowTimer, &QTimer::timeout, this, [this] {
        m_isSlow = true;
        emit statusChanged();
    });
}

PictureSession::~PictureSession()
{
    cancelLoad(PictureSide::Left);
    cancelLoad(PictureSide::Right);
}

void PictureSession::setSettings(const PictureSettings& settings)
{
    if (settings == m_settings) {
        return;
    }
    const PictureSettings old = std::exchange(m_settings, settings);
    const auto formatOf = [](const PictureSettings& from, PictureSide side) {
        return side == PictureSide::Left || from.sameFormat ? from.leftFormat : from.rightFormat;
    };
    for (const PictureSide side : {PictureSide::Left, PictureSide::Right}) {
        if (formatOf(old, side) != formatOf(settings, side) && !at(side).file.path.isEmpty()) {
            startLoad(side, at(side).file.path);
        }
    }
    emit settingsChanged();
    if (old.mode != settings.mode || old.tolerance != settings.tolerance || old.blendPercent != settings.blendPercent
        || old.ignoreUnimportant != settings.ignoreUnimportant || old.autoScale != settings.autoScale
        || old.replacements != settings.replacements) {
        requestCompare();
    }
    emit statusChanged();
}

void PictureSession::setColors(const PictureDifferenceColors& colors)
{
    if (m_colors != colors) {
        m_colors = colors;
        requestCompare();
    }
}

void PictureSession::setShaded(bool isShaded)
{
    if (m_isShaded != isShaded) {
        m_isShaded = isShaded;
        emit settingsChanged();
        requestCompare();
    }
}

bool PictureSession::isLoading() const
{
    return fileState(PictureSide::Left) == FileState::Loading || fileState(PictureSide::Right) == FileState::Loading;
}

// Loading -------------------------------------------------------------------

void PictureSession::open(PictureSide side, const QString& path)
{
    at(side).turn = {};
    m_offset = {};
    startLoad(side, path);
}

void PictureSession::open(const QString& leftPath, const QString& rightPath)
{
    at(PictureSide::Left).file = {.path = leftPath};
    at(PictureSide::Right).file = {.path = rightPath};
    open(PictureSide::Left, leftPath);
    open(PictureSide::Right, rightPath);
}

void PictureSession::openImage(PictureSide side, const QImage& image)
{
    at(side).turn = {};
    m_offset = {};
    startLoad(side, {});
    // Converting a large picture takes time too.
    m_jobs.cancel(at(side).loadJob);
    at(side).loadJob = m_jobs.start([this, side, image](const folders::JobToken&) -> std::function<void()> {
        const PictureFile file = pictureFileOf(image);
        return [this, side, file] { loaded(side, file); };
    });
}

void PictureSession::cancelLoad(PictureSide side)
{
    at(side).loadStop.request_stop();
    m_jobs.cancel(at(side).loadJob);
}

void PictureSession::startLoad(PictureSide side, const QString& path)
{
    if (!isLoading()) {
        m_loadTimer.start();
    }
    cancelLoad(side);
    stopCompare();
    m_slowTimer.start();
    m_isFirstCompare = true;
    m_isCompared = false;
    m_compareError.clear();
    Side& own = at(side);
    own.state = FileState::Loading;
    own.file = {.path = path};
    own.reported = {};
    own.loadStop = {};
    m_prepared.sides[size_t(side)] = {};
    m_difference = {};
    m_differenceLevels = {};
    PictureLoadRequest request;
    request.path = path;
    request.formatPath = at(otherSide(side)).file.path;
    request.formatId =
        side == PictureSide::Left || m_settings.sameFormat ? m_settings.leftFormat : m_settings.rightFormat;
    request.formats = FileFormatLibrary::instance().formats();
    own.loadJob = m_jobs.start(
        [this, side, request, stop = own.loadStop.get_token()](const folders::JobToken&) -> std::function<void()> {
            const PictureFile file = loadPictureFile(request, stop);
            return [this, side, file] { loaded(side, file); };
        });
    emit sideChanged(side);
    emit picturesChanged();
    emit statusChanged();
}

void PictureSession::loaded(PictureSide side, const PictureFile& file)
{
    Side& own = at(side);
    own.file = file;
    own.state = !file.error.ok()  ? FileState::Failed
        : file.pixels.isEmpty() ? FileState::Empty
                                : FileState::Loaded;
    alignMetadata();
    emit sideChanged(side);
    requestCompare();
}

void PictureSession::alignMetadata()
{
    m_metadata = alignPictureMetadata(at(PictureSide::Left).file.metadata, at(PictureSide::Right).file.metadata);
    if (!hasBothSides()) {
        for (PictureMetadataRow& row : m_metadata) {
            row.isDifferent = false; // there is nothing to differ from
        }
    }
}

void PictureSession::reload()
{
    reload(PictureSide::Left);
    reload(PictureSide::Right);
}

void PictureSession::reload(PictureSide side)
{
    // What came from the clipboard is as it was.
    if (!at(side).file.path.isEmpty()) {
        startLoad(side, at(side).file.path);
    }
}

void PictureSession::recompare()
{
    if (!isLoading()) {
        m_compareError.clear();
        requestCompare();
    }
}

void PictureSession::swapSides()
{
    if (isLoading()) {
        return;
    }
    stopCompare();
    std::swap(m_sides[0], m_sides[1]);
    std::swap(m_prepared.sides[0], m_prepared.sides[1]);
    if (!m_settings.sameFormat) {
        std::swap(m_settings.leftFormat, m_settings.rightFormat);
    }
    m_offset = -m_offset;
    m_difference.overlap = {};
    m_differenceLevels = {};
    alignMetadata();
    emit sideChanged(PictureSide::Left);
    emit sideChanged(PictureSide::Right);
    emit picturesChanged();
    requestCompare();
}

// Comparing -----------------------------------------------------------------

void PictureSession::setTurn(PictureSide side, PictureTurn turn)
{
    if (at(side).turn != turn) {
        at(side).turn = turn;
        requestCompare();
    }
}

void PictureSession::setOffset(QPoint offset)
{
    const QPoint within = offsetWithin(pixels(PictureSide::Left).size(), pixels(PictureSide::Right).size(), offset);
    if (m_offset != within) {
        m_offset = within;
        emit picturesChanged();
        requestCompare();
    }
}

QRect PictureSession::area(PictureSide side) const
{
    return QRect(side == PictureSide::Left ? QPoint() : m_offset, pixels(side).size());
}

void PictureSession::stopCompare()
{
    m_jobs.cancel(m_compareJob);
    m_compareJob = 0;
    m_compareAgain = false;
    m_slowTimer.stop();
    m_isSlow = false;
}

// One after the other, always the newest wishes: while something is dragged each result is still seen.
void PictureSession::requestCompare()
{
    if (isLoading()) {
        emit statusChanged();
    } else if (isComparing()) {
        m_compareAgain = true;
    } else {
        startCompare();
    }
}

void PictureSession::startCompare()
{
    m_compareAgain = false;
    Prepared prepared = m_prepared;
    for (const PictureSide side : {PictureSide::Left, PictureSide::Right}) {
        PreparedSide& own = prepared.sides[size_t(side)];
        if (own.original != at(side).file.pixels || own.turn != at(side).turn) {
            own = {.original = at(side).file.pixels, .turn = at(side).turn, .size = {}, .pixels = {}, .levels = {}};
        }
    }
    PictureCompareRequest request;
    request.offset = m_offset;
    request.mode = m_settings.mode;
    request.tolerance = m_settings.tolerance;
    request.blendPercent = m_settings.blendPercent;
    request.ignoreUnimportant = m_settings.ignoreUnimportant;
    request.replacements = m_settings.replacements;
    request.colors = m_colors;
    request.isShaded = m_isShaded;
    const bool hasAlpha = file(PictureSide::Left).hasAlpha || file(PictureSide::Right).hasAlpha;
    if (!m_slowTimer.isActive() && !m_isSlow) {
        m_slowTimer.start();
    }
    m_compareJob = m_jobs.start([this, prepared, request, autoScale = m_settings.autoScale,
                                 hasAlpha](const folders::JobToken& token) -> std::function<void()> {
        const Compared compared =
            work(prepared, request, autoScale, hasAlpha, [&token] { return token.isCancelled(); });
        return [this, compared] { compareDone(compared); };
    });
    emit statusChanged();
}

PictureSession::Compared PictureSession::work(Prepared prepared, PictureCompareRequest request, bool autoScale,
                                              bool hasAlpha, const PictureCancelled& isCancelled)
{
    Compared compared;
    std::array<PicturePixels, 2> turned;
    for (size_t i = 0; i < 2; ++i) {
        const PreparedSide& side = prepared.sides[i];
        const bool isTurned = !side.pixels.isEmpty() && !side.size.isValid();
        turned[i] = isTurned ? side.pixels : turnedPicture(side.original, side.turn, isCancelled);
    }
    const PictureSizes sizes = autoScale ? autoScaledSizes(turned[0].size(), turned[1].size())
                                         : PictureSizes{turned[0].size(), turned[1].size()};
    for (size_t i = 0; i < 2; ++i) {
        PreparedSide& side = prepared.sides[i];
        const QSize size = i == 0 ? sizes.left : sizes.right;
        const bool isScaled = size != turned[i].size();
        if (side.pixels.isEmpty() || side.pixels.size() != size || side.size != (isScaled ? size : QSize())) {
            side.pixels = isScaled ? scaledPicture(turned[i], size, isCancelled) : turned[i];
            side.size = isScaled ? size : QSize();
            // A side without transparency is only drawn faster; the pixels are the same.
            side.levels = pictureLevels(side.pixels, hasAlpha, isCancelled);
        }
        compared.hasRoom = compared.hasRoom && side.pixels.isEmpty() == side.original.isEmpty();
    }
    request.left = prepared.sides[0].pixels;
    request.right = prepared.sides[1].pixels;
    request.offset = offsetWithin(request.left.size(), request.right.size(), request.offset);
    compared.difference = comparePictures(request, isCancelled);
    compared.hasRoom = compared.hasRoom && compared.difference.outcome != PictureDifference::Outcome::NoRoom;
    compared.levels =
        pictureLevels(compared.difference.picture, hasAlpha && request.mode == PictureMode::Blend, isCancelled);
    compared.prepared = std::move(prepared);
    return compared;
}

void PictureSession::compareDone(const Compared& done)
{
    m_compareJob = 0;
    m_prepared = done.prepared;
    m_difference = done.difference;
    m_differenceLevels = done.levels;
    if (hasBothSides()) {
        m_offset = offsetWithin(pixels(PictureSide::Left).size(), pixels(PictureSide::Right).size(), m_offset);
    }
    m_isCompared = done.hasRoom;
    m_compareError = done.hasRoom ? QString() : tr("There is not enough memory to compare the pictures.");
    const bool isFirst = std::exchange(m_isFirstCompare, false);
    if (isFirst) {
        m_loadSeconds = m_loadTimer.isValid() ? double(m_loadTimer.elapsed()) / 1000 : -1;
    }
    if (m_compareAgain) {
        startCompare();
    } else {
        stopCompare();
    }
    emit picturesChanged();
    emit statusChanged();
    if (isFirst && m_isCompared) {
        emit compared();
    }
}

void PictureSession::cancelCompare()
{
    if (!isComparing()) {
        return;
    }
    stopCompare();
    m_isCompared = false;
    m_compareError = tr("The comparison was stopped.");
    emit picturesChanged();
    emit statusChanged();
}

bool PictureSession::hasMetadataDifferences() const
{
    return std::ranges::any_of(m_metadata, &PictureMetadataRow::isDifferent);
}

std::optional<PictureSession::Result> PictureSession::result() const
{
    if (!m_isCompared || !hasBothSides()) {
        return std::nullopt;
    }
    if (m_difference.important() > 0 || (m_settings.compareMetadata && hasMetadataDifferences())) {
        return Result::Important;
    }
    return m_difference.similar > 0 ? Result::Unimportant : Result::Same;
}

// The disk ------------------------------------------------------------------

void PictureSession::checkDisk()
{
    for (const PictureSide side : {PictureSide::Left, PictureSide::Right}) {
        const Side& own = at(side);
        if (own.state != FileState::Loaded || own.file.path.isEmpty()) {
            continue;
        }
        m_jobs.start([this, side, path = own.file.path,
                      known = own.file.stamp](const folders::JobToken&) -> std::function<void()> {
            const std::optional<FileStamp> now = fileStamp(path);
            return [this, side, path, known, now] {
                Side& target = at(side);
                // Only once for each change, and not when the side shows something else by now.
                if (now && now->exists && *now != known && target.file.path == path && target.file.stamp == known
                    && target.state == FileState::Loaded && target.reported != *now) {
                    target.reported = *now;
                    emit changedOnDisk(side);
                }
            };
        });
    }
}

} // namespace chrono_compare
