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
#include "picturecompare/picture_colors.h"
#include "picturecompare/picture_file.h"
#include "picturecompare/picture_levels.h"
#include "picturecompare/picture_side.h"
#include "picturecompare/picture_transform.h"

#include <QElapsedTimer>
#include <QTimer>

#include <array>

// --- Version ------------------------------------------------------------
// picture_session.h 0.2.26

// --- Version history ----------------------------------------------------
// v0.2.26: Initial release

namespace chrono_compare {

// The two pictures of a Picture Compare: reading them, how they are turned and stand over each other, and their
// differences, worked out on other threads. It shows nothing itself.
class PictureSession : public QObject
{
    Q_OBJECT

public:
    enum class FileState { Empty, Loading, Loaded, Failed };
    enum class Result { Same, Unimportant, Important };

    explicit PictureSession(QObject* parent = nullptr);
    ~PictureSession() override;

    const PictureSettings& settings() const { return m_settings; }
    void setSettings(const PictureSettings& settings);
    void setColors(const PictureDifferenceColors& colors);
    bool isShaded() const { return m_isShaded; }
    void setShaded(bool isShaded);

    void open(PictureSide side, const QString& path);
    void open(const QString& leftPath, const QString& rightPath);
    void openImage(PictureSide side, const QImage& image);
    // As they stand: turned and shifted as before.
    void reload();
    void reload(PictureSide side);
    void recompare();
    void swapSides();

    FileState fileState(PictureSide side) const { return at(side).state; }
    const PictureFile& file(PictureSide side) const { return at(side).file; }
    bool hasPicture(PictureSide side) const { return !at(side).file.pixels.isEmpty(); }
    bool hasBothSides() const { return hasPicture(PictureSide::Left) && hasPicture(PictureSide::Right); }
    bool isLoading() const;

    PictureTurn turn(PictureSide side) const { return at(side).turn; }
    void setTurn(PictureSide side, PictureTurn turn);
    QPoint offset() const { return m_offset; }
    void setOffset(QPoint offset);

    // Turned and enlarged, as they are compared.
    const PicturePixels& pixels(PictureSide side) const { return m_prepared.sides[size_t(side)].pixels; }
    const PictureLevels& levels(PictureSide side) const { return m_prepared.sides[size_t(side)].levels; }
    // In the left picture: where a picture is, and where any is.
    QRect area(PictureSide side) const;
    QRect canvas() const { return area(PictureSide::Left).united(area(PictureSide::Right)); }

    bool isComparing() const { return m_compareJob != 0; }
    bool isCompared() const { return m_isCompared; }
    // Pictures that are slow to compare; the person may stop it.
    bool isSlow() const { return m_isSlow; }
    void cancelCompare();
    QString compareError() const { return m_compareError; }
    double loadSeconds() const { return m_loadSeconds; }
    const PictureDifference& difference() const { return m_difference; }
    const PictureLevels& differenceLevels() const { return m_differenceLevels; }
    const QList<PictureMetadataRow>& metadata() const { return m_metadata; }
    bool hasMetadataDifferences() const;
    // Nothing: not compared, or a side is missing.
    std::optional<Result> result() const;

    // Looks whether another program changed the files; answers with changedOnDisk().
    void checkDisk();

signals:
    void sideChanged(chrono_compare::PictureSide side);
    void picturesChanged(); // what is drawn
    void settingsChanged();
    void statusChanged();
    void compared(); // for the first time after loading
    void changedOnDisk(chrono_compare::PictureSide side);

private:
    struct Side
    {
        PictureFile file;
        FileState state = FileState::Empty;
        PictureTurn turn;
        quint64 loadJob = 0;
        std::stop_source loadStop;
        FileStamp reported; // the change on disk that was told already
    };
    struct PreparedSide
    {
        PicturePixels original;
        PictureTurn turn;
        QSize size; // asked for
        PicturePixels pixels;
        PictureLevels levels;
    };
    struct Prepared
    {
        std::array<PreparedSide, 2> sides;
    };
    struct Compared
    {
        Prepared prepared;
        PictureDifference difference;
        PictureLevels levels;
        bool hasRoom = true;
    };

    Side& at(PictureSide side) { return m_sides[size_t(side)]; }
    const Side& at(PictureSide side) const { return m_sides[size_t(side)]; }
    void startLoad(PictureSide side, const QString& path);
    void cancelLoad(PictureSide side);
    void loaded(PictureSide side, const PictureFile& file);
    void alignMetadata();
    void stopCompare();
    void requestCompare();
    void startCompare();
    void compareDone(const Compared& done);
    static Compared work(Prepared prepared, PictureCompareRequest request, bool autoScale, bool hasAlpha,
                         const PictureCancelled& isCancelled);

    PictureSettings m_settings;
    PictureDifferenceColors m_colors;
    bool m_isShaded = true;
    std::array<Side, 2> m_sides;
    QPoint m_offset;

    Prepared m_prepared;
    PictureDifference m_difference;
    PictureLevels m_differenceLevels;
    QList<PictureMetadataRow> m_metadata;

    bool m_isCompared = false;
    bool m_isFirstCompare = true;
    bool m_compareAgain = false;
    bool m_isSlow = false;
    quint64 m_compareJob = 0;
    QString m_compareError;
    QElapsedTimer m_loadTimer;
    double m_loadSeconds = -1;
    QTimer m_slowTimer;
    folders::BackgroundJobs m_jobs;
};

} // namespace chrono_compare
