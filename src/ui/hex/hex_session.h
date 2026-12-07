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
#include "hex/hex_document.h"
#include "hex/hex_file.h"
#include "hex/hex_settings.h"
#include "hex/hex_visible_cells.h"

#include <QElapsedTimer>
#include <QObject>
#include <QSet>
#include <QTimer>

#include <array>
#include <atomic>
#include <optional>

// --- Version ------------------------------------------------------------
// hex_session.h 0.0.14

// --- Version history ----------------------------------------------------
// v0.0.14: A side that is no file is reloaded too
// v0.0.11: Initial release

namespace chrono_compare {

// The two files of a Hex Compare: their bytes, how they stand next to each
// other, and the work on other threads. It shows nothing itself.
class HexSession : public QObject
{
    Q_OBJECT

public:
    enum class FileState { Empty, Loading, Loaded, Failed };

    explicit HexSession(QObject* parent = nullptr);
    ~HexSession() override;

    const HexSettings& settings() const { return m_settings; }
    // Edited sides keep their bytes. Does not open anything.
    void setSettings(const HexSettings& settings);

    void open(HexSide side, const QString& path);
    void open(const QString& leftPath, const QString& rightPath);
    // Bytes that are no file (the clipboard).
    void openBytes(HexSide side, const QByteArray& bytes);
    void reload();
    // Drops the edits; what came from the clipboard is as it was opened.
    void reload(HexSide side);
    // Compares again; the edits stay, but can no longer be undone.
    void recompare();
    void swapSides();

    FileState fileState(HexSide side) const { return at(side).state; }
    const HexFile& file(HexSide side) const { return at(side).file; }
    const HexDocument& document(HexSide side) const { return at(side).document; }
    const HexContent& content(HexSide side) const { return at(side).document.content(); }
    bool isModified(HexSide side) const { return at(side).document.isModified(); }
    bool isModified() const { return isModified(HexSide::Left) || isModified(HexSide::Right); }
    bool canEdit(HexSide side) const;
    bool hasBothSides() const { return hasBytes(HexSide::Left) && hasBytes(HexSide::Right); }

    bool isLoading() const;
    bool isComparing() const { return m_phase == Phase::Comparing; }
    bool isCompared() const { return m_phase == Phase::Compared; }
    int progress() const { return m_progress ? m_progress->load() : 0; }
    QString compareError() const { return m_compareError; }
    double loadSeconds() const { return m_loadSeconds; }
    // Stops comparing; nothing can be edited until it is compared again.
    void cancelCompare();

    const HexAlignment& alignment() const { return m_alignment; }
    const HexVisibleCells& visible() const { return m_visible; }
    HexFilter filter() const { return m_filter; }
    void setFilter(HexFilter filter);

    void edit(HexSide side, const HexSpans& spans, bool amend = false);
    bool canUndo() const { return !m_undoOrder.empty(); }
    bool canRedo() const { return !m_redoOrder.empty(); }
    void undo();
    void redo();

    struct SaveOptions
    {
        QString path{};
        BackupSettings backup{};
        bool mayReplaceChanged = false;
        bool replaceReadOnly = false;
    };
    void save(HexSide side, const SaveOptions& options);
    bool isSaving() const { return at(HexSide::Left).isSaving || at(HexSide::Right).isSaving; }

    // Looks whether another program changed the files; answers with changedOnDisk().
    void checkDisk();
    // Reads bytes that are about to be shown.
    void fetch(HexSide side, qint64 offset, qint64 length);

signals:
    void alignmentChanged(); // the cells, or which of them are shown
    void bytesFetched();
    void sideChanged(chrono_compare::HexSide side);
    void statusChanged();
    void compared(); // for the first time after loading
    void edited(chrono_compare::HexSide side, qint64 offset); // by undo or redo, at this place
    void saveFinished(chrono_compare::HexSide side, const QString& path, const chrono_compare::FileError& error);
    void changedOnDisk(chrono_compare::HexSide side);

private:
    enum class Phase { Nothing, Comparing, Compared };
    struct Side
    {
        HexDocument document;
        HexFile file;
        FileState state = FileState::Empty;
        quint64 loadJob = 0;
        std::stop_source loadStop;
        bool isSaving = false;
        std::optional<SaveOptions> saveNext; // asked for while a save was running
        FileStamp reported; // the change on disk that was told already
    };

    Side& at(HexSide side) { return m_sides[size_t(side)]; }
    const Side& at(HexSide side) const { return m_sides[size_t(side)]; }
    bool hasBytes(HexSide side) const;
    void startLoad(HexSide side, const QString& path);
    void cancelLoad(HexSide side);
    void loaded(HexSide side, const HexFile& file);
    void forgetEdits(HexSide side);
    void startCompare();
    void compareDone(const ByteComparison& result);
    void markEdited(HexSide side, const HexSpans& spans);
    void refine();
    void followEdit(HexSide side, const HexSpans& spans);
    void cellsChanged();

    HexSettings m_settings;
    std::array<Side, 2> m_sides;
    HexAlignment m_alignment;
    HexVisibleCells m_visible;
    HexFilter m_filter = HexFilter::All;

    Phase m_phase = Phase::Nothing;
    bool m_isFirstCompare = true;
    quint64 m_compareJob = 0;
    std::shared_ptr<std::atomic_int> m_progress;
    QString m_compareError;
    QElapsedTimer m_loadTimer;
    double m_loadSeconds = -1;

    // Cells at both ends that no edit since the last comparison touched.
    qint64 m_cleanFront = -1; // -1: nothing was edited
    qint64 m_cleanBack = 0;
    qint64 m_lengthChange = 0;

    std::vector<HexSide> m_undoOrder;
    std::vector<HexSide> m_redoOrder;
    QSet<std::pair<int, qint64>> m_fetching;
    QTimer m_progressTimer;
    folders::BackgroundJobs m_jobs;
};

} // namespace chrono_compare
