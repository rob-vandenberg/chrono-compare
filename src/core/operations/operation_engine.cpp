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

#include "operations/operation_engine.h"

#include "files/atomic_file_writer.h"
#include "files/file_removal.h"
#include "operations/disk_item.h"
#include "operations/operation_text.h"
#include "places/places.h"
#include "remote/remote_address.h"

#include <QFile>

#include <algorithm>
#include <cerrno>
#include <utility>

// --- Version ------------------------------------------------------------
// operation_engine.cpp 0.2.32

// --- Version history ----------------------------------------------------
// v0.2.32: Remote services
// v0.2.31: Archives are made anew once, at the end
// v0.0.13: Refused when a file changed since it was seen
// v0.0.7: Initial release

namespace chrono_compare::operations {

namespace {

// The resolution of the timestamps of some disks.
constexpr qint64 newerToleranceMilliseconds = 2000;

FileFacts factsOf(const QString& path, const DiskItem& item)
{
    return {path, item.size(), item.modified()};
}

bool isAsSeen(const QString& path, const std::optional<ItemVersion>& seen, bool followLinks)
{
    if (!seen)
        return true;
    const DiskItem item = lookAt(path, followLinks);
    if (!item.exists || !seen->exists)
        return item.exists == seen->exists && item.error.ok();
    return !item.isFolder() && item.size() == seen->size && item.modified().toMSecsSinceEpoch() == seen->modified;
}

// The folder's permissions, and always what is needed to work in it.
constexpr mode_t workInFolder = 0700;

} // namespace

OperationEngine::OperationEngine(const OperationRequest& request, OperationListener& listener, std::stop_token stop)
    : m_request(request)
    , m_listener(listener)
    , m_stop(std::move(stop))
{
    const FileOperationSettings& settings = request.settings;
    if (!settings.confirmReadOnly)
        m_alwaysYes |= QuestionReason::ReadOnly;
    if (!settings.confirmOverwritingNewer)
        m_alwaysYes |= QuestionReason::Newer;
    if (request.isSynchronization) {
        const QuestionReasons all =
            QuestionReason::ReadOnly | QuestionReason::Newer | QuestionReason::Exists | QuestionReason::NoTrash;
        if (settings.synchronize == SynchronizeConfirmations::YesToAll)
            m_alwaysYes = all;
        else if (settings.synchronize == SynchronizeConfirmations::NoToAll)
            m_alwaysNo = all;
    }
}

OperationResult OperationEngine::run()
{
    const places::PlaceWork work;
    const places::JobScope job([this] { return stopped(); });
    log(LogKind::Summary, OperationText::started(m_request));
    OperationPlanner::Control control;
    control.stop = m_stop;
    control.mayRetry = [this](ActionKind action, const FileError& error) {
        const ErrorAnswer answer = answerTo({action, error.path, error});
        if (answer == ErrorAnswer::Retry)
            return !stopped();
        ItemResult item{action, error.path, {}, Outcome::Failed, error};
        m_result.items.append(item);
        ++m_result.failed;
        log(LogKind::Warning, OperationText::failed(action, error));
        return false;
    };
    control.progressed = [this](const std::vector<Step>& steps, const QString& current) {
        m_progress.filesTotal = qint64(steps.size());
        m_progress.current = current;
        report();
    };
    OperationPlanner planner(m_request, control);
    m_steps = planner.plan();
    m_folders.resize(m_steps.size());

    m_progress = {};
    m_progress.isPreparing = false;
    for (const Step& step : m_steps) {
        m_progress.filesTotal += step.countsAsFile() ? 1 : 0;
        m_progress.bytesTotal += step.size;
    }
    for (std::size_t i = 0; i < m_steps.size() && !stopped(); ++i)
        runStep(i);
    m_result.cancelled = m_result.cancelled || m_stop.stop_requested();

    // Whatever happened, no file keeps the name it only waited under.
    for (auto it = m_aside.cbegin(); it != m_aside.cend(); ++it) {
        if (!renameItem(it.key(), it.value(), false).ok())
            log(LogKind::Warning, OperationText::nameKept(it.value(), it.key()));
    }
    commitPlaces();
    m_result.cancelled = m_result.cancelled || m_stop.stop_requested();
    log(LogKind::Summary, OperationText::finished(m_request, m_result));
    return m_result;
}

// The archive a step changes; empty when it changes none.
QString OperationEngine::containerOf(const Step& step) const
{
    if (places::PlaceWork::current()->next().isEmpty())
        return {}; // no archive is changed at all
    for (const QString& path : {step.target, step.source}) {
        if (path.isEmpty())
            continue;
        const std::optional<places::PlacePath> place = places::find(path);
        if (place && places::PlaceWork::current()->startedEdit(place->container))
            return place->container;
        if (step.kind == StepKind::CopyFile && path == step.target)
            break; // out of an archive, which stays as it is
    }
    return {};
}

// Every archive is made anew with all that changed in it. A cancelled operation leaves them as they were.
void OperationEngine::commitPlaces()
{
    places::PlaceWork& work = *places::PlaceWork::current();
    const FileProgress progress = [this](qint64 done, qint64 total) {
        m_progress.fileBytesDone = done;
        m_progress.fileBytesTotal = total;
        report();
    };
    for (QString container = work.next(); !container.isEmpty(); container = work.next()) {
        m_progress.current = container;
        report();
        FileError error = makeFileError(FileErrorKind::Cancelled, container);
        while (!stopped()) {
            error = work.commit(container, [this] { return stopped(); }, progress);
            if (error.ok() || stopped())
                break;
            const ActionKind action = m_request.actions.isEmpty() ? ActionKind::Copy : m_request.actions.first().kind;
            if (answerTo({action, error.path.isEmpty() ? container : error.path, error}) != ErrorAnswer::Retry)
                break;
        }
        if (!error.ok())
            commitFailed(container, error);
        else
            m_uncommitted.remove(container);
        work.drop(container);
    }
}

void OperationEngine::commitFailed(const QString& container, const FileError& error)
{
    // The archive itself is made; what had to wait for it could not be done.
    const bool isMade = !places::PlaceWork::current()->startedEdit(container);
    const QList<Uncommitted> results = isMade ? QList<Uncommitted>() : m_uncommitted.take(container);
    for (const Uncommitted& waiting : results) {
        ItemResult& item = m_result.items[waiting.result];
        if (item.outcome != Outcome::Done)
            continue;
        item.outcome = Outcome::Failed;
        item.error = error;
        m_result.done -= waiting.countsAsFile ? 1 : 0;
    }
    if (error.kind != FileErrorKind::Cancelled) {
        m_result.failed += std::max<qint64>(1, results.size());
        const ActionKind action = m_request.actions.isEmpty() ? ActionKind::Copy : m_request.actions.first().kind;
        log(LogKind::Warning, OperationText::failed(action, error));
    }
    if (!isMade)
        log(LogKind::Warning, OperationText::archiveKept(container));
}

void OperationEngine::runStep(std::size_t index)
{
    const Step& step = m_steps[index];
    m_progress.current = step.source.isEmpty() ? step.target : step.source;
    m_progress.fileBytesDone = 0;
    m_progress.fileBytesTotal = step.size;
    m_bytesBefore = m_progress.bytesDone;
    report();

    Outcome outcome = Outcome::Done;
    FileError error;
    for (;;) {
        if (step.folderStep >= 0 && !m_folders[std::size_t(step.folderStep)].usable) {
            outcome = Outcome::Skipped;
            break;
        }
        outcome = Outcome::Done;
        error = perform(index, outcome);
        if (stopped())
            break;
        if (error.ok())
            break;
        if (error.kind == FileErrorKind::Cancelled) {
            m_result.cancelled = true;
            break;
        }
        outcome = Outcome::Failed;
        if (answerTo({step.action, error.path.isEmpty() ? m_progress.current : error.path, error})
                != ErrorAnswer::Retry
            || stopped())
            break;
    }
    // What was stopped halfway was not done; what got done before the stop was.
    if (stopped() && outcome != Outcome::Failed && (!error.ok() || outcome == Outcome::Skipped))
        return;
    record(step, outcome, error);
    m_progress.filesDone += step.countsAsFile() ? 1 : 0;
    m_progress.bytesDone = m_bytesBefore + step.size;
    report();
}

FileError OperationEngine::perform(std::size_t index, Outcome& outcome)
{
    const Step& step = m_steps[index];
    if (FileError error = checkVersions(step); !error.ok())
        return error;
    switch (step.kind) {
    case StepKind::Refuse:
        return step.refusal;
    case StepKind::MakeFolder:
        return makeFolderLike(index);
    case StepKind::FinishFolder:
        return finishFolder(step, outcome);
    case StepKind::CopyFile:
    case StepKind::MoveFile:
    case StepKind::ExchangeFiles:
        return transfer(step, outcome);
    case StepKind::TrashItem:
        return trash(step, outcome);
    case StepKind::DeleteFile:
        if (permitDelete(step) == Permit::Go)
            return deletePermanently(step.source);
        outcome = Outcome::Skipped;
        return {};
    case StepKind::RemoveFolder: {
        FileError error = deletePermanently(step.source);
        // Kept for what the filter or the person kept in it.
        if (error.kind == FileErrorKind::FolderNotEmpty) {
            outcome = Outcome::Kept;
            return {};
        }
        return error;
    }
    case StepKind::Rename:
        return rename(step);
    case StepKind::SetPermissions:
    case StepKind::Touch:
        return touchOrPermissions(step);
    case StepKind::NewFolder:
        return makeFolder(step.target);
    }
    return {};
}

// Only of the file an action is about, never of what lies in its folder.
FileError OperationEngine::checkVersions(const Step& step) const
{
    const Action& action = m_request.actions.at(step.actionIndex);
    const bool isFileStep = step.kind == StepKind::CopyFile || step.kind == StepKind::MoveFile
        || step.kind == StepKind::DeleteFile || step.kind == StepKind::TrashItem;
    if (!isFileStep || step.source != action.source)
        return {};
    if (!isAsSeen(step.source, action.sourceAsSeen, m_request.followLinks))
        return makeFileError(FileErrorKind::ChangedOnDisk, step.source);
    if (!isAsSeen(step.target, action.targetAsSeen, m_request.followLinks))
        return makeFileError(FileErrorKind::ChangedOnDisk, step.target);
    return {};
}

FileError OperationEngine::makeFolderLike(std::size_t index)
{
    const Step& step = m_steps[index];
    FolderState& state = m_folders[index];
    const DiskItem source = lookAt(step.source, true);
    if (!source.exists)
        return source.error.ok() ? makeFileError(FileErrorKind::NotFound, step.source) : source.error;
    state.source = source.status;
    const DiskItem target = lookAt(step.target, m_request.followLinks);
    if (!target.error.ok())
        return target.error;
    const bool isArchive = source.isRegular() && m_request.isArchiveOpened && m_request.isArchiveOpened(step.source);
    if (target.exists) {
        if (!target.isFolder() && !(isArchive && target.isRegular()))
            return makeFileError(FileErrorKind::AlreadyExists, step.target);
        state.usable = true;
        return {};
    }
    // The same kind of archive, with what takes part of the first.
    if (isArchive) {
        FileError error = places::PlaceWork::current()->makeArchive(step.target);
        state.usable = error.ok();
        return error;
    }
    if (FileError error = makeFolder(step.target); !error.ok())
        return error;
    state.made = true;
    state.usable = true;
    const quint32 mode = (source.status.st_mode & 0777) | workInFolder;
    setPermissions(step.target, mode, 0777 & ~mode, false);
    return {};
}

FileError OperationEngine::finishFolder(const Step& step, Outcome& outcome)
{
    const FolderState& state = m_folders[std::size_t(step.folderStep)];
    if (state.made) {
        // As far as the disk can: a folder without its timestamp is still whole.
        setModified(step.target, state.source.st_mtim, false);
        setPermissions(step.target, state.source.st_mode & 0777, 0777 & ~state.source.st_mode, false);
    }
    if (!step.removeSource)
        return {};
    // What moved into an archive is still here until that is safe.
    if (const QString container = containerOf(step); !container.isEmpty()) {
        const std::optional<places::PlacePath> target = places::find(step.target);
        if (target && target->container == container) {
            places::PlaceWork::current()->afterCommit(container, [source = step.source]() -> FileError {
                const FileError error = deletePermanently(source);
                return error.kind == FileErrorKind::FolderNotEmpty ? FileError{} : error;
            });
            return {};
        }
    }
    FileError error = deletePermanently(step.source);
    if (error.kind == FileErrorKind::FolderNotEmpty) {
        outcome = Outcome::Kept;
        return {};
    }
    return error;
}

FileError OperationEngine::transfer(const Step& step, Outcome& outcome)
{
    const FileProgress progress = [this](qint64 done, qint64 total) {
        m_progress.fileBytesDone = done;
        m_progress.fileBytesTotal = total;
        m_progress.bytesDone = m_bytesBefore + done;
        report();
    };
    const places::JobScope job([this] { return stopped(); }, progress);
    if (step.kind == StepKind::ExchangeFiles)
        return exchangeItems(step.source, step.target, m_stop, progress);

    TransferOptions options;
    options.backup = m_request.backup;
    options.followLinks = m_request.followLinks && step.kind == StepKind::CopyFile;
    if (permitTransfer(step, options) != Permit::Go) {
        outcome = Outcome::Skipped;
        return {};
    }
    // Copy to Folder may name a folder that is not there yet, and a selected file's folder may be missing.
    const QString folder = step.target.first(std::max<qsizetype>(step.target.lastIndexOf(QLatin1Char('/')), 0));
    if (!folder.isEmpty() && !lookAt(folder, true).exists) {
        if (FileError error = makeArchiveLike(step); !error.ok())
            return error;
    }
    if (!folder.isEmpty() && !lookAt(folder, true).exists) {
        if (FileError error = makeFolder(folder); !error.ok())
            return error;
    }
    if (step.kind != StepKind::CopyFile)
        return moveItem(step.source, step.target, options, m_stop, progress);
    FileError error = copyItem(step.source, step.target, options, m_stop, progress);
    if (error.ok() && m_request.touchAfterUpload)
        touchAfterUpload(step);
    return error;
}

// Where a remote service does not take the time of a file, the file takes the one it got there.
void OperationEngine::touchAfterUpload(const Step& step)
{
    if (!remote::isRemotePath(step.target) || remote::isRemotePath(step.source))
        return;
    const DiskItem source = lookAt(step.source, true);
    const DiskItem target = lookAt(step.target, true);
    if (source.isRegular() && !source.isInPlace && target.exists && target.modified() != source.modified())
        setModified(step.source, target.status.st_mtim, true);
}

// Out of an archive that is not there on the other side: the same kind of archive is made there.
FileError OperationEngine::makeArchiveLike(const Step& step)
{
    const std::optional<places::PlacePath> source = places::find(step.source);
    if (!source)
        return {};
    const QString inside = QLatin1Char('/') + source->inside;
    const QString name = source->container.mid(source->container.lastIndexOf(QLatin1Char('/')));
    if (!step.target.endsWith(name + inside))
        return {};
    const QString container = step.target.chopped(inside.size());
    if (lookAt(container, true).exists || places::PlaceWork::current()->startedEdit(container))
        return {};
    const QString folder = container.first(container.lastIndexOf(QLatin1Char('/')));
    if (!folder.isEmpty() && !lookAt(folder, true).exists) {
        if (FileError error = makeFolder(folder); !error.ok())
            return error;
    }
    return places::PlaceWork::current()->makeArchive(container);
}

OperationEngine::Permit OperationEngine::permitTransfer(const Step& step, TransferOptions& options)
{
    const DiskItem target = lookAt(step.target);
    if (!target.exists || target.isFolder())
        return Permit::Go; // the transfer itself refuses a folder
    const DiskItem source = lookAt(step.source, options.followLinks);
    // Refused below, so not worth a question.
    if (source.isSameAs(target))
        return Permit::Go;
    Question question;
    question.action = step.action;
    question.source = factsOf(step.source, source);
    question.target = factsOf(step.target, target);
    if (isReadOnly(step.target))
        question.reasons |= QuestionReason::ReadOnly;
    if (source.exists && target.modified().toMSecsSinceEpoch()
                > source.modified().toMSecsSinceEpoch() + newerToleranceMilliseconds)
        question.reasons |= QuestionReason::Newer;
    const bool replacesInMove = step.kind == StepKind::MoveFile && !m_request.isSynchronization
        && m_request.settings.confirmReplacingDuringMove;
    if (step.confirmReplacing || replacesInMove)
        question.reasons |= QuestionReason::Exists;
    const Permit permit = ask(question);
    options.overwrite = permit == Permit::Go;
    options.replaceReadOnly = options.overwrite && question.reasons.testFlag(QuestionReason::ReadOnly);
    return permit;
}

OperationEngine::Permit OperationEngine::permitDelete(const Step& step)
{
    if (!step.hasReadOnly && !isReadOnly(step.source))
        return Permit::Go;
    Question question;
    question.action = step.action;
    question.reasons = QuestionReason::ReadOnly;
    question.source = factsOf(step.source, lookAt(step.source));
    question.isFolder = step.isFolder;
    return ask(question);
}

FileError OperationEngine::trash(const Step& step, Outcome& outcome)
{
    if (permitDelete(step) != Permit::Go) {
        outcome = Outcome::Skipped;
        return {};
    }
    // Where there is no trash, as in an archive: deleting for good is the person's own choice.
    if (!lookAt(step.source).isInPlace) {
        const FileError error = moveToTrash(step.source);
        if (error.kind != FileErrorKind::TrashFailed || stopped())
            return error;
    }
    Question question;
    question.action = step.action;
    question.reasons = QuestionReason::NoTrash;
    question.source = factsOf(step.source, lookAt(step.source));
    question.isFolder = step.isFolder;
    if (ask(question) != Permit::Go) {
        outcome = Outcome::Skipped;
        return {};
    }
    return removePermanently(step.source);
}

FileError OperationEngine::removePermanently(const QString& path)
{
    if (lookAt(path).isFolder()) {
        FileResult<FolderNames> listed = namesInFolder(path, m_stop);
        if (!listed.ok())
            return listed.error;
        for (const QString& name : std::as_const(listed.value->names)) {
            if (stopped())
                return makeFileError(FileErrorKind::Cancelled, path);
            if (FileError error = removePermanently(path + QLatin1Char('/') + name); !error.ok())
                return error;
        }
    }
    return deletePermanently(path);
}

FileError OperationEngine::rename(const Step& step)
{
    const Action& action = m_request.actions.at(step.actionIndex);
    const DiskItem source = lookAt(step.source);
    if (!source.exists)
        return source.error.ok() ? makeFileError(FileErrorKind::NotFound, step.source) : source.error;
    // On a disk that ignores case, another case of the name is the file itself.
    const bool onlyCase = step.source.compare(step.target, Qt::CaseInsensitive) == 0
        && lookAt(step.target).isSameAs(source);
    if (FileError error = renameItem(step.source, step.target, onlyCase); !error.ok())
        return error;
    m_aside.remove(step.source);
    if (step.target != action.target)
        m_aside.insert(step.target, action.source);
    return {};
}

FileError OperationEngine::touchOrPermissions(const Step& step)
{
    if (step.kind == StepKind::Touch)
        return setModified(step.source, step.time, m_request.followLinks);
    const Action& action = m_request.actions.at(step.actionIndex);
    return setPermissions(step.source, action.setPermissions, action.clearPermissions, m_request.followLinks);
}

OperationEngine::Permit OperationEngine::ask(Question question)
{
    if (question.reasons & m_alwaysNo)
        return Permit::Skip;
    const QuestionReasons open = question.reasons & ~m_alwaysYes;
    if (!open)
        return Permit::Go;
    question.reasons = open;
    const Answer answer = m_listener.ask(question);
    if (m_stop.stop_requested())
        return Permit::Cancel;
    switch (answer) {
    case Answer::YesToAll:
        m_alwaysYes |= open;
        return Permit::Go;
    case Answer::Yes:
        return Permit::Go;
    case Answer::NoToAll:
        m_alwaysNo |= open;
        return Permit::Skip;
    case Answer::No:
        return Permit::Skip;
    case Answer::Cancel:
        break;
    }
    m_result.cancelled = true;
    return Permit::Cancel;
}

ErrorAnswer OperationEngine::answerTo(const FailedItem& item)
{
    if (stopped())
        return ErrorAnswer::Abort;
    if (m_skipAllErrors)
        return ErrorAnswer::Skip;
    const ErrorAnswer answer = m_listener.askAfterError(item);
    if (answer == ErrorAnswer::SkipAll)
        m_skipAllErrors = true;
    if (answer == ErrorAnswer::Abort)
        m_result.cancelled = true;
    return answer;
}

void OperationEngine::record(const Step& step, Outcome outcome, const FileError& error)
{
    // Stepping aside is only half a rename.
    if (step.kind == StepKind::Rename && step.target != m_request.actions.at(step.actionIndex).target
        && outcome == Outcome::Done)
        return;
    m_result.items.append({step.action, step.source, step.target, outcome, error});
    if (outcome == Outcome::Done) {
        if (const QString container = containerOf(step); !container.isEmpty())
            m_uncommitted[container].append({m_result.items.size() - 1, step.countsAsFile()});
    }
    if (outcome == Outcome::Failed) {
        ++m_result.failed;
        log(LogKind::Warning, OperationText::failed(step.action, error));
        return;
    }
    if (outcome == Outcome::Done && step.countsAsFile()) {
        ++m_result.done;
        if (step.kind == StepKind::CopyFile || step.kind == StepKind::MoveFile
            || step.kind == StepKind::ExchangeFiles)
            m_result.bytes += step.size;
    }
    if (outcome == Outcome::Skipped && step.countsAsFile())
        ++m_result.skipped;
    if (outcome == Outcome::Done && step.kind == StepKind::FinishFolder)
        return;
    if (const QString text = OperationText::done(step.action, step.source, step.target, outcome); !text.isEmpty())
        log(LogKind::Detail, text);
}

void OperationEngine::log(LogKind kind, const QString& text)
{
    const LogEntry entry{QDateTime::currentDateTime(), kind, text};
    m_result.log.append(entry);
    m_listener.logged(entry);
}

void OperationEngine::report()
{
    m_listener.progressed(m_progress);
}

} // namespace chrono_compare::operations
