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

#include "operations/operation_plan.h"

#include "files/atomic_file_writer.h"
#include "operations/disk_item.h"

#include <QCoreApplication>
#include <QFile>
#include <QSet>

#include <algorithm>
#include <utility>

// --- Version ------------------------------------------------------------
// operation_plan.cpp 0.2.31

// --- Version history ----------------------------------------------------
// v0.2.31: Archives, as folders where the request says so
// v0.0.15: Deleting what may not be there
// v0.0.7: Initial release

namespace chrono_compare::operations {

namespace {

// Deeper than any path can be: a followed link that leads back to itself ends here.
constexpr int greatestDepth = 200;

class PlanText
{
    Q_DECLARE_TR_FUNCTIONS(chrono_compare::operations::PlanText)

public:
    static QString insideItself() { return tr("A folder cannot be copied or moved into itself."); }
    static QString tooDeep() { return tr("The folders are too deep, or a symbolic link leads back to its own folder."); }
    static QString unreadableName() { return tr("A name in this folder is not valid UTF-8; that item is left alone."); }
    static QString noPath() { return tr("There is no path."); }
    static QString folderAndFile() { return tr("One is a folder and the other is not."); }
};

QString inFolder(const QString& folder, const QString& name)
{
    if (folder.isEmpty())
        return name;
    return folder.endsWith(QLatin1Char('/')) ? folder + name : folder + QLatin1Char('/') + name;
}

// Archives only lead into themselves by their paths.
bool leadsInto(const QString& target, const QString& folder, const DiskItem& item)
{
    return item.isInPlace ? target.startsWith(folder + QLatin1Char('/')) : isInsideFolder(target, item);
}

bool isNoPath(const QString& path)
{
    return path.isEmpty() || path == QLatin1String("/");
}

FileError missing(const DiskItem& item, const QString& path)
{
    return item.error.ok() ? makeFileError(FileErrorKind::NotFound, path) : item.error;
}

} // namespace

OperationPlanner::OperationPlanner(const OperationRequest& request, Control control)
    : m_request(request)
    , m_control(std::move(control))
{
}

Step OperationPlanner::stepFor(StepKind kind, const QString& source, const QString& target) const
{
    Step step;
    step.kind = kind;
    step.action = m_action->kind;
    step.source = source;
    step.target = target;
    step.actionIndex = m_actionIndex;
    step.confirmReplacing = m_action->confirmReplacing;
    return step;
}

void OperationPlanner::refuse(const FileError& error, const QString& source, const QString& target)
{
    Step step = stepFor(StepKind::Refuse, source, target);
    step.refusal = error;
    m_steps.push_back(step);
}

OperationPlanner::Contents OperationPlanner::contentsOf(const QString& folder, const QString& relativePath)
{
    Contents contents;
    for (;;) {
        FileResult<FolderNames> listed = namesInFolder(folder, m_control.stop);
        if (!listed.ok()) {
            if (listed.error.kind != FileErrorKind::Cancelled && m_control.mayRetry(m_action->kind, listed.error))
                continue;
            contents.complete = false;
            return contents;
        }
        if (listed.value->unreadableNames > 0) {
            refuse({FileErrorKind::Other, folder, PlanText::unreadableName()}, folder, {});
            contents.complete = false;
        }
        for (const QString& name : std::as_const(listed.value->names)) {
            const QString path = inFolder(folder, name);
            if (!m_request.filter
                || m_request.filter({path, inFolder(relativePath, name),
                                     lookAt(path, m_request.followLinks).isFolder()}))
                contents.names.append(name);
            else
                contents.complete = false;
        }
        if (m_control.progressed)
            m_control.progressed(m_steps, folder);
        return contents;
    }
}

// An archive whose contents take part one by one; a move always takes the whole file.
bool OperationPlanner::isOpenedArchive(bool moves, const DiskItem& item, const QString& source,
                                       const QString& target) const
{
    if (moves || !item.isRegular() || !m_request.isArchiveOpened || !m_request.isArchiveOpened(source))
        return false;
    // Without its contents it is only made when it is not there; with them, they go into the one that is.
    return !m_action->withContents || lookAt(target).exists;
}

void OperationPlanner::addTransfer(bool moves, const QString& source, const QString& target,
                                   const QString& relativePath, qsizetype folderStep, int depth)
{
    if (m_control.stop.stop_requested())
        return;
    // A moved link stays a link: what it points to is not the person's to move.
    const DiskItem item = lookAt(source, m_request.followLinks && !moves);
    if (!item.exists)
        return refuse(missing(item, source), source, target);

    if (!item.isFolder() && !isOpenedArchive(moves, item, source, target)) {
        Step step = stepFor(moves ? StepKind::MoveFile : StepKind::CopyFile, source, target);
        step.size = item.size();
        step.folderStep = folderStep;
        m_steps.push_back(step);
        return;
    }
    if (depth > greatestDepth)
        return refuse({FileErrorKind::Other, source, PlanText::tooDeep()}, source, target);
    if (depth == 0) {
        if (lookAt(target).isSameAs(item) || source == target)
            return refuse(makeFileError(FileErrorKind::SameFile, target), source, target);
        if (leadsInto(target, source, item))
            return refuse({FileErrorKind::Other, source, PlanText::insideItself()}, source, target);
    }

    Step make = stepFor(StepKind::MakeFolder, source, target);
    make.folderStep = folderStep;
    make.isFolder = true;
    m_steps.push_back(make);
    const qsizetype made = qsizetype(m_steps.size()) - 1;
    if (m_action->withContents) {
        const Contents contents = contentsOf(source, relativePath);
        for (const QString& name : contents.names) {
            addTransfer(moves, inFolder(source, name), inFolder(target, name), inFolder(relativePath, name), made,
                        depth + 1);
        }
    }
    Step finish = stepFor(StepKind::FinishFolder, source, target);
    finish.folderStep = made;
    finish.isFolder = true;
    finish.removeSource = moves;
    (m_action->withContents ? m_steps : m_lateSteps).push_back(finish);
}

bool OperationPlanner::addDelete(const QString& path, const QString& relativePath, qint64& size, bool& hasReadOnly)
{
    if (m_control.stop.stop_requested())
        return false;
    const DiskItem item = lookAt(path);
    if (!item.exists) {
        refuse(missing(item, path), path, {});
        return false;
    }
    size += item.size();
    hasReadOnly = hasReadOnly || isReadOnly(path);
    if (!item.isFolder()) {
        Step step = stepFor(m_request.useTrash ? StepKind::TrashItem : StepKind::DeleteFile, path, {});
        step.size = item.size();
        m_steps.push_back(step);
        return true;
    }

    bool whole = m_action->withContents;
    if (m_action->withContents) {
        const std::size_t before = m_steps.size();
        qint64 inside = 0;
        bool readOnlyInside = false;
        const Contents contents = contentsOf(path, relativePath);
        whole = contents.complete;
        for (const QString& name : contents.names)
            whole = addDelete(inFolder(path, name), inFolder(relativePath, name), inside, readOnlyInside) && whole;
        size += inside;
        hasReadOnly = hasReadOnly || readOnlyInside;
        if (whole && m_request.useTrash && !m_control.stop.stop_requested()) {
            // The folder goes to the trash in one piece, so that it can come back in one piece.
            m_steps.resize(before);
            Step step = stepFor(StepKind::TrashItem, path, {});
            step.size = inside;
            step.isFolder = true;
            step.hasReadOnly = readOnlyInside;
            m_steps.push_back(step);
            return true;
        }
    }
    Step step = stepFor(StepKind::RemoveFolder, path, {});
    step.isFolder = true;
    (m_action->withContents ? m_steps : m_lateSteps).push_back(step);
    return whole;
}

void OperationPlanner::addExchange(const QString& left, const QString& right, const QString& relativePath)
{
    if (m_control.stop.stop_requested())
        return;
    const DiskItem a = lookAt(left);
    const DiskItem b = lookAt(right);
    if (!a.error.ok())
        return refuse(a.error, left, right);
    if (!b.error.ok())
        return refuse(b.error, right, left);
    if (!b.exists)
        return addTransfer(true, left, right, relativePath, -1, 0);
    if (!a.exists)
        return addTransfer(true, right, left, relativePath, -1, 0);
    if (a.isSameAs(b))
        return refuse(makeFileError(FileErrorKind::SameFile, right), left, right);
    if (a.isFolder() != b.isFolder())
        return refuse({FileErrorKind::Other, left, PlanText::folderAndFile()}, left, right);
    if (!a.isFolder()) {
        Step step = stepFor(StepKind::ExchangeFiles, left, right);
        step.size = a.size() + b.size();
        m_steps.push_back(step);
        return;
    }
    if (leadsInto(right, left, a) || leadsInto(left, right, b))
        return refuse({FileErrorKind::Other, left, PlanText::insideItself()}, left, right);
    if (!m_action->withContents)
        return;
    const QStringList leftNames = contentsOf(left, relativePath).names;
    const QStringList rightNames = contentsOf(right, relativePath).names;
    const QSet<QString> onLeft(leftNames.begin(), leftNames.end());
    const QSet<QString> onRight(rightNames.begin(), rightNames.end());
    // What the filter keeps out on one side stays in its place on both.
    QStringList names;
    for (const QString& name : leftNames) {
        if (onRight.contains(name) || !lookAt(inFolder(right, name)).exists)
            names.append(name);
    }
    for (const QString& name : rightNames) {
        if (!onLeft.contains(name) && !lookAt(inFolder(left, name)).exists)
            names.append(name);
    }
    for (const QString& name : std::as_const(names))
        addExchange(inFolder(left, name), inFolder(right, name), inFolder(relativePath, name));
}

void OperationPlanner::addTouch()
{
    Step step = stepFor(StepKind::Touch, m_action->source, {});
    if (m_action->modified) {
        step.time = systemTime(*m_action->modified);
    } else {
        const DiskItem other = lookAt(m_action->target, m_request.followLinks);
        if (!other.exists)
            return refuse(missing(other, m_action->target), m_action->source, {});
        step.time = other.status.st_mtim;
    }
    m_steps.push_back(step);
}

void OperationPlanner::addRenames(qsizetype first, qsizetype last)
{
    // A name that is still in use becomes free first.
    QList<qsizetype> waiting;
    QSet<QString> inUse;
    for (qsizetype i = first; i < last; ++i) {
        waiting.append(i);
        inUse.insert(m_request.actions.at(i).source);
    }
    const auto add = [this](qsizetype index, const QString& from, const QString& to) {
        m_actionIndex = index;
        m_action = &m_request.actions.at(index);
        m_steps.push_back(stepFor(StepKind::Rename, from, to));
    };
    QList<std::pair<qsizetype, QString>> viaOther;
    while (!waiting.isEmpty()) {
        const auto free = std::find_if(waiting.begin(), waiting.end(), [&](qsizetype index) {
            const Action& action = m_request.actions.at(index);
            return action.target == action.source || !inUse.contains(action.target);
        });
        if (free != waiting.end()) {
            const Action& action = m_request.actions.at(*free);
            inUse.remove(action.source);
            add(*free, action.source, action.target);
            waiting.erase(free);
            continue;
        }
        // They want each other's names: one steps aside.
        const qsizetype index = waiting.takeFirst();
        const Action& action = m_request.actions.at(index);
        inUse.remove(action.source);
        const QString aside = QFile::decodeName(temporaryNameBeside(QFile::encodeName(action.source)));
        add(index, action.source, aside);
        viaOther.append({index, aside});
    }
    for (const auto& [index, aside] : std::as_const(viaOther))
        add(index, aside, m_request.actions.at(index).target);
}

std::vector<Step> OperationPlanner::plan()
{
    for (m_actionIndex = 0; m_actionIndex < m_request.actions.size(); ++m_actionIndex) {
        if (m_control.stop.stop_requested())
            break;
        const Action& action = m_request.actions.at(m_actionIndex);
        m_action = &action;
        const bool needsSource = action.kind != ActionKind::NewFolder;
        const bool needsTarget = action.kind != ActionKind::Delete && action.kind != ActionKind::SetPermissions
            && action.kind != ActionKind::Touch;
        if ((needsSource && isNoPath(action.source)) || (needsTarget && isNoPath(action.target))) {
            refuse({FileErrorKind::Other, action.source, PlanText::noPath()}, action.source, action.target);
            continue;
        }
        switch (action.kind) {
        case ActionKind::Copy:
        case ActionKind::Move:
            addTransfer(action.kind == ActionKind::Move, action.source, action.target, action.relativePath, -1, 0);
            break;
        case ActionKind::Delete: {
            qint64 size = 0;
            bool hasReadOnly = false;
            if (const DiskItem item = lookAt(action.source); action.onlyIfExists && !item.exists && item.error.ok())
                break;
            addDelete(action.source, action.relativePath, size, hasReadOnly);
            break;
        }
        case ActionKind::Exchange:
            addExchange(action.source, action.target, action.relativePath);
            break;
        case ActionKind::Rename: {
            const qsizetype first = m_actionIndex;
            qsizetype last = first + 1;
            while (last < m_request.actions.size() && m_request.actions.at(last).kind == ActionKind::Rename
                   && !isNoPath(m_request.actions.at(last).source) && !isNoPath(m_request.actions.at(last).target))
                ++last;
            addRenames(first, last);
            m_actionIndex = last - 1;
            break;
        }
        case ActionKind::SetPermissions:
            m_steps.push_back(stepFor(StepKind::SetPermissions, action.source, {}));
            break;
        case ActionKind::Touch:
            addTouch();
            break;
        case ActionKind::NewFolder:
            m_steps.push_back(stepFor(StepKind::NewFolder, {}, action.target));
            break;
        }
    }
    // Deepest first, so that a folder is empty when its turn comes.
    std::stable_sort(m_lateSteps.begin(), m_lateSteps.end(),
                     [](const Step& a, const Step& b) { return a.source.size() > b.source.size(); });
    m_steps.insert(m_steps.end(), m_lateSteps.begin(), m_lateSteps.end());
    return std::move(m_steps);
}

} // namespace chrono_compare::operations
