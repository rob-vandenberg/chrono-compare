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

#pragma once

#include "folders/background_jobs.h"
#include "mediacompare/media_comparison.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <array>
#include <atomic>

// --- Version ------------------------------------------------------------
// media_session.h 0.2.25

// --- Version history ----------------------------------------------------
// v0.2.25: Initial release

namespace chrono_compare {

// What a Media Compare works on: both files and how they compare, and the work on other threads. It shows nothing
// itself, and it only reads.
class MediaSession : public QObject
{
    Q_OBJECT

public:
    enum class FileState { Empty, Loading, Loaded, Failed };

    explicit MediaSession(QObject* parent = nullptr);
    ~MediaSession() override;

    const MediaSettings& settings() const { return m_settings; }
    void setSettings(const MediaSettings& settings);

    void open(MediaSide side, const QString& path);
    void open(const QString& leftPath, const QString& rightPath);
    void reload();
    void recompare();
    void swapSides();

    FileState fileState(MediaSide side) const { return at(side).state; }
    const MediaFile& file(MediaSide side) const { return at(side).file; }
    bool isLoading() const;
    bool hasBothSides() const;

    const MediaComparison& comparison() const { return m_comparison; }
    // The tags are compared; the sound may still be.
    bool isCompared() const { return m_isCompared; }
    bool isComparingSound() const { return m_soundJob != 0; }
    int progress() const { return m_progress ? m_progress->load() : 0; }
    // Why it is not known whether the sound is the same; empty when it is known.
    QString soundError() const { return m_soundError; }
    void cancelSound();
    // Tags and sound are compared, and nothing is open.
    bool isFinished() const;
    double loadSeconds() const { return m_loadSeconds; }

    // Looks whether another program changed the files; answers with changedOnDisk().
    void checkDisk();

signals:
    void rowsChanged();
    void sideChanged(chrono_compare::MediaSide side);
    void statusChanged();
    void compared(); // everything, the sound too
    void changedOnDisk(chrono_compare::MediaSide side);

private:
    struct Side
    {
        MediaFile file;
        FileState state = FileState::Empty;
        quint64 job = 0;
        std::stop_source stop;
        FileStamp reported; // the change on disk that was told already
    };

    Side& at(MediaSide side) { return m_sides[size_t(side)]; }
    const Side& at(MediaSide side) const { return m_sides[size_t(side)]; }
    void cancelLoad(MediaSide side);
    void cancelCompare();
    void startLoad(MediaSide side, QString path); // a copy: the path may be that of the side itself
    void loaded(MediaSide side, const MediaFile& file);
    void startCompare();
    void tagsCompared(const MediaComparison& comparison);
    void startSound();

    MediaSettings m_settings;
    std::array<Side, 2> m_sides;
    MediaComparison m_comparison;
    bool m_isCompared = false;
    quint64 m_compareJob = 0;
    quint64 m_soundJob = 0;
    SoundVerdict m_sound = SoundVerdict::Unknown;
    QString m_soundError;
    std::shared_ptr<std::atomic_int> m_progress;
    QTimer m_progressTimer;
    QElapsedTimer m_loadTimer;
    double m_loadSeconds = -1;
    folders::BackgroundJobs m_jobs;
};

} // namespace chrono_compare
