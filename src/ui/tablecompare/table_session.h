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
#include "tablecompare/table_comparison.h"
#include "tablecompare/table_side.h"
#include "tablecompare/table_source.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <array>
#include <atomic>

// --- Version ------------------------------------------------------------
// table_session.h 0.2.36

// --- Version history ----------------------------------------------------
// v0.2.36: Work on another thread stops editing, and names the contents it was worked out from
// v0.2.27: Initial release

namespace chrono_compare {

// The two files of a Table Compare: their tables, how the rows stand next to each other, and the work on other
// threads. It shows nothing itself.
class TableSession : public QObject
{
    Q_OBJECT

public:
    enum class FileState { Empty, Loading, Loaded, Failed };

    struct Side
    {
        QString path{};
        QString caption{}; // of a text that is no file
        QString text{};    // that text
        FileFormat format{};
        TableContent content{}; // without its sheets
        TableDocument document{};
        TableValueReader reader{};
        FileState state = FileState::Empty;
        bool isSaving = false;
        quint64 opening = 0; // which opening of a file this is
    };

    explicit TableSession(QObject* parent = nullptr);
    ~TableSession() override;

    const TableSessionSettings& settings() const { return m_settings; }
    // Edited sides are not read again. Does not open anything.
    void setSettings(const TableSessionSettings& settings);

    void open(TableSide side, const QString& path);
    void open(const QString& leftPath, const QString& rightPath);
    void openText(TableSide side, const QString& text, const QString& caption);
    void reload();
    void reload(TableSide side);
    void cancelLoad();
    // Compares again; the edits stay, but can no longer be undone.
    void recompare();
    void swapSides();

    const Side& side(TableSide side) const { return m_sides[size_t(side)]; }
    const TableDocument& document(TableSide side) const { return m_sides[size_t(side)].document; }
    bool isModified(TableSide side) const { return document(side).isModified(); }
    bool isModified() const { return isModified(TableSide::Left) || isModified(TableSide::Right); }
    bool canEdit(TableSide side) const;
    bool hasBothSides() const;
    bool isLoading() const;
    bool isComparing() const { return m_isComparing; }
    bool isCompared() const { return m_isCompared; }
    // Compared, and nothing was edited since.
    bool isCurrent() const
    {
        return m_isCompared && !m_isComparing && !m_recompare.isActive() && m_compareError.isEmpty();
    }
    int progress() const { return m_progress ? m_progress->load() : 0; }
    QString compareError() const { return m_compareError; }
    double loadSeconds() const { return m_loadSeconds; }
    void cancelCompare();

    const TableComparison& comparison() const { return m_comparison; }
    // The sheet of a side in a comparison sheet; null when there is none.
    const TableSheet* sheet(TableSide side, int number) const;
    DifferenceKind cellKind(int number, const TableComparedRow& row, int column) const;
    QString cell(TableSide side, int number, int fileRow, int column) const;
    const TableCellComparer& comparer() const { return m_comparer; }

    // `partners`: the rows of the other side that new ones stand beside.
    void edit(TableSide side, const TableEdit& edit, const QHash<int, int>& partners = {});
    bool canUndo() const { return !m_undoOrder.empty() && !isLoading() && !m_isWorking; }
    bool canRedo() const { return !m_redoOrder.empty() && !isLoading() && !m_isWorking; }
    void undo();
    void redo();
    // While find, replace or sort works on another thread, nothing is edited, so that its result still fits.
    void setWorking(bool working);
    bool isWorking() const { return m_isWorking; }
    // Names the contents of both sides; the same stamp is the same tables.
    struct ContentStamp
    {
        std::array<quint64, 2> openings{};
        std::array<quint64, 2> states{};

        bool operator==(const ContentStamp& other) const = default;
    };
    ContentStamp contentStamp() const;

    // Puts two rows beside each other until the files are reloaded.
    void align(int number, int leftRow, int rightRow);

    struct SaveOptions
    {
        QString path{};
        BackupSettings backup{};
        bool mayReplaceChanged = false;
        bool replaceReadOnly = false;
        bool replaceUnrepresentable = false;
        bool asUtf8 = false;
    };
    void save(TableSide side, const SaveOptions& options);
    bool isSaving() const { return m_sides[0].isSaving || m_sides[1].isSaving; }

    // Looks whether another program changed the files; answers with changedOnDisk().
    void checkDisk();

signals:
    void comparisonChanged();
    void sideChanged(chrono_compare::TableSide side);
    void statusChanged();
    void compared(); // for the first time after loading
    void recompared(); // after an edit
    void edited(chrono_compare::TableSide side, int sheet, int row); // by undo or redo, at this place
    void saveFinished(chrono_compare::TableSide side, const QString& path, const chrono_compare::TextSaveResult& result);
    void changedOnDisk(chrono_compare::TableSide side, bool deleted);

private:
    struct Work
    {
        quint64 loadJob = 0;
        std::stop_source loadStop{};
        std::shared_ptr<std::atomic_int> loadProgress{};
        std::optional<SaveOptions> saveNext{}; // asked for while a save was running
        std::optional<FileStamp> reported{};   // the change on disk that was told already
        bool isChecking = false;
    };

    Side& at(TableSide side) { return m_sides[size_t(side)]; }
    Work& work(TableSide side) { return m_work[size_t(side)]; }
    bool isDisabled(TableSide side) const { return m_settings.sides[size_t(side)].disableEditing; }
    void startLoad(TableSide side, const QString& path);
    void stopLoad(TableSide side);
    void loaded(TableSide side, const FileFormat& format, TableContent content);
    void adoptSyntax(TableSide side);
    void forgetEdits(TableSide side);
    void startCompare(bool isFirst);
    void compareDone(TableComparison comparison, bool isFirst);
    void follow(TableSide side, const TableEdit& edit, const QHash<int, int>& partners);

    TableSessionSettings m_settings;
    std::array<Side, 2> m_sides;
    std::array<Work, 2> m_work;
    TableComparison m_comparison;
    TableCellComparer m_comparer;
    QMap<int, QList<ManualAlignment>> m_alignments;

    bool m_isWorking = false;
    bool m_isComparing = false;
    bool m_isCompared = false;
    bool m_isFirstCompare = true;
    quint64 m_compareJob = 0;
    std::shared_ptr<std::atomic_int> m_progress;
    QString m_compareError;
    QElapsedTimer m_loadTimer;
    double m_loadSeconds = -1;

    quint64 m_lastOpening = 0;
    std::vector<TableSide> m_undoOrder;
    std::vector<TableSide> m_redoOrder;
    QTimer m_progressTimer;
    QTimer m_recompare;
    folders::BackgroundJobs m_jobs;
};

} // namespace chrono_compare
