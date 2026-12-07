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

#include "mediacompare/media_session.h"

// --- Version ------------------------------------------------------------
// media_session.cpp 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

namespace {

constexpr int maximumJobs = 16;

} // namespace

MediaSession::MediaSession(QObject* parent)
    : QObject(parent)
    , m_jobs(maximumJobs)
{
    m_progressTimer.setInterval(200);
    connect(&m_progressTimer, &QTimer::timeout, this, &MediaSession::statusChanged);
}

MediaSession::~MediaSession()
{
    cancelLoad(MediaSide::Left);
    cancelLoad(MediaSide::Right);
}

bool MediaSession::isLoading() const
{
    return fileState(MediaSide::Left) == FileState::Loading || fileState(MediaSide::Right) == FileState::Loading;
}

bool MediaSession::hasBothSides() const
{
    return fileState(MediaSide::Left) == FileState::Loaded && fileState(MediaSide::Right) == FileState::Loaded;
}

bool MediaSession::isFinished() const
{
    return m_isCompared && m_compareJob == 0 && m_soundJob == 0 && hasBothSides() && m_soundError.isEmpty();
}

void MediaSession::setSettings(const MediaSettings& settings)
{
    const bool rulesChanged = m_settings.unimportantFields != settings.unimportantFields;
    m_settings = settings;
    if (rulesChanged && !isLoading()) {
        startCompare();
    }
}

// Loading -------------------------------------------------------------------

void MediaSession::open(MediaSide side, const QString& path)
{
    startLoad(side, path);
}

void MediaSession::open(const QString& leftPath, const QString& rightPath)
{
    startLoad(MediaSide::Left, leftPath);
    startLoad(MediaSide::Right, rightPath);
}

void MediaSession::reload()
{
    open(file(MediaSide::Left).path, file(MediaSide::Right).path);
}

void MediaSession::cancelLoad(MediaSide side)
{
    at(side).stop.request_stop();
    m_jobs.cancel(at(side).job);
}

void MediaSession::cancelCompare()
{
    m_jobs.cancel(m_compareJob);
    m_jobs.cancel(m_soundJob);
    m_compareJob = 0;
    m_soundJob = 0;
    m_progressTimer.stop();
}

void MediaSession::startLoad(MediaSide side, QString path)
{
    if (!isLoading()) {
        m_loadTimer.start();
    }
    cancelLoad(side);
    cancelCompare();
    m_isCompared = false;
    m_sound = SoundVerdict::Unknown;
    m_soundError.clear();
    Side& own = at(side);
    own.file = {};
    own.file.path = path;
    own.reported = {};
    own.stop = {};
    own.state = FileState::Loading;
    own.job = m_jobs.start(
        [this, side, path, stop = own.stop.get_token()](const folders::JobToken&) -> std::function<void()> {
            const MediaFile file = loadMediaFile(path, stop);
            return [this, side, file] { loaded(side, file); };
        });
    emit sideChanged(side);
    emit statusChanged();
}

void MediaSession::loaded(MediaSide side, const MediaFile& file)
{
    Side& own = at(side);
    own.file = file;
    own.state = !file.error.ok()      ? FileState::Failed
        : file.path.isEmpty() ? FileState::Empty
                                      : FileState::Loaded;
    emit sideChanged(side);
    if (!isLoading()) {
        startCompare();
    }
}

void MediaSession::swapSides()
{
    if (isLoading()) {
        return;
    }
    std::swap(m_sides[0], m_sides[1]);
    emit sideChanged(MediaSide::Left);
    emit sideChanged(MediaSide::Right);
    startCompare();
}

// Comparing -----------------------------------------------------------------

void MediaSession::recompare()
{
    if (!isLoading()) {
        m_sound = SoundVerdict::Unknown;
        startCompare();
    }
}

void MediaSession::startCompare()
{
    cancelCompare();
    m_soundError.clear();
    m_compareJob = m_jobs.start([this, left = file(MediaSide::Left), right = file(MediaSide::Right),
                                 settings = m_settings, sound = m_sound, isPair = hasBothSides()](
                                    const folders::JobToken&) -> std::function<void()> {
        MediaComparison comparison = compareMedia(left, right, settings, sound);
        // A file alone differs from nothing.
        if (!isPair) {
            for (MediaRow& row : comparison.rows) {
                row.kind = DifferenceKind::Same;
            }
        }
        return [this, comparison] { tagsCompared(comparison); };
    });
    emit statusChanged();
}

void MediaSession::tagsCompared(const MediaComparison& comparison)
{
    m_compareJob = 0;
    m_comparison = comparison;
    m_isCompared = true;
    if (m_loadTimer.isValid()) {
        m_loadSeconds = double(m_loadTimer.elapsed()) / 1000;
        m_loadTimer.invalidate();
    }
    if (m_sound == SoundVerdict::Unknown && hasBothSides()
        && needsSoundComparison(file(MediaSide::Left), file(MediaSide::Right))) {
        startSound();
    }
    emit rowsChanged();
    emit statusChanged();
    if (isFinished()) {
        emit compared();
    }
}

void MediaSession::startSound()
{
    m_progress = std::make_shared<std::atomic_int>(0);
    m_progressTimer.start();
    m_soundJob = m_jobs.start([this, left = file(MediaSide::Left), right = file(MediaSide::Right),
                               progress = m_progress](const folders::JobToken& token) -> std::function<void()> {
        CompareControl control;
        control.isCancelled = [&token] { return token.isCancelled(); };
        control.progress = [progress](int percent) { progress->store(percent); };
        SoundVerdict verdict = SoundVerdict::Unknown;
        try {
            verdict = compareSound(left, right, control);
        } catch (const CompareCancelled&) {
            return {};
        }
        return [this, verdict] {
            m_soundJob = 0;
            m_progressTimer.stop();
            m_sound = verdict;
            if (verdict == SoundVerdict::Unknown) {
                m_soundError = tr("The sound could not be compared.");
            } else if (verdict == SoundVerdict::Different) {
                startCompare();
                return;
            }
            emit statusChanged();
            if (isFinished()) {
                emit compared();
            }
        };
    });
}

void MediaSession::cancelSound()
{
    if (m_soundJob != 0) {
        m_jobs.cancel(m_soundJob);
        m_soundJob = 0;
        m_progressTimer.stop();
        m_soundError = tr("The sound was not compared.");
        emit statusChanged();
    }
}

// The disk ------------------------------------------------------------------

void MediaSession::checkDisk()
{
    for (const MediaSide side : {MediaSide::Left, MediaSide::Right}) {
        const Side& own = at(side);
        if (own.state != FileState::Loaded) {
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
